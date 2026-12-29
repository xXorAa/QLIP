#include "qlip_cp2200.h"
#include <string.h>

#define CP2200_BASE 0x1d000UL
#define CP2200_TIMER 0x1c060UL
#define REG_TXAUTOWR 0x03
#define REG_TXBUSY 0x54
#define REG_TXCN 0x53
#define REG_TXSTARTH 0x59
#define REG_TXSTARTL 0x5a
#define REG_RXAUTORD 0x01
#define REG_RXCN 0x11
#define REG_TLBVALID 0x1c
#define REG_CPLENH 0x1f
#define REG_CPLENL 0x20
#define REG_INT0 0x63
#define REG_INT0RD 0x76
#define REG_INT1 0x7f
#define REG_PHYCN 0x78
#define REG_RSTEN 0x72
#define REG_SWRST 0x75
#define REG_VDMCN 0x13
#define REG_TXPWR 0x7a
#define REG_PHYCF 0x79
#define REG_RXFILT 0x10
#define REG_MACADDR 0x0a
#define REG_MACDATAH 0x0b
#define REG_MACDATAL 0x0c
#define REG_MACRW 0x0d
#define RESET_SELFINT 0x20
#define PHY_LINKSTA 0x01
#define TICKS_PER_SECOND 40000000UL
#define MAX_FRAME 1514
#define MIN_FRAME 60

static qlip_cp2200_io_t bound_io;
static int has_bound_io;

static uint8_t reg_read(uint8_t reg)
{
  if (has_bound_io)
    return bound_io.read(bound_io.opaque, reg);
  return *(volatile uint8_t *)(CP2200_BASE + (unsigned long)reg * 4);
}

static void reg_write(uint8_t reg, uint8_t value)
{
  if (has_bound_io) {
    bound_io.write(bound_io.opaque, reg, value);
    return;
  }
  *(volatile uint8_t *)(CP2200_BASE + (unsigned long)reg * 4) = value;
}

static uint32_t ticks(void)
{
  if (has_bound_io)
    return bound_io.ticks(bound_io.opaque);
  return *(volatile uint32_t *)CP2200_TIMER;
}

int qlip_cp2200_bind(const qlip_cp2200_io_t *io)
{
  if (!io) {
    memset(&bound_io, 0, sizeof bound_io);
    has_bound_io = 0;
    return 0;
  }
  if (!io->read || !io->write || !io->ticks)
    return -1;
  bound_io = *io;
  has_bound_io = 1;
  return 0;
}

static int wait_status(uint8_t reg, uint8_t mask, uint32_t limit)
{
  uint32_t start = ticks();
  while ((uint32_t)(ticks() - start) < limit)
    if (reg_read(reg) & mask)
      return 0;
  return -1;
}

static void mac_write(uint8_t address, uint8_t high, uint8_t low)
{
  reg_write(REG_MACADDR, address);
  reg_write(REG_MACDATAH, high);
  reg_write(REG_MACDATAL, low);
  reg_write(REG_MACRW, 1);
}

int qlip_cp2200_init(uint8_t mac[6])
{
  unsigned i;
  uint32_t start;
  if (!mac)
    return -1;
  reg_write(REG_RSTEN, 4);
  reg_write(REG_VDMCN, 0);
  reg_write(REG_SWRST, 4);
  (void)reg_read(REG_INT0);
  if (wait_status(REG_INT0RD, RESET_SELFINT, 10UL * TICKS_PER_SECOND))
    return -1;

  reg_write(REG_PHYCN, 0);
  reg_write(REG_TXPWR, 0x80);
  reg_write(REG_PHYCF, 0xe2);
  reg_write(REG_PHYCN, 0xe0);
  start = ticks();
  while ((uint32_t)(ticks() - start) < 2UL * 40000UL) {
    if (reg_read(REG_PHYCN) & PHY_LINKSTA)
      break;
  }
  if (!(reg_read(REG_PHYCN) & PHY_LINKSTA))
    return -1;

  reg_write(0x69, 0x1f);
  reg_write(0x68, 0xfa);
  for (i = 0; i < 6; ++i)
    mac[i] = reg_read(0x05);
  mac_write(0x12, mac[1], mac[0]);
  mac_write(0x11, mac[3], mac[2]);
  mac_write(0x10, mac[5], mac[4]);
  mac_write(0x01, 0x40, 0x12);
  mac_write(0x02, 0x00, 0x12);
  mac_write(0x03, 0x0c, 0x12);
  mac_write(0x05, 0x05, 0xee);
  mac_write(0x00, 0x00, 0x01);
  reg_write(REG_RXFILT, 0x0c);
  reg_write(REG_INT0, 0xff);
  reg_write(REG_INT1, 0xff);
  (void)reg_read(REG_INT0);
  (void)reg_read(REG_INT1);
  return 0;
}

int qlip_cp2200_send(const uint8_t *frame, size_t len)
{
  size_t i, wire_len;
  if (!frame || len < 14 || len > MAX_FRAME)
    return -1;
  if (reg_read(REG_TXBUSY))
    return -2;
  wire_len = len < MIN_FRAME ? MIN_FRAME : len;
  reg_write(REG_TXSTARTH, 0);
  reg_write(REG_TXSTARTL, 0);
  for (i = 0; i < wire_len; ++i)
    reg_write(REG_TXAUTOWR, i < len ? frame[i] : 0);
  /* TXAUTOWR advances TXSTART while updating the inclusive TXEND. */
  reg_write(REG_TXSTARTH, 0);
  reg_write(REG_TXSTARTL, 0);
  reg_write(REG_TXCN, 1);
  return 0;
}

int qlip_cp2200_receive(uint8_t *frame, size_t capacity, size_t *frame_len)
{
  size_t i, packet_len, payload_len;
  if (!frame || !frame_len)
    return -1;
  *frame_len = 0;
  if (!(reg_read(REG_TLBVALID) & 0xff))
    return 0;
  packet_len = ((size_t)reg_read(REG_CPLENH) << 8) | reg_read(REG_CPLENL);
  if (packet_len < 4 || packet_len - 4 > capacity) {
    reg_write(REG_RXCN, 2);
    return -1;
  }
  payload_len = packet_len - 4;
  for (i = 0; i < packet_len; ++i) {
    uint8_t byte = reg_read(REG_RXAUTORD);
    if (i < payload_len)
      frame[i] = byte;
  }
  reg_write(REG_RXCN, 4);
  *frame_len = payload_len;
  return 1;
}
