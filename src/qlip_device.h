#ifndef QLIP_DEVICE_H
#define QLIP_DEVICE_H
#include <qdos.h>
#define QLIP_DEV_SLOTS 4
#define QLIP_DEV_BYTES 576
/* All offsets consumed by src/qdos_driver.s, checked in test/layout.c. */
struct qlip_devslot {
  volatile unsigned long used; /* 0 free, 1 reserved by QDOS */
  volatile unsigned long protocol; /* 1=TCP, 2=UDP, 3=SCK */
  char name[80]; /* QDOS device name, NUL-terminated by driver */
  /* 0 connect queued, 1 connecting, 2 live, 3 closed, 4 error,
   * 5 DNS pending, 6 anonymous, 7 DNS queued, 8 DNS ready, 9 DNS failed. */
  volatile unsigned long state;
  volatile unsigned short tx_len;
  volatile unsigned short rx_len;
  volatile unsigned short rx_pos;
  volatile short index;
  unsigned char tx[QLIP_DEV_BYTES];
  unsigned char rx[QLIP_DEV_BYTES];
};
extern struct qlip_devslot qlip_devslots[QLIP_DEV_SLOTS];
extern long qlip_driver_open(void), qlip_driver_io(void), qlip_driver_close(void);
int qlip_device_install(void);
void qlip_device_uninstall(void);
void qlip_device_step(void);
/* Supervisor-safe control helpers: no network processing, traps or waits. */
long qlip_driver_connect(struct qlip_devslot *,const unsigned char *,
                         unsigned long,long);
long qlip_driver_gethostbyname(struct qlip_devslot *,const char *,void *);
#endif
