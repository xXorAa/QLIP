# QLIP R2 verification and handoff (2026-10-31)

## Confirmed with actual JS and Minerva QDOS guests

1. Original uIP 1.0 `uip.c` compiled to 68000 QDOS by user's GCC 2.95.3.
2. SER1I reads and writes RFC1055 SLIP frames through QLBox R26, with QLBox IPDEV explicitly off and independent modem on SER2.
3. Real uIP TCP SYN/SYN-ACK/ACK and echoed payload under both ROMs, verified using a deterministic host-side synthetic peer. Deliberately corrupted TCP response packets are rejected.
4. Real QDOS IOSS `TCP_` driver installed by `MT.LIOD`; `QLIPDEV` opens `TCP_10.0.2.2:2323`, transfers bytes using IO.SSTRG/IO.FBYTE and IP_SEND/IP_RECV, closes, reopens, and removes driver after success.
5. Separate QDOS `QLIPNET` service compiled and loops, but reliable independent-job access has **not** been established.

## Not yet verified / not implemented

- **Real libslirp** (mock only) and external Internet.
- **Resident service used from a second QDOS job**; synchronization and driver lifecycle need hardening.
- All of the sQLux/UQLX IPDEV ABI. Numeric `TCP_` connect open mode is only a small subset; `UDP_` and `SCK_` are detected but return unimplemented, rather than pretending to work.
- DNS, hostname opens, UDP, bind/listen/accept and most IP_* calls, client applications including unmodified QLTerm.
- Real QL UART/modem link, multi-client fairness and crash-safe driver unloading.

## Next engineering milestone

Make `QLIPNET` safe across two genuine QDOS jobs, using an independent client executable and real scheduling/timeout tests. Document and implement complete documented socket trap register semantics and channel lifecycle before using QLTerm as the main compatibility oracle. Next add DNS and UDP. Then link to actual host libslirp and test NAT with `--ipdev off --slip ser1 --modem ser2`.

Preserve the original R1 proof and QLBox R26 source; R2 is a separate code tree.
