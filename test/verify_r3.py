#!/usr/bin/env python3
"""Independent build and actual JS/Minerva QDOS guest execution of QLIP R3.

This test deliberately links a strict synthetic TCP/UDP/DNS peer, not libslirp.
It proves guest-native uIP/SLIP, resident cross-job I/O, DNS, UDP, TCP and
QLBox host port-forward routing, but NOT live NAT or Internet connectivity.
"""
import argparse
import pathlib
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser()
p.add_argument('--qlbox', type=pathlib.Path, required=True)
p.add_argument('--gcc', type=pathlib.Path, required=True)
a = p.parse_args()
qlbox = a.qlbox.resolve()
compiler = a.gcc.resolve()
assert (ROOT/'upstream/uip-master/uip/uip.c').is_file()
assert (qlbox/'src/slip.c').is_file()
assert compiler.is_file()

def run(args, *, cwd=None, expected=0, timeout=90, env=None):
    proc=subprocess.run(args,cwd=cwd, env=env,capture_output=True,timeout=timeout)
    if proc.returncode!=expected:
        raise AssertionError('expected %d but got %d: %s\nSTDOUT:\n%s\nSTDERR:\n%s' %
                (expected,proc.returncode,args,
                 proc.stdout.decode(errors='replace')[-2000:],
                 proc.stderr.decode(errors='replace')[-4000:]))
    return proc

run(['make','-B','-j4','all','QDOS_GCC='+str(compiler)],cwd=ROOT)
run(['make','layout','QDOS_GCC='+str(compiler)],cwd=ROOT)
with tempfile.TemporaryDirectory(prefix='qlip-r3-') as tmp:
    path=pathlib.Path(tmp)
    build=path/'emulator'
    build.mkdir()
    for sub in ('src','vendor','rom','tools','tests'):
        shutil.copytree(qlbox/sub,build/sub)
    shutil.copy2(qlbox/'Makefile',build/'Makefile')
    mock=path/'slirp-peer.o'
    run(['cc','-std=c99','-O0','-Wall','-Wextra','-Werror',
         '-I'+str(ROOT/'test/mock'),'-c',str(ROOT/'test/mock/slirp_tcp_udp.c'),
         '-o',str(mock)])
    run(['make','-j4','qlbox-headless','CFLAGS=-O0',
         'SLIRP_CFLAGS=-I'+str(ROOT/'test/mock'),
         'SLIRP_LIBS='+str(mock)],cwd=build,timeout=150)
    exe=build/'qlbox-headless'
    for rom in ('js','minerva'):
        for prog in ('QLIPTCP','QLIPDEV','QLIPUDP'):
            run([str(exe),'--headless','--no-config','--rom',rom,
                 '--ram','640','--ipdev','off','--slip','ser1','--modem','ser2',
                 '--run',str(ROOT/prog),'--frames','50000'],cwd=build)
            print('PASS',rom,prog,'native uIP + QDOS + SLIP',flush=True)
        mount=path/('mount-'+rom)
        mount.mkdir()
        for prog in ('QLIPNET','QLIPCL'):
            f=mount/prog
            shutil.copy2(ROOT/prog,f)
            # QDOS EXEC metadata must cover bss + stack or the job faults!
            run([sys.executable,str(build/'tools/qlfile.py'),'exec',str(f),
                 '--data-space',str(16000 if prog=='QLIPNET' else 4096)])
        script=mount/'launch.bas'
        script.write_text('EXEC WIN1_QLIPNET\nPAUSE 20\n'
                          'EXEC WIN1_QLIPCL\nPAUSE 100\n')
        run([str(exe),'--headless','--no-config','--rom',rom,'--ram','256',
             '--mount',str(mount),'--ipdev','off','--slip','ser1',
             '--modem','ser2','--frames','2100','--type-at','10',
             '--type',str(script)],cwd=build,timeout=70)
        for fname in ('TCPOUT','DNSOUT','UDPOUT'):
            f=mount/fname
            if not f.exists() or f.read_bytes()!=b'PASS:0\n':
                raise AssertionError('%s: %s did not pass' % (rom,fname))
        print('PASS',rom,'independent EXEC jobs: TCP, hostname DNS, UDP',flush=True)
    p=run([str(exe),'--headless','--no-config','--ipdev','off',
           '--slip','ser1','--modem','ser2','--mount',str(mount),
           '--slip-forward','8080:80',
           '--frames','10'],cwd=build)
    assert b'forwarding 127.0.0.1:8080' in p.stderr
    print('PASS mock libslirp loopback-only host forwarding config',flush=True)
    for bad in ('0:80','8080:0','8080:70000','8080:abc','8080:80junk'):
        run([str(exe),'--headless','--no-config','--slip-forward',bad,
             '--frames','10'],cwd=build,expected=2)
    print('PASS malformed host-forward arguments rejected',flush=True)
print('ALL R3 INTEGRATION GATES PASS (synthetic peer; real libslirp not tested)')
