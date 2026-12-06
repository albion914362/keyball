/*
 * albion/qmk_new_compat.h — 新しい QMK（RP2040 版だけで使う）で、Pro Micro 版と同じ keymap.c をそのまま使うための読み替え
 * 2026-12-06: RP2040 版を QMK 0.22.14 → 新しい QMK（2025-11 の 594558ec）に変えたときに追加。
 * 新しい QMK ではマウスボタンと LED（RGB マトリクス）のキー名が変わったため、古い名前を新しい名前に置き換える。
 * キーの番号（Remap で見える値）はマウスボタンは同じ、LED キーは新しい番号になる。
 */
#pragma once

#define KC_BTN1 MS_BTN1
#define KC_BTN2 MS_BTN2
#define KC_BTN3 MS_BTN3
#define KC_BTN4 MS_BTN4
#define KC_BTN5 MS_BTN5

#define RGB_TOG  RM_TOGG
#define RGB_MOD  RM_NEXT
#define RGB_RMOD RM_PREV
#define RGB_HUI  RM_HUEU
#define RGB_HUD  RM_HUED
#define RGB_SAI  RM_SATU
#define RGB_SAD  RM_SATD
#define RGB_VAI  RM_VALU
#define RGB_VAD  RM_VALD
