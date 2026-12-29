#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "cp2200.h"
#include "qlip_cp2200.h"

typedef struct {
  cp2200_t chip;
  uint64_t ticks;
  unsigned sent;
  size_t sent_len;
  uint8_t sent_frame[1514];
} probe_t;

static uint8_t read_reg(void *opaque, uint8_t reg)
{
  probe_t *p = opaque;
  cp2200_poll(&p->chip, p->ticks * 25);
  return cp2200_read(&p->chip, reg);
}

static void write_reg(void *opaque, uint8_t reg, uint8_t value)
{
  probe_t *p = opaque;
  cp2200_poll(&p->chip, p->ticks * 25);
  cp2200_write(&p->chip, reg, value);
}

static uint32_t read_ticks(void *opaque)
{
  probe_t *p = opaque;
  p->ticks += 40000;
  cp2200_poll(&p->chip, p->ticks * 25);
  return p->ticks;
}

static void sent(void *opaque, const uint8_t *frame, size_t len)
{
  probe_t *p = opaque;
  assert(len <= sizeof p->sent_frame);
  memcpy(p->sent_frame, frame, len);
  p->sent_len = len;
  p->sent++;
}

int main(void)
{
  probe_t p;
  qlip_cp2200_io_t io;
  const uint8_t expected_mac[6] = {0x02, 0x51, 0x68, 0x00, 0x00, 0x01};
  uint8_t mac[6];
  uint8_t frame[64] = {0};
  uint8_t rx[1514];
  size_t rx_len = 0;
  memset(&p, 0, sizeof p);
  cp2200_init(&p.chip, expected_mac, sent, &p);
  io.opaque = &p;
  io.read = read_reg;
  io.write = write_reg;
  io.ticks = read_ticks;
  assert(qlip_cp2200_bind(&io) == 0);
  assert(qlip_cp2200_init(mac) == 0);
  assert(memcmp(mac, expected_mac, sizeof mac) == 0);

  memcpy(frame, expected_mac, 6);
  frame[6] = 0x02;
  frame[11] = 0x02;
  frame[12] = 0x08;
  frame[13] = 0x06;
  for (unsigned i = 14; i < 60; i++)
    frame[i] = (uint8_t)i;
  assert(qlip_cp2200_send(frame, 60) == 0);
  assert(p.sent == 1 && p.sent_len == 60);
  assert(memcmp(p.sent_frame, frame, 60) == 0);
  assert(qlip_cp2200_send(frame, 0) < 0);
  assert(qlip_cp2200_send(frame, 1515) < 0);

  assert(cp2200_receive(&p.chip, frame, 60));
  assert(qlip_cp2200_receive(rx, sizeof rx, &rx_len) == 1);
  assert(rx_len == 60);
  assert(memcmp(rx, frame, rx_len) == 0);
  assert(qlip_cp2200_receive(rx, sizeof rx, &rx_len) == 0);
  assert(qlip_cp2200_receive(rx, 20, &rx_len) == 0);
  puts("PASS CP2200 register TX/RX framing, inclusive TXEND and bounds");
  return 0;
}
