# Outbound SCK_/socket-library support over Q68 CP2200

## Implemented scope

The driver implements the outbound path used by the supplied qdos-socket
library and qdos-irc, retaining the guest uIP TCP/IP stack:

- Case-insensitive `SCK_`, `TCP_`, `UDP_` device recognition.
- `SCK_` mode 0 control channels and anonymous `TCP_` mode 0 channels.
- `IP_CONNECT` (`$59`): a 16-byte QDOS `sockaddr_in` at A2, length in D1.
  This library uses a 16-bit AF_INET family, port at offset 2 and address
  at offset 4. The request is queued; data I/O waits for establishment.
- `IP_GETHOSTBYNAME` (`$5e`): numeric IPv4 results and guest DNS A lookups.
  The returned hostent, address list, alias list and strings reside in the
  caller's buffer. DNS work runs in the resident job, not in trap context.
- Existing `IP_SEND`/`IP_RECV` (`$51`/`$53`) with zero flags; socket recv
  returns successful short reads rather than waiting to fill the buffer.
  A socket send that fills the bounded TX mailbox returns its partial count.
- Close and subsequent slot reuse. Existing addressed TCP_/UDP_ opens remain.

This is **not full socket compatibility**. Bind/listen/accept, socket options,
shutdown, fcntl/ioctl, detailed IP_ERRNO, reverse lookups and the other netdb
operations remain unsupported. Nonzero send/recv flags are rejected. Generic
SCK_ accept opens are rejected rather than pretending to work. No physical
Q68 validation or complete TCP conformance claim is made.

## ABI fixes required for real clients

QDOS socket() opens lowercase `tcp_` in mode 0, not `SCK_`. gethostbyname()
opens lowercase `sck_` separately. Merely enabling uppercase SCK_ misses both
parts of this caller contract.

SMSQ/E accesses the channel through A0 after invoking an I/O handler,
including when an ERR.NC request is scheduled for retry. The C control
helpers must preserve A0 and preserve A1/A2 and input parameters across
retries. Clobbering A0 corrupted channel bookkeeping; the initial socket
library probe stalled before reporting its numeric host result. Preserving
these registers allowed the peer to receive its payload.

IP_RECV must not share the QDOS fill-buffer completion policy. The next
regression received an echo at the host but blocked waiting for a 64-byte
recv to fill with a shorter reply. Successful short-read completion fixed
that failure and allowed the unmodified IRC client to process PING.

## Verification

All below used the production sQ68Lay sources and actual libslirp 4.9.9.
No host socket redirection was added to QLIP. Emulator source/config and
original guest media were not changed; each boot used a disposable SD copy.

- Sanitizer-backed host tests passed: CP2200 register TX/RX, uIP ARP and
  sQ68Lay CP2200/libslirp gateway ARP.
- All QDOS targets built using QDOS-GCC 16.2.0, `-O1 -Wall -Werror`.
  The devslot offset/stride layout assertions also compiled.
- Booted SMSQ/E from the SD image's Q68_SMSQ.WIN. Do not substitute a generic
  QPC SMSQE.bin with `--smsqe`; that is not the Q68 firmware used here.
- `QLIPSCKPROBE`, linked to the installed qdos-socket library, passed mixed-case
  control open/close, numeric gethostbyname, socket, connect, send and a recv
  buffer deliberately larger than the reply. Host received
  `QLIP-SCK-ROUNDTRIP`; guest wrote `PASS SCK socket-library roundtrip`.
- A separate library probe resolved `example.com` through the guest UDP/DNS
  path, then connected to the controlled host echo peer. Guest wrote
  `DNS OK`, `HOST OK`, `CONNECT OK`, `SEND OK`, `PASS ABI`.
- Existing `../qdos-irc/qirc` (not patched/rebuilt for this test) sent:

      NICK qtest
      USER qtest 8 * :qtest
      MODE qtest +i
      PONG :sck-acceptance

  The host supplied `001 ... :SCK_CLIENT_WELCOME` and `PING :sck-acceptance`.
  The guest displayed the welcome, and its closed logfile contained
  `001 - qtest SCK_CLIENT_WELCOME`. This proves bidirectional application
  traffic, not merely a TCP accept. The test endpoint was local, not a
  public IRC network. qirc was quit normally before extracting its logfile;
  an open QDOS file can still have a zero length in its directory entry.
- Each successful emulator run ended through MCP QUIT with exit 0.

Resident SHA256 for these passing boots:
`7507180ce54e2154842b8c5b96c4d93bc4f2f70296f79c611b666b0e0e2dda68`.
Original sQ68Lay/network.img retained SHA256
`eaa585e96f9f9475e1e4217588b4665d6b5c56c78e27f829a16d4b69120db0f9`.

Local evidence/harness directory:
`/home/graeme/.hermes/cache/scratch/qlip-qirc.SBjcTK/`.
The `qirc-green`, `sck-library-green`, and `abi-dns` subdirectories contain
results.json, guest.txt, screen.png, emulator.log and copied guest media.
`qirc-red`, `abi-register-fix`, and earlier subdirectories preserve failing
controls. `run_qirc.py` is a local fixture-specific harness, not a portable
project test runner. Its `--name` must identify a new run directory.

## Build and use

Original Adam Dunkels uIP 1.0 is included as the `upstream/uip-master`
submodule from https://github.com/adamdunkels/uip.git, pinned to commit
`a49def743f6e5c7d0c0f2d724f0b8e0c563a4a37`, the revision used for verification.
It is not replaced with a host stack or modified to implement socket calls.
Initialize it after cloning (or clone with `--recurse-submodules`); the
Makefile uses `upstream/uip-master/uip` without a `UIP` override:

    git submodule update --init --recursive
    make QDOS_GCC=/path/to/qdos-gcc \
      CFLAGS='-O1 -Wall' QLIPNET_CP2200 QLIPSCKPROBE
    make SQ68LAY=../sQ68Lay \
      test-cp2200 test-arp test-slirp

GCC 16.2.0's `-Os` currently emits `%ccr` syntax rejected by this QDOS
assembler. `-O1` builds the targets without that compiler/assembler issue.

Copy executables with their QDOS type/data-space metadata (qxltool `wr`
recognizes the compiler's XTcc trailer). Run the resident asynchronously:

    EXEC WIN1_QLIPNET_CP2200
    EXEC WIN1_QLIPSCKPROBE;'host-ip echo-port'

Use a controlled non-loopback host IP. sQ68Lay disables libslirp host-loopback
access, so 10.0.2.2 is not a substitute for this host listener setup.
The resident currently uses static 10.0.2.15/24, router 10.0.2.2,
DNS server 10.0.2.3. Do not load QoENet or another TCP_/UDP_ driver alongside
it, and do not kill the resident while its channels remain open.

Reference contracts: ../sQLux/docs/socket.md and
../toolchain/qdos-socket/{socket,connect,gethostbyname,send,recv,select}.c.
