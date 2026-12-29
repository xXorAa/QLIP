/* Trap helpers only validate/copy caller memory and publish mailbox work.
 * Never enter uIP, issue QDOS traps or wait here: this is the caller's
 * supervisor context, not the resident job that owns the network state. */
#include <qdos.h>
#include <string.h>
#include "qlip_device.h"

#define IP_AF_INET 2
#define QDOS_ERR_NI (-19)

typedef struct {
  char *name;
  char **aliases;
  int address_type;
  int address_length;
  char **address_list;
} qlip_hostent_t;

typedef struct {
  qlip_hostent_t host;
  char name[254];
  char *aliases[1];
  char *addresses[2];
  unsigned char address[4];
} qlip_host_reply_t;

static unsigned read_be16(const unsigned char *p) {
  return ((unsigned)p[0] << 8) | p[1];
}

static char *put_uint(char *p, unsigned value) {
  char digits[5];
  unsigned n=0;
  do {
    digits[n++]=(char)('0'+value%10);
    value/=10;
  } while(value && n<sizeof digits);
  while(n) *p++=digits[--n];
  return p;
}

static int format_tcp_target(char *dst, const unsigned char *ip, unsigned port) {
  char *p=dst;
  unsigned i;
  const char prefix[]="TCP_";
  for(i=0;i<sizeof prefix-1;i++)*p++=prefix[i];
  for(i=0;i<4;i++) {
    p=put_uint(p,ip[i]);
    if(i<3)*p++='.';
  }
  *p++=':';
  p=put_uint(p,port);
  *p=0;
  return p-dst<80 ? 0 : -1;
}

long qlip_driver_connect(struct qlip_devslot *d, const unsigned char *addr,
                         unsigned long length, long timeout) {
  unsigned port;
  (void)timeout;
  if(!d || !addr || length<16 || d->used!=1 || d->state!=6)
    return QDOS_ERR_NI;
  if(read_be16(addr)!=IP_AF_INET)return QDOS_ERR_NI;
  port=read_be16(addr+2);
  if(!port || format_tcp_target(d->name,addr+4,port))return QDOS_ERR_NI;
  if(d->protocol!=2)d->protocol=1;
  if(d->protocol==2)memcpy(d->name,"UDP_",4);
  d->index=-1;
  d->state=0; /* Publish last; resident will perform the connect. */
  return 0;
}

static int parse_numeric(const char *name, unsigned char ip[4]) {
  unsigned i,n;
  const char *p=name;
  for(i=0;i<4;i++) {
    if(*p<'0' || *p>'9')return 0;
    n=0;
    do {
      n=n*10+(unsigned)(*p++-'0');
      if(n>255)return 0;
    } while(*p>='0' && *p<='9');
    ip[i]=(unsigned char)n;
    if(i<3) {if(*p++!='.')return 0;}
    else if(*p)return 0;
  }
  return 1;
}

long qlip_driver_gethostbyname(struct qlip_devslot *d, const char *name,
                               void *buffer) {
  qlip_host_reply_t *result=(qlip_host_reply_t *)buffer;
  unsigned char ip[4];
  unsigned i;
  if(!d || d->used!=1 || !name || !buffer)return QDOS_ERR_NI;
  if(!parse_numeric(name,ip)) {
    if(d->protocol!=3)return QDOS_ERR_NI;
    if(d->state==6) {
      for(i=0;name[i] && i<sizeof d->name-1;i++)d->name[i]=name[i];
      if(name[i])return QDOS_ERR_NI;
      d->name[i]=0;
      d->state=7; /* Queued DNS request; QDOS retries ERR.NC with timeout -1. */
      return -1;
    }
    if(d->state==7 || d->state==5)return -1;
    if(d->state!=8)return QDOS_ERR_NI;
    memcpy(ip,d->rx,sizeof ip);
  }
  memset(result,0,sizeof *result);
  strncpy(result->name,name,sizeof result->name-1);
  result->host.name=result->name;
  result->host.aliases=result->aliases;
  result->host.address_type=IP_AF_INET;
  result->host.address_length=4;
  result->host.address_list=result->addresses;
  memcpy(result->address,ip,sizeof ip);
  result->addresses[0]=(char *)result->address;
  if(d->protocol==3)d->state=6;
  return 0;
}
