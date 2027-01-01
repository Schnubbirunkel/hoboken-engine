#!/usr/bin/env python3
"""Measures how much processor time the finished program needs, without any game files.

load.py PROGRAM [LIMIT]   A stand-in for the game (source: load.asm) waits for input for 5 s, then draws and calculates
as fast as it can for 5 s, then ends. Fails when it takes much longer than that, or needs more than LIMIT % of one processor.
"""
import os, struct, subprocess, sys, tempfile, time
CODE = bytes.fromhex("""
0e1fb800908ec0b81300cd101e07e8850083c05ba3e000b9280051e8830059e2f9b401cd16b80300cd33890ee200e865003b06e0007ce08306e0005bb800a08ec031ff8b2ee600ff06e600
ba6400b9a000bef000ac01e830d0a801740326880547e2f15289e831d2bb0700f7f30106e8008316ea00005a81c7a0004a75d01e07e81e0066ff06ec00e80b003b06e0007cabb8004ccd21
0631c08ec026a16c0407c35589e583ec145657bef0008d7eec1e1607b90a00f3a51f1e078b46f43b06f0007d0683c003a3e400a1e0002b06e200b9370031d2f7f1a3e4005f5e89ec5dc300
000000000000000000000000000000
""".replace("\n", "")) + b"Z" * 176

def exe():
    size = 32 + len(CODE); paras = (len(CODE) + 15) // 16
    return struct.pack("<14H", 0x5A4D, size % 512, (size + 511) // 512, 0, 2, 0x100, 0xFFFF, paras, 0x800, 0, 0, 0, 28, 0).ljust(32, b"\0") + CODE

def cpu(p):
    if os.name != "nt":
        import resource
        u = resource.getrusage(resource.RUSAGE_CHILDREN); return u.ru_utime + u.ru_stime
    import ctypes
    from ctypes import wintypes
    t = [wintypes.FILETIME() for _ in range(4)]; k = ctypes.windll.kernel32
    k.GetProcessTimes(wintypes.HANDLE(int(p._handle)), *[ctypes.byref(x) for x in t])
    return sum((x.dwHighDateTime << 32 | x.dwLowDateTime) / 1e7 for x in t[2:])

with tempfile.TemporaryDirectory() as d:
    with open(os.path.join(d, "SLH.EXE"), "wb") as f: f.write(exe())
    env = dict(os.environ, HOBOKEN_NO_UPDATE="1", HOBOKEN_LOAD_FILE=os.path.join(d, "load.txt")); t = time.time(); p = subprocess.Popen([os.path.abspath(sys.argv[1]), d], env=env)
    try: code = p.wait(60)
    except subprocess.TimeoutExpired: p.kill(); sys.exit("::error::the program did not end")
    wall = time.time() - t; emu = "?"
    if os.path.exists(env["HOBOKEN_LOAD_FILE"]): emu = f'{float(open(env["HOBOKEN_LOAD_FILE"]).read()):.0f}'
    used = cpu(p); pct = used * 100 / wall
    print(f"::notice::{sys.platform}: {wall:.1f} s for 10 s of play, {used:.1f} s of processor time = {pct:.0f} % of one processor, emulation alone {emu} %")
    if code: sys.exit(f"exit code {code}")
    if wall > 16: sys.exit("::error::too slow")
    if len(sys.argv) > 2 and pct > float(sys.argv[2]): sys.exit("::error::too much processor time")
