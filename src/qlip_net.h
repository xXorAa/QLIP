#ifndef QLIP_NET_H
#define QLIP_NET_H
#include "uip.h"
#define QLIP_RX_MAX 600
#define QLIP_SOCKETS 4
#define QLIP_QUEUE 576
struct qlip_socket {
  unsigned char used, kind, state, tx_wait, rx_closed, force_abort;
  unsigned short tx_len, rx_len;
  unsigned char tx[QLIP_QUEUE];
  unsigned char rx[QLIP_QUEUE];
  struct uip_conn *tcp;
  struct uip_udp_conn *udp;
};
extern struct qlip_socket qlip_sockets[QLIP_SOCKETS];
int qlip_init(const char *device);
void qlip_close(void);
int qlip_tcp_connect(unsigned char a, unsigned char b, unsigned char c, unsigned char d, unsigned port);
int qlip_tcp_write(int sock, const unsigned char *buf, unsigned n);
int qlip_tcp_read(int sock, unsigned char *buf, unsigned capacity);
int qlip_tcp_state(int sock);
void qlip_tcp_disconnect(int sock);
int qlip_udp_connect(unsigned char a,unsigned char b,unsigned char c,unsigned char d,unsigned port);
int qlip_udp_write(int sock,const unsigned char *buf,unsigned n);
int qlip_udp_read(int sock,unsigned char *buf,unsigned cap);
void qlip_udp_disconnect(int sock);
void qlip_dns_init(void);
int qlip_dns_start(const char *host);
int qlip_dns_poll(unsigned char addr[4]);
void qlip_dns_cancel(void);
int qlip_pump(unsigned budget);
void qlip_tcp_appcall(void);
void qlip_udp_appcall(void);
#endif
