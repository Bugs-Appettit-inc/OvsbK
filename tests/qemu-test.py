#!/usr/bin/env python3
"""Teste do OvsbOS ORRA no QEMU via QMP (send-key, mouse-move, screendump).
Uso: qemu-test.py [--virtio] [--seconds N] [--keys "abc"] [--mouse dx,dy]
                  [--screendump file] [--serial file]
Retorna 0 e imprime o log serial (filtrado) no stdout.
"""
import argparse, json, os, socket, subprocess, sys, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = os.path.join(ROOT, "build")

class QMP:
    def __init__(self, path):
        self.s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.s.settimeout(10)
        self.s.connect(path)
        self.f = self.s.makefile("rw", encoding="utf-8")
        self.f.readline()  # greeting
        self.execute("qmp_capabilities")
    def execute(self, cmd, args=None):
        msg = {"execute": cmd}
        if args: msg["arguments"] = args
        self.f.write(json.dumps(msg) + "\n"); self.f.flush()
        while True:
            line = self.f.readline()
            if not line: return {}
            d = json.loads(line)
            if "return" in d or "error" in d: return d
    def close(self):
        try: self.s.close()
        except Exception: pass

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--virtio", action="store_true")
    ap.add_argument("--seconds", type=int, default=20)
    ap.add_argument("--keys", default="")
    ap.add_argument("--mouse", default="")
    ap.add_argument("--screendump", default="")
    ap.add_argument("--serial", default="serial-fase4.log")
    ap.add_argument("--display", default="none", help="none ou vnc=:1 (vnc aceita mouse_move)")
    a = ap.parse_args()
    serial = os.path.join(BUILD, a.serial)
    qmp_sock = os.path.join(BUILD, "qmp.sock")
    for f in (serial, qmp_sock):
        try: os.unlink(f)
        except FileNotFoundError: pass
    cmd = ["qemu-system-x86_64", "-cdrom", os.path.join(BUILD, "ovsbos-orra.iso"),
           "-serial", f"file:{serial}", "-m", "1024", "-display", a.display,
           "-qmp", f"unix:{qmp_sock},server,nowait"]
    if a.virtio:
        # -vga virtio: o virtio-gpu vira o display primario (screendump
        # captura ele; com -device ele seria secundario e o screendump
        # sairia 720x400 da VGA em modo texto).
        cmd += ["-vga", "virtio"]
    p = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        time.sleep(8)
        q = QMP(qmp_sock)
        for ch in a.keys:
            # QMP qcodes: espaco e "spc" (nao "space"), "/" e "slash".
            qcode = {"\n": "ret", " ": "spc", "/": "slash", "-": "minus",
                     ".": "dot", "_": "underscore", "=": "equal", "+": "plus",
                     ",": "comma", ";": "semicolon", "[": "bracket_left",
                     "]": "bracket_right", "'": "apostrophe", "`": "grave_accent",
                     "\\": "backslash", "*": "asterisk"}.get(ch, ch)
            print("send-key", qcode, q.execute("send-key", {"keys": [{"type": "qcode", "data": qcode}]}))
            time.sleep(0.4)
        if a.mouse:
            dx, dy = (int(v) for v in a.mouse.split(","))
            # HMP sendmouse: <botao> <dx> <dy>; via QMP human-monitor-command.
            # HMP mouse_move (dx, dy); input-send-event nao existe neste
            # QEMU e o mouse e descartado com -display none (usar --display vnc).
            print("mouse_move", q.execute("human-monitor-command", {"command-line": f"mouse_move {dx} {dy}"}))
            time.sleep(1)
            print("mouse_move", q.execute("human-monitor-command", {"command-line": f"mouse_move {dx} {dy}"}))
        time.sleep(max(0, a.seconds - 9))
        if a.screendump:
            print("screendump", q.execute("screendump", {"filename": a.screendump}))
        q.close()
    finally:
        p.terminate()
        try: p.wait(timeout=5)
        except subprocess.TimeoutExpired: p.kill()
    log = open(serial, errors="replace").read()
    print(f"--- serial ({len(log)} bytes) ---")
    for line in log.splitlines():
        if line.startswith(("I1", "C2")): continue
        print(line)
    return 0

if __name__ == "__main__":
    sys.exit(main())
