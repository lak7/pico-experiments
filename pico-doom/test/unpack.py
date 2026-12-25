def unpack_row(cur, p):
    """p: row number, then the packed row (see usbpack.h)."""
    y = p[0]; bits = int.from_bytes(p[1:], 'little'); n = 0
    at = y * 320; left = 0
    for x in range(320):
        above = cur[at + x - 320] if y else 0
        b = bits >> n & 2047
        if not b & 1: v = above; n += 1
        elif not b & 2: v = left; n += 2
        elif not b & 4: v = above & 240 | b >> 3 & 15; n += 7
        else: v = b >> 3 & 255; n += 11
        cur[at + x] = left = v
        if n > 512: bits >>= n; n = 0
    return n
