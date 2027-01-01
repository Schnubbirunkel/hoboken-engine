#!/usr/bin/env python3
"""seal.py HOBOSTR.DAT in out: seals a language pack for the owner of the game, or opens it again.

The key stream comes from the SHA-256 of HOBOSTR.DAT, so the same call works in both directions.
"""
import hashlib, sys
game, src, dst = sys.argv[1:4]
key = hashlib.sha256(open(game, "rb").read()).hexdigest()
d = open(src, "rb").read()
o = bytearray()
for i in range(0, len(d), 32):
    k = hashlib.sha256(f"hoboken-lang:{key}:{i // 32}".encode()).digest()
    o += bytes(a ^ b for a, b in zip(d[i:i + 32], k))
open(dst, "wb").write(o)
