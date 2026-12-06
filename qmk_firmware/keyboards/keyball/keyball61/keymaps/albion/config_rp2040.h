/*
 * albion/config_rp2040.h — Keyball61 RP2040 conversion settings (QWERTY / Onishi common)
 * Used only by keymaps/albion_qwerty_rp and keymaps/albion_onishi_rp
 */
#pragma once

// 新しい QMK 用のキー名の読み替え（Pro Micro 版の keymap.c をそのまま使うため）
#include "qmk_new_compat.h"

// Trackball sensor (PMW3360) uses SPI0 on Pro Micro pins B1/B2/B3 (GP22/GP23/GP20)
#define SPI_DRIVER   SPID0
#define SPI_SCK_PIN  B1
#define SPI_MOSI_PIN B2
#define SPI_MISO_PIN B3

// 左右の判定: 新しい QMK（2024 年の変更 #22775）で既定が逆になったため、Pro Micro 版（0.22.14）と同じ判定にする
// （Keyball Link のファームと同じ設定）。実機で左右が逆になったら、この行を消す
#define SPLIT_HAND_MATRIX_GRID_LOW_IS_LEFT

// トラックボールのセンサー（PMW3360）に、起動時にセンサー用プログラム（SROM 0x04、QMK 標準と同じ版）を送る
// （2026-12-06 albion さんの指示。Pro Micro 版は容量の都合で入れていなかった）
#define KEYBALL_PMW3360_UPLOAD_SROM_ID 0x04

// Double-tap the reset switch to enter the bootloader (RPI-RP2 drive)
#define RP2040_BOOTLOADER_DOUBLE_TAP_RESET
#define RP2040_BOOTLOADER_DOUBLE_TAP_RESET_TIMEOUT 500U

// ===== RP2040 で復活・追加する機能（2026-11-02 albion さんの選択） =====

// キー入力
#undef NO_ACTION_ONESHOT               // ワンショットキー（OSM・OSL）を使えるようにする
#undef DYNAMIC_KEYMAP_MACRO_COUNT      // Remap のマクロを復活（QMK 標準の 16 個）

// 長押し・同時押しの判定
#define TAPPING_TERM 200               // 長押しと判定するまでの基本の時間（ミリ秒）
#define TAPPING_TERM_PER_KEY           // 親指の長押しキーごとに時間を変える（rp_features.h）
#define PERMISSIVE_HOLD                // 長押しキーを押したまま別のキーを押して離したら、すぐ長押し扱い
#define QUICK_TAP_TERM 120             // 素早く2回押したときは、2回目を長押しにしない

// トラックボール
#define ALBION_PRECISION_CPI 4         // 精密モード中の CPI（4 = 400）

// LED
#define RGB_MATRIX_TIMEOUT 600000      // 10分触らなければ LED を消す
#define RGB_MATRIX_KEYPRESSES          // キーを押すと光るエフェクトに必要
#define RGB_MATRIX_FRAMEBUFFER_EFFECTS // ヒートマップ・デジタルレインに必要
// LED エフェクト44種類を全部入れる（単色は常に入っている）
#define ENABLE_RGB_MATRIX_ALPHAS_MODS
#define ENABLE_RGB_MATRIX_GRADIENT_UP_DOWN
#define ENABLE_RGB_MATRIX_GRADIENT_LEFT_RIGHT
#define ENABLE_RGB_MATRIX_BREATHING
#define ENABLE_RGB_MATRIX_BAND_SAT
#define ENABLE_RGB_MATRIX_BAND_VAL
#define ENABLE_RGB_MATRIX_BAND_PINWHEEL_SAT
#define ENABLE_RGB_MATRIX_BAND_PINWHEEL_VAL
#define ENABLE_RGB_MATRIX_BAND_SPIRAL_SAT
#define ENABLE_RGB_MATRIX_BAND_SPIRAL_VAL
#define ENABLE_RGB_MATRIX_CYCLE_ALL
#define ENABLE_RGB_MATRIX_CYCLE_LEFT_RIGHT
#define ENABLE_RGB_MATRIX_CYCLE_UP_DOWN
#define ENABLE_RGB_MATRIX_RAINBOW_MOVING_CHEVRON
#define ENABLE_RGB_MATRIX_CYCLE_OUT_IN
#define ENABLE_RGB_MATRIX_CYCLE_OUT_IN_DUAL
#define ENABLE_RGB_MATRIX_CYCLE_PINWHEEL
#define ENABLE_RGB_MATRIX_CYCLE_SPIRAL
#define ENABLE_RGB_MATRIX_DUAL_BEACON
#define ENABLE_RGB_MATRIX_RAINBOW_BEACON
#define ENABLE_RGB_MATRIX_RAINBOW_PINWHEELS
#define ENABLE_RGB_MATRIX_RAINDROPS
#define ENABLE_RGB_MATRIX_JELLYBEAN_RAINDROPS
#define ENABLE_RGB_MATRIX_HUE_BREATHING
#define ENABLE_RGB_MATRIX_HUE_PENDULUM
#define ENABLE_RGB_MATRIX_HUE_WAVE
#define ENABLE_RGB_MATRIX_PIXEL_FRACTAL
#define ENABLE_RGB_MATRIX_PIXEL_FLOW
#define ENABLE_RGB_MATRIX_PIXEL_RAIN
#define ENABLE_RGB_MATRIX_TYPING_HEATMAP
#define ENABLE_RGB_MATRIX_DIGITAL_RAIN
#define ENABLE_RGB_MATRIX_SOLID_REACTIVE_SIMPLE
#define ENABLE_RGB_MATRIX_SOLID_REACTIVE
#define ENABLE_RGB_MATRIX_SOLID_REACTIVE_WIDE
#define ENABLE_RGB_MATRIX_SOLID_REACTIVE_MULTIWIDE
#define ENABLE_RGB_MATRIX_SOLID_REACTIVE_CROSS
#define ENABLE_RGB_MATRIX_SOLID_REACTIVE_MULTICROSS
#define ENABLE_RGB_MATRIX_SOLID_REACTIVE_NEXUS
#define ENABLE_RGB_MATRIX_SOLID_REACTIVE_MULTINEXUS
#define ENABLE_RGB_MATRIX_SPLASH
#define ENABLE_RGB_MATRIX_MULTISPLASH
#define ENABLE_RGB_MATRIX_SOLID_SPLASH
#define ENABLE_RGB_MATRIX_SOLID_MULTISPLASH
// Caps Lock・IME の表示に使う LED（左上 ESC と右上の端のキー）
#define ALBION_CAPS_LED 24
#define ALBION_IME_LED  44

// OLED
#undef  OLED_TIMEOUT
#define OLED_TIMEOUT 300000            // 5分触らなければ画面を消す（その前にスクリーンセーバー）
#define ALBION_SAVER_SEC 60            // 1分触らなければスクリーンセーバー
#define ALBION_BOOT_ANIM_MS 3200       // 起動アニメの長さ
// 2026-12-06 OLED の見直し（albion さんの選択: P6・P7・P10・N1・N4・N5・N6・N8）
#undef  OLED_FONT_H                    // カタカナ入りの文字（N1）
#undef  OLED_FONT_START
#undef  OLED_FONT_END
#define OLED_FONT_H "keyboards/keyball/keyball61/keymaps/albion/albion_font_rp.c"
#define OLED_FONT_START 32
#define OLED_FONT_END 253              // 0xC4〜0xFD が半角カタカナ
#define ALBION_STATS_SAVE_MIN 10       // 累計の打鍵数を保存する間隔（分）（P6）
#define ALBION_LAYER_FLASH_MS 400      // レイヤーが変わったとき Layer 行を反転する時間（P10）
#define ALBION_OLED_SHIFT_MIN 3        // 焼き付き対策で表示を 1 ドット上下にずらす間隔（分）。0 でしない（N8）

// 左右の連携（USB 側から反対側へ、レイヤー・Caps・IME・光らせるキーなどを送る）
#define SPLIT_TRANSACTION_IDS_USER ALBION_SYNC
