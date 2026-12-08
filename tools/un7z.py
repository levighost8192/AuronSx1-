import struct, lzma, sys, zlib, os
f = open(sys.argv[1], 'rb')
outdir = sys.argv[2]
f.seek(12)
nho, nhs, nhc = struct.unpack('<QQI', f.read(20))
f.seek(32 + nho); hdr = f.read(nhs)
pos = 0
def rn():
    global pos
    b = hdr[pos]; pos += 1
    mask = 0x80; v = 0
    for i in range(8):
        if b & mask == 0:
            hi = b & (mask - 1)
            return v | (hi << (8 * i))
        v |= hdr[pos] << (8 * i); pos += 1; mask >>= 1
    return v
def rb():
    global pos
    b = hdr[pos]; pos += 1; return b
def read_streams_info():
    pack_pos = 0; pack_sizes = []; folders = []; unpack_sizes = []
    while True:
        t = rb()
        if t == 0: break
        if t == 6:
            pack_pos = rn(); n = rn()
            while True:
                tt = rb()
                if tt == 0: break
                if tt == 9: pack_sizes = [rn() for _ in range(n)]
                elif tt == 10:
                    alld = rb(); 
                    if not alld: raise Exception('crc bits')
                    for _ in range(n): pass
                    global pos
                    pos += 4 * n
        elif t == 7:
            assert rb() == 11
            nf = rn(); assert rb() == 0
            for _ in range(nf):
                nc = rn(); coders = []
                for _ in range(nc):
                    fl = rb(); idl = fl & 15
                    cid = bytes(hdr[pos:pos+idl]); pos_inc(idl)
                    nin = nout = 1
                    if fl & 0x10: nin = rn(); nout = rn()
                    props = b''
                    if fl & 0x20:
                        pl = rn(); props = bytes(hdr[pos:pos+pl]); pos_inc(pl)
                    coders.append((cid, nin, nout, props))
                totout = sum(c[2] for c in coders); totin = sum(c[1] for c in coders)
                nbp = totout - 1
                bps = [(rn(), rn()) for _ in range(nbp)]
                npk = totin - nbp
                if npk > 1: [rn() for _ in range(npk)]
                folders.append((coders, bps))
            tt = rb(); assert tt == 12
            for fo in folders:
                unpack_sizes.append([rn() for _ in range(sum(c[2] for c in fo[0]))])
            tt = rb()
            global fcrc
            fcrc = [False] * len(folders)
            if tt == 10:
                fcrc = read_digests(len(folders)); tt = rb()
            assert tt == 0
        elif t == 8:
            global substreams
            nums = [1] * len(folders)
            tt = rb()
            if tt == 13:
                nums = [rn() for _ in folders]; tt = rb()
            sizes = []
            if tt == 9:
                for fi, n in enumerate(nums):
                    if n == 0: continue
                    acc = 0
                    for _ in range(n - 1):
                        v = rn(); sizes.append(v); acc += v
                    sizes.append(unpack_sizes[fi][-1] - acc)
                tt = rb()
            else:
                for fi, n in enumerate(nums):
                    if n == 1: sizes.append(unpack_sizes[fi][-1])
            substreams = (nums, sizes)
            while tt != 0:
                if tt == 10:
                    nunk = sum(n for n, d in zip(nums, fcrc) if not (n == 1 and d))
                    read_digests(nunk)
                else:
                    raise Exception('ss tag %d' % tt)
                tt = rb()
    return pack_pos, pack_sizes, folders, unpack_sizes
fcrc = []
def read_digests(n):
    alld = rb()
    if alld: defined = [True] * n
    else:
        defined = []; mask = 0; b = 0
        for i in range(n):
            if mask == 0: b = rb(); mask = 0x80
            defined.append(bool(b & mask)); mask >>= 1
    pos_inc(4 * sum(defined))
    return defined
def pos_inc(n):
    global pos; pos += n
def filt(coder, data=None):
    cid, nin, nout, props = coder
    if cid == b'\x21':
        d = props[0]; dict_size = 0
        return {'id': lzma.FILTER_LZMA2, 'dict_size': 1 << 26} if False else None
    return None
def lz_filters(coder):
    cid, _, _, props = coder
    if cid == b'\x21':
        b = props[0]
        ds = (2 | (b & 1)) << (b // 2 + 11) if b < 40 else 0xFFFFFFFF
        return {'id': lzma.FILTER_LZMA2, 'dict_size': ds}
    if cid == b'\x03\x01\x01':
        lc_lp_pb = props[0]
        ds = struct.unpack('<I', props[1:5])[0]
        lc = lc_lp_pb % 9; r = lc_lp_pb // 9; lp = r % 5; pb = r // 5
        return {'id': lzma.FILTER_LZMA1, 'dict_size': ds, 'lc': lc, 'lp': lp, 'pb': pb}
    if cid == b'\x03': return {'id': lzma.FILTER_DELTA, 'dist': props[0] + 1}
    if cid == b'\x03\x03\x01\x03': return {'id': lzma.FILTER_X86}
    raise Exception('coder %r' % cid)
t = rb()
if t == 23:  # encoded header
    pp, ps, folders, us = read_streams_info()
    coder = folders[0][0][0]
    f.seek(32 + pp); raw = f.read(ps[0])
    hdr = lzma.LZMADecompressor(format=lzma.FORMAT_RAW, filters=[lz_filters(coder)]).decompress(raw)[:us[0][0]]
    pos = 0; t = rb()
assert t == 1
t = rb()
if t == 2: raise Exception('archive props')
if t == 3: raise Exception('addl')
assert t == 4
pp, ps, folders, us = read_streams_info()
t = rb()
assert t == 5
nfiles = rn()
names = []; emptystream = []
substreams = None
while True:
    tt = rb()
    if tt == 0: break
    sz = rn(); end = pos + sz
    if tt == 17:
        ext = rb(); assert ext == 0
        raw = hdr[pos:end]; s = raw.decode('utf-16le').split('\x00'); names = s[:nfiles]
    pos = end
print('substreams', substreams)
if os.environ.get('SKIP'): sys.exit()
print('files:', names, 'folders', len(folders), 'unpack', us, 'pack', ps)
# folders: simple case 1 coder per folder (maybe +filters)
foff = 32 + pp
for fi, (coders, bps) in enumerate(folders):
    print('folder', fi, [c[0].hex() for c in coders])
    filters = [lz_filters(c) for c in reversed(coders)] if len(coders) > 1 else [lz_filters(coders[0])]
    dec = lzma.LZMADecompressor(format=lzma.FORMAT_RAW, filters=filters)
    f.seek(foff); remaining = ps[fi]; foff += ps[fi]
    total = us[fi][-1]
    # stream out into one blob, then split by files
    outp = os.path.join(outdir, '_stream_%d.bin' % fi)
    with open(outp, 'wb') as o:
        written = 0
        while remaining > 0 and not dec.eof:
            chunk = f.read(min(1 << 22, remaining)); remaining -= len(chunk)
            data = dec.decompress(chunk)
            o.write(data); written += len(data)
        print('written', written, 'expected', total)
