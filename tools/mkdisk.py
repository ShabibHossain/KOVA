#!/usr/bin/env python3
# mkdisk.py out.img os.bin app.kvex...
# sector 0-64: OS, sector 65: app names (16 bytes each), then 128-sector slots per app (120 used)
import os, sys
out, osbin, apps = sys.argv[1], sys.argv[2], sys.argv[3:]
blobs = [a for a in apps if a.endswith(".blob")]    # Doom, kept at sector 2048
apps = [a for a in apps if a not in blobs]
assert len(apps) <= 7, "too many apps"
img = bytearray(open(osbin, "rb").read())
assert len(img) == 65 * 512, "OS image has the wrong size"
names = bytearray(512)
body = bytearray()
for i, path in enumerate(apps):
    name = os.path.splitext(os.path.basename(path))[0].encode()
    assert len(name) <= 15, "app name too long"
    data = open(path, "rb").read()
    assert len(data) == 61440 and data[:4] == b"KVEX", path + " is not a kvex"
    names[i * 16 : i * 16 + len(name)] = name
    body += data + bytes(65536 - len(data))
img += names + body
img += bytes(max(0, 1 << 20 - 0) - len(img))
if os.path.exists(out):        # keep the user's saved files
    old = open(out, "rb").read()
    img[1024 * 512 :] = old[1024 * 512 : 1 << 20]
# file system: 16-byte names in sector 1056, file k is the 4 sectors from 1024 + 4k
DIR = 1056 * 512
if not any(img[DIR : DIR + 128]):
    if os.path.exists(out):    # one-time move of a disk made before there was a directory
        found = ["notes.txt", "todo.txt", "main.kva", "game.kva"]
        data = None
    else:                      # a new disk starts with whatever is in files/
        found = sorted(os.listdir("files"))[:8]
        data = [open("files/" + f, "rb").read()[:2047] for f in found]
    for k, f in enumerate(found):
        img[DIR + 16 * k : DIR + 16 * k + len(f[:14])] = f[:14].encode()
        if data:
            at = (1024 + 4 * k) * 512
            img[at : at + len(data[k])] = data[k]
for b in blobs:
    img += open(b, "rb").read()     # starts at 1 MB = sector 2048
open(out, "wb").write(img)
