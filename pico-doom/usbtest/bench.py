"""Measures the moving-picture stream from usbtest.uf2 for 10 seconds."""
import glob, time, serial
s = serial.Serial(glob.glob('/dev/cu.usbmodem*')[0], 115200, timeout=0.2)
s.write(b's'); time.sleep(0.3); s.reset_input_buffer(); s.write(b'p')
n = frames = 0; first = None; tail = b''; t0 = time.time()
while time.time() - t0 < 6:
    d = s.read(max(1, s.in_waiting))
    if not d: continue
    first = first or time.time()
    n += len(d); frames += (tail + d).count(b'\xd0\x01\x08\x00DOOM'); tail = (tail + d)[-7:]
if not first: raise SystemExit('nothing received')
el = time.time() - first
print(f'{n/el/1000:.0f} kB/s, {frames/el:.1f} frames/s uncompressed')
s.write(b's')
