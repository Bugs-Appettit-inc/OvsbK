#!/usr/bin/env python3
"""Captura o framebuffer do ORRA na run GL (virgl) via QMP pmemsave e
verifica o triangulo do egl-test (verde sobre vermelho, 256x256
centralizado num fb 640x480). Gera build/fb-gl.png (se PIL) e
build/fb-gl.ppm sempre.
Uso: python3 tests/fb-gl.py
O fb virtio-gpu-gl: 640x480x32, buf fisico lido do log ([VESA] fb ... buf=).
"""
import json, os, re, socket, subprocess, sys, time

os.chdir(os.path.expanduser("~/workspace/ovsbk-orra"))
LOG = "build/serial-f7-gl.log"
DUMP = "/tmp/fb-gl.bin"
PNG = "build/fb-gl.png"
PPM = "build/fb-gl.ppm"
QMP = "build/qmp.sock"
FB_W, FB_H = 640, 480
FB_SIZE = FB_W * FB_H * 4

def qmp(s, cmd, args=None):
    msg = {"execute": cmd}
    if args: msg["arguments"] = args
    s.sendall((json.dumps(msg) + "\n").encode())
    buf = b""
    while b"\n" not in buf:
        buf += s.recv(65536)
    return json.loads(buf.decode())

for f in (QMP, LOG):
    try: os.unlink(f)
    except FileNotFoundError: pass
subprocess.run(["pkill", "-f", "Xvfb :99"], stderr=subprocess.DEVNULL)
time.sleep(1)
xvfb = subprocess.Popen(["Xvfb", ":99", "-screen", "0", "1280x800x24"],
                        stdout=open("/tmp/xvfb.log", "w"), stderr=subprocess.STDOUT)
time.sleep(2)
env = dict(os.environ, DISPLAY=":99")
qemu = subprocess.Popen(["qemu-system-x86_64", "-cdrom", "build/ovsbos-orra.iso",
    "-serial", "file:" + LOG, "-m", "1024", "-display", "gtk,gl=on",
    "-device", "virtio-gpu-gl-pci", "-qmp", "unix:" + QMP + ",server,nowait"],
    env=env, stdout=open("/tmp/qemu-gl.log", "w"), stderr=subprocess.STDOUT)
time.sleep(18)
s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM); s.settimeout(10)
s.connect(QMP); f = s.makefile("rw", encoding="utf-8"); f.readline()
qmp(s, "qmp_capabilities")
for ch in "egltest\n":
    qc = {"\n": "ret"}.get(ch, ch)
    qmp(s, "send-key", {"keys": [{"type": "qcode", "data": qc}]})
    time.sleep(0.4)
# espera o egl-test OK
ok = False
for _ in range(60):
    time.sleep(0.5)
    try:
        if b"egl-test OK" in open(LOG, "rb").read():
            ok = True; break
    except FileNotFoundError: pass
print("egl-test OK:", ok)
if not ok:
    qemu.terminate(); xvfb.terminate(); sys.exit(1)
log = open(LOG, "rb").read().decode("utf-8", "replace")
m = re.search(r"\[VESA\] fb virtio-gpu \d+x\d+ buf=0x([0-9a-f]+)", log)
fb_phys = int(m.group(1), 16) if m else 0xafb6010
print("fb phys: 0x%x" % fb_phys)
r = qmp(s, "pmemsave", {"val": fb_phys, "size": FB_SIZE, "filename": DUMP})
print("pmemsave:", r)
qmp(s, "quit"); qemu.wait(); xvfb.terminate()
data = open(DUMP, "rb").read()
print("dump bytes:", len(data))
# o fb e u32 0xAARRGGBB (little-endian: B,G,R,A). Triangulo 256x256
# centralizado: ox=(640-256)/2=192, oy=(480-256)/2=112.
ox, oy = (FB_W - 256) // 2, (FB_H - 256) // 2
def px(x, y):
    o = (y * FB_W + x) * 4
    b, g, r, a = data[o], data[o+1], data[o+2], data[o+3]
    return (r, g, b, a)
green = red = other = 0
for y in range(oy, oy + 256):
    for x in range(ox, ox + 256):
        p = px(x, y)
        if p == (0, 255, 0, 255): green += 1
        elif p == (255, 0, 0, 255): red += 1
        else: other += 1
print("centro fb (320,240) =", px(320, 240), " canto tri (192,112) =", px(192, 112))
print("verdes=%d vermelhos=%d outros=%d (esperado 8192/57344/0)" % (green, red, other))
# PPM (P6) p/ inspecao
with open(PPM, "wb") as out:
    out.write(("P6\n%d %d\n255\n" % (FB_W, FB_H)).encode())
    for y in range(FB_H):
        row = bytearray()
        for x in range(FB_W):
            r, g, b, a = px(x, y)
            row += bytes((r, g, b))
        out.write(row)
print("ppm:", PPM)
try:
    from PIL import Image
    img = Image.open(PPM)
    img.save(PNG)
    print("png:", PNG)
except ImportError:
    print("sem PIL; ppm gerado")
