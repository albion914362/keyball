# rules.mk — Keyball61 Onishi layout for RP2040 (keymaps/albion_onishi_rp)
ALBION_RP_DIR := $(dir $(lastword $(MAKEFILE_LIST)))
include $(ALBION_RP_DIR)../albion_onishi/rules.mk
include $(ALBION_RP_DIR)../albion/rules_rp2040.mk
