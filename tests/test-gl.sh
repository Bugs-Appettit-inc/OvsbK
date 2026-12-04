#!/bin/bash
# test-gl.sh — roda o ORRA no QEMU com virtio-gpu-gl-pci (virgl) sob Xvfb.
# Uso: test-gl.sh $'comando\n'  — as teclas sao digitadas no shell do guest.
# Logs: build/serial-f7-gl.log (serial do guest), /tmp/qemu-gl.log (stderr do QEMU).
set -u
cd ~/workspace/ovsbk-orra || exit 1
KEYS="${1:-}"
rm -f build/qmp.sock build/serial-f7-gl.log
pkill -f "Xvfb :99" 2>/dev/null; sleep 1
Xvfb :99 -screen 0 1280x800x24 >/tmp/xvfb.log 2>&1 &
XVFB=$!
sleep 2
DISPLAY=:99 qemu-system-x86_64 -cdrom build/ovsbos-orra.iso \
    -serial file:build/serial-f7-gl.log -m 1024 \
    -display gtk,gl=on -device virtio-gpu-gl-pci \
    -qmp unix:build/qmp.sock,server,nowait 2>/tmp/qemu-gl.log &
QEMU=$!
sleep 18
python3 - "$KEYS" <<'PYEOF'
import json, socket, sys, time
keys = sys.argv[1]
s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
s.settimeout(10)
s.connect("build/qmp.sock")
f = s.makefile("rw", encoding="utf-8")
f.readline()  # greeting
def exe(cmd, args=None):
    msg = {"execute": cmd}
    if args: msg["arguments"] = args
    f.write(json.dumps(msg) + "\n"); f.flush()
    while True:
        d = json.loads(f.readline())
        if "return" in d or "error" in d: return d
exe("qmp_capabilities")
for ch in keys:
    qcode = {"\n": "ret", " ": "spc", "/": "slash", "-": "minus",
             ".": "dot", "_": "underscore", "=": "equal", "+": "plus",
             ",": "comma", ";": "semicolon"}.get(ch, ch)
    print("send-key", qcode, exe("send-key", {"keys": [{"type": "qcode", "data": qcode}]}))
    time.sleep(0.4)
PYEOF
sleep 15
kill $QEMU 2>/dev/null; wait $QEMU 2>/dev/null
kill $XVFB 2>/dev/null
echo "=== qemu stderr ==="
tail -5 /tmp/qemu-gl.log
