/* QLIP resident service/job. Run using QDOS EXEC, not EX/W (wait).
 * All uIP state belongs to this live QDOS job. Do NOT force-kill it
 * while TCP_ channels remain open: QDOS retains driver code pointers.
 * Cross-job TCP/UDP/DNS is guest-tested with a synthetic network peer.
 * This is NOT a complete IPDEV ABI or production-ready device lifecycle.
 */
#include <qdos.h>
#include "qlip_net.h"
#include "qlip_device.h"
#ifdef QLIP_DIAG
static void mark(const char *file) {
  chanid_t ch=io_open(file,2);
  if(ch>=0) {io_sbyte(ch,10,'!');io_close(ch);}
}
#else
#define mark(x) ((void)0)
#endif
int main(void) {
  int rc;
  mark("WIN1_STEP0");
#ifdef QLIP_CP2200
  rc=qlip_init("CP2200");
#else
  rc=qlip_init("SER1I");
#endif
  mark("WIN1_STEP1");
  if(rc)return 10;
  rc=qlip_device_install();
  if(rc){qlip_close();return 11;}
  mark("WIN1_STEP2");
  for(;;) {
    qlip_device_step();
    qlip_pump(64);
    qlip_device_step();
    mt_susjb(-1,1,(char *)0);
  }
  return 0;
}
