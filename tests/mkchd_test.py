#!/usr/bin/env python3
"""Gera CHDs v5 sinteticos para testar o leitor (emu/chd.c + emu/cd.c): mapa comprimido (hunks cdzl, cdfl, sem compressao) e mapa
nao comprimido, metadados CHT2 (pre-lacuna no arquivo "V", virtual, faixa de 301 frames = 3 de preenchimento), audio big-endian.
O FLAC vem do encoder do ffmpeg (nivel 8: LPC, mid/side). Saida em /tmp/chdtest: *.chd, *.expect (setores esperados por LBA), *.toc.
Uso: python3 tests/mkchd_test.py"""
import os, struct, zlib, subprocess, wave, tempfile, random
import numpy as np
OUT = "/tmp/chdtest"; os.makedirs(OUT, exist_ok=True)
FPH = 8; FRAME = 2448; HUNK = FPH * FRAME

def pcm_track(kind, nframes, seed):
    """PCM estereo int16 little-endian de nframes setores (588 amostras cada)"""
    n = nframes * 588; t = np.arange(n); rng = np.random.RandomState(seed)
    if kind == "tone":      # seno + ruido leve, canais iguais com fase diferente
        l = 6000*np.sin(t*0.031) + rng.randn(n)*80; r = 5000*np.sin(t*0.047+1) + rng.randn(n)*80
    elif kind == "stereo":  # senos diferentes e um trecho de silencio digital no inicio (subquadros constantes)
        l = 9000*np.sin(t*0.013) * (0.5+0.5*np.sin(t*0.0002)); r = 7000*np.sin(t*0.021)
        l[:40*588] = 0; r[:40*588] = 0
    else:                   # ruido de escala total nos primeiros setores, depois L=R
        l = rng.randint(-32768, 32768, n).astype(float); r = rng.randint(-32768, 32768, n).astype(float)
        k = 60*588; l[k:] = 7000*np.sin(t[k:]*0.05); r[k:] = l[k:]
    a = np.empty(n*2, dtype='<i2'); a[0::2] = np.clip(l, -32768, 32767).astype('<i2'); a[1::2] = np.clip(r, -32768, 32767).astype('<i2')
    return a.tobytes()

def data_sector(f):
    b = bytearray(2352); b[0] = 0; b[1:11] = b'\xff'*10; b[11] = 0; b[12:15] = b'\x00\x02\x00'; b[15] = 2
    for i in range(16, 2352): b[i] = (f*7 + i*13) & 255
    return bytes(b)

def flac_frames(pcm_le):
    """FLAC (ffmpeg, nivel 8, blocos de 1176) sem o cabecalho: so os quadros"""
    with tempfile.TemporaryDirectory() as d:
        w = wave.open(d+"/i.wav", "wb"); w.setnchannels(2); w.setsampwidth(2); w.setframerate(44100); w.writeframes(pcm_le); w.close()
        subprocess.check_call(["ffmpeg","-y","-loglevel","error","-i",d+"/i.wav","-c:a","flac","-compression_level","8","-frame_size","1176",d+"/o.flac"])
        b = open(d+"/o.flac","rb").read()
    assert b[:4] == b"fLaC"; p = 4
    while True:
        h = b[p]; ln = int.from_bytes(b[p+1:p+4], "big"); p += 4 + ln
        if h & 0x80: break
    return b[p:]

class Bits:
    def __init__(s): s.v = 0; s.n = 0
    def put(s, val, nb): s.v = (s.v << nb) | (val & ((1 << nb) - 1)); s.n += nb
    def bytes(s):
        pad = (-s.n) % 8; v = s.v << pad; return v.to_bytes((s.n + pad)//8, "big")

def raw_deflate(b):
    c = zlib.compressobj(9, zlib.DEFLATED, -15); return c.compress(b) + c.flush()

def build(name, tracks, compressed=True):
    """tracks: lista de dicts type(DATA/AUDIO) frames pregap pgtype('V'/'' ) kind. Escreve name.chd/.expect/.toc"""
    # --- quadros do arquivo (2448 bytes) e layout esperado do disco (implementacao independente da do C) ---
    frames = []; layout = []; disc = 0
    for i, t in enumerate(tracks):
        F = t["frames"]; P = t.get("pregap", 0); inf = P > 0 and t.get("pgv", False)
        if t["type"] == "AUDIO":
            pcm = pcm_track(t["kind"], F, 100+i)
            if inf: pcm = b"\0"*(P*2352) + pcm[P*2352:]       # pre-lacuna gravada no arquivo = silencio
        fstart = len(frames)
        for f in range(F):
            if t["type"] == "DATA": sec = data_sector(f)
            else: sec = pcm[f*2352:(f+1)*2352]
            stored = sec if t["type"] == "DATA" else b"".join(sec[k+1:k+2]+sec[k:k+1] for k in range(0, 2352, 2))   # audio big-endian no CHD
            frames.append(stored + b"\0"*96)
        frames += [b"\0"*FRAME]*((4 - F % 4) % 4)
        if inf: idx0 = disc; idx1 = disc + P; start = disc; disc += F
        else:
            gap = P if i > 0 else 0          # na faixa 1 a pre-lacuna virtual e ignorada (LBA 0 ja e depois da pre-lacuna do disco)
            if i > 0 and t["type"] == "AUDIO" and not P and tracks[i-1]["type"] == "DATA": gap = 150
            start = disc + gap; idx0 = disc if gap else start; idx1 = start; disc = start + F
        layout.append(dict(start=start, F=F, idx1=idx1, type=t["type"], fstart=fstart,
                           sec=(lambda ts=t, pcmx=(pcm if ts_ok(t) else None): (ts, pcmx))()))
    leadout = disc
    while len(frames) % FPH: frames.append(b"\0"*FRAME)
    nh = len(frames)//FPH
    # --- arquivo esperado: setor por LBA 0..leadout-1 (lacunas virtuais = zeros) ---
    exp = bytearray(leadout*2352)
    for L in layout:
        for k in range(L["F"]):
            lba = L["start"] + k
            if 0 <= lba < leadout:
                fr = frames[L["fstart"]+k][:2352]
                exp[lba*2352:(lba+1)*2352] = fr if L["type"] == "DATA" else b"".join(fr[j+1:j+2]+fr[j:j+1] for j in range(0, 2352, 2))
    open(f"{OUT}/{name}.expect","wb").write(exp)
    with open(f"{OUT}/{name}.toc","w") as f:
        f.write(f"{len(tracks)}\n")
        for L in layout: a = L["idx1"] + 150; f.write(f"{a//4500} {(a//75)%60}\n")
        a = leadout + 150; f.write(f"{a//4500} {(a//75)%60}\n{leadout}\n")
    # --- hunks ---
    hunks = []   # (tipo, bytes)
    for h in range(nh):
        fr = frames[h*FPH:(h+1)*FPH]; sect = b"".join(x[:2352] for x in fr); sub = b"".join(x[2352:] for x in fr)
        kinds = {("A" if layout_type_at(layout, h*FPH+j) == "AUDIO" else "D") for j in range(FPH)}
        raw = b"".join(fr)
        if not compressed: hunks.append((4, raw)); continue
        if kinds == {"A"} and h % 2 == 0:       # audio puro: FLAC (cdfl = codec 2)
            le = b"".join(sect[2352*j+k+1:2352*j+k+2]+sect[2352*j+k:2352*j+k+1] for j in range(FPH) for k in range(0, 2352, 2))
            hunks.append((2, flac_frames(le) + raw_deflate(sub)))
        elif h % 5 == 3:  hunks.append((4, raw))                # sem compressao
        else:                                                    # cdzl (codec 1): ecc(1) + tamanho(2) + deflate(setores) + deflate(subcodigo)
            a = raw_deflate(sect); hunks.append((1, b"\0" + len(a).to_bytes(2, "big") + a + raw_deflate(sub)))
    # --- metadados CHT2 ---
    meta = []
    for i, t in enumerate(tracks):
        ty = "AUDIO" if t["type"] == "AUDIO" else "MODE2_RAW"; P = t.get("pregap", 0)
        pg = ("V" if t.get("pgv") else "") + ("AUDIO" if t["type"] == "AUDIO" else "MODE2_RAW")
        meta.append(f"TRACK:{i+1} TYPE:{ty} SUBTYPE:NONE FRAMES:{t['frames']} PREGAP:{P} PGTYPE:{pg} PGSUB:NONE POSTGAP:0\0".encode())
    metaoff = 124; mbytes = b""; pos = metaoff
    for i, m in enumerate(meta):
        nxt = pos + 16 + len(m) if i+1 < len(meta) else 0
        mbytes += b"CHT2" + bytes([1]) + len(m).to_bytes(3, "big") + nxt.to_bytes(8, "big") + m; pos += 16 + len(m)
    mapoff = metaoff + len(mbytes)
    if compressed:
        bw = Bits()
        for _ in range(16): bw.put(4, 4)            # arvore de Huffman: 16 simbolos, todos com 4 bits (codigo = simbolo)
        for ty, _ in hunks: bw.put(ty, 4)            # tipos de compressao
        for ty, d in hunks:
            if ty <= 3: bw.put(len(d), 16); bw.put(0, 16)
            elif ty == 4: bw.put(0, 16)
        mapbits = bw.bytes(); first = mapoff + 16 + len(mapbits)
        maphdr = len(mapbits).to_bytes(4, "big") + first.to_bytes(6, "big") + b"\0\0" + bytes([16, 16, 0, 0])
        mapblob = maphdr + mapbits; dataoff = first; comps = [b"cdlz", b"cdzl", b"cdfl", b"\0\0\0\0"]
        body = b"".join(d for _, d in hunks)
    else:
        dataoff = mapoff + nh*4
        dataoff = (dataoff + HUNK - 1)//HUNK*HUNK       # hunks alinhados ao tamanho do hunk
        mapblob = b"".join(((dataoff//HUNK) + h).to_bytes(4, "big") for h in range(nh)); comps = [b"\0\0\0\0"]*4
        body = b"".join(d for _, d in hunks)
    hdr = b"MComprHD" + struct.pack(">II", 124, 5) + b"".join(comps) + struct.pack(">QQQII", nh*HUNK, mapoff, metaoff, HUNK, FRAME) + b"\0"*60
    assert len(hdr) == 124
    with open(f"{OUT}/{name}.chd","wb") as f:
        f.write(hdr); f.write(mbytes); f.write(mapblob); f.write(b"\0"*(dataoff - mapoff - len(mapblob))); f.write(body)
    print(name, "faixas", len(tracks), "hunks", nh, "lead-out", leadout, "tipos", sorted({t for t,_ in hunks}))

def ts_ok(t): return t["type"] == "AUDIO"
_types = []
def layout_type_at(layout, fr):
    for L in layout:
        if L["fstart"] <= fr < L["fstart"] + L["F"]: return L["type"]
    return "PAD"

A = [dict(type="DATA", frames=300),
     dict(type="AUDIO", frames=600, pregap=150, pgv=True, kind="tone"),
     dict(type="AUDIO", frames=450, pregap=150, pgv=False, kind="stereo"),
     dict(type="AUDIO", frames=301, kind="noise")]
D = [dict(type="DATA", frames=300), dict(type="AUDIO", frames=300, kind="tone")]
E = [dict(type="DATA", frames=200, pregap=150, pgv=False), dict(type="AUDIO", frames=200, pregap=150, pgv=True, kind="stereo")]
if __name__ == "__main__":
    build("a", A, True); build("a_none", A, False); build("d", D, True); build("e", E, True)
