/*
 * albion/oled_kana.h — OLED に半角カタカナを出すための文字コード（RP2040 版）
 * 文字の形は albion_font_rp.c の 0xC4〜0xFD。濁点・半濁点は1文字として後ろに付ける（例: KN_TA KN_DAK = ﾀﾞ）
 * 使い方: oled_write_P(PSTR(KN_KA KN_NA), false);  // ｶﾅ
 */
#pragma once

#define KN_WO   "\xC4" // ｦ
#define KN_XA   "\xC5" // ｧ
#define KN_XI   "\xC6" // ｨ
#define KN_XU   "\xC7" // ｩ
#define KN_XE   "\xC8" // ｪ
#define KN_XO   "\xC9" // ｫ
#define KN_XYA  "\xCA" // ｬ
#define KN_XYU  "\xCB" // ｭ
#define KN_XYO  "\xCC" // ｮ
#define KN_XTU  "\xCD" // ｯ
#define KN_BAR  "\xCE" // ｰ
#define KN_A    "\xCF" // ｱ
#define KN_I    "\xD0" // ｲ
#define KN_U    "\xD1" // ｳ
#define KN_E    "\xD2" // ｴ
#define KN_O    "\xD3" // ｵ
#define KN_KA   "\xD4" // ｶ
#define KN_KI   "\xD5" // ｷ
#define KN_KU   "\xD6" // ｸ
#define KN_KE   "\xD7" // ｹ
#define KN_KO   "\xD8" // ｺ
#define KN_SA   "\xD9" // ｻ
#define KN_SI   "\xDA" // ｼ
#define KN_SU   "\xDB" // ｽ
#define KN_SE   "\xDC" // ｾ
#define KN_SO   "\xDD" // ｿ
#define KN_TA   "\xDE" // ﾀ
#define KN_TI   "\xDF" // ﾁ
#define KN_TU   "\xE0" // ﾂ
#define KN_TE   "\xE1" // ﾃ
#define KN_TO   "\xE2" // ﾄ
#define KN_NA   "\xE3" // ﾅ
#define KN_NI   "\xE4" // ﾆ
#define KN_NU   "\xE5" // ﾇ
#define KN_NE   "\xE6" // ﾈ
#define KN_NO   "\xE7" // ﾉ
#define KN_HA   "\xE8" // ﾊ
#define KN_HI   "\xE9" // ﾋ
#define KN_HU   "\xEA" // ﾌ
#define KN_HE   "\xEB" // ﾍ
#define KN_HO   "\xEC" // ﾎ
#define KN_MA   "\xED" // ﾏ
#define KN_MI   "\xEE" // ﾐ
#define KN_MU   "\xEF" // ﾑ
#define KN_ME   "\xF0" // ﾒ
#define KN_MO   "\xF1" // ﾓ
#define KN_YA   "\xF2" // ﾔ
#define KN_YU   "\xF3" // ﾕ
#define KN_YO   "\xF4" // ﾖ
#define KN_RA   "\xF5" // ﾗ
#define KN_RI   "\xF6" // ﾘ
#define KN_RU   "\xF7" // ﾙ
#define KN_RE   "\xF8" // ﾚ
#define KN_RO   "\xF9" // ﾛ
#define KN_WA   "\xFA" // ﾜ
#define KN_NN   "\xFB" // ﾝ
#define KN_DAK  "\xFC" // ﾞ
#define KN_HAN  "\xFD" // ﾟ
