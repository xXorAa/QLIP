/* Test real QDOS IO.OPEN/IO.SSTRG/IO.FBYTE -> driver -> genuine uIP TCP.
 * In-process integration probe explicitly advances the network service;
 * the separately built QLIPNET is the long-lived (not yet tested multi-job)
 * service and shares the exact same TCP_ driver implementation.
 */
#include <qdos.h>
#include "qlip_device.h"
#include "qlip_net.h"
#include <string.h>
static const unsigned char testmsg[]="QLIP-QLDOS-TCP-DEV";
static int roundtrip(int use_ip_traps) {
  chanid_t ch;
  unsigned long spins;
  unsigned char rx[sizeof testmsg];
  int rc=0,n=0,wr;
  REGS_t in, out;
  ch=io_open("TCP_10.0.2.2:2323",1);
  if(ch<0) return 12;
  for(spins=0;spins<20000ul;spins++) {
    qlip_device_step();
    if(qlip_pump(32)) {rc=13;goto done;}
    if(qlip_devslots[0].state==2)break;
    if(qlip_devslots[0].state==4){rc=14;goto done;}
  }
  if(spins==20000ul){rc=15;goto done;}
  if(use_ip_traps) {
    memset(&in,0,sizeof in);
    in.D0=0x51;in.D1=0;in.D2=sizeof testmsg-1;in.D3=10;
    in.A0=(addreg_t)ch;in.A1=(addreg_t)testmsg;
    wr=(int)qdos3(&in,&out);
    if(wr || out.D0 || out.D1!=(int)sizeof testmsg-1){rc=16;goto done;}
  } else {
    wr=io_sstrg(ch,10,(void *)testmsg,sizeof testmsg-1);
    if(wr!=(int)sizeof testmsg-1){rc=16;goto done;}
  }
  for(spins=0;spins<20000ul;spins++) {
    qlip_device_step();
    if(qlip_pump(32)){rc=17;goto done;}
    qlip_device_step();
    if(use_ip_traps) {
      if(qlip_devslots[0].rx_len==(unsigned)sizeof testmsg-1) {
        memset(&in,0,sizeof in);
        in.D0=0x53;in.D1=0;in.D2=sizeof testmsg-1;in.D3=0;
        in.A0=(addreg_t)ch;in.A1=(addreg_t)rx;
        wr=(int)qdos3(&in,&out);
        if(wr || out.D0 || out.D1!=(int)sizeof testmsg-1){rc=20;goto done;}
        n=sizeof testmsg-1;break;
      }
    } else if(io_fbyte(ch,0,(char *)&rx[n])==0) {
      n++;
      if(n==(int)sizeof testmsg-1)break;
    }
  }
  if(spins==20000ul){rc=18;goto done;}
  if(memcmp(rx,testmsg,sizeof testmsg-1))rc=19;
done:
  io_close(ch);
  /* Teardown must release the underlying uIP connection, otherwise
   * repeated opens exhaust the four-connection table permanently. */
  qlip_device_step();
  return rc;
}
int main(void) {
  int rc;
  if(qlip_init("SER1I"))return 10;
  if(qlip_device_install()) {qlip_close();return 11;}
  rc=roundtrip(0);
  if(!rc)rc=roundtrip(1);
  qlip_device_uninstall();
  qlip_close();
  return rc;
}
