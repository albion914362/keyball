/*
 * albion/fw_update_core.h — USB ケーブルのまま（WebHID で）ファームを書き換える機能の本体（RP2040 版だけ）
 *
 * 会社 PC のように「外付けドライブへの書き込み」が禁止されていると、RPI-RP2 ドライブに .uf2 を保存できない。
 * そこで Remap と同じ通り道（VIA の Raw HID）で新しいファームを受け取り、記憶チップの空き場所（受け取り用の場所）に
 * いったん保存し、壊れていないことを確かめてから、自分で先頭に写して再起動する。
 *
 * このファイルは機械に依存しない部分だけ（パソコン上のテストでも同じものを使う）。
 * 記憶チップの読み書きは、読み込む側が次のものを用意する。
 *   ALB_FWU_ERASE_SECTOR(off)      受け取り用の場所の 4KB を消す（off は記憶チップの先頭からの位置）
 *   ALB_FWU_PROGRAM_PAGE(off, buf) 256 バイト書く
 *   ALB_FWU_READ(off)              読み出し用のポインタ（const uint8_t *）
 *   ALB_FWU_IS_LEFT()              左側なら true
 *   ALB_FWU_STAGE_OFFSET           受け取り用の場所（記憶チップの先頭からの位置）
 *   ALB_FWU_MAX_SIZE               受け取れる大きさの上限
 *
 * やりとり（32 バイト。1 バイト目は VIA で使っていない 0xAB）
 *   送る: [0]=0xAB [1]=命令 [2..]=中身    返す: [0]=0xAB [1]=命令 [2]=結果 [3..]=中身
 *   0x01 INFO   返す [3]=版 [4]=左なら1 [5..8]=上限 [9]=状態
 *   0x02 BEGIN  送る [2..5]="ALBU" [6..9]=大きさ [10..13]=CRC32
 *   0x03 DATA   送る [2..5]=位置 [6]=長さ(1..24) [7..30]=中身   返す [3..6]=次に欲しい位置
 *   0x04 COMMIT 中身を確かめ、OK なら少し待ってから書き換えて再起動する
 *   0x05 ABORT  受け取りをやめる
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#define ALB_FWU_CMD        0xAB
#define ALB_FWU_VERSION    1
#define ALB_FWU_SECTOR     4096u
#define ALB_FWU_PAGE       256u
#define ALB_FWU_CHUNK      24u

enum { ALB_FWU_INFO = 0x01, ALB_FWU_BEGIN, ALB_FWU_DATA, ALB_FWU_COMMIT, ALB_FWU_ABORT };

enum {
  ALB_FWU_OK = 0,
  ALB_FWU_E_ARG,      // 中身がおかしい（合言葉・長さ）
  ALB_FWU_E_STATE,    // 順番がおかしい（BEGIN の前に DATA など）
  ALB_FWU_E_OFFSET,   // 位置が飛んだ
  ALB_FWU_E_SIZE,     // 大きすぎる・小さすぎる・256 の倍数でない
  ALB_FWU_E_CRC,      // 受け取った中身が壊れている
  ALB_FWU_E_IMAGE,    // RP2040 のファームとして正しくない
  ALB_FWU_E_FLASH,    // 書いたものを読み返したら違った
  ALB_FWU_E_CMD,      // 知らない命令
};

enum { ALB_FWU_IDLE = 0, ALB_FWU_RECEIVING, ALB_FWU_READY };

static struct {
  uint8_t  state;
  uint32_t size;
  uint32_t crc;
  uint32_t next;                 // 次に受け取る位置
  uint8_t  page[ALB_FWU_PAGE];   // 256 バイトたまったら書く
} alb_fwu;

static uint32_t alb_fwu_rd32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static void     alb_fwu_wr32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

// ふつうの CRC32（zip と同じ）。ツール側も同じ計算をする
static uint32_t alb_fwu_crc32(const uint8_t *p, uint32_t n)
{
  uint32_t c = 0xFFFFFFFFu;
  while (n--) {
    c ^= *p++;
    for (uint8_t k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
  }
  return ~c;
}

// RP2040 の起動プログラム（先頭 256 バイト）の検査値。ROM が起動時に確かめるのと同じ計算
static uint32_t alb_fwu_boot2_crc(const uint8_t *p)
{
  uint32_t c = 0xFFFFFFFFu;
  for (uint32_t i = 0; i < 252; i++) {
    c ^= (uint32_t)p[i] << 24;
    for (uint8_t k = 0; k < 8; k++) c = (c << 1) ^ (0x04C11DB7u & (0u - (c >> 31)));
  }
  return c;
}

// 受け取ったファームが RP2040 用として起動できる形かを確かめる
static bool alb_fwu_image_ok(const uint8_t *img, uint32_t size)
{
  if (size < ALB_FWU_SECTOR) return false;
  if (alb_fwu_boot2_crc(img) != alb_fwu_rd32(img + 252)) return false;  // 起動プログラムが壊れている
  uint32_t sp    = alb_fwu_rd32(img + 0x100);   // 起動直後のスタックの位置（RAM の中のはず）
  uint32_t reset = alb_fwu_rd32(img + 0x104);   // 最初に動かす場所（記憶チップの中、かつ Thumb なので奇数）
  if (sp < 0x20000000u || sp > 0x20042000u) return false;
  if (!(reset & 1u) || reset < 0x10000100u || reset >= 0x10000000u + size) return false;
  return true;
}

static void alb_fwu_reset(void) { alb_fwu.state = ALB_FWU_IDLE; alb_fwu.next = 0; }

// 256 バイトを受け取り用の場所に書く（4KB の頭なら先に消す）。読み返して確かめる
static bool alb_fwu_flush_page(uint32_t page_off)
{
  uint32_t off = ALB_FWU_STAGE_OFFSET + page_off;
  if ((page_off % ALB_FWU_SECTOR) == 0) ALB_FWU_ERASE_SECTOR(off);
  ALB_FWU_PROGRAM_PAGE(off, alb_fwu.page);
  return memcmp(ALB_FWU_READ(off), alb_fwu.page, ALB_FWU_PAGE) == 0;
}

// 1 回分の命令を処理して、返事を data に書く。COMMIT が通ったら true（呼んだ側が書き換えを始める）
static bool alb_fwu_handle(uint8_t *data)
{
  uint8_t  cmd = data[1];
  uint8_t  st  = ALB_FWU_OK;
  bool     go  = false;
  uint8_t  in[32];
  memcpy(in, data, 32);
  memset(data + 2, 0, 30);

  switch (cmd) {
    case ALB_FWU_INFO:
      data[3] = ALB_FWU_VERSION;
      data[4] = ALB_FWU_IS_LEFT() ? 1 : 0;
      alb_fwu_wr32(data + 5, ALB_FWU_MAX_SIZE);
      data[9] = alb_fwu.state;
      break;

    case ALB_FWU_BEGIN: {
      uint32_t size = alb_fwu_rd32(in + 6);
      if (memcmp(in + 2, "ALBU", 4) != 0) { st = ALB_FWU_E_ARG; break; }
      if (size < ALB_FWU_SECTOR || size > ALB_FWU_MAX_SIZE || (size % ALB_FWU_PAGE) != 0) { st = ALB_FWU_E_SIZE; alb_fwu_reset(); break; }
      alb_fwu.size  = size;
      alb_fwu.crc   = alb_fwu_rd32(in + 10);
      alb_fwu.next  = 0;
      alb_fwu.state = ALB_FWU_RECEIVING;
      break;
    }

    case ALB_FWU_DATA: {
      uint32_t off = alb_fwu_rd32(in + 2);
      uint8_t  len = in[6];
      if (alb_fwu.state != ALB_FWU_RECEIVING) { st = ALB_FWU_E_STATE; break; }
      if (len == 0 || len > ALB_FWU_CHUNK) { st = ALB_FWU_E_ARG; break; }
      if (off != alb_fwu.next) { st = ALB_FWU_E_OFFSET; break; }      // 同じものが 2 回来たときなども、欲しい位置を返す
      if (off + len > alb_fwu.size) { st = ALB_FWU_E_SIZE; break; }
      for (uint8_t i = 0; i < len; i++) {
        uint32_t p = off + i;
        alb_fwu.page[p % ALB_FWU_PAGE] = in[7 + i];
        if ((p % ALB_FWU_PAGE) == ALB_FWU_PAGE - 1) {
          if (!alb_fwu_flush_page(p - (ALB_FWU_PAGE - 1))) { st = ALB_FWU_E_FLASH; alb_fwu_reset(); break; }
        }
      }
      if (st == ALB_FWU_OK) alb_fwu.next = off + len;
      break;
    }

    case ALB_FWU_COMMIT:
      if (alb_fwu.state != ALB_FWU_RECEIVING || alb_fwu.next != alb_fwu.size) { st = ALB_FWU_E_STATE; break; }
      if (alb_fwu_crc32(ALB_FWU_READ(ALB_FWU_STAGE_OFFSET), alb_fwu.size) != alb_fwu.crc) { st = ALB_FWU_E_CRC; alb_fwu_reset(); break; }
      if (!alb_fwu_image_ok(ALB_FWU_READ(ALB_FWU_STAGE_OFFSET), alb_fwu.size)) { st = ALB_FWU_E_IMAGE; alb_fwu_reset(); break; }
      alb_fwu.state = ALB_FWU_READY;
      go = true;
      break;

    case ALB_FWU_ABORT:
      alb_fwu_reset();
      break;

    default:
      st = ALB_FWU_E_CMD;
      break;
  }
  data[0] = ALB_FWU_CMD;
  data[1] = cmd;
  data[2] = st;
  if (cmd == ALB_FWU_DATA) alb_fwu_wr32(data + 3, alb_fwu.next);
  return go;
}

/*
 * 受け取り用の場所から先頭へ写す手順（RP2040 では RAM の上で、割り込みを止めて動かす）。
 * 途中で電源が切れても「起動しない＝自動で書き込みモード（RPI-RP2）になる」ように、
 * 最初に先頭の 4KB（起動プログラム）を消し、残りを書いてから、最後に先頭の 4KB を書く。
 *   ALB_FWU_APPLY_ERASE(off)        4KB を消す
 *   ALB_FWU_APPLY_PROGRAM(off, buf) 4KB を書く
 *   ALB_FWU_APPLY_COPY(buf, off)    受け取り用の場所の off から 4KB を buf に写す
 */
#define ALB_FWU_APPLY_BODY(size, buf)                                   \
  do {                                                                  \
    ALB_FWU_APPLY_ERASE(0);                                             \
    for (uint32_t o_ = ALB_FWU_SECTOR; o_ < (size); o_ += ALB_FWU_SECTOR) { \
      ALB_FWU_APPLY_COPY(buf, o_);                                      \
      ALB_FWU_APPLY_ERASE(o_);                                          \
      ALB_FWU_APPLY_PROGRAM(o_, buf);                                   \
    }                                                                   \
    ALB_FWU_APPLY_COPY(buf, 0);                                         \
    ALB_FWU_APPLY_PROGRAM(0, buf);                                      \
  } while (0)
