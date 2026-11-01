# QLIP R4 — native QDOS resident TCP/IP + live QLTerm Telnet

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
- **Not verified:** actual real libslirp NAT (system library unavailable in
  test environment), inbound QDOS TCP accept/listen, full sQLux/UQLX `SCK_`
  and IP_* ABI, QLTerm unchanged, real serial hardware, HTTP server.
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
