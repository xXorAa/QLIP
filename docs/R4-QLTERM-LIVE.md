# QLIP R4: live QLTerm Telnet compatibility

## Proven

- Tested unchanged QLTerm Version 3.00b1 through QLBox R28A + actual
  libslirp Linux shared library, QLBox IPDEV disabled, SLIP on SER1 and
  Hayes modem on SER2.
- JS ROM: 192 KB and 256 KB RAM completed outbound TCP connect, genuine
  Telnet IAC negotiation (20 bytes), received server banner on QLTerm's
  visible terminal display, and transmitted typed text to a native
  localhost TCP server via real libslirp.
- Entering an IP **without** a port also worked with the server bound
  to port 23: QLTerm itself appends the default `:23`.
- At 128 KB, the resident service can start but QLTerm cannot establish
  the session. QLBox RAM sizes are in 64 KB steps, so 192 KB is the first
  supported configuration above stock 128 KB. This is a measured floor
  for the *pair of binaries*, not a proven theoretical minimum for uIP.
- Original R3 synthetic TCP/UDP/DNS/device/resident tests pass with the
  revised guest code under both JS and Minerva ROMs.

## Root cause and fixes

1. QDOS `IO.SSTRG` and `IO.FSTRG` use a 16-bit `D2` count. QLTerm
   legitimately leaves the high 16 bits unchanged. R3 was using a 32-bit
   `cmp.l d2,d1` and did not reset the output `D1` length counter,
   causing an unbounded read from QLTerm's memory until the 576-byte
   QDOS driver mailbox filled. The R4 assembly normalizes D2 to its
   low word and resets D1. The special IP_SEND/IP_RECV paths still
   treat D2 as a long to match their separate ABI.
2. The mailbox is 576 bytes, while a TCP packet has only 560 bytes of
   data space with the configured 600-byte uIP packet buffer. uIP 1.0
   copies data *before* clamping to negotiated MSS. R4 bounds native
   `qlip_tcp_write()` and splits pending mailbox writes into MSS-sized
   pieces, retaining the remainder for a subsequent ACK.

No changes to the original uIP 1.0 source, QLTerm executable, QLBox R28A,
or R3 baseline.

## Guest build and launch

```
make QDOS_GCC=/path/to/qdos-gcc
mkdir -p /tmp/qlipwin
cp QLIPNET /tmp/qlipwin/
cp /path/to/QLTERM /tmp/qlipwin/
python3 /path/to/qlbox/tools/qlfile.py exec /tmp/qlipwin/QLIPNET --data-space 16000
python3 /path/to/qlbox/tools/qlfile.py exec /tmp/qlipwin/QLTERM --data-space 10240
qlbox --rom js --ram 192 --mount /tmp/qlipwin --ipdev off --slip ser1 --modem ser2
```

In SuperBASIC: `EXEC WIN1_QLIPNET`, then `EXEC_W WIN1_QLTERM`.
In QLTerm, select **Interface -> Telnet**, then **Connect** and enter
`10.0.2.2` to use the host's loopback TCP port 23 via libslirp. For a
nonprivileged local listener, enter `10.0.2.2:2323` instead.

## Reproduction/test harness

`test/qlterm_telnet_live.c` automates those guest keystrokes using the
QLBox core (build it with the same libslirp-enabled QLBox core as R28A).
`test/qlterm_telnet_live.py` runs a real Linux TCP echo/banner listener,
checks QLTerm's 20-byte Telnet negotiation and typed text, and records
an actual PPM screenshot. Bind to port 2323 without elevated privileges;
port 23 may require elevated permissions. This is *not* a substitute for
uIP guest execution, nor does it run against the built-in IPDEV.

## Known limitations

- Minerva QLTerm's *interactive launch* has not yet passed the screen-
  automation harness; it sometimes sends keys to a SuperBASIC prompt
  before the application starts. Core R4 guest networking regressions
  pass under Minerva.
- TCP block reads/writes, close/bind/listen/socket API coverage, and
  arbitrary existing QL applications remain incomplete.
- 128 KB resident+QLTerm use does not pass; memory optimization remains
  a future separate milestone.
- Server test is a localhost Telnet-like endpoint and does not assert
  external Internet Telnet server compatibility.
