#!/usr/bin/env python3
# mkdisk.py out.img os.bin app.kvex...
# sector 0-64: OS, sector 65: app names (16 bytes each), then 64-sector slots per app (44 used)
import os, sys
out, osbin, apps = sys.argv[1], sys.argv[2], sys.argv[3:]
assert len(apps) <= 14, "too many apps"
img = bytearray(open(osbin, "rb").read())
assert len(img) == 65 * 512, "OS image has the wrong size"
names = bytearray(512)
body = bytearray()
for i, path in enumerate(apps):
    name = os.path.splitext(os.path.basename(path))[0].encode()
    assert len(name) <= 15, "app name too long"
    data = open(path, "rb").read()
    assert len(data) == 22528 and data[:4] == b"KVEX", path + " is not a kvex"
    names[i * 16 : i * 16 + len(name)] = name
    body += data + bytes(32768 - len(data))
img += names + body
img += bytes(max(0, 1 << 20 - 0) - len(img))
if os.path.exists(out):        # keep the user's saved files
    old = open(out, "rb").read()
    img[1024 * 512 :] = old[1024 * 512 :]
open(out, "wb").write(img)
