#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "q68_net.h"
#include "qlip_cp2200.h"

#define NIC_BASE 0x1d000UL
#define TICK_NS 1000000ULL

typedef struct { uint32_t ticks; } probe_t;

static uint8_t nic_read(void *opaque, uint8_t reg)
{
  (void)opaque;
  return q68_net_read(NIC_BASE + (uint32_t)reg * 4);
}

static void nic_write(void *opaque, uint8_t reg, uint8_t value)
{
  (void)opaque;
  q68_net_write(NIC_BASE + (uint32_t)reg * 4, value);
}

static uint32_t nic_ticks(void *opaque)
{
  probe_t *probe = opaque;
  probe->ticks++;
  q68_net_advance(TICK_NS);
  q68_net_service(false);
  return probe->ticks;
}

int main(void)
{
  const uint8_t local_mac[6] = {2, 0x51, 0x68, 0, 0, 1};
  uint8_t frame[60] = {0};
  uint8_t rx[1514];
  size_t rx_len = 0;
  probe_t probe = {0};
  qlip_cp2200_io_t io = {&probe, nic_read, nic_write, nic_ticks};

  assert(q68_net_open("slirp", "02:51:68:00:00:01") == 0);
  assert(qlip_cp2200_bind(&io) == 0);
  uint8_t detected_mac[6];
  assert(qlip_cp2200_init(detected_mac) == 0);
  assert(memcmp(detected_mac, local_mac, sizeof local_mac) == 0);

  memset(frame, 0xff, 6);
  memcpy(frame + 6, local_mac, 6);
  frame[12] = 0x08; frame[13] = 0x06;
  frame[14] = 0; frame[15] = 1;
  frame[16] = 0x08; frame[17] = 0;
  frame[18] = 6; frame[19] = 4;
  frame[20] = 0; frame[21] = 1;
  memcpy(frame + 22, local_mac, 6);
  frame[28] = 10; frame[30] = 2; frame[31] = 15;
  memset(frame + 32, 0, 6);
  frame[38] = 10; frame[40] = 2; frame[41] = 2;

  assert(qlip_cp2200_send(frame, 42) == 0);
  for (unsigned n = 0; n < 2000; ++n) {
    q68_net_service(false);
    int rc = qlip_cp2200_receive(rx, sizeof rx, &rx_len);
    if (rc == 1) {
      assert(rx_len >= 42);
      assert(rx[12] == 0x08 && rx[13] == 0x06);
      assert(rx[20] == 0 && rx[21] == 2);
      assert(rx[28] == 10 && rx[29] == 0 && rx[30] == 2 && rx[31] == 2);
      assert(rx[38] == 10 && rx[39] == 0 && rx[40] == 2 && rx[41] == 15);
      printf("PASS sQ68Lay CP2200/libslirp gateway ARP reply (%lu-byte frame)\n",
             (unsigned long)rx_len);
      q68_net_close();
      return 0;
    }
    assert(rc == 0);
    nic_ticks(&probe);
  }
  q68_net_close();
  assert(!"timed out waiting for real slirp gateway ARP response");
  return 1;
}
