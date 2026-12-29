QDOS_GCC ?= qdos-gcc
CC ?= cc
CFLAGS ?= -Os -Wall
UIP = upstream/uip-master/uip
INCS = -Isrc -I$(UIP)
SQ68LAY ?= ../sQ68Lay
CORE = $(UIP)/uip.c src/qlip_net.c src/qlip_dns.c
all: QLIPTCP QLIPDEV QLIPNET QLIPNET_CP2200 QLIPUDP QLIPCL QLIPSCKPROBE
QLIPTCP: $(CORE) src/qlip_tcp_probe.c src/uip-conf.h src/qlip_net.h
	$(QDOS_GCC) $(CFLAGS) $(INCS) $(CORE) src/qlip_tcp_probe.c -o $@
QLIPNET: $(CORE) src/qlip_socket.c src/qlip_device.c src/qdos_driver.s src/qlip_resident.c src/uip-conf.h src/qlip_net.h src/qlip_device.h
	$(QDOS_GCC) $(CFLAGS) $(INCS) $(CORE) src/qlip_socket.c src/qlip_device.c src/qdos_driver.s src/qlip_resident.c -o $@
QLIPNET_CP2200: $(CORE) $(UIP)/uip_arp.c src/qlip_cp2200.c src/qlip_socket.c src/qlip_device.c src/qdos_driver.s src/qlip_resident.c src/uip-conf.h src/qlip_net.h src/qlip_device.h src/qlip_cp2200.h
	$(QDOS_GCC) $(CFLAGS) -DQLIP_CP2200 $(INCS) $(CORE) $(UIP)/uip_arp.c src/qlip_cp2200.c src/qlip_socket.c src/qlip_device.c src/qdos_driver.s src/qlip_resident.c -o $@
QLIPDEV: $(CORE) src/qlip_socket.c src/qlip_device.c src/qdos_driver.s src/qlip_device_probe.c src/uip-conf.h src/qlip_net.h src/qlip_device.h
	$(QDOS_GCC) $(CFLAGS) $(INCS) $(CORE) src/qlip_socket.c src/qlip_device.c src/qdos_driver.s src/qlip_device_probe.c -o $@
QLIPUDP: $(CORE) src/qlip_socket.c src/qlip_device.c src/qdos_driver.s src/qlip_udp_probe.c src/uip-conf.h src/qlip_net.h src/qlip_device.h
	$(QDOS_GCC) $(CFLAGS) $(INCS) $(CORE) src/qlip_socket.c src/qlip_device.c src/qdos_driver.s src/qlip_udp_probe.c -o $@
QLIPCL: src/qlip_client.c
	$(QDOS_GCC) $(CFLAGS) -Isrc src/qlip_client.c -o $@
QLIPSCKPROBE: test/qlip_sck_probe.c
	$(QDOS_GCC) $(CFLAGS) test/qlip_sck_probe.c -lsocket -o $@
test-cp2200: test/qlip_cp2200_probe.c src/qlip_cp2200.c src/qlip_cp2200.h $(SQ68LAY)/include/cp2200.h $(SQ68LAY)/src/cp2200.c
	@mkdir -p .build
	$(CC) -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -Isrc -I$(SQ68LAY)/include test/qlip_cp2200_probe.c src/qlip_cp2200.c $(SQ68LAY)/src/cp2200.c -o .build/qlip_cp2200_probe
	.build/qlip_cp2200_probe
test-arp: test/qlip_arp_probe.c $(UIP)/uip.c $(UIP)/uip_arp.c src/uip-conf.h
	@mkdir -p .build
	$(CC) -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -DQLIP_CP2200 -DUIP_CONF_BYTE_ORDER=4321 -Isrc -I$(UIP) test/qlip_arp_probe.c $(UIP)/uip.c $(UIP)/uip_arp.c -o .build/qlip_arp_probe
	.build/qlip_arp_probe
test-slirp: test/qlip_slirp_probe.c src/qlip_cp2200.c src/qlip_cp2200.h $(SQ68LAY)/include/q68_net.h $(SQ68LAY)/src/q68_net.c $(SQ68LAY)/src/net_slirp.c $(SQ68LAY)/src/cp2200.c
	@mkdir -p .build
	$(CC) -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -Isrc -I$(SQ68LAY)/include $$(pkg-config --cflags slirp) test/qlip_slirp_probe.c src/qlip_cp2200.c $(SQ68LAY)/src/q68_net.c $(SQ68LAY)/src/net_slirp.c $(SQ68LAY)/src/cp2200.c $$(pkg-config --libs slirp) -o .build/qlip_slirp_probe
	.build/qlip_slirp_probe
layout: test/layout.c src/qlip_device.h
	$(QDOS_GCC) $(CFLAGS) -Isrc -c test/layout.c -o /tmp/qlip-r2-layout.o
clean:
	rm -f QLIPTCP QLIPDEV QLIPNET QLIPNET_CP2200 QLIPUDP QLIPCL QLIPSCKPROBE .build/qlip_cp2200_probe .build/qlip_arp_probe .build/qlip_slirp_probe
.PHONY: all clean test-cp2200 test-arp test-slirp
