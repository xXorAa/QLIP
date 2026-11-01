/* Bounded, one-at-a-time IPv4 DNS A resolver over native uIP UDP.
 * No host resolver, no QLBox IPDEV calls. QDOS time is used for retries.
 * Decoding is deliberately stricter than uIP 1.0 apps/resolv/resolv.c:
 * untrusted compressed names and record counts are bounds-checked.
 */
#include <qdos.h>
#include <string.h>
#include "qlip_net.h"
#define QLIP_DNS_LEN 128
static struct {
  short sock, active, tries;
  unsigned short id;
  long when;
  unsigned char query[QLIP_DNS_LEN];
  unsigned short query_len;
} dns;
static unsigned short rd16(const unsigned char *p) {return ((unsigned)p[0]<<8)|p[1];}
static void wr16(unsigned char *p,unsigned n) {p[0]=(unsigned char)(n>>8);p[1]=(unsigned char)n;}
static int skipname(const unsigned char *p,unsigned n,unsigned *pos) {
  unsigned off=*pos,steps=0;
  while(off<n && steps++<n) {
    unsigned x=p[off++];
    if(x==0) {*pos=off;return 1;}
    if((x&0xc0)==0xc0) {
      if(off>=n || (((x&63)<<8)|p[off])>=n)return 0;
      *pos=off+1;return 1;
    }
    if((x&0xc0) || x>63 || x>n-off)return 0;
    off+=x;
  }
  return 0;
}
static int parse_reply(const unsigned char *p,unsigned n,unsigned char addr[4]) {
  unsigned i,off,questions,answers,t,len;
  if(n<12 || rd16(p)!=dns.id || !(p[2]&0x80) || (p[2]&0x78) ||
     (p[3]&0x0f) || rd16(p+4)>1 || rd16(p+6)>16)return -1;
  questions=rd16(p+4);answers=rd16(p+6);off=12;
  for(i=0;i<questions;i++) {
    if(!skipname(p,n,&off) || n-off<4)return -1;
    off+=4;
  }
  for(i=0;i<answers;i++) {
    if(!skipname(p,n,&off) || n-off<10)return -1;
    t=rd16(p+off);len=rd16(p+off+8);off+=10;
    if(len>n-off)return -1;
    if(t==1 && rd16(p+off-8)==1 && len==4) {
      memcpy(addr,p+off,4);return 1;
    }
    off+=len;
  }
  return -1;
}
void qlip_dns_cancel(void) {
  if(dns.active)qlip_udp_disconnect(dns.sock);
  dns.active=0;dns.sock=-1;
}
void qlip_dns_init(void) {memset(&dns,0,sizeof dns);dns.sock=-1;dns.id=0x514c;}
int qlip_dns_start(const char *host) {
  unsigned len=0,lab=0,labpos=12,i;
  if(dns.active)return -2;
  memset(dns.query,0,sizeof dns.query);
  dns.query[0]=(unsigned char)(dns.id>>8);dns.query[1]=(unsigned char)dns.id;
  dns.query[2]=1;dns.query[5]=1; /* recursion desired; one QD */
  len=13;labpos=12;
  for(i=0;host[i];i++) {
    unsigned char c=(unsigned char)host[i];
    if(c=='.') {
      if(lab==0 || lab>63)return -1;
      dns.query[labpos]=(unsigned char)lab;
      lab=0;labpos=len++;
    } else {
      if(c<=32 || c>=127 || ++lab>63 || len>=QLIP_DNS_LEN-6)return -1;
      dns.query[len++]=c;
    }
  }
  if(lab==0 || len>=QLIP_DNS_LEN-6)return -1;
  dns.query[labpos]=(unsigned char)lab;
  dns.query[len++]=0;wr16(dns.query+len,1);len+=2;
  wr16(dns.query+len,1);len+=2;
  dns.sock=(short)qlip_udp_connect(10,0,2,3,53);
  if(dns.sock<0)return -1;
  dns.query_len=(unsigned short)len;
  dns.tries=1;dns.active=1;dns.when=mt_rclck();
  if(qlip_udp_write(dns.sock,dns.query,len)<0) {
    qlip_udp_disconnect(dns.sock);dns.active=0;return -1;
  }
  return 0;
}
/* 0 pending, 1 resolved, -1 failed. DNS socket is always released. */
int qlip_dns_poll(unsigned char addr[4]) {
  unsigned char r[QLIP_QUEUE];
  int n,rc;
  long now;
  if(!dns.active)return -1;
  n=qlip_udp_read(dns.sock,r,sizeof r);
  if(n>0) {
    rc=parse_reply(r,(unsigned)n,addr);
    if(rc==1) {qlip_udp_disconnect(dns.sock);dns.active=0;return 1;}
  }
  now=mt_rclck();
  if(now-dns.when>=2) {
    if(dns.tries>=4) {qlip_udp_disconnect(dns.sock);dns.active=0;return -1;}
    if(qlip_udp_write(dns.sock,dns.query,dns.query_len)<0)return 0;
    dns.tries++;dns.when=now;
  }
  return 0;
}
