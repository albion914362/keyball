/*
 * albion/rp_features.h — RP2040 版だけで使う機能（QWERTY / 大西 共通）
 * keymaps/albion_*_rp/keymap.c から読み込む。Pro Micro 版では使わない。
 *
 *  - 精密モード（ALB_PREC: 押している間だけボールを遅くする。Remap では「USER03」）
 *  - 親指の長押しキーごとの長押し時間
 *  - レイヤーで使うキーだけ光らせる（L1〜L4。何も割り当てていないキーは消す）
 *  - Caps Lock 中は左上、かな入力中は右上を光らせる
 *  - OLED: 起動アニメ、スクリーンセーバー、打鍵速度グラフ（USB 側）、Luna の追加の動き（反対側）
 *
 * 前提: このファイルの前に Pro Micro 版の keymap.c を、関数名を base_* に読み替えて読み込んでおく。
 */
#pragma once

#include <stdlib.h>
#include "transactions.h"

// ---------------------------------------------------------------------------
// キーコード
enum albion_rp_keycodes {
  ALB_PREC = KC_MY_BTN3 + 1, // 精密モード（Remap の USER03）
};

// ---------------------------------------------------------------------------
// USB 側 → 反対側に送る状態
#define ALB_F_CAPS 0x01
#define ALB_F_IME  0x02

typedef struct {
  uint8_t layer;     // 今いちばん上のレイヤー
  uint8_t flags;     // ALB_F_*
  uint8_t jump_seq;  // スペースを押すたびに 1 増える（Luna のジャンプ用）
  uint8_t idle_sec;  // 最後に触ってからの秒数（255 で止まる）
  uint8_t mask[10];  // レイヤーで使うキーの LED（1 = 光らせる）
} albion_sync_t;

static albion_sync_t alb_state;      // 両側で使う今の状態
static albion_sync_t alb_sent;       // 最後に送った状態（USB 側）
static uint16_t      alb_sent_timer;
static bool          alb_ime_on;
static uint8_t       alb_jump_seq;
static uint8_t       alb_prec_saved;
static bool          alb_prec_on;

static void alb_sync_handler(uint8_t in_len, const void *in, uint8_t out_len, void *out)
{
  if (in_len == sizeof(albion_sync_t)) memcpy(&alb_state, in, sizeof(albion_sync_t));
}

static bool alb_led_lit(uint8_t i) { return alb_state.mask[i >> 3] & (1 << (i & 7)); }

// レイヤーで使うキー（透過・未割り当て以外）の LED を求める（USB 側）
static void alb_update_mask(uint8_t layer)
{
  memset(alb_state.mask, 0, sizeof(alb_state.mask));
  for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
    for (uint8_t col = 0; col < MATRIX_COLS; col++) {
      uint8_t led = g_led_config.matrix_co[row][col];
      if (led == NO_LED || led >= 80) continue;
      uint16_t kc = keymap_key_to_keycode(layer, (keypos_t){.row = row, .col = col});
      if (kc != KC_TRNS && kc != KC_NO) alb_state.mask[led >> 3] |= 1 << (led & 7);
    }
  }
}

// ---------------------------------------------------------------------------
// 長押し時間（親指キーごと）
uint16_t get_tapping_term(uint16_t keycode, keyrecord_t *record)
{
  switch (keycode) {
  case LT(2, KC_SPC):  return 220; // Space: 長め（空白の打ち間違いでレイヤーに入らない）
  case LT(2, KC_ENT):  return 200;
  case LT(1, KC_LNG2): return 180; // 英数・かな: 短め（記号レイヤーにすぐ入れる）
  case LT(3, KC_LNG1): return 180;
  default:             return TAPPING_TERM;
  }
}

// ---------------------------------------------------------------------------
// キー入力
bool process_record_user(uint16_t keycode, keyrecord_t *record)
{
  bool pressed = record->event.pressed;
  uint16_t tap_kc = keycode;
  if (IS_QK_LAYER_TAP(keycode) && record->tap.count) tap_kc = QK_LAYER_TAP_GET_TAP_KEYCODE(keycode);

  if (pressed) {
    if (tap_kc == KC_LNG1) alb_ime_on = true;   // かな
    if (tap_kc == KC_LNG2) alb_ime_on = false;  // 英数
    if (tap_kc == KC_SPC)  alb_jump_seq++;      // Luna がジャンプ
  }

  if (keycode == ALB_PREC) {
    if (pressed && !alb_prec_on) {
      alb_prec_saved = keyball_get_cpi();
      alb_prec_on    = true;
      keyball_set_cpi(ALBION_PRECISION_CPI);
    } else if (!pressed && alb_prec_on) {
      alb_prec_on = false;
      keyball_set_cpi(alb_prec_saved);
    }
    return false;
  }
  return base_process_record_user(keycode, record);
}

// ---------------------------------------------------------------------------
// 起動・レイヤー・毎回の処理
void keyboard_post_init_user(void)
{
  if (!is_keyboard_master()) transaction_register_rpc(ALBION_SYNC, alb_sync_handler);
  base_keyboard_post_init_user();
}

layer_state_t layer_state_set_user(layer_state_t state)
{
  state = base_layer_state_set_user(state);
  alb_state.layer = get_highest_layer(state);
  alb_update_mask(alb_state.layer);
  return state;
}

void housekeeping_task_user(void)
{
  if (!is_keyboard_master()) return;
  uint32_t idle = last_input_activity_elapsed() / 1000;
  alb_state.idle_sec = idle > 255 ? 255 : idle;
  alb_state.flags    = (host_keyboard_led_state().caps_lock ? ALB_F_CAPS : 0) | (alb_ime_on ? ALB_F_IME : 0);
  alb_state.jump_seq = alb_jump_seq;
  if (memcmp(&alb_state, &alb_sent, sizeof(alb_state)) != 0 || timer_elapsed(alb_sent_timer) > 1000) {
    if (transaction_rpc_send(ALBION_SYNC, sizeof(alb_state), &alb_state)) {
      alb_sent       = alb_state;
      alb_sent_timer = timer_read();
    }
  }
}

// ---------------------------------------------------------------------------
// LED: レイヤーで使うキーだけ光らせる、Caps・IME の表示
#ifdef RGB_MATRIX_ENABLE
bool rgb_matrix_indicators_advanced_user(uint8_t led_min, uint8_t led_max)
{
  if (alb_state.layer > 0) {
    for (uint8_t i = led_min; i < led_max; i++) {
      if (HAS_FLAGS(g_led_config.flags[i], LED_FLAG_KEYLIGHT) && !alb_led_lit(i)) rgb_matrix_set_color(i, 0, 0, 0);
    }
  }
  uint8_t v = rgb_matrix_get_val();
  if (v < 40) v = 40;
  if ((alb_state.flags & ALB_F_CAPS) && ALBION_CAPS_LED >= led_min && ALBION_CAPS_LED < led_max)
    rgb_matrix_set_color(ALBION_CAPS_LED, v, v, v);              // 白
  if ((alb_state.flags & ALB_F_IME) && ALBION_IME_LED >= led_min && ALBION_IME_LED < led_max)
    rgb_matrix_set_color(ALBION_IME_LED, v, v / 3, 0);           // オレンジ
  return false;
}
#endif

// ---------------------------------------------------------------------------
// OLED
#ifdef OLED_ENABLE

// 起動アニメ: 「albion's Keyball61」が右から左へ流れる
static bool alb_render_boot(void)
{
  static bool done = false;
  if (done) return false;
  uint32_t t = timer_read32();
  if (t >= ALBION_BOOT_ANIM_MS) {
    done = true;
    oled_clear();
    return false;
  }
  static const char msg[] PROGMEM = "albion's Keyball61";
  const int8_t len  = sizeof(msg) - 1;
  int8_t       head = 21 - (int8_t)(t * (21 + len) / ALBION_BOOT_ANIM_MS); // 先頭の文字の位置
  oled_set_cursor(0, 1);
  for (int8_t c = 0; c < 21; c++) {
    int8_t k = c - head;
    oled_write_char(k >= 0 && k < len ? pgm_read_byte(msg + k) : ' ', false);
  }
  return true;
}

// スクリーンセーバー: 星が右から左へ流れる
#define ALB_STARS 14
static bool alb_render_saver(uint8_t idle_sec)
{
  static bool     active = false;
  static uint16_t timer  = 0;
  static uint8_t  sx[ALB_STARS], sy[ALB_STARS], sv[ALB_STARS];
  if (idle_sec < ALBION_SAVER_SEC) {
    if (active) {
      active = false;
      oled_clear();
    }
    return false;
  }
  if (!is_oled_on()) return true; // 画面が消えたら描かない（描くと画面が点いてしまう）
  if (!active) {
    active = true;
    oled_clear();
    for (uint8_t i = 0; i < ALB_STARS; i++) {
      sx[i] = rand() % OLED_DISPLAY_WIDTH;
      sy[i] = rand() % OLED_DISPLAY_HEIGHT;
      sv[i] = 1 + rand() % 3;
    }
  }
  if (timer_elapsed(timer) < 60) return true;
  timer = timer_read();
  for (uint8_t i = 0; i < ALB_STARS; i++) {
    oled_write_pixel(sx[i], sy[i], false);
    if (sx[i] < sv[i]) {
      sx[i] = OLED_DISPLAY_WIDTH - 1;
      sy[i] = rand() % OLED_DISPLAY_HEIGHT;
      sv[i] = 1 + rand() % 3;
    } else {
      sx[i] -= sv[i];
    }
    oled_write_pixel(sx[i], sy[i], true);
  }
  return true;
}

// 打鍵速度グラフ（USB 側の右下、x 60〜127・y 16〜31）
#define ALB_GRAPH_X 60
#define ALB_GRAPH_W (OLED_DISPLAY_WIDTH - ALB_GRAPH_X)
#define ALB_GRAPH_Y 16
#define ALB_GRAPH_H 16
#define ALB_GRAPH_MAX_WPM 120
static void alb_render_wpm_graph(bool force)
{
  static uint8_t  hist[ALB_GRAPH_W];
  static uint16_t timer = 0;
  if (!force && timer_elapsed(timer) < 1000) return; // 1 秒ごとに 1 ドット流れる（約 1 分ぶん）
  timer = timer_read();
  memmove(hist, hist + 1, ALB_GRAPH_W - 1);
  uint8_t wpm = get_current_wpm();
  if (wpm > ALB_GRAPH_MAX_WPM) wpm = ALB_GRAPH_MAX_WPM;
  hist[ALB_GRAPH_W - 1] = (uint16_t)wpm * (ALB_GRAPH_H - 1) / ALB_GRAPH_MAX_WPM;
  for (uint8_t x = 0; x < ALB_GRAPH_W; x++) {
    for (uint8_t y = 0; y < ALB_GRAPH_H; y++) {
      bool on = (y == ALB_GRAPH_H - 1) || (ALB_GRAPH_H - 1 - y) <= hist[x];
      if (hist[x] == 0 && y != ALB_GRAPH_H - 1) on = false;
      oled_write_pixel(ALB_GRAPH_X + x, ALB_GRAPH_Y + y, on);
    }
  }
}

void oledkit_render_info_user(void)
{
  if (alb_render_boot()) return;
  static bool was_saver = false;
  bool saver = alb_render_saver(alb_state.idle_sec);
  if (saver) {
    was_saver = true;
    return;
  }
  base_oledkit_render_info_user(); // Ball 行・CPI 行・Layer（Pro Micro 版と同じ）
  oled_set_cursor(0, 3);
  oled_write_P(PSTR("WPM:"), false);
  oled_write(get_u8_str(get_current_wpm(), ' '), false);
  alb_render_wpm_graph(was_saver);
  was_saver = false;
}

// Luna（反対側）: Pro Micro 版の動きに、Space でジャンプ・Caps Lock 中は吠え続ける・L3/L4 で座るを足す
#define LUNA_JUMP_MS 400
void oledkit_render_logo_user(void)
{
  if (alb_render_boot()) return;
  if (alb_render_saver(alb_state.idle_sec)) {
    luna_timer = 0;
    return;
  }
  if (!is_oled_on()) return;
  if (timer_elapsed(luna_timer) < LUNA_FRAME_MS) return;
  luna_timer = timer_read();
  luna_frame ^= 1;

  static uint8_t  seen_seq = 0;
  static uint16_t jump_timer;
  static bool     jumping     = false;
  static bool     was_jumping = false;
  if (alb_state.jump_seq != seen_seq) {
    seen_seq   = alb_state.jump_seq;
    jump_timer = timer_read();
    jumping    = true;
  }
  // 時間がたったら着地（タイマーは約65秒で一周するので、着地したらもう時間は見ない）
  if (jumping && timer_elapsed(jump_timer) >= LUNA_JUMP_MS) jumping = false;

  uint8_t wpm  = get_current_wpm();
  uint8_t mods = get_mods();
  uint8_t pose;
  if (alb_state.layer >= 3)                                       pose = LUNA_SIT;   // スクロール・クリック中は座って待つ
  else if (mods & MOD_MASK_CTRL)                                  pose = LUNA_SNEAK;
  else if ((mods & MOD_MASK_SHIFT) || (alb_state.flags & ALB_F_CAPS)) pose = LUNA_BARK;
  else if (wpm <= LUNA_MIN_WALK_SPEED)                            pose = LUNA_SIT;
  else if (wpm <= LUNA_MIN_RUN_SPEED)                             pose = LUNA_WALK;
  else                                                            pose = LUNA_RUN;

  bool redraw = jumping != was_jumping;
  if (pose == LUNA_WALK || pose == LUNA_RUN) {
    luna_x += (pose == LUNA_RUN) ? 2 : 1;
    if (luna_x > 16) luna_x = 0;
    redraw = true;
  }
  if (redraw) oled_clear();
  was_jumping = jumping;

  const char *p   = luna_frames[pose][luna_frame];
  uint8_t     top = jumping ? 0 : 1;
  for (uint8_t page = 0; page < 3; page++) {
    oled_set_cursor(luna_x, top + page);
    oled_write_raw_P(p + page * 32, 32);
  }
}

#endif // OLED_ENABLE
