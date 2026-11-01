/* Actual uIP TCP (not hand-coded TCP): QDOS -> SLIP -> mock IPv4 TCP peer */
#include "qlip_net.h"
#include <string.h>
static const unsigned char msg[]="QLIP-UIP-TCP-68000";
int main(void) {
  unsigned long tries;
  unsigned char reply[64];
  int s,rc,n;
  rc=qlip_init("SER1I");if(rc) return 10;
  s=qlip_tcp_connect(10,0,2,2,2323);
  if(s<0) {qlip_close();return 11;}
  for(tries=0;tries<30000ul;tries++) {
    if(qlip_pump(32)) {qlip_close();return 12;}
    if(qlip_tcp_state(s)==2) break;
    if(qlip_tcp_state(s)==4) {qlip_close();return 13;}
  }
  if(tries==30000ul) {qlip_close();return 14;}
  if(qlip_tcp_write(s,msg,sizeof msg-1)!=(int)sizeof msg-1) {qlip_close();return 15;}
  for(tries=0;tries<30000ul;tries++) {
    if(qlip_pump(32)) {qlip_close();return 16;}
    n=qlip_tcp_read(s,reply,sizeof reply);
    if(n>0) {qlip_close();return n==(int)sizeof msg-1 && !memcmp(reply,msg,n)?0:17;}
    if(qlip_tcp_state(s)==4) {qlip_close();return 18;}
  }
  qlip_close();return 19;
}
