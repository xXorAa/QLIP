#include "qlip_device.h"
#include <stddef.h>
#define VERIFY(f,o) typedef char layout_##f[(offsetof(struct qlip_devslot,f)==o)?1:-1]
VERIFY(used,0);VERIFY(protocol,4);VERIFY(name,8);VERIFY(state,88);
VERIFY(tx_len,92);VERIFY(rx_len,94);VERIFY(rx_pos,96);
VERIFY(index,98);VERIFY(tx,100);VERIFY(rx,676);
typedef char layout_size[(sizeof(struct qlip_devslot)==1252)?1:-1];
int main(void) {return 0;}
