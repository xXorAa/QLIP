#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "uip.h"
#include "uip_arp.h"

void qlip_tcp_appcall(void) {}
void qlip_udp_appcall(void) {}

static void set_ip(unsigned char *p, unsigned a, unsigned b, unsigned c, unsigned d)
{
  p[0] = (unsigned char)a;
  p[1] = (unsigned char)b;
  p[2] = (unsigned char)c;
  p[3] = (unsigned char)d;
}

int main(void)
{
  const unsigned char local_mac[6] = {2, 0x51, 0x68, 0, 0, 1};
  const unsigned char gateway_mac[6] = {0x52, 0x55, 0x0a, 0, 2, 2};
  uip_ipaddr_t local, mask, gateway;

  uip_init();
  uip_arp_init();
  memcpy(uip_ethaddr.addr, local_mac, sizeof local_mac);
  uip_ipaddr(local, 10, 0, 2, 15);
  uip_ipaddr(mask, 255, 255, 255, 0);
  uip_ipaddr(gateway, 10, 0, 2, 2);
  uip_sethostaddr(local);
  uip_setnetmask(mask);
  uip_setdraddr(gateway);

  memset(uip_buf, 0, sizeof uip_buf);
  uip_len = 20;
  set_ip(&uip_buf[30], 1, 1, 1, 1);
  uip_arp_out();
  assert(uip_len == 42);
  assert(uip_buf[0] == 0xff && uip_buf[5] == 0xff);
  assert(memcmp(&uip_buf[6], local_mac, 6) == 0);
  assert(uip_buf[12] == 0x08 && uip_buf[13] == 0x06);
  assert(uip_buf[20] == 0 && uip_buf[21] == 1);
  assert(uip_buf[28] == 10 && uip_buf[29] == 0 &&
         uip_buf[30] == 2 && uip_buf[31] == 15);
  assert(uip_buf[38] == 10 && uip_buf[39] == 0 &&
         uip_buf[40] == 2 && uip_buf[41] == 2);

  memset(uip_buf, 0, sizeof uip_buf);
  memset(uip_buf, 0xff, 6);
  memcpy(&uip_buf[6], gateway_mac, 6);
  uip_buf[12] = 0x08;
  uip_buf[13] = 0x06;
  uip_buf[14] = 0;
  uip_buf[15] = 1;
  uip_buf[16] = 0x08;
  uip_buf[17] = 0;
  uip_buf[18] = 6;
  uip_buf[19] = 4;
  uip_buf[20] = 0;
  uip_buf[21] = 2;
  memcpy(&uip_buf[22], gateway_mac, 6);
  set_ip(&uip_buf[28], 10, 0, 2, 2);
  memcpy(&uip_buf[32], local_mac, 6);
  set_ip(&uip_buf[38], 10, 0, 2, 15);
  uip_len = 42;
  uip_arp_arpin();
  assert(uip_len == 0);

  memset(uip_buf, 0, sizeof uip_buf);
  uip_len = 20;
  set_ip(&uip_buf[30], 1, 1, 1, 1);
  uip_arp_out();
  assert(uip_len == 34);
  assert(memcmp(&uip_buf[0], gateway_mac, 6) == 0);
  assert(memcmp(&uip_buf[6], local_mac, 6) == 0);
  assert(uip_buf[12] == 0x08 && uip_buf[13] == 0x00);
  puts("PASS uIP Ethernet ARP request, gateway learning and IPv4 framing");
  return 0;
}
