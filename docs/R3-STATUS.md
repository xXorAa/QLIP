# QLIP R3: test and implementation handoff (2026-10-31)

## Actual successful QDOS guest tests

- Built uIP 1.0 on GCC 2.95.3/m68k-qdos, no host socket ABI.
- R2 TCP probes continue to pass under JS/Minerva with the QLBox IPDEV off.
- R3 UDP_ numeric port=5353 passes under JS/Minerva with UDP pseudoheader
  checksum verified by the independent host test double.
- Executed QLIPNET via **SuperBASIC EXEC** with `--data-space 16000` and
  launched QLIPCL as an independent QDOS job; TCP, hostname DNS, UDP all
  passed. Test QL RAM was 256 KiB; also passed at 640 KiB.
- DNS requests are real UDP port 53 packets from the QL uIP stack to
  10.0.2.3. The synthetic gateway returns echo.test -> 10.0.2.2; a strict
  bounded DNS question/answer parser extracts one IPv4 A response.
- QLBox `--slip-forward 8080:80` validated against mock libslirp, rejecting
  wrong port ranges and binding the host side only to 127.0.0.1. A real
  host forwarding connection or guest HTTP listener was not tested.
- R26 codec/bridge and the original R2 direct-device tests remain passing.

## Limitations and next work

1. Real libslirp library was not present in this environment, and network
   downloads are unavailable. The API is wired into the QLBox host using
   `pkg-config slirp`; **no NAT, DNS forward to the real Internet, or actual
   host browser connection is claimed**. Link to a patched libslirp on the
   user's machine and exercise real TCP/UDP/DNS/ICMP. Do not include the
   mock object in production builds.
2. uIP supports TCP listening, but native `TCP_` QDOS bind/listen/accept,
   SCK_ control/accept, $50-$7C trap coverage, UDP datagram boundaries,
   and QLTerm/C68 socket compatibility remain unimplemented or incomplete.
3. The QDOS resident driver executes tiny assembly on TRAP #2/#3 and never
   runs the C uIP engine inside supervisor context. Register preservation
   was strengthened in R3 for separate-job operation. The service remains
   owner of the code/data: do NOT force-kill it with channels open, because
   QDOS retains pointers into its job memory. Cross-job bulk-write retries
   before TCP establishment require rework; the passing client uses
   IO.SBYTE/IO.FBYTE and cooperative waits.
4. 128 KiB QL service-only startup succeeded, but two-job tests did not;
   identify whether the second job fails to load or something else consumes
   memory. The service binary is ~23 KiB plus 10.7 KiB BSS/data and its
   QDOS EXEC data-space budget; QL screen, other job and QDOS use memory too.
5. TCP RX queue overflow can currently ACK truncated data; implement correct
   flow control and bounded buffering before large QLTerm transfers. UDP
   socket API is an early connect-form prototype and not datagram-complete.
6. Add the original uIP HTTP server only after resident device and real
   libslirp traffic work, with server run via EXEC not EXEC_W so no window
   is occupied. Host forwarding should allow 127.0.0.1:8080 -> QL:80.
7. Real QL serial hardware (including 8-bit binary, RTS/CTS compatibility)
   is untested; emulator slip bridge is not a physical UART implementation.

## Regressions

Run `test/verify_r3.py` with R27 QLBox source and QDOS GCC R3. It exercises
real m68k guest CPU and native TCP/UDP/DNS code. The synthetic peer validates
outgoing IP and TCP/UDP checksums, not real libslirp behavior.

**No SCK_ or complete socket ABI claim. No unmodified QLTerm claim. No 128 KB
resident+client claim. No genuine Internet connectivity claim.**
