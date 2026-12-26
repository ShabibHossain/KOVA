#!/usr/bin/env python3
"""Compiler tests: boot examples in QEMU and compare the screen; check bad code is rejected.
Run with --update only after checking the new output by eye."""
import os, subprocess, sys, tempfile, time
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(root)
tmp = tempfile.mkdtemp()
failed = 0

def check(ok, label):
    global failed
    failed += not ok
    print(("ok   " if ok else "FAIL ") + label)

def compile_(src):
    return subprocess.run(["build/kovac"], input=src, capture_output=True, timeout=20)

def boot(name):
    asm, img, scr = (os.path.join(tmp, name + e) for e in (".asm", ".bin", ".scr"))
    r = compile_(open(f"examples/{name}.kva", "rb").read())
    if r.returncode:
        return "compile error: " + r.stderr.decode()
    open(asm, "wb").write(r.stdout)
    subprocess.run(["nasm", "-f", "bin", asm, "-o", img], check=True)
    q = subprocess.Popen(["qemu-system-x86_64", "-display", "none", "-monitor", "stdio",
                          "-drive", "format=raw,file=" + img],
                         stdin=subprocess.PIPE, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, text=True)
    time.sleep(4)
    q.communicate(f'pmemsave 0xb8000 4000 "{scr}"\nquit\n', timeout=20)
    d = open(scr, "rb").read()[::2]
    rows = [d[i*80:(i+1)*80].decode("cp437").rstrip() for i in range(25)]
    return "\n".join(x for x in rows if x and not x.startswith(("SeaBIOS", "iPXE", "Booting"))) + "\n"

for name in ["hello", "math", "if", "args", "burn", "loops", "fixes"]:
    out, path = boot(name), f"tests/{name}.out"
    if "--update" in sys.argv:
        open(path, "w").write(out)
        print(f"--- {name}\n{out}")
    else:
        check(os.path.exists(path) and open(path).read() == out, "boot " + name)

bad = ["shwo<!oops!>", "show<!unclosed", "show<nope>", "x-y-?1?", "x-?1?-", "x-?65536?",
       "x-!a!\nx-?1?", "x-?1?\nx-!a!", "else", "end", "if<?1?.?1?>", "grant<nothing>", "forge<f a>\nseal\ngrant<f>", "forge<f>\nseal\ngrant<f ?1?>",
       "forge<f>\nseal\nforge<f>\nseal", "x-!" + "a"*64 + "!"]
for src in bad:
    check(compile_((src + "\n").encode()).returncode != 0, "rejects " + repr(src[:30]))

# variable table: 256 fit, 257 must be rejected
many = lambda n: "".join(f"v{i}-?1?\n" for i in range(n)).encode()
check(compile_(many(256)).returncode == 0, "256 variables compile")
check(compile_(many(257)).returncode != 0, "257 variables rejected")

print(f"{failed} failed")
sys.exit(1 if failed else 0)
