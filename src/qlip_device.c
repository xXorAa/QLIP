/* Native QDOS IOSS driver with bounded mailbox for a resident uIP job.
 * Supervisor trap helpers only publish bounded requests. All uIP/DNS
 * work remains in the resident job.
 */
#include "qlip_device.h"
#include "qlip_net.h"
#include <string.h>
struct qlip_devslot qlip_devslots[QLIP_DEV_SLOTS];
static QLD_LINK_t driver;
static int installed;
static short owned[QLIP_DEV_SLOTS];
#ifdef QLIP_TRACE
static void writetrace(const char *file,unsigned n) {
 chanid_t ch=io_open(file,2);
 if(ch>=0) {
   char out[8];unsigned i=0;out[i++]=(char)('0'+(n/10000)%10);
   out[i++]=(char)('0'+(n/1000)%10);
   out[i++]=(char)('0'+(n/100)%10);
   out[i++]=(char)('0'+(n/10)%10);
   out[i++]=(char)('0'+n%10);out[i++]='\n';
   io_sstrg(ch,10,out,i);io_close(ch);
 }
}
#endif
int qlip_device_install(void) {
  if(installed) return -1;
  {unsigned k;
    memset(qlip_devslots,0,sizeof qlip_devslots);
    for(k=0;k<QLIP_DEV_SLOTS;k++)owned[k]=-1;
  }
  memset(&driver,0,sizeof driver);
  driver.ld_open=qlip_driver_open;
  driver.ld_io=qlip_driver_io;
  driver.ld_close=qlip_driver_close;
  mt_liod(&driver);
  installed=1;
  return 0;
}
void qlip_device_uninstall(void) {
  if(installed) {mt_riod(&driver);installed=0;}
}
/* Only numeric TCP addresses supported in this incremental native milestone.
 * No host-side socket or host-side DNS hook is involved. */
static int dns_owner=-1;
static unsigned dns_port;
/* Return 1 numeric, 2 hostname (asynchronous DNS), or 0 invalid. */
static int parse(const char *str,unsigned char a[4],unsigned *port,char host[64]) {
  unsigned i,n,h=0;
  const char *p=str,*colon;
  if(strncmp(p,"TCP_",4) && strncmp(p,"UDP_",4)) return 0;
  p+=4;
  colon=strrchr(p,':');
  if(!colon || colon==p || colon-p>63)return 0;
  for(i=0;p+i<colon;i++)host[h++]=p[i];
  host[h]=0;
  n=0;
  p=colon+1;
  if(*p<'0'||*p>'9')return 0;
  while(*p>='0'&&*p<='9') {n=n*10+(unsigned)(*p++-'0');if(n>65535)return 0;}
  if(*p || !n)return 0;
  *port=n;
  p=host;
  for(i=0;i<4;i++) {
    n=0;
    if(*p<'0'||*p>'9')break;
    do {n=n*10+(unsigned)(*p++-'0');if(n>255)return 0;} while(*p>='0'&&*p<='9');
    a[i]=(unsigned char)n;
    if(i<3) {if(*p++!='.')break;}
  }
  if(i==4 && *p==0)return 1;
  for(i=0;i<h;i++) {
    char c=host[i];
    if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||
         (c>='0'&&c<='9')||c=='-'||c=='.'))return 0;
    if(c=='.' && (!i || i==h-1 || host[i-1]=='.'))return 0;
  }
  return 2;
}
static int connect_slot(struct qlip_devslot *d,unsigned i,
                        const unsigned char a[4],unsigned port) {
  int idx;
  if(d->protocol==2)idx=qlip_udp_connect(a[0],a[1],a[2],a[3],port);
  else idx=qlip_tcp_connect(a[0],a[1],a[2],a[3],port);
  if(idx<0) {d->state=4;return 0;}
  d->index=(short)idx;owned[i]=(short)idx;
  d->state=d->protocol==2?2:1;
  return 1;
}
void qlip_device_step(void) {
  unsigned i,port,n;
  unsigned char addr[4];
  char host[64];
  int kind,rs;
  struct qlip_devslot *d;
  struct qlip_socket *s;
  for(i=0;i<QLIP_DEV_SLOTS;i++) {
    d=&qlip_devslots[i];
    if(d->used!=1) {
      if(dns_owner==(int)i) {
        qlip_dns_cancel();dns_owner=-1;
      }
      if(owned[i]>=0) {if(d->protocol==2) qlip_udp_disconnect(owned[i]); else qlip_tcp_disconnect(owned[i]);owned[i]=-1;}
      continue;
    }
    if(d->state==0 && owned[i]>=0) {
      qlip_tcp_disconnect(owned[i]);owned[i]=-1;
    }
    if(d->protocol==3 && d->state==7) {
      if(dns_owner!=-1)continue;
      if(qlip_dns_start(d->name)<0) {d->state=9;continue;}
      dns_owner=(int)i;d->state=5;
      continue;
    }
    if(d->state==5 && dns_owner==(int)i) {
      rs=qlip_dns_poll(addr);
      if(rs>0) {
        dns_owner=-1;
        if(d->protocol==3) {memcpy(d->rx,addr,4);d->state=8;}
        else connect_slot(d,i,addr,dns_port);
      } else if(rs<0) {dns_owner=-1;d->state=d->protocol==3?9:4;}
      continue;
    }
    if(d->state==0) {
      if(d->protocol!=1 && d->protocol!=2) {d->state=4;continue;}
      kind=parse(d->name,addr,&port,host);
      if(!kind) {d->state=4;continue;}
      if(kind==2) {
        if(dns_owner!=-1)continue;
        if(qlip_dns_start(host)<0) {d->state=4;continue;}
        dns_owner=(int)i;dns_port=port;d->state=5;
        continue;
      }
      if(!connect_slot(d,i,addr,port))continue;
    }
    if(d->index<0 || d->index>=QLIP_SOCKETS)continue;
    s=&qlip_sockets[d->index];
    if(d->protocol==1) {
      if(d->state==1 && qlip_tcp_state(d->index)==2)d->state=2;
      if(qlip_tcp_state(d->index)==4)d->state=4;
      if(qlip_tcp_state(d->index)==3)d->state=3;
    }
    if(d->state!=2)continue;
    if(d->tx_len && s->tx_len==0) {
      n=d->tx_len;
      /* uip_send() copies BEFORE limiting to the negotiated MSS.
       * Never copy the full 576-byte QDOS mailbox into a 560-byte
       * uIP payload buffer; split at the negotiated MSS instead. */
      if(d->protocol==1 && s->tcp) {
        unsigned mss=(unsigned)s->tcp->mss;
        if(mss>UIP_BUFSIZE-UIP_LLH_LEN-UIP_TCPIP_HLEN)
          mss=UIP_BUFSIZE-UIP_LLH_LEN-UIP_TCPIP_HLEN;
        if(n>mss)n=mss;
      }
#ifdef QLIP_TRACE
      writetrace("WIN1_RCVLEN",n);
#endif
      if(n && (d->protocol==2 ? qlip_udp_write(d->index,d->tx,n) :
          qlip_tcp_write(d->index,d->tx,n))==(int)n) {
        memmove(d->tx,d->tx+n,d->tx_len-n);
        d->tx_len-=(unsigned short)n;
      }
    }
    if(d->rx_pos==d->rx_len) {d->rx_pos=0;d->rx_len=0;}
    if(d->rx_len==0) {
      n=d->protocol==2 ? (unsigned)qlip_udp_read(d->index,d->rx,QLIP_DEV_BYTES) :
        (unsigned)qlip_tcp_read(d->index,d->rx,QLIP_DEV_BYTES);
      if((int)n>0)d->rx_len=(unsigned short)n;
    }
  }
}
