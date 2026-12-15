#!/usr/bin/env python3
# QA helper: virtual gamepad via /dev/uinput, driven by lines "key <code>" on a FIFO.
import os, sys, struct, time, fcntl, errno
UI_SET_EVBIT = 0x40045564
UI_SET_KEYBIT = 0x40045565
UI_DEV_CREATE = 0x5501
UI_DEV_DESTROY = 0x5502
EV_SYN, EV_KEY = 0, 1
KEYS = [304, 305, 306, 307, 308, 310, 311, 312, 313, 314, 315, 316]
fifo = sys.argv[1]
fd = os.open('/dev/uinput', os.O_WRONLY | os.O_NONBLOCK)
fcntl.ioctl(fd, UI_SET_EVBIT, EV_KEY)
for k in KEYS:
    fcntl.ioctl(fd, UI_SET_KEYBIT, k)
buf = bytearray(1116)
nm = b'BananaDeck QA Pad'
buf[0:len(nm)] = nm
struct.pack_into('<HHHH', buf, 80, 3, 0x1209, 0x0001, 1)
os.write(fd, bytes(buf))
fcntl.ioctl(fd, UI_DEV_CREATE)
print('created', flush=True)
open('/tmp/vpad.ready', 'w').write(str(os.getpid()))
def ev(t, c, v):
    os.write(fd, struct.pack('<qqHHi', 0, 0, t, c, v))
def key(code):
    ev(EV_KEY, code, 1); ev(EV_SYN, 0, 0); time.sleep(0.14)
    ev(EV_KEY, code, 0); ev(EV_SYN, 0, 0)
    print('emitted', code, flush=True)
while True:
    try:
        with open(fifo, 'r') as f:
            for line in f:
                parts = line.split()
                if len(parts) == 2 and parts[0] == 'key':
                    key(int(parts[1]))
    except Exception as e:
        print('err', e, flush=True)
        time.sleep(0.2)
