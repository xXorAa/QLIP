#ifndef QLIP_CP2200_H
#define QLIP_CP2200_H
#include <stddef.h>
#include <stdint.h>
typedef struct {
  void *opaque;
  uint8_t (*read)(void *, uint8_t);
  void (*write)(void *, uint8_t, uint8_t);
  uint32_t (*ticks)(void *);
} qlip_cp2200_io_t;
int qlip_cp2200_bind(const qlip_cp2200_io_t *);
int qlip_cp2200_init(uint8_t mac[6]);
int qlip_cp2200_send(const uint8_t *, size_t);
int qlip_cp2200_receive(uint8_t *, size_t, size_t *);
#endif
