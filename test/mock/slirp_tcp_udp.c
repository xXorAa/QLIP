/* Deterministic TCP peer substituting for libslirp ONLY in unit/integration
 * tests. Independently checks wire checksums and TCP three-way handshake.
 */
#include <slirp/libslirp.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>
#include <arpa/inet.h>
struct Slirp { SlirpCb cb; void *opaque; int stage, syns, payloads; uint32_t peer_isn; };
Slirp *slirp_init(int restricted,bool en,struct in_addr n,struct in_addr m,struct in_addr h,
 bool en6,struct in6_addr p,uint8_t pl,struct in6_addr h6,const char *hostname,
 const char *tftp,const char *path,const char *boot,struct in_addr dhcp,
 struct in_addr dns,struct in6_addr dns6,const char **search,const char *domain,
 const SlirpCb *cb,void *opaque) {
 Slirp *s=(Slirp *)calloc(1,sizeof *s);
 (void)restricted;(void)en;(void)n;(void)m;(void)h;(void)en6;(void)p;
 (void)pl;(void)h6;(void)hostname;(void)tftp;(void)path;(void)boot;
 (void)dhcp;(void)dns;(void)dns6;(void)search;(void)domain;
 assert(s);s->cb=*cb;s->opaque=opaque;s->peer_isn=0x10203040;return s;
}
void slirp_cleanup(Slirp *s) {free(s);}
int slirp_add_hostfwd(Slirp *s,int is_udp,struct in_addr ha,int hp,struct in_addr ga,int gp) {
 assert(s && !is_udp && ha.s_addr == inet_addr("127.0.0.1") &&
        ga.s_addr == inet_addr("10.0.2.15") && hp==8080 && gp==80);
 return 0;
}
void slirp_pollfds_fill(Slirp *s,uint32_t *t,SlirpAddPollCb cb,void *o) {(void)s;(void)t;(void)cb;(void)o;}
void slirp_pollfds_poll(Slirp *s,int e,SlirpGetREventsCb cb,void *o) {(void)s;(void)e;(void)cb;(void)o;}
static uint16_t get16(const uint8_t *p) {return (uint16_t)((p[0]<<8)|p[1]);}
static uint32_t get32(const uint8_t *p) {return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
static void put16(uint8_t *p,uint16_t x) {p[0]=(uint8_t)(x>>8);p[1]=(uint8_t)x;}
static void put32(uint8_t *p,uint32_t x) {p[0]=(uint8_t)(x>>24);p[1]=(uint8_t)(x>>16);p[2]=(uint8_t)(x>>8);p[3]=(uint8_t)x;}
static uint32_t isum(const uint8_t *p,unsigned n,uint32_t sum) {
 unsigned i;for(i=0;i+1<n;i+=2) sum+=((uint32_t)p[i]<<8)|p[i+1];
 if(n&1)sum+=((uint32_t)p[n-1]<<8);
 while(sum>>16)sum=(sum&65535u)+(sum>>16);
 return sum;
}
static uint16_t ck(const uint8_t *p,unsigned n) {return (uint16_t)(~isum(p,n,0));}
static uint16_t tcpck(const uint8_t *ip,unsigned iplen) {
 uint8_t ph[12];uint32_t sum;
 memcpy(ph,ip+12,8);ph[8]=0;ph[9]=6;put16(ph+10,(uint16_t)(iplen-20));
 sum=isum(ph,12,0);sum=isum(ip+20,iplen-20,sum);
 return (uint16_t)~sum;
}
static void udp_reply(Slirp *s,const uint8_t *f,int n) {
 uint8_t out[1500],*ip,*udp,*dns;
 unsigned iplen,plen,sz,rlen;
 uint16_t recvsum, sum,port;
 uint8_t pseudo[12];
 uint32_t accu;
 const uint8_t *in=f+14;
 iplen=get16(in+2);
 assert(iplen==(unsigned)n-14 && iplen>=28);
 assert(ck(in,20)==0);
 assert(in[9]==17);
 port=get16(in+22);assert(port==5353 || port==53);
 plen=iplen-28;
 assert(get16(in+24)==8+plen);
 memcpy(pseudo,in+12,8);pseudo[8]=0;pseudo[9]=17;put16(pseudo+10,8+plen);
 recvsum=get16(in+26);
 accu=isum(pseudo,12,0);accu=isum(in+20,8+plen,accu);
 assert(recvsum==0 || (uint16_t)~accu==0);
 memset(out,0,sizeof out);
 memcpy(out,f+6,6);memcpy(out+6,f,6);
 out[12]=8;out[13]=0;ip=out+14;udp=ip+20;
 ip[0]=0x45;ip[8]=64;ip[9]=17;
 memcpy(ip+12,in+16,4);memcpy(ip+16,in+12,4);
 put16(udp,port);put16(udp+2,get16(in+20));
 if(port==53) {
   assert(plen>=17 && plen<=250);
   dns=udp+8;
   memcpy(dns,in+28,plen);dns[2]=0x81;dns[3]=0x80;
   put16(dns+6,1); /* one A answer after the question */
   rlen=plen;
   dns[rlen++]=0xc0;dns[rlen++]=0x0c;
   dns[rlen++]=0;dns[rlen++]=1;
   dns[rlen++]=0;dns[rlen++]=1;
   dns[rlen++]=0;dns[rlen++]=0;dns[rlen++]=0;dns[rlen++]=60;
   dns[rlen++]=0;dns[rlen++]=4;
   dns[rlen++]=10;dns[rlen++]=0;dns[rlen++]=2;dns[rlen++]=2;
   plen=rlen;
 } else memcpy(udp+8,in+28,plen);
 sz=14+28+plen;
 assert(sz<=sizeof out);
 put16(ip+2,28+plen);put16(udp+4,8+plen);
 memcpy(pseudo,ip+12,8);put16(pseudo+10,8+plen);
 accu=isum(pseudo,12,0);accu=isum(udp,8+plen,accu);
 sum=(uint16_t)~accu;if(!sum)sum=0xffff;
 put16(udp+6,sum);put16(ip+10,ck(ip,20));
 if(plen && getenv("QLIP_MOCK_CORRUPT"))out[14+28]^=1;
 assert(s->cb.send_packet(out,sz,s->opaque)==(ssize_t)sz);
}
static void reply(Slirp *s,const uint8_t *f,int n,uint8_t flags,
 uint32_t seq,uint32_t ack,const uint8_t *payload,unsigned plen) {
 uint8_t out[1500],*ip,*tcp;
 unsigned sz=14+20+20+plen;
 assert(sz<=sizeof out);
 memset(out,0,sz);
 memcpy(out,f+6,6);memcpy(out+6,f,6);out[12]=8;out[13]=0;
 ip=out+14;tcp=ip+20;
 ip[0]=0x45;put16(ip+2,(uint16_t)(40+plen));ip[8]=64;ip[9]=6;
 memcpy(ip+12,f+30,4);memcpy(ip+16,f+26,4);
 put16(tcp,get16(f+36));put16(tcp+2,get16(f+34));
 put32(tcp+4,seq);put32(tcp+8,ack);tcp[12]=0x50;tcp[13]=flags;
 put16(tcp+14,0x2000);
 if(plen)memcpy(tcp+20,payload,plen);
 put16(tcp+16,tcpck(ip,40+plen));put16(ip+10,ck(ip,20));
 /* Negative oracle: corrupt Ethernet payload without fixing TCP checksum. */
 if(plen && getenv("QLIP_MOCK_CORRUPT"))out[14+40]^=1;
 assert(s->cb.send_packet(out,sz,s->opaque)==(ssize_t)sz);
 (void)n;
}
void slirp_input(Slirp *s,const uint8_t *f,int n) {
 const uint8_t *ip,*tcp;
 unsigned iplen,ihl,thl,plen;
 uint8_t flags;
 uint32_t seq;
 if(n==42 && f[12]==8 && f[13]==6)return;
 assert(n>=42 && f[12]==8 && f[13]==0);
 if(f[14+9]==17) {udp_reply(s,f,n);return;}
 assert(n>=54);
 ip=f+14;ihl=(unsigned)(ip[0]&15)*4;assert(ihl==20 && ip[9]==6);
 iplen=get16(ip+2);assert(iplen==(unsigned)n-14 && ck(ip,20)==0);
 assert(tcpck(ip,iplen)==0);
 tcp=ip+20;thl=(unsigned)(tcp[12]>>4)*4;
 assert(thl>=20 && thl<=iplen-20);
 assert(get16(tcp+2)==2323);
 flags=tcp[13];seq=get32(tcp+4);plen=iplen-20-thl;

 if(flags&2) {
   s->syns++;
   s->stage=1;
   reply(s,f,n,0x12,s->peer_isn,seq+1,NULL,0);
 } else if(plen) {
   s->payloads++;
   assert(s->stage && get32(tcp+8)==s->peer_isn+1);
   reply(s,f,n,0x18,s->peer_isn+1,seq+plen,tcp+thl,plen);
   s->stage=2;
 } else if(flags&0x10) { /* pure ACK */ }
 else {fprintf(stderr,"unexpected TCP flags %02x\n",flags);abort();}
}
