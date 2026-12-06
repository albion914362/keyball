# rules.mk — Keyball61 QWERTY for RP2040 (keymaps/albion_qwerty_rp)
ALBION_RP_DIR := $(dir $(lastword $(MAKEFILE_LIST)))
include $(ALBION_RP_DIR)../albion_qwerty/rules.mk
include $(ALBION_RP_DIR)../albion/rules_rp2040.mk
