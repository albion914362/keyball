# albion/rules_rp2040.mk — RP2040 conversion (QWERTY / Onishi common)
# Pro Micro のピン名を RP2040 Pro Micro 互換ボードのピンに読み替える
CONVERT_TO = rp2040_ce

# ===== RP2040 で復活・追加する機能（2026-11-02 albion さんの選択） =====
EXTRAKEY_ENABLE = yes        # 音量・再生キー
CONSOLE_ENABLE = yes         # デバッグ表示（hid_listen で見る。Raw HID は VIA で有効）
RGB_MATRIX_CUSTOM_USER = yes # 自作エフェクト（rgb_matrix_user.inc）
