/*
 * keymap.c — Keyball61 onishi for RP2040 (keymaps/albion_onishi_rp)
 * キー配置・LED の位置・オートマウスは Pro Micro 版（keymaps/albion_onishi/keymap.c）と共通。
 * Pro Micro 版の関数を base_* に読み替えて読み込み、RP2040 版の機能（../albion/rp_features.h）を足す。
 */
#include QMK_KEYBOARD_H
#include "quantum.h"
#ifdef OLED_ENABLE
#    include "lib/oledkit/oledkit.h"
#endif

#define keyboard_post_init_user   base_keyboard_post_init_user
#define layer_state_set_user      base_layer_state_set_user
#define process_record_user       base_process_record_user
#define oledkit_render_info_user  base_oledkit_render_info_user
#define oledkit_render_logo_user  base_oledkit_render_logo_user
#include "../albion_onishi/keymap.c"
#undef keyboard_post_init_user
#undef layer_state_set_user
#undef process_record_user
#undef oledkit_render_info_user
#undef oledkit_render_logo_user

#include "../albion/rp_features.h"
