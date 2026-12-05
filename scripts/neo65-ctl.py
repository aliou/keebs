#!/usr/bin/env python3
"""Control the NEO65 bt_soak diagnostic firmware over raw HID.

  neo65-ctl.py daemon LOG     keep the device open, log firmware lines to LOG,
                              accept commands written to /tmp/neo65-ctl.fifo
  neo65-ctl.py soak CYCLES HOLD_MS USB_MS EARLY_MS
  neo65-ctl.py stop | boot | pair-old | pair-new | status
  neo65-ctl.py bt-for MS      stay on BT1 for MS, then return to USB

Run inside the repo devShell, which provides the `hid` module.
"""
import os
import struct
import sys
import threading
import time

FIFO = "/tmp/neo65-ctl.fifo"
VID, PID, USAGE_PAGE = 0xFFFE, 0x0015, 0xFF60
CMDS = {"soak": 1, "stop": 2, "boot": 3, "pair-old": 4, "pair-new": 5, "bt-for": 6, "status": 8}


def stamp():
    t = time.time()
    return time.strftime("%H:%M:%S", time.localtime(t)) + f".{int(t * 1000) % 1000:03d}"


def encode(args):
    name, nums = args[0], [int(a) for a in args[1:]]
    pkt = bytes([CMDS[name]]) + b"".join(struct.pack("<H", n) for n in nums)
    return pkt.ljust(32, b"\0")


def daemon(log_path):
    import hid

    log = open(log_path, "a", buffering=1)

    def out(kind, line):
        log.write(f"{stamp()} {kind} {line}\n")

    if not os.path.exists(FIFO):
        os.mkfifo(FIFO)
    pending = []
    lock = threading.Lock()

    def fifo_reader():
        while True:
            with open(FIFO) as f:
                for line in f:
                    if line.strip():
                        with lock:
                            pending.append(line.split())

    threading.Thread(target=fifo_reader, daemon=True).start()
    dev, text = None, ""
    while True:
        if dev is None:
            path = next((d["path"] for d in hid.enumerate(VID, PID) if d["usage_page"] == USAGE_PAGE), None)
            if path is None:
                time.sleep(0.05)
                continue
            try:
                dev = hid.Device(path=path)
                out("ctl", "open")
            except Exception:
                dev = None
                time.sleep(0.1)
                continue
        try:
            with lock:
                cmds, pending[:] = pending[:], []
            for c in cmds:
                dev.write(b"\0" + encode(c))
                out("ctl", "sent " + " ".join(c))
            data = dev.read(32, 50)
        except Exception:
            out("ctl", "closed")
            dev, text = None, ""
            continue
        if not data:
            continue
        if data[0] == 0xFE:
            text += bytes(data[1:]).split(b"\0")[0].decode(errors="replace")
            while "\n" in text:
                line, text = text.split("\n", 1)
                out("fw", line)
        else:
            out("ctl", f"reply cmd={data[0]} phase={data[1]} devs={data[2]} state={data[3]} ver={data[4]} cycle={data[5]} pass={data[6]} fail={data[7]}")


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(1)
    if sys.argv[1] == "daemon":
        daemon(sys.argv[2])
    elif sys.argv[1] in CMDS:
        encode(sys.argv[1:])
        with open(FIFO, "w") as f:
            f.write(" ".join(sys.argv[1:]) + "\n")
    else:
        print(__doc__)
        sys.exit(1)


if __name__ == "__main__":
    main()
