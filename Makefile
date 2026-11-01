QDOS_GCC ?= qdos-gcc
CC ?= cc
CFLAGS ?= -Os -Wall
UIP = upstream/uip-master/uip
INCS = -Isrc -I$(UIP)
CORE = $(UIP)/uip.c src/qlip_net.c src/qlip_dns.c
all: QLIPTCP QLIPDEV QLIPNET QLIPUDP QLIPCL
QLIPTCP: $(CORE) src/qlip_tcp_probe.c src/uip-conf.h src/qlip_net.h
	$(QDOS_GCC) $(CFLAGS) $(INCS) $(CORE) src/qlip_tcp_probe.c -o $@
QLIPNET: $(CORE) src/qlip_device.c src/qdos_driver.s src/qlip_resident.c src/uip-conf.h src/qlip_net.h src/qlip_device.h
	$(QDOS_GCC) $(CFLAGS) $(INCS) $(CORE) src/qlip_device.c src/qdos_driver.s src/qlip_resident.c -o $@
QLIPDEV: $(CORE) src/qlip_device.c src/qdos_driver.s src/qlip_device_probe.c src/uip-conf.h src/qlip_net.h src/qlip_device.h
	$(QDOS_GCC) $(CFLAGS) $(INCS) $(CORE) src/qlip_device.c src/qdos_driver.s src/qlip_device_probe.c -o $@
QLIPUDP: $(CORE) src/qlip_device.c src/qdos_driver.s src/qlip_udp_probe.c src/uip-conf.h src/qlip_net.h src/qlip_device.h
	$(QDOS_GCC) $(CFLAGS) $(INCS) $(CORE) src/qlip_device.c src/qdos_driver.s src/qlip_udp_probe.c -o $@
QLIPCL: src/qlip_client.c
	$(QDOS_GCC) $(CFLAGS) -Isrc src/qlip_client.c -o $@
layout: test/layout.c src/qlip_device.h
	$(QDOS_GCC) $(CFLAGS) -Isrc -c test/layout.c -o /tmp/qlip-r2-layout.o
clean:
	rm -f QLIPTCP QLIPDEV QLIPNET QLIPUDP QLIPCL
.PHONY: all clean
