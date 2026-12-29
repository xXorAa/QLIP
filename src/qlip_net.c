/* uIP 1.0 QDOS/SLIP integration, no emulator-dependent socket calls.
 * The protocol and TCP/UDP engines come from the unmodified uIP core.
 * R3 adds resident QDOS TCP_/UDP_ and bounded DNS (not full sQLux IPDEV).
 */
#include <qdos.h>
#include <string.h>
#include "qlip_net.h"
#ifdef QLIP_CP2200
#include "qlip_cp2200.h"
#include "uip_arp.h"
#endif
#define SL_END 0300
#define SL_ESC 0333
#define SL_ESC_END 0334
#define SL_ESC_ESC 0335
#define QLIP_TX_TIMEOUT 5
#define QLIP_SERIAL_BUDGET 256
struct qlip_socket qlip_sockets[QLIP_SOCKETS];
#ifndef QLIP_CP2200
static chanid_t serial_ch = -1;
static unsigned char input[QLIP_RX_MAX];
static unsigned rxpos, rxesc, rxbad;
#endif
static long last_second;
#ifdef QLIP_CP2200
static int cp2200_active;
static long last_arp_second;
#endif
static int errflag;
#ifndef QLIP_CP2200
static int emit(unsigned char c) {
  int r = io_sbyte(serial_ch, QLIP_TX_TIMEOUT, c);
  if(r) errflag = r;
  return r;
}
#endif
static void output(void) {
#ifdef QLIP_CP2200
  if(!uip_len || !cp2200_active) return;
  uip_arp_out();
  if(uip_len && qlip_cp2200_send(uip_buf,uip_len))errflag=-1;
#else
  unsigned i;
  if(!uip_len || serial_ch < 0) return;
  /* uIP with LLH_LEN=0 emits raw IPv4, exactly the RFC1055 payload. */
  if(emit(SL_END)) return;
  for(i=0;i<uip_len;i++) {
    unsigned char c=uip_buf[i];
    if(c==SL_END || c==SL_ESC) {
      if(emit(SL_ESC) || emit(c==SL_END?SL_ESC_END:SL_ESC_ESC)) return;
    } else if(emit(c)) return;
  }
  emit(SL_END);
#endif
}
#ifdef QLIP_CP2200
static void ethernet_reply(void) {
  if(uip_len && qlip_cp2200_send(uip_buf,uip_len))errflag=-1;
}
#endif
void qlip_tcp_appcall(void) {
  struct qlip_socket *s = uip_conn->appstate;
  if(!s || !s->used || s->tcp!=uip_conn) { if(uip_connected()) uip_abort(); return; }
  if(s->force_abort) { uip_abort();s->used=0;s->tcp=0;return; }
  if(uip_connected()) s->state=2;
  if(uip_aborted() || uip_timedout()) { s->state=4; s->rx_closed=1; return; }
  if(uip_closed()) { s->state=3; s->rx_closed=1; return; }
  if(uip_newdata()) {
    unsigned n=uip_datalen();
    if(n>QLIP_QUEUE-s->rx_len) n=QLIP_QUEUE-s->rx_len;
    if(n) { memcpy(s->rx+s->rx_len,uip_appdata,n); s->rx_len+=n; }
    /* Data beyond the bounded queue is not silently expanded; uIP
     * currently ACKs it, so applications should drain promptly. */
  }
  if(uip_acked()) { s->tx_wait=0; s->tx_len=0; }
  if((uip_rexmit() || uip_poll() || uip_connected()) && s->tx_len) {
    uip_send(s->tx,s->tx_len);
  }
}
/* uIP UDP preserves its connection's remote endpoint and sends whole datagrams.
 * Incoming datagrams are accepted only if the fixed receive queue is empty;
 * never concatenate unrelated UDP datagrams or invent a successful short read. */
void qlip_udp_appcall(void) {
  struct qlip_socket *s;
  unsigned n;
  if(!uip_udp_conn) return;
  s=uip_udp_conn->appstate;
  if(!s || !s->used || s->udp!=uip_udp_conn) return;
  if(uip_newdata()) {
    n=uip_datalen();
    if(n<=QLIP_QUEUE && s->rx_len==0) {
      memcpy(s->rx,uip_appdata,n);
      s->rx_len=(unsigned short)n;
    }
  }
  if(uip_poll() && s->tx_len) {
    n=s->tx_len;
    memcpy(uip_appdata,s->tx,n);
    uip_udp_send(n);
    s->tx_len=0;
  }
}
int qlip_init(const char *device) {
  uip_ipaddr_t ip, mask, router;
  int i;
#ifdef QLIP_CP2200
  unsigned char mac[6];
  if(!device || strcmp(device,"CP2200"))return -1;
  if(qlip_cp2200_init(mac))return -1;
  for(i=0;i<6;i++)uip_ethaddr.addr[i]=mac[i];
  cp2200_active=1;
#else
  serial_ch=io_open(device,0);
  if(serial_ch<0) return (int)serial_ch;
#endif
  memset(qlip_sockets,0,sizeof qlip_sockets);
  last_second=mt_rclck();errflag=0;
#ifndef QLIP_CP2200
  rxpos=rxesc=rxbad=0;
#endif
  uip_init();
#ifdef QLIP_CP2200
  uip_arp_init();
  last_arp_second=last_second;
#endif
  qlip_dns_init();
  uip_ipaddr(ip,10,0,2,15);uip_sethostaddr(ip);
  uip_ipaddr(mask,255,255,255,0);uip_setnetmask(mask);
  uip_ipaddr(router,10,0,2,2);uip_setdraddr(router);
  for(i=0;i<QLIP_SOCKETS;i++) qlip_sockets[i].state=0;
  return 0;
}
void qlip_close(void) {
#ifdef QLIP_CP2200
  cp2200_active=0;
#else
  if(serial_ch>=0) io_close(serial_ch);
  serial_ch=-1;
#endif
}
int qlip_tcp_connect(unsigned char a,unsigned char b,unsigned char c,unsigned char d,unsigned port) {
  unsigned i;
  uip_ipaddr_t addr;
  struct uip_conn *cptr;
  for(i=0;i<QLIP_SOCKETS;i++) if(!qlip_sockets[i].used) break;
  if(i>=QLIP_SOCKETS || !port) return -1;
  uip_ipaddr(addr,a,b,c,d);
  cptr=uip_connect(&addr,HTONS(port));
  if(!cptr) return -2;
  memset(&qlip_sockets[i],0,sizeof qlip_sockets[i]);
  qlip_sockets[i].used=1;qlip_sockets[i].kind=1;qlip_sockets[i].state=1;
  qlip_sockets[i].tcp=cptr;
  cptr->appstate=&qlip_sockets[i];
  /* Send initial SYN now, not after the first QDOS clock tick. */
  uip_periodic_conn(cptr);
  if(uip_len)output();
  return (int)i;
}
void qlip_tcp_disconnect(int sock) {
  struct qlip_socket *s;
  if(sock<0 || sock>=QLIP_SOCKETS || !qlip_sockets[sock].used)return;
  s=&qlip_sockets[sock];
  if(s->tcp) {
    s->force_abort=1;
    uip_poll_conn(s->tcp);
    if(uip_len)output();
  }
  s->used=0;s->tcp=0;
}
int qlip_tcp_state(int s) {
  if(s<0 || s>=QLIP_SOCKETS || !qlip_sockets[s].used) return -1;
  return qlip_sockets[s].state;
}
int qlip_tcp_write(int s,const unsigned char *buf,unsigned n) {
  struct qlip_socket *p;
  if(s<0 || s>=QLIP_SOCKETS || !qlip_sockets[s].used) return -1;
  p=&qlip_sockets[s];
  /* uip_send() copies before its MSS clamp: bound the copy here. */
  if(p->state!=2 || p->tx_len || !p->tcp ||
     n>(unsigned)p->tcp->mss ||
     n>UIP_BUFSIZE-UIP_LLH_LEN-UIP_TCPIP_HLEN || n>QLIP_QUEUE) return -2;
  if(n) memcpy(p->tx,buf,n);
  p->tx_len=n;p->tx_wait=1;
  /* Trigger the application poll without advancing TCP retransmission
   * timers. Real time, not emulated CPU speed, governs the RTO. */
  uip_poll_conn(p->tcp);
  if(uip_len)output();
  return (int)n;
}
int qlip_tcp_read(int s,unsigned char *buf,unsigned cap) {
  struct qlip_socket *p;
  unsigned n;
  if(s<0 || s>=QLIP_SOCKETS || !qlip_sockets[s].used) return -1;
  p=&qlip_sockets[s];
  n=p->rx_len;
  if(n>cap) n=cap;
  if(n) {memcpy(buf,p->rx,n);memmove(p->rx,p->rx+n,p->rx_len-n);p->rx_len-=n;}
  return (int)n;
}
/* Real uIP UDP connections, using the same shared serial/IPv4 state. */
int qlip_udp_connect(unsigned char a,unsigned char b,unsigned char c,unsigned char d,unsigned port) {
  unsigned i;
  uip_ipaddr_t addr;
  struct uip_udp_conn *cptr;
  if(!port)return -1;
  for(i=0;i<QLIP_SOCKETS;i++) if(!qlip_sockets[i].used) break;
  if(i>=QLIP_SOCKETS)return -1;
  uip_ipaddr(addr,a,b,c,d);
  cptr=uip_udp_new(&addr,HTONS(port));
  if(!cptr)return -2;
  memset(&qlip_sockets[i],0,sizeof qlip_sockets[i]);
  qlip_sockets[i].used=1;
  qlip_sockets[i].kind=2;
  qlip_sockets[i].state=2;
  qlip_sockets[i].udp=cptr;
  cptr->appstate=&qlip_sockets[i];
  return (int)i;
}
void qlip_udp_disconnect(int idx) {
  struct qlip_socket *s;
  if(idx<0 || idx>=QLIP_SOCKETS || !qlip_sockets[idx].used)return;
  s=&qlip_sockets[idx];
  if(s->kind==2 && s->udp) {
    s->udp->appstate=0;
    uip_udp_remove(s->udp);
  }
  s->udp=0;s->used=0;
}
int qlip_udp_write(int idx,const unsigned char *buf,unsigned n) {
  struct qlip_socket *s;
  if(idx<0 || idx>=QLIP_SOCKETS || !qlip_sockets[idx].used)return -1;
  s=&qlip_sockets[idx];
  if(s->kind!=2 || !s->udp || s->tx_len || n==0 || n>QLIP_QUEUE)return -2;
  memcpy(s->tx,buf,n);s->tx_len=(unsigned short)n;
  uip_udp_periodic_conn(s->udp);
  if(uip_len)output();
  return (int)n;
}
int qlip_udp_read(int idx,unsigned char *buf,unsigned cap) {
  struct qlip_socket *s;
  unsigned n;
  if(idx<0 || idx>=QLIP_SOCKETS || !qlip_sockets[idx].used)return -1;
  s=&qlip_sockets[idx];
  if(s->kind!=2)return -1;
  n=s->rx_len;
  if(n>cap)return -2; /* Preserve datagram; caller must provide enough space. */
  if(n)memcpy(buf,s->rx,n);
  s->rx_len=0;
  return (int)n;
}
/* One complete IP packet at a time; uIP buffer is shared and never reentered. */
static void received(void) {
#ifdef QLIP_CP2200
  if(uip_len<14)return;
  if(uip_buf[12]==0x08 && uip_buf[13]==0x06) {
    uip_arp_arpin();
    ethernet_reply();
    return;
  }
  if(uip_buf[12]!=0x08 || uip_buf[13]!=0x00 || uip_len<34 ||
     (uip_buf[14]>>4)!=4)return;
  uip_input();
  if(uip_len)output();
#else
  if(!rxpos || rxbad || rxesc) return;
  if((input[0]>>4)!=4 || rxpos<20) return;
  if(rxpos>UIP_BUFSIZE) return;
  memcpy(uip_buf,input,rxpos);
  uip_len=rxpos;
  uip_input();
  if(uip_len) output();
#endif
}
int qlip_pump(unsigned budget) {
  unsigned i;
  int rc;
#ifndef QLIP_CP2200
  char c;
  unsigned x;
#endif
#ifdef QLIP_CP2200
  size_t frame_len;
  if(!cp2200_active) return -1;
#else
  if(serial_ch<0) return -1;
#endif
  if(budget>QLIP_SERIAL_BUDGET) budget=QLIP_SERIAL_BUDGET;
#ifdef QLIP_CP2200
  for(i=0;i<budget;i++) {
    rc=qlip_cp2200_receive(uip_buf,UIP_BUFSIZE,&frame_len);
    if(rc<=0)break;
    uip_len=(u16_t)frame_len;
    received();
  }
#else
  for(i=0;i<budget;i++) {
    rc=io_fbyte(serial_ch,0,&c);
    if(rc) break;
    x=(unsigned char)c;
    if(x==SL_END) {
      received();rxpos=rxesc=rxbad=0;
    } else if(!rxbad) {
      if(rxesc) {
        rxesc=0;
        if(x==SL_ESC_END) x=SL_END;
        else if(x==SL_ESC_ESC) x=SL_ESC;
        else {rxbad=1;continue;}
      } else if(x==SL_ESC) {rxesc=1;continue;}
      if(rxpos==sizeof input) rxbad=1;
      else input[rxpos++]=(unsigned char)x;
    }
  }
#endif
  /* Run timers only when the guest QDOS clock advances.
   * Using the CPU poll count would make uIP time out immediately on
   * accelerated emulators or very fast hosts. QDOS RCLCK has 1 s
   * resolution; consequently this is 1 Hz rather than ideal 2 Hz. */
  if(mt_rclck()!=last_second) {
    last_second=mt_rclck();
    for(i=0;i<UIP_CONNS;i++) {uip_periodic(i);if(uip_len)output();}
#if UIP_UDP
    for(i=0;i<UIP_UDP_CONNS;i++) {uip_udp_periodic(i);if(uip_len)output();}
#endif
#ifdef QLIP_CP2200
    if(last_second-last_arp_second>=10) {
      last_arp_second=last_second;
      uip_arp_timer();
    }
#endif
  }
  return errflag;
}
