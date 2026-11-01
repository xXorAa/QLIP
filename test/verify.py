#!/usr/bin/env python3
"""QLIP R2 repeatable build & genuine JS/Minerva guest execution tests.

The libslirp replacement is intentionally a deterministic test double. A
passing result proves guest TCP/IP/SLIP/QDOS device, NOT host NAT or Internet.

Usage: python3 test/verify.py --qlbox /path/to/R26-source --gcc /path/to/qdos-gcc
"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
ap = argparse.ArgumentParser()
ap.add_argument('--qlbox', type=Path, required=True)
ap.add_argument('--gcc', type=Path, required=True)
a = ap.parse_args()
qlbox = a.qlbox.resolve()
compiler = a.gcc.resolve()
assert (root/'upstream/uip-master/uip/uip.c').exists()
assert (root/'src/qdos_driver.s').exists()
assert (qlbox/'src/slip.c').is_file()
assert compiler.is_file()

def call(argv, *, cwd=None, env=None, timeout=120, expected=0):
    p = subprocess.run(argv, cwd=cwd, env=env, timeout=timeout,
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if p.returncode != expected:
        raise RuntimeError('command %s, expected %s, returned %s\nstdout:\n%s\nstderr:\n%s' %
                           (argv, expected, p.returncode,
                            p.stdout.decode(errors='replace'),
                            p.stderr.decode(errors='replace')))
    return p

with tempfile.TemporaryDirectory(prefix='qlip-r2-') as t:
    d = Path(t)
    # Recompile all three guest programs from the included original uIP 1.0 source.
    call(['make', '-B', '-j2', 'all', 'QDOS_GCC='+str(compiler)], cwd=root)
    call(['make', 'layout', 'QDOS_GCC='+str(compiler)], cwd=root)
    # Copy only R26 build inputs: do not modify/overwrite original R26.
    for p in ('src', 'vendor', 'rom', 'tools'):
        shutil.copytree(qlbox/p, d/p)
    shutil.copy2(qlbox/'Makefile', d/'Makefile')
    obj = d/'slirp_tcp.o'
    call(['cc', '-std=c99', '-Wall', '-Wextra', '-Werror',
          '-I'+str(root/'test/mock'), '-c', str(root/'test/mock/slirp_tcp.c'),
          '-o', str(obj)])
    call(['make', '-j2', 'qlbox-headless',
          'SLIRP_CFLAGS=-I'+str(root/'test/mock'),
          'SLIRP_LIBS='+str(obj)], cwd=d)
    exe = d/'qlbox-headless'
    for prog in ('QLIPTCP','QLIPDEV'):
        for rom in ('js','minerva'):
            cmd = [str(exe), '--no-config', '--rom', rom, '--ram', '640',
                   '--ipdev', 'off', '--slip', 'ser1', '--modem', 'ser2',
                   '--run', str(root/prog), '--frames', '50000']
            call(cmd, cwd=d, timeout=120)
            print('PASS', prog, rom,
                  '(genuine QDOS + genuine uIP 1.0 + RFC1055 + mock TCP peer)')
            bad_env = dict(os.environ, QLIP_MOCK_CORRUPT='1')
            err = 19 if prog == 'QLIPTCP' else 18
            call(cmd, cwd=d, env=bad_env, expected=err, timeout=120)
            print('PASS', prog, rom, 'corrupted TCP datagram rejected (rc=%d)'%err)
    print('ALL PASS: real m68k/uIP/QDOS driver integration with a mock SLIRP peer')
    print('NOT TESTED: real libslirp NAT; independent resident-job access;')
    print('            complete SCK_/UDP_/DNS API; unmodified QLTerm')
