/* QLIP R4 integration harness: run an unchanged QLTerm QDOS executable
 * against the native resident QLIPNET and an actual libslirp backend.
 * This is a QLBox test harness, not QDOS code; build it against QLBox CORE.
 * Invocation: ./qlterm_telnet_live ROM RAM MOUNT IP[:PORT] SCREEN.ppm
 * Server and pass/fail logic live in test/qlterm_telnet_live.py.
 */
#define _POSIX_C_SOURCE 200809L
#include "ql.h"
#include "hostfs.h"
#include "modem.h"
#include "ipdev.h"
#include "slip.h"
#include "terminal.h"
#include <stdio.h>
#include <stdlib.h>
static void frames(int n) {
  while(n--) { modem_poll();slip_poll();ql_frame(); }
}
static void type(const char *p) {
  while(*p) { ql_type((unsigned char)*p);frames(*p=='\n'?75:6);++p; }
}
static void key(unsigned k) {
  ql_key(k,0,1);frames(2);ql_key(k,0,0);frames(25);
}
int main(int argc,char **argv) {
  const char *rom=argc>1?argv[1]:"js";
  int ram=argc>2?atoi(argv[2]):192;
  const char *mount=argc>3?argv[3]:".";
  const char *target=argc>4?argv[4]:"10.0.2.2:2323";
  const char *screen=argc>5?argv[5]:"qlterm-r4.ppm";
  if(!hostfs_init(mount)||!ql_init(rom,ram,0)||
     !slip_init(1)||!modem_init(2,1)) return 2;
  ql.ipdev_enabled=0;ql.boot_mode=0xec;terminal_init();
  frames(550);
  type("EXEC WIN1_QLIPNET\n");frames(200);
  type("EXEC_W WIN1_QLTERM\n");frames(700);
  key(0x3c);ql_type('c');frames(120);type(target);ql_type('\n');
  frames(2400);
  type("QLTERM LIVE TEST\n");frames(500);
  ql_ppm(screen);
  slip_shutdown();modem_shutdown();hostfs_shutdown();
  return 0;
}
