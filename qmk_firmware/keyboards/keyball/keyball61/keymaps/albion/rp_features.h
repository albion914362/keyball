/*
 * albion/rp_features.h — RP2040 版だけで使う機能（QWERTY / 大西 共通）
 * keymaps/albion_*_rp/keymap.c から読み込む。Pro Micro 版では使わない。
 *
 *  - 精密モード（ALB_PREC: 押している間だけボールを遅くする。Remap では「USER03」）
 *  - 親指の長押しキーごとの長押し時間
 *  - レイヤーで使うキーだけ光らせる（L1〜L4。何も割り当てていないキーは消す）
 *  - Caps Lock 中は左上、かな入力中は右上を光らせる
 *  - OLED: 起動アニメ、スクリーンセーバー、打鍵速度グラフ（USB 側）、Luna の追加の動き（反対側）
 *  - OLED（2026-12-06 追加）: カタカナ（N1）、画面の切り替えキー ALB_OLED（Remap では「USER04」）で
 *    打鍵数・稼働時間のページ（P6・N4）、ボールの動きレーダー（P7）、レイヤー切り替えの反転（P10）、
 *    待機中に Luna が寝る（N5）、ボールの向きに Luna が走る（N6）、焼き付き対策の位置ずらし（N8）
 *  - USB ケーブルのまま（WebHID で）ファームを書き換える機能（会社 PC 向け。fw_update_rp.h）
 *
 * 前提: このファイルの前に Pro Micro 版の keymap.c を、関数名を base_* に読み替えて読み込んでおく。
 */
#pragma once

#include <stdlib.h>
#include "transactions.h"
#include "fw_update_rp.h"
#ifdef OLED_ENABLE
#    include "i2c_master.h"
#    include "oled_kana.h"
#endif

// ---------------------------------------------------------------------------
// キーコード
enum albion_rp_keycodes {
  ALB_PREC = KC_MY_BTN3 + 1, // 精密モード（Remap の USER03）
  ALB_OLED,                  // USB 側の OLED のページ切り替え（Remap の USER04）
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
  int8_t   ball_dir;   // ボールの横の動き（-2 左に速く 〜 +2 右に速く、0 止まっている）（Luna 用）
  uint8_t  reserved;
  uint32_t keys_total; // 累計の打鍵数（反対側も 10 分ごとに保存する）
} albion_sync_t;

static albion_sync_t alb_state;      // 両側で使う今の状態
static albion_sync_t alb_sent;       // 最後に送った状態（USB 側）
static uint16_t      alb_sent_timer;
static bool          alb_ime_on;
static uint8_t       alb_jump_seq;
static uint8_t       alb_prec_saved;
static bool          alb_prec_on;
#ifdef OLED_ENABLE
static void alb_oled_next_page(void);
#endif

// 打鍵数（P6）
static uint32_t alb_keys_session;   // 電源を入れてからの打鍵数（USB 側）
static uint32_t alb_total_saved;    // この側に保存してある累計
static uint32_t alb_total_save_timer;
static bool     alb_total_merged;   // 反対側に保存してある累計と突き合わせたか（USB 側）

static uint32_t alb_read_total(void)
{
  uint32_t v = eeconfig_read_user();
  return v == 0xFFFFFFFF ? 0 : v;
}

// 累計が増えていたら ALBION_STATS_SAVE_MIN 分ごとに保存する（書き込み回数を抑えるため）
static void alb_save_total(uint32_t total)
{
  if (total <= alb_total_saved) return;
  if (timer_elapsed32(alb_total_save_timer) < (uint32_t)ALBION_STATS_SAVE_MIN * 60000UL) return;
  eeconfig_update_user(total);
  alb_total_saved      = total;
  alb_total_save_timer = timer_read32();
}

static void alb_sync_handler(uint8_t in_len, const void *in, uint8_t out_len, void *out)
{
  if (in_len == sizeof(albion_sync_t)) memcpy(&alb_state, in, sizeof(albion_sync_t));
  if (out_len >= sizeof(uint32_t)) memcpy(out, &alb_total_saved, sizeof(uint32_t)); // 反対側の保存値を返す
}

static inline bool alb_led_lit(uint8_t i) { return alb_state.mask[i >> 3] & (1 << (i & 7)); }

// レイヤーで使うキー（透過・未割り当て以外）の LED を求める（USB 側）
static void alb_update_mask(uint8_t layer)
{
  memset(alb_state.mask, 0, sizeof(alb_state.mask));
#ifdef RGB_MATRIX_ENABLE  // LED なし（RGB_MATRIX_ENABLE = no）でもビルドできるように
  for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
    for (uint8_t col = 0; col < MATRIX_COLS; col++) {
      uint8_t led = g_led_config.matrix_co[row][col];
      if (led == NO_LED || led >= 80) continue;
      uint16_t kc = keymap_key_to_keycode(layer, (keypos_t){.row = row, .col = col});
      if (kc != KC_TRNS && kc != KC_NO) alb_state.mask[led >> 3] |= 1 << (led & 7);
    }
  }
#else
  (void)layer;
#endif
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
    alb_keys_session++;                         // 打鍵数（P6）
    alb_state.keys_total++;
    if (tap_kc == KC_LNG1) alb_ime_on = true;   // かな
    if (tap_kc == KC_LNG2) alb_ime_on = false;  // 英数
    if (tap_kc == KC_SPC)  alb_jump_seq++;      // Luna がジャンプ
  }

#ifdef OLED_ENABLE
  if (keycode == ALB_OLED) {
    if (pressed) alb_oled_next_page();
    return false;
  }
#endif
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
  alb_total_saved      = alb_read_total();
  alb_total_save_timer = timer_read32();
  alb_state.keys_total = alb_total_saved;
  if (!is_keyboard_master()) transaction_register_rpc(ALBION_SYNC, alb_sync_handler);
#ifdef RGB_MATRIX_ENABLE  // Pro Micro 版の keymap.c は LED ありのときだけ keyboard_post_init_user を持つ
  base_keyboard_post_init_user();
#endif
}

layer_state_t layer_state_set_user(layer_state_t state)
{
  state = base_layer_state_set_user(state);
  alb_state.layer = get_highest_layer(state);
  alb_update_mask(alb_state.layer);
  return state;
}

// ボールの横の動きを -2〜+2 にまとめる（止まってから 0.3 秒は前の向きを保つ）
static int8_t alb_ball_dir(void)
{
  static int8_t   dir   = 0;
  static uint16_t timer = 0;
  int16_t x = keyball.last_mouse.x;
  if (x != 0) {
    dir   = x >= 8 ? 2 : x > 0 ? 1 : x <= -8 ? -2 : -1;
    timer = timer_read();
  } else if (dir != 0 && timer_elapsed(timer) > 300) {
    dir = 0;
  }
  return dir;
}

void housekeeping_task_user(void)
{
  alb_fwu_task(); // WebHID で受け取ったファームの書き換え（受け取りが終わったときだけ動く）
  if (!is_keyboard_master()) {
    alb_save_total(alb_state.keys_total); // 反対側も累計を保存しておく（USB をさす側を変えても続きから数える）
    return;
  }
  uint32_t idle = last_input_activity_elapsed() / 1000;
  alb_state.idle_sec = idle > 255 ? 255 : idle;
  alb_state.flags    = (host_keyboard_led_state().caps_lock ? ALB_F_CAPS : 0) | (alb_ime_on ? ALB_F_IME : 0);
  alb_state.jump_seq = alb_jump_seq;
  alb_state.ball_dir = alb_ball_dir();
  if (memcmp(&alb_state, &alb_sent, sizeof(alb_state)) != 0 || timer_elapsed(alb_sent_timer) > 1000) {
    bool ok;
    if (!alb_total_merged) {
      // 最初の 1 回は反対側に保存してある累計を受け取り、多いほうに合わせる
      uint32_t other = 0;
      ok = transaction_rpc_exec(ALBION_SYNC, sizeof(alb_state), &alb_state, sizeof(other), &other);
      if (ok) {
        if (other != 0xFFFFFFFF && other > alb_total_saved) alb_state.keys_total += other - alb_total_saved;
        alb_total_merged = true;
      }
    } else {
      ok = transaction_rpc_send(ALBION_SYNC, sizeof(alb_state), &alb_state);
    }
    if (ok) {
      alb_sent       = alb_state;
      alb_sent_timer = timer_read();
    }
  }
  alb_save_total(alb_state.keys_total);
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

// 焼き付き対策（N8）: ALBION_OLED_SHIFT_MIN 分ごとに表示全体を 1 ドット下にずらす・戻す。
// 画面の表示開始行（SSD1306 の Display Start Line）を 0 ⇔ 63 に切り替える。
// 63 にすると一番上の行に画面メモリの 63 行目（使っていない所）が出るので、最初にそこを消しておく。
// ずらしている間は一番下の 1 行（y = 31）が見えなくなるので、グラフ・レーダーは y = 30 までに描く。
static void alb_oled_shift(void)
{
#if ALBION_OLED_SHIFT_MIN > 0
  static bool     ready   = false;
  static bool     shifted = false;
  static uint32_t timer   = 0;
  if (!ready) {
    static const uint8_t addr[] = {0x00, 0x21, 0, OLED_DISPLAY_WIDTH - 1, 0x22, 7, 7}; // 7 ページ目（56〜63 行）
    uint8_t zero[OLED_DISPLAY_WIDTH] = {0};
    if (i2c_transmit(OLED_DISPLAY_ADDRESS << 1, addr, sizeof(addr), OLED_I2C_TIMEOUT) == I2C_STATUS_SUCCESS &&
        i2c_write_register(OLED_DISPLAY_ADDRESS << 1, 0x40, zero, sizeof(zero), OLED_I2C_TIMEOUT) == I2C_STATUS_SUCCESS) {
      ready = true;
      timer = timer_read32();
    }
    return;
  }
  if (timer_elapsed32(timer) < (uint32_t)ALBION_OLED_SHIFT_MIN * 60000UL) return;
  timer   = timer_read32();
  shifted = !shifted;
  uint8_t cmd[] = {0x00, (uint8_t)(0x40 | (shifted ? 63 : 0))};
  i2c_transmit(OLED_DISPLAY_ADDRESS << 1, cmd, sizeof(cmd), OLED_I2C_TIMEOUT);
#endif
}

// 数字を右寄せして書く（width 文字）。comma なら 3 桁ごとにカンマを入れる
static void alb_write_number(uint32_t v, uint8_t width, bool comma)
{
  char    buf[16];
  uint8_t n = 0, digits = 0;
  do {
    if (comma && digits && digits % 3 == 0) buf[n++] = ',';
    buf[n++] = '0' + v % 10;
    v /= 10;
    digits++;
  } while (v && n < sizeof(buf));
  for (uint8_t i = n; i < width; i++) oled_write_char(' ', false);
  while (n) oled_write_char(buf[--n], false);
}

static void alb_write_2d(uint8_t v)
{
  oled_write_char('0' + v / 10 % 10, false);
  oled_write_char('0' + v % 10, false);
}

// USB 側のページ（N4）: 0 = いつもの画面、1 = 打鍵数・稼働時間（P6）
#define ALB_PAGES 2
static uint8_t alb_page       = 0;
static bool    alb_page_dirty = true;
static void alb_oled_next_page(void)
{
  alb_page       = (alb_page + 1) % ALB_PAGES;
  alb_page_dirty = true;
}

// 打鍵速度グラフ（USB 側の右下、x 76〜127・y 16〜30。1 秒ごとに 1 ドット流れる、約 50 秒ぶん）
#define ALB_GRAPH_X 76
#define ALB_GRAPH_W (OLED_DISPLAY_WIDTH - ALB_GRAPH_X)
#define ALB_GRAPH_Y 16
#define ALB_GRAPH_H 15
#define ALB_GRAPH_MAX_WPM 120
static uint8_t alb_wpm_hist[ALB_GRAPH_W];
static bool alb_update_wpm_hist(void)
{
  static uint16_t timer = 0;
  if (timer_elapsed(timer) < 1000) return false;
  timer = timer_read();
  memmove(alb_wpm_hist, alb_wpm_hist + 1, ALB_GRAPH_W - 1);
  uint8_t wpm = get_current_wpm();
  if (wpm > ALB_GRAPH_MAX_WPM) wpm = ALB_GRAPH_MAX_WPM;
  alb_wpm_hist[ALB_GRAPH_W - 1] = (uint16_t)wpm * (ALB_GRAPH_H - 1) / ALB_GRAPH_MAX_WPM;
  return true;
}
static void alb_render_wpm_graph(void)
{
  for (uint8_t x = 0; x < ALB_GRAPH_W; x++) {
    uint8_t h = alb_wpm_hist[x];
    for (uint8_t y = 0; y < ALB_GRAPH_H; y++) {
      bool on = (y == ALB_GRAPH_H - 1) || (h > 0 && (ALB_GRAPH_H - 1 - y) <= h);
      oled_write_pixel(ALB_GRAPH_X + x, ALB_GRAPH_Y + y, on);
    }
  }
}

// ボールの動きレーダー（P7）: x 58〜72・y 16〜30 の四角の中で、点がボールを動かした向きに動く
#define ALB_RADAR_X 58
#define ALB_RADAR_Y 16
#define ALB_RADAR_S 15
static void alb_render_radar(bool force)
{
  static uint16_t timer = 0;
  static int16_t  ax = 0, ay = 0; // 動きをならした値
  static int8_t   px = 0, py = 0; // いま描いている点の位置（中心から）
  if (!force && timer_elapsed(timer) < 50) return;
  timer = timer_read();
  int16_t mx = keyball.last_mouse.x, my = keyball.last_mouse.y;
  if (mx == 0 && my == 0) { // スクロール中は h・v で動かす
    mx = keyball.last_mouse.h;
    my = -keyball.last_mouse.v;
  }
  ax = ax * 3 / 4 + mx;
  ay = ay * 3 / 4 + my;
  int8_t nx = ax / 4, ny = ay / 4;
  const int8_t lim = ALB_RADAR_S / 2 - 2;
  if (nx > lim) nx = lim;
  if (nx < -lim) nx = -lim;
  if (ny > lim) ny = lim;
  if (ny < -lim) ny = -lim;
  const uint8_t cx = ALB_RADAR_X + ALB_RADAR_S / 2, cy = ALB_RADAR_Y + ALB_RADAR_S / 2;
  if (force) {
    for (uint8_t i = 0; i < ALB_RADAR_S; i++) { // 外枠は点線
      bool on = (i % 2) == 0;
      oled_write_pixel(ALB_RADAR_X + i, ALB_RADAR_Y, on);
      oled_write_pixel(ALB_RADAR_X + i, ALB_RADAR_Y + ALB_RADAR_S - 1, on);
      oled_write_pixel(ALB_RADAR_X, ALB_RADAR_Y + i, on);
      oled_write_pixel(ALB_RADAR_X + ALB_RADAR_S - 1, ALB_RADAR_Y + i, on);
    }
  }
  if (!force && nx == px && ny == py) return;
  // 前の点を消して、中心の印と新しい点（2x2）を描く
  for (uint8_t dx = 0; dx < 2; dx++)
    for (uint8_t dy = 0; dy < 2; dy++) oled_write_pixel(cx + px + dx - 1, cy + py + dy - 1, false);
  oled_write_pixel(cx, cy, true);
  px = nx;
  py = ny;
  for (uint8_t dx = 0; dx < 2; dx++)
    for (uint8_t dy = 0; dy < 2; dy++) oled_write_pixel(cx + px + dx - 1, cy + py + dy - 1, true);
}

// 打鍵数・稼働時間のページ（P6）
static void alb_render_stats_page(void)
{
  oled_set_cursor(0, 0);
  oled_write_P(PSTR(KN_TA KN_DAK KN_KE KN_NN KN_SU KN_U), false); // ﾀﾞｹﾝｽｳ（電源を入れてから）
  alb_write_number(alb_keys_session, 15, true);
  oled_set_cursor(0, 1);
  oled_write_P(PSTR(KN_RU KN_I KN_KE KN_I), false); // ﾙｲｹｲ
  alb_write_number(alb_state.keys_total, 17, true);
  oled_set_cursor(0, 2);
  oled_write_P(PSTR(KN_KI KN_TO KN_DAK KN_U " " KN_SI KN_DAK KN_KA KN_NN), false); // ｷﾄﾞｳ ｼﾞｶﾝ
  uint32_t sec = timer_read32() / 1000;
  uint32_t h   = sec / 3600;
  oled_write_P(PSTR("  "), false);
  alb_write_number(h, 4, false); // 時間（約 1193 時間で 0 に戻る）
  oled_write_char(':', false);
  alb_write_2d(sec / 60 % 60);
  oled_write_char(':', false);
  alb_write_2d(sec % 60);
  oled_set_cursor(0, 3);
  oled_write_P(PSTR(KN_HE KN_HAN KN_BAR KN_SI KN_DAK "            2/2"), false); // ﾍﾟｰｼﾞ
}

void oledkit_render_info_user(void)
{
  alb_oled_shift();
  if (alb_render_boot()) return;
  static bool was_saver = false;
  bool saver = alb_render_saver(alb_state.idle_sec);
  if (saver) {
    was_saver = true;
    return;
  }
  bool updated = alb_update_wpm_hist();
  bool force   = was_saver || alb_page_dirty;
  if (alb_page_dirty) {
    oled_clear();
    alb_page_dirty = false;
  }
  was_saver = false;
  if (alb_page == 1) {
    alb_render_stats_page();
    return;
  }
  base_oledkit_render_info_user(); // Ball 行・CPI 行・Layer（Pro Micro 版と同じ）
  // レイヤーが変わったら Layer 行を少しの間反転する（P10）
  static uint8_t  shown_layer = 0;
  static uint16_t flash_timer = 0;
  static bool     flashing    = false;
  if (alb_state.layer != shown_layer) {
    shown_layer = alb_state.layer;
    flash_timer = timer_read();
    flashing    = true;
  }
  if (flashing && timer_elapsed(flash_timer) >= ALBION_LAYER_FLASH_MS) flashing = false;
  if (flashing) {
    oled_set_cursor(0, 2);
    oled_write_P(PSTR("Layer:"), true);
    oled_write(get_u8_str(get_highest_layer(layer_state), ' '), true);
  }
  oled_set_cursor(0, 3);
  oled_write_P(PSTR("WPM:"), false);
  oled_write(get_u8_str(get_current_wpm(), ' '), false);
  if (updated || force) alb_render_wpm_graph();
  alb_render_radar(force);
}

// Luna（反対側）: Pro Micro 版の動きに、Space でジャンプ・Caps Lock 中は吠え続ける・L3/L4 で座るを足す
// 2026-12-06: ボールを動かすとその向きに歩く・走る（N6）、待機中は座って寝る（N5）
#define LUNA_JUMP_MS 400
static void alb_draw_luna(const char *p, uint8_t x, uint8_t top, bool flip)
{
  uint8_t buf[32];
  for (uint8_t page = 0; page < 3; page++) {
    for (uint8_t i = 0; i < 32; i++) buf[i] = pgm_read_byte(p + page * 32 + (flip ? 31 - i : i));
    oled_set_cursor(x, top + page);
    oled_write_raw((const char *)buf, 32);
  }
}

static bool    luna_left = false; // 左向き

// 待機中: 座って寝る（Z が浮かぶ）
static void alb_render_luna_sleep(bool enter)
{
  static uint16_t timer = 0;
  static uint8_t  step  = 0;
  if (enter) {
    oled_clear();
    alb_draw_luna(luna_frames[LUNA_SIT][0], luna_x, 1, luna_left);
    step  = 0;
    timer = timer_read();
  }
  if (!enter && timer_elapsed(timer) < 700) return;
  timer = timer_read();
  // 頭の上あたり（右向きなら右上、左向きなら左上）に z・Z を順に出す
  uint8_t zx = luna_left ? (luna_x >= 1 ? luna_x - 1 : 0) : luna_x + 5;
  if (zx > 20) zx = 20;
  oled_set_cursor(zx, 1);
  oled_write_char(step >= 1 ? 'z' : ' ', false);
  oled_set_cursor(zx, 0);
  oled_write_char(step >= 2 ? 'Z' : ' ', false);
  step = (step + 1) % 4;
}

void oledkit_render_logo_user(void)
{
  alb_oled_shift();
  if (alb_render_boot()) return;
  static bool sleeping = false;
  if (alb_state.idle_sec >= ALBION_SAVER_SEC) {
    if (!is_oled_on()) return; // 画面が消えたら描かない（描くと画面が点いてしまう）
    alb_render_luna_sleep(!sleeping);
    sleeping = true;
    luna_timer = 0;
    return;
  }
  bool woke = sleeping;
  sleeping  = false;
  if (!is_oled_on()) return;
  if (!woke && timer_elapsed(luna_timer) < LUNA_FRAME_MS) return;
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
  int8_t  ball = alb_state.ball_dir;
  uint8_t pose;
  bool    left = false;
  if (ball != 0) {                                                pose = (ball == 2 || ball == -2) ? LUNA_RUN : LUNA_WALK; left = ball < 0; } // ボールの向きに走る
  else if (alb_state.layer >= 3)                                  pose = LUNA_SIT;   // スクロール・クリック中は座って待つ
  else if (mods & MOD_MASK_CTRL)                                  pose = LUNA_SNEAK;
  else if ((mods & MOD_MASK_SHIFT) || (alb_state.flags & ALB_F_CAPS)) pose = LUNA_BARK;
  else if (wpm <= LUNA_MIN_WALK_SPEED)                            pose = LUNA_SIT;
  else if (wpm <= LUNA_MIN_RUN_SPEED)                             pose = LUNA_WALK;
  else                                                            pose = LUNA_RUN;
  if (pose == LUNA_WALK || pose == LUNA_RUN) luna_left = left;   // 止まっているときは最後の向きのまま

  bool redraw = woke || jumping != was_jumping;
  if (pose == LUNA_WALK || pose == LUNA_RUN) {
    uint8_t step = (pose == LUNA_RUN) ? 2 : 1;
    if (luna_left) luna_x = luna_x >= step ? luna_x - step : 16; // 左端まで行ったら右端から
    else           luna_x = luna_x + step > 16 ? 0 : luna_x + step;
    redraw = true;
  }
  if (redraw) oled_clear();
  was_jumping = jumping;

  alb_draw_luna(luna_frames[pose][luna_frame], luna_x, jumping ? 0 : 1, luna_left);
}

#endif // OLED_ENABLE
