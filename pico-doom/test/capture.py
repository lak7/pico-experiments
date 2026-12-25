"""Reads the Pico's stream for a while: prints what came, saves pictures and raw frames.
usage: capture.py seconds outprefix [t:key[:hold] ...]   (keys are USB scancodes, e.g. 1.5:41)"""
import glob, struct, sys, time, zlib, serial
FAST = '--fast' in sys.argv; sys.argv = [a for a in sys.argv if a != '--fast']     # don't unpack
secs, out = float(sys.argv[1]), sys.argv[2]
events = []
for a in sys.argv[3:]:
    p = a.split(':'); t, k, h = float(p[0]), int(p[1]), float(p[2]) if len(p) > 2 else 0.15
    events += [(t, bytes([68, k])), (t + h, bytes([85, k]))]
events.sort()
s = serial.Serial(glob.glob('/dev/cu.usbmodem*')[0], 115200, timeout=0.05)
s.write(b's'); time.sleep(0.2); s.reset_input_buffer(); s.write(b'p')
t0 = time.time(); d = bytearray()
while time.time() - t0 < secs:
    while events and time.time() - t0 >= events[0][0]: s.write(events.pop(0)[1])
    try: d += s.read(max(1, s.in_waiting))
    except serial.SerialException as e: print('LOST at', round(time.time() - t0, 2), e); break
try: s.write(b's')
except Exception: pass
el = time.time() - t0
open(out + '.raw', 'wb').write(d)
i = 0 if d[:1] == b'\xd0' else d.find(b'\xd0\x01\x08\x00DOOM'); frames = []; counts = {}; cur = bytearray(64000); pal = None; bad = 0; audio = b''; touches = []
sizes = {}
import os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from unpack import unpack_row
while 0 <= i and i + 4 <= len(d):
    if d[i] != 0xD0:
        bad += 1; i = d.find(b'\xd0\x01\x08\x00DOOM', i); continue
    t, n = d[i+1], struct.unpack_from('<H', d, i+2)[0]; p = d[i+4:i+4+n]; i += 4 + n
    if len(p) < n: break
    counts[t] = counts.get(t, 0) + 1; sizes[t] = sizes.get(t, 0) + n + 4
    if t == 2: pal = bytes(p)
    elif t == 3: cur[p[0]*320:(p[0]+p[1])*320] = p[2:]
    elif t == 4:
        if n > 1 + 320*11//8 + 4: bad += 1
        if FAST: pass
        else: unpack_row(cur, p)
    elif t == 5: frames.append((bytes(cur), pal))
    elif t == 6: print('info:', p.decode(errors='replace'))
    elif t == 7: audio += p
    elif t == 8: touches.append([p[0]] + [v/32 for v in struct.unpack('<8h', p[1:])])
print(f'{len(d)/el/1000:.0f} kB/s, {len(frames)} frames = {len(frames)/el:.1f} fps, desyncs {bad}, records {counts}, bytes {sizes}')
if touches: print('touch now', touches[-1], 'max', [max(t[k] for t in touches) for k in range(1, 9)])
def png(name, f, pal):
    rows = b''.join(b'\0' + f[y*320:(y+1)*320] for y in range(200))
    ch = lambda k, b: struct.pack('>I', len(b)) + k + b + struct.pack('>I', zlib.crc32(k + b))
    open(name, 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', 320, 200, 8, 3, 0, 0, 0)) + ch(b'PLTE', pal or bytes(768)) + ch(b'IDAT', zlib.compress(rows)) + ch(b'IEND', b''))
if frames:
    pick = [frames[len(frames)*k//6] for k in range(6)]
    sheet = bytearray(960*400)
    for k, (f, _) in enumerate(pick):
        for y in range(200): o = (k//3*200 + y)*960 + k%3*320; sheet[o:o+320] = f[y*320:(y+1)*320]
    rows = b''.join(b'\0' + bytes(sheet[y*960:(y+1)*960]) for y in range(400))
    ch = lambda k, b: struct.pack('>I', len(b)) + k + b + struct.pack('>I', zlib.crc32(k + b))
    open(out + '.png', 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', 960, 400, 8, 3, 0, 0, 0)) + ch(b'PLTE', frames[-1][1] or bytes(768)) + ch(b'IDAT', zlib.compress(rows)) + ch(b'IEND', b''))
    open(out + '.frames', 'wb').write(b''.join(f for f, _ in frames))
if audio: open(out + '.adpcm', 'wb').write(audio)
