"""Decodes the captured sound packets to a .wav and prints how loud and continuous they are."""
import re, struct, sys, wave
STEP = eval(re.search(r'const STEP = (\[.*?\])', open(__file__.rsplit('/', 2)[0] + '/index.html').read(), re.S).group(1)); IDX = [-1,-1,-1,-1,2,4,6,8]
d = open(sys.argv[1] + '.adpcm', 'rb').read(); out = bytearray(); jumps = 0; last = None; peak = 0; tot = 0
for o in range(0, len(d) - 519, 520):
    st = struct.unpack_from('<4h', d, o); ch = []
    if last and (st[0], st[1], st[2], st[3]) != last: jumps += 1
    end = []
    for c in range(2):
        v, i = st[2*c], st[2*c+1]; s = []
        for b in d[o+8:o+520]:
            k = b >> 4*c & 15; q = STEP[i]; e = q >> 3
            if k & 4: e += q
            if k & 2: e += q >> 1
            if k & 1: e += q >> 2
            v = max(-32768, min(32767, v + (-e if k & 8 else e))); i = max(0, min(88, i + IDX[k & 7])); s.append(v)
        ch.append(s); end += [v, i]
    last = tuple(end); m = max(abs(x) for x in ch[0] + ch[1]); peak = max(peak, m); tot += m
    for a, b in zip(*ch): out += struct.pack('<hh', a, b)
n = len(d) // 520
print(f'{n} packets, {n*512/24858:.1f} s, peak {peak}, mean packet peak {tot/n:.0f}, discontinuities {jumps}')
w = wave.open(sys.argv[1] + '.wav', 'wb'); w.setnchannels(2); w.setsampwidth(2); w.setframerate(24858); w.writeframes(out)
