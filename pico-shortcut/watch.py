"""Prints what the Pico reports: taps, and how strongly each key is touched. watch.py [seconds]"""
import glob, re, sys, time, serial
s = serial.Serial(glob.glob('/dev/cu.usbmodem*')[0], 115200, timeout=0.02); t = time.time(); buf = b''; quiet = [0]*8; peak = [0]*8; near = n = 0
try:
    while time.time() - t < float((sys.argv + ['30'])[1]):
        s.write(b'T'); buf += s.read(256)
        while b'\r\n' in buf:
            l, buf = buf.split(b'\r\n', 1); l = l.decode(errors='replace')
            if re.fullmatch(r'(-?\d+ ){8}', l):
                v = list(map(int, l.split())); n += 1
                if max(v) < 64: quiet = [max(a, b) for a, b in zip(quiet, v)]
                else: near += 1; peak = [max(a, b) for a, b in zip(peak, v)]
            elif l: print(f'{time.time()-t:5.1f}s', l, '| strongest', peak, flush=True); peak = [0]*8
except serial.SerialException as e: print(f'{time.time()-t:5.1f}s', 'Pico went away (restarted?):', e)
print(n, 'readings,', near, 'with a finger near; highest while quiet', quiet, '(128 is a touch)')
