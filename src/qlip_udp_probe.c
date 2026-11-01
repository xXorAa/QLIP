/* Independent native QDOS UDP device/SLIP probe. The peer validates checksums. */
#include <qdos.h>
#include "qlip_net.h"
#include "qlip_device.h"
#include <string.h>
static const unsigned char message[]="QLIP-UDP-NATIVE";
int main(void) {
  chanid_t ch;
  unsigned long spin;
  unsigned char out[sizeof message];
  int rc=0, n=0;
  if(qlip_init("SER1I"))return 10;
  qlip_device_install();
  ch=io_open("UDP_10.0.2.2:5353",1);
  if(ch<0) {rc=11;goto cleanup;}
  for(spin=0;spin<20000ul;spin++) {
    qlip_device_step();qlip_pump(32);
    if(qlip_devslots[0].state==2)break;
  }
  if(spin==20000ul) {rc=12;goto close;}
  if(io_sstrg(ch,10,(void *)message,sizeof message-1)!=(int)sizeof message-1)
    {rc=13;goto close;}
  for(spin=0;spin<20000ul;spin++) {
    qlip_device_step();qlip_pump(32);qlip_device_step();
    if(io_fbyte(ch,0,(char *)&out[n])==0) {
      n++;
      if(n==(int)sizeof message-1)break;
    }
  }
  if(spin==20000ul)rc=14;
  else if(memcmp(out,message,sizeof message-1))rc=15;
close:
  io_close(ch);
  qlip_device_step();
cleanup:
  qlip_device_uninstall();qlip_close();
  return rc;
}
