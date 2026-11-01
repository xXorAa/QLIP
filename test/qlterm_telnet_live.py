#!/usr/bin/env python3
"""Real libslirp + genuine QDOS QLTerm client test.

Requires a prebuilt QLBox-linked harness and a mount containing QLIPNET
and the original QLTERM executable (both with QDOS executable metadata).
Does not substitute any simulated network stack or fake QLTerm.
"""
import argparse
import os
import pathlib
import socket
import subprocess
import threading

p = argparse.ArgumentParser()
p.add_argument('--harness', type=pathlib.Path, required=True)
p.add_argument('--mount', type=pathlib.Path, required=True)
p.add_argument('--libslirp-dir', type=pathlib.Path, required=True)
p.add_argument('--rom', choices=['js','minerva'], default='js')
p.add_argument('--ram', type=int, default=192)
p.add_argument('--port', type=int, default=2323)
p.add_argument('--screen', type=pathlib.Path, default=pathlib.Path('qlterm-r4.ppm'))
a = p.parse_args()
if not ((a.mount/'QLIPNET').exists() and (a.mount/'QLTERM').exists()):
    p.error('mount must contain the QLIPNET and QLTERM QDOS executables')
received = bytearray()
errors = []
ready = threading.Event()

def server():
    try:
        with socket.socket() as listener:
            listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            listener.bind(('127.0.0.1', a.port))
            listener.listen(1)
            listener.settimeout(25)
            ready.set()
            with listener.accept()[0] as conn:
                conn.settimeout(10)
                conn.sendall(b'Hello from genuine libslirp and QLIP!\r\n')
                while True:
                    try:
                        buf = conn.recv(4096)
                    except socket.timeout:
                        break
                    if not buf:
                        break
                    received.extend(buf)
                    if b'QLTERM LIVE TEST' in received:
                        conn.sendall(b'QLTerm live connection confirmed\r\n')
    except Exception as ex:
        errors.append(repr(ex))
        ready.set()

threading.Thread(target=server, daemon=True).start()
if not ready.wait(3) or errors:
    raise RuntimeError('local TCP listener failed: '+repr(errors))
env = dict(os.environ)
env['LD_LIBRARY_PATH'] = str(a.libslirp_dir.resolve()) + ':' + env.get('LD_LIBRARY_PATH','')
target = '10.0.2.2' if a.port == 23 else '10.0.2.2:'+str(a.port)
proc = subprocess.run([str(a.harness.resolve()),a.rom,str(a.ram),
    str(a.mount.resolve()),target,str(a.screen.resolve())],
    capture_output=True,env=env,timeout=90)
negotiation = bytes.fromhex('fffd00fffb00fffd01fffd03fffb03fffb18fffb1f')
ok = (proc.returncode == 0 and negotiation in received and
      b'QLTERM LIVE TEST\r' in received and not errors)
print('QLTerm ROM=%s RAM=%dKB TCP port=%d' % (a.rom,a.ram,a.port))
print('real libslirp guest negotiation:', 'PASS' if negotiation in received else 'FAIL')
print('real libslirp guest typed data:', 'PASS' if b'QLTERM LIVE TEST\r' in received else 'FAIL')
print('guest byte count:',len(received),'emulator exit:',proc.returncode)
if errors:print('local server errors:',errors)
if proc.stderr:print('emulator stderr:',proc.stderr.decode(errors='replace')[-500:])
print('screenshot:',a.screen)
if not ok:raise SystemExit(1)
