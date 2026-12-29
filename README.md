# QLIP R4 — native QDOS resident TCP/IP + live QLTerm Telnet

## CP2200 / SMSQ/E target

`QLIPNET_CP2200` builds the resident service for Q68 CP2200 Ethernet instead
of the SER1I SLIP transport. It uses the existing uIP stack with Ethernet
headers and uIP ARP; the current network configuration is static
10.0.2.15/24 with gateway 10.0.2.2, matching sQ68Lay's libslirp network.
Initialize the pinned original uIP 1.0 submodule and build with a QDOS-GCC
toolchain:

```sh
git submodule update --init --recursive
make QDOS_GCC=/path/to/qdos-gcc CFLAGS='-O1 -Wall' \
  QLIPNET_CP2200 QLIPSCKPROBE
```

`make test-cp2200 test-arp test-slirp SQ68LAY=../sQ68Lay`
checks register-level TX/RX against sQ68Lay's production CP2200 model, uIP
ARP behavior, and a real libslirp gateway ARP reply through sQ68Lay's
`q68_net`/CP2200 backend. These are host-side integration tests.

The outbound socket-library path is now also guest-tested under SMSQ/E in
sQ68Lay with real libslirp: case-insensitive `SCK_` control opens,
`IP_GETHOSTBYNAME` (numeric and DNS), anonymous `TCP_` plus `IP_CONNECT`,
`IP_SEND`/short `IP_RECV`, and close. The existing qdos-irc executable
registered with a controlled host IRC endpoint, displayed its welcome and
replied to PING. See `docs/SCK-CP2200.md` for evidence and reproduction.
This is not the complete socket ABI: bind/listen/accept, options, fcntl,
ioctl, detailed IP_ERRNO mapping and other netdb operations remain pending.
Physical Q68 hardware has not been tested.

The `upstream/uip-master` submodule uses https://github.com/adamdunkels/uip.git,
pinned to `a49def743f6e5c7d0c0f2d724f0b8e0c563a4a37`, the original uIP 1.0
sources used for validation. New clones can use `git clone --recurse-submodules`.
The Makefile uses its `uip` directory by default; `UIP` remains overridable.
With QDOS-GCC 16.2.0, `-Os` currently emits a CCR instruction rejected by the
assembler; verification uses `-O1`.

R4 changes only the native QDOS driver and uIP integration relative to
frozen R3. **Live QLTerm Telnet is verified with real libslirp** on the JS
ROM at 192 and 256 KB. See `docs/R4-QLTERM-LIVE.md` for the fixes,
reproduction steps, screenshots and limits. The historical R3 status
below is retained as baseline documentation.

---

# R3 baseline documentation

**R3 builds actual Motorola 68000 QDOS programs** with the supplied QDOS GCC
2.95.3. The TCP/IP state machine is the unmodified original Adam Dunkels uIP
1.0. Only the QDOS driver, SLIP transport, bounded DNS adapter, and tests are
project-specific. No native QDOS networking is redirected into QLBox IPDEV.

## Status: tested versus not yet implemented

- **Guest tested under JS and Minerva:** TCP/UDP over SER1I RFC1055 SLIP;
  `TCP_10.0.2.2:2323`, `UDP_10.0.2.2:5353`, asynchronous numeric and
  hostname (`TCP_echo.test:2323`) opens; genuine resident `QLIPNET` running
  under QDOS `EXEC`; independent `QLIPCL` job sharing the driver; no display
  window held by the service. The independent TCP/UDP/DNS tests pass with
  256 KiB of configured QL RAM.
- **QLBox R27 host:** `--ipdev off --slip ser1 --modem ser2` continues to
  keep the old IPDEV optional, with independent SLIP/modem devices; new
  `--slip-forward 8080:80` loopback-only inbound TCP mapping.
- **Not verified (historical R3 baseline):** actual real libslirp NAT
  (system library unavailable in that test environment), inbound QDOS TCP
  accept/listen, full sQLux/UQLX `SCK_` and IP_* ABI, QLTerm unchanged,
  real serial hardware, HTTP server. See the CP2200 section above for the
  newly validated outbound socket path.
- **128 KiB stock QL:** service can start, but concurrent service + client
  has **not** passed there. The same pair passes at 256/640 KiB.
- **Caveats:** cross-job IO.SBYTE / IO.FBYTE works; bulk IO.SSTRG from a
  second job before connection establishment is not yet reliable. Extended
  UDP datagram modes and full socket option/bind/listen ABI are pending.

## Build (Linux or another supported QDOS-GCC host)

```sh
make QDOS_GCC=/path/to/QDOS-GCC-R3/bin/qdos-gcc
make layout QDOS_GCC=/path/to/QDOS-GCC-R3/bin/qdos-gcc
```

QDOS programs: `QLIPNET` resident service (23 KiB), `QLIPCL` independent
client (12 KiB), and `QLIPTCP`, `QLIPDEV`, `QLIPUDP` transport/device tests.
**The EXEC data-space header matters:** the resident's BSS exceeds 10 KiB,
so a QDOS header claiming only 4 KiB can corrupt itself at launch.

Prepare executable files in a writable WIN1 mounted directory:

```sh
cp QLIPNET QLIPCL /tmp/qlip-win/
python3 /path/to/qlbox/tools/qlfile.py exec /tmp/qlip-win/QLIPNET --data-space 16000
python3 /path/to/qlbox/tools/qlfile.py exec /tmp/qlip-win/QLIPCL  --data-space 4096
```

Start QLBox built against libslirp, mounting the same directory:

```sh
qlbox --rom js --mount /tmp/qlip-win --ram 256 \
  --ipdev off --slip ser1 --modem ser2
```

In SuperBASIC (separate asynchronous jobs, not EXEC_W):

```basic
EXEC WIN1_QLIPNET
EXEC WIN1_QLIPCL
```

`QLIPCL` creates `TCPOUT`, `DNSOUT` and `UDPOUT` test files in WIN1_.
The synthetic peer used by the test scripts implements the named
`echo.test` endpoint. **Real libslirp will not resolve `echo.test` to an
actual echo server**: use real DNS names and services for live networking.

## Repeatable verification

```sh
python3 test/verify_r3.py \
  --qlbox /path/to/QLBOX-R27-source \
  --gcc /path/to/QDOS-GCC-R3/bin/qdos-gcc
```

This builds QDOS binaries, QLBox using a **synthetic** independently checking
TCP/UDP/DNS peer, and runs real QDOS guest programs under both ROMs. The
verification clearly distinguishes a mock from a live network. See
`docs/R3-STATUS.md` and QLBox `docs/R27-SLIP-FORWARD.md`.

Upstream original sources, license and copyrights remain under
`upstream/uip-master`. R2 and QLBox R26 are immutable predecessor archives.
