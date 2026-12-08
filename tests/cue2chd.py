#!/usr/bin/env python3
"""Converte um .cue/.bin (multi-faixa) em CHD v5 com o gravador de tests/mkchd_test.py, para testar o leitor com um disco real:
dados em cdzl, audio em cdzl e, nos primeiros hunks de audio, em cdfl (FLAC do ffmpeg). Metadados CHT2 como o chdman (pre-lacuna no arquivo = PGTYPE com V).
Uso: python3 tests/cue2chd.py jogo.cue saida.chd [hunks_flac=200]"""
import sys, os, re, struct, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mkchd_test as M
cue, outp = sys.argv[1], sys.argv[2]; nflac = int(sys.argv[3]) if len(sys.argv) > 3 else 200
base = os.path.dirname(os.path.abspath(cue)); tracks = []; cur = None
for ln in open(cue, encoding="latin-1"):
    ln = ln.strip()
    m = re.match(r'FILE\s+"(.*)"', ln)
    if m: fname = m.group(1); continue
    m = re.match(r'TRACK\s+(\d+)\s+(\S+)', ln)
    if m: cur = dict(file=fname, audio=m.group(2).upper() == "AUDIO", i0=None, i1=0); tracks.append(cur); continue
    m = re.match(r'INDEX\s+(\d+)\s+(\d+):(\d+):(\d+)', ln)
    if m and cur is not None:
        f = (int(m.group(2))*60 + int(m.group(3)))*75 + int(m.group(4)); cur["i0" if m.group(1) == "00" else "i1"] = f
for t in tracks: t["frames"] = os.path.getsize(os.path.join(base, t["file"])) // 2352
tmp = outp + ".data"; hunks = []; buf = []; kinds = []; audio_hunks = 0
def flush(f):
    global audio_hunks
    fr = buf[:M.FPH]; del buf[:M.FPH]; ks = kinds[:M.FPH]; del kinds[:M.FPH]
    sect = b"".join(x[:2352] for x in fr); sub = b"".join(x[2352:] for x in fr)
    if set(ks) == {"A"}:
        use = audio_hunks < nflac; audio_hunks += 1
        if use:
            le = b"".join(sect[2352*j+k+1:2352*j+k+2] + sect[2352*j+k:2352*j+k+1] for j in range(M.FPH) for k in range(0, 2352, 2))
            d = M.flac_frames(le) + M.raw_deflate(sub); hunks.append((2, len(d))); f.write(d); return
    c = zlib.compressobj(1, zlib.DEFLATED, -15); a = c.compress(sect) + c.flush(); c2 = zlib.compressobj(1, zlib.DEFLATED, -15); s2 = c2.compress(sub) + c2.flush()
    d = b"\0" + len(a).to_bytes(2, "big") + a + s2; hunks.append((1, len(d))); f.write(d)
with open(tmp, "wb") as f:
    for t in tracks:
        with open(os.path.join(base, t["file"]), "rb") as src:
            for n in range(t["frames"]):
                sec = src.read(2352)
                if t["audio"]: sec = bytearray(sec); sec[0::2], sec[1::2] = sec[1::2], sec[0::2]; sec = bytes(sec)
                buf.append(sec + b"\0"*96); kinds.append("A" if t["audio"] else "D")
                while len(buf) >= M.FPH: flush(f)
        for _ in range((4 - t["frames"] % 4) % 4):
            buf.append(b"\0"*M.FRAME); kinds.append("P")
            while len(buf) >= M.FPH: flush(f)
    while buf:
        buf.append(b"\0"*M.FRAME); kinds.append("P")
        while len(buf) >= M.FPH: flush(f)
nh = len(hunks)
meta = []
for i, t in enumerate(tracks):
    pre = (t["i1"] - t["i0"]) if t["i0"] is not None else 0
    ty = "AUDIO" if t["audio"] else "MODE2_RAW"; pg = ("V" if pre else "") + ty
    meta.append(f"TRACK:{i+1} TYPE:{ty} SUBTYPE:NONE FRAMES:{t['frames']} PREGAP:{pre} PGTYPE:{pg} PGSUB:NONE POSTGAP:0\0".encode())
metaoff = 124; mbytes = b""; pos = metaoff
for i, m in enumerate(meta):
    nxt = pos + 16 + len(m) if i+1 < len(meta) else 0
    mbytes += b"CHT2" + bytes([1]) + len(m).to_bytes(3, "big") + nxt.to_bytes(8, "big") + m; pos += 16 + len(m)
mapoff = metaoff + len(mbytes); bw = M.Bits()
for _ in range(16): bw.put(4, 4)
for ty, _ in hunks: bw.put(ty, 4)
for ty, ln in hunks: bw.put(ln, 16); bw.put(0, 16)
mapbits = bw.bytes(); first = mapoff + 16 + len(mapbits)
maphdr = len(mapbits).to_bytes(4, "big") + first.to_bytes(6, "big") + b"\0\0" + bytes([16, 16, 0, 0])
hdr = b"MComprHD" + struct.pack(">II", 124, 5) + b"cdlzcdzlcdfl\0\0\0\0" + struct.pack(">QQQII", nh*M.HUNK, mapoff, metaoff, M.HUNK, M.FRAME) + b"\0"*60
with open(outp, "wb") as o:
    o.write(hdr); o.write(mbytes); o.write(maphdr); o.write(mapbits)
    with open(tmp, "rb") as d:
        while True:
            b = d.read(1 << 22)
            if not b: break
            o.write(b)
os.remove(tmp); print(outp, "faixas", len(tracks), "hunks", nh, "cdfl:", sum(1 for t,_ in hunks if t == 2), "tamanho", os.path.getsize(outp)//1000000, "MB")
