#!/usr/bin/env python3
"""Run KOVA OS in QEMU. Typing "outta here" in the KOVA Terminal makes the OS send
byte 6 over serial; we then save a screenshot and close QEMU, which frees the mouse."""
import os, socket, subprocess, sys, tempfile, time

img = sys.argv[1] if len(sys.argv) > 1 else "build/os.img"
shots = "screenshots"
sock = os.path.join(tempfile.mkdtemp(), "mon")
qemu = subprocess.Popen(
    ["qemu-system-x86_64", "-accel", "kvm", "-accel", "tcg",
     "-display", "sdl",     # locks the mouse properly on Wayland; Ctrl+Alt+G frees it
     "-drive", "format=raw,file=" + img,
     "-serial", "stdio", "-monitor", "unix:%s,server,nowait" % sock],
    stdin=subprocess.DEVNULL, stdout=subprocess.PIPE)


def screenshot():
    os.makedirs(shots, exist_ok=True)
    path = os.path.abspath(os.path.join(shots, time.strftime("kova-%Y%m%d-%H%M%S.png")))
    with socket.socket(socket.AF_UNIX) as s:
        s.connect(sock)
        s.settimeout(10)
        reply = b""
        s.sendall(("screendump %s -f png\n" % path).encode())
        while reply.count(b"(qemu) ") < 2:  # greeting, then "command finished"
            reply += s.recv(4096)
    print("screenshot:", path, flush=True)


while True:
    data = os.read(qemu.stdout.fileno(), 64)
    if not data:
        break
    if 6 in data:
        time.sleep(0.5)  # let the screen redraw
        screenshot()
        qemu.terminate()  # closing QEMU is the sure way to get the mouse back
        sys.exit(0)

sys.exit(qemu.wait())
