/*
 * albion/fw_update_rp.h — USB ケーブルのまま（WebHID で）ファームを書き換える機能の RP2040 用の部分
 * rp_features.h から読み込む。中身の説明は fw_update_core.h を参照。
 *
 * 記憶チップ（4MB）の使い方
 *   0x000000〜          今のファーム（約 75KB）
 *   0x100000〜0x17FFFF  受け取り用の場所（512KB）
 *   0x1FE000〜0x1FFFFF  設定の保存場所（QMK の EEPROM 代わり。QMK が 2MB として扱うため）
 */
#pragma once

#include "hardware/flash.h"
#include "hardware/sync.h"
#include "hardware/structs/watchdog.h"
#include "hardware/structs/psm.h"
#include "hardware/regs/m0plus.h"
#include "hardware/regs/addressmap.h"
#include "pico/bootrom.h"
#include "raw_hid.h"
#include "timer.h"

#define ALB_FWU_STAGE_OFFSET 0x100000u
#define ALB_FWU_MAX_SIZE     0x80000u

_Static_assert(ALB_FWU_STAGE_OFFSET + ALB_FWU_MAX_SIZE <= PICO_FLASH_SIZE_BYTES - 0x10000u, "受け取り用の場所が設定の保存場所に重なる");

static void alb_fwu_erase_sector(uint32_t off)
{
  uint32_t ints = save_and_disable_interrupts();
  flash_range_erase(off, FLASH_SECTOR_SIZE);
  restore_interrupts(ints);
}

static void alb_fwu_program_page(uint32_t off, const uint8_t *buf)
{
  uint32_t ints = save_and_disable_interrupts();
  flash_range_program(off, buf, FLASH_PAGE_SIZE);
  restore_interrupts(ints);
}

#define ALB_FWU_ERASE_SECTOR(off)      alb_fwu_erase_sector(off)
#define ALB_FWU_PROGRAM_PAGE(off, buf) alb_fwu_program_page(off, buf)
#define ALB_FWU_READ(off)              ((const uint8_t *)(XIP_NOCACHE_NOALLOC_BASE + (off)))
#define ALB_FWU_IS_LEFT()              is_keyboard_left()

#include "fw_update_core.h"

// ---------------------------------------------------------------------------
// 書き換え（RAM の上で動かす。ここから先は記憶チップの中のプログラムを一切呼ばない）
static struct {
  rom_connect_internal_flash_fn connect;
  rom_flash_exit_xip_fn         exit_xip;
  rom_flash_range_erase_fn      erase;
  rom_flash_range_program_fn    program;
  rom_flash_flush_cache_fn      flush;
  rom_flash_enter_cmd_xip_fn    enter_xip;
} alb_fwu_rom;
static uint32_t alb_fwu_buf[ALB_FWU_SECTOR / 4];

static void __no_inline_not_in_flash_func(alb_fwu_apply_copy)(uint32_t *dst, uint32_t off)
{
  // 読むときだけ記憶チップを「読み出しモード（ROM の汎用 03h 読み出し）」に戻す
  alb_fwu_rom.flush();
  alb_fwu_rom.enter_xip();
  const volatile uint32_t *src = (const volatile uint32_t *)(XIP_NOCACHE_NOALLOC_BASE + ALB_FWU_STAGE_OFFSET + off);
  for (uint32_t i = 0; i < ALB_FWU_SECTOR / 4; i++) dst[i] = src[i];
  alb_fwu_rom.connect();
  alb_fwu_rom.exit_xip();
}

// 4KB 書いたあと読み返して確かめ、違っていたら消して書き直す（3 回まで）
static uint32_t alb_fwu_vbuf[ALB_FWU_SECTOR / 4];
static void __no_inline_not_in_flash_func(alb_fwu_apply_program)(uint32_t off, const uint32_t *buf)
{
  for (uint8_t t = 0; t < 3; t++) {
    if (t) alb_fwu_rom.erase(off, ALB_FWU_SECTOR, 1u << 16, 0xD8);
    alb_fwu_rom.program(off, (const uint8_t *)buf, ALB_FWU_SECTOR);
    alb_fwu_rom.flush();
    alb_fwu_rom.enter_xip();
    const volatile uint32_t *p = (const volatile uint32_t *)(XIP_NOCACHE_NOALLOC_BASE + off);
    bool same = true;
    for (uint32_t i = 0; i < ALB_FWU_SECTOR / 4; i++) {
      alb_fwu_vbuf[i] = p[i];
      if (alb_fwu_vbuf[i] != buf[i]) same = false;
    }
    alb_fwu_rom.connect();
    alb_fwu_rom.exit_xip();
    if (same) return;
  }
}

#undef  ALB_FWU_APPLY_ERASE
#undef  ALB_FWU_APPLY_PROGRAM
#undef  ALB_FWU_APPLY_COPY
#define ALB_FWU_APPLY_ERASE(off)        alb_fwu_rom.erase((off), ALB_FWU_SECTOR, 1u << 16, 0xD8)
#define ALB_FWU_APPLY_PROGRAM(off, buf) alb_fwu_apply_program((off), (buf))
#define ALB_FWU_APPLY_COPY(buf, off)    alb_fwu_apply_copy((buf), (off))

static void __no_inline_not_in_flash_func(alb_fwu_apply_ram)(uint32_t size)
{
  watchdog_hw->ctrl &= ~WATCHDOG_CTRL_ENABLE_BITS;   // 途中でウォッチドッグに止められないように
  alb_fwu_rom.connect();
  alb_fwu_rom.exit_xip();
  ALB_FWU_APPLY_BODY(size, alb_fwu_buf);
  alb_fwu_rom.flush();
  // チップ全体を再起動する（RPI-RP2 ドライブで書き込んだあとと同じ。CPU だけの再起動だと SPI などの周辺回路が
  // 前の状態のまま残り、トラックボールが動かないことがあった）。ウォッチドッグで発振回路以外をすべてリセットする
  psm_hw->wdsel = PSM_WDSEL_BITS & ~(PSM_WDSEL_ROSC_BITS | PSM_WDSEL_XOSC_BITS);
  watchdog_hw->scratch[4] = 0;                       // ROM に「ふつうに起動」させる
  watchdog_hw->ctrl |= WATCHDOG_CTRL_TRIGGER_BITS;
  for (;;) {}
}

static void alb_fwu_apply(void)
{
  alb_fwu_rom.connect   = (rom_connect_internal_flash_fn)rom_func_lookup(ROM_FUNC_CONNECT_INTERNAL_FLASH);
  alb_fwu_rom.exit_xip  = (rom_flash_exit_xip_fn)rom_func_lookup(ROM_FUNC_FLASH_EXIT_XIP);
  alb_fwu_rom.erase     = (rom_flash_range_erase_fn)rom_func_lookup(ROM_FUNC_FLASH_RANGE_ERASE);
  alb_fwu_rom.program   = (rom_flash_range_program_fn)rom_func_lookup(ROM_FUNC_FLASH_RANGE_PROGRAM);
  alb_fwu_rom.flush     = (rom_flash_flush_cache_fn)rom_func_lookup(ROM_FUNC_FLASH_FLUSH_CACHE);
  alb_fwu_rom.enter_xip = (rom_flash_enter_cmd_xip_fn)rom_func_lookup(ROM_FUNC_FLASH_ENTER_CMD_XIP);
  if (!alb_fwu_rom.connect || !alb_fwu_rom.exit_xip || !alb_fwu_rom.erase || !alb_fwu_rom.program || !alb_fwu_rom.flush || !alb_fwu_rom.enter_xip) {
    alb_fwu_reset();
    return;
  }
  uint32_t size = alb_fwu.size;
  (void)save_and_disable_interrupts();
  alb_fwu_apply_ram(size);
}

// ---------------------------------------------------------------------------
// VIA（Remap と同じ通り道）に命令を足す。0xAB 以外はこれまでどおり VIA が処理する
static uint16_t alb_fwu_apply_timer;
static bool     alb_fwu_apply_pending;

bool via_command_kb(uint8_t *data, uint8_t length)
{
  if (length < 32 || data[0] != ALB_FWU_CMD) return false;
  bool go = alb_fwu_handle(data);
  raw_hid_send(data, length);
  if (go) {
    alb_fwu_apply_pending = true;     // 返事がパソコンに届くよう、少し待ってから書き換える
    alb_fwu_apply_timer   = timer_read();
  }
  return true;
}

// housekeeping_task_user から呼ぶ
static void alb_fwu_task(void)
{
  if (alb_fwu_apply_pending && timer_elapsed(alb_fwu_apply_timer) > 300) {
    alb_fwu_apply_pending = false;
    alb_fwu_apply();
  }
}
