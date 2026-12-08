#!/usr/bin/env python3
"""Vetores FLAC reais (encoder do ffmpeg) para o decodificador do CHD: varios niveis de compressao, modos de canal, tamanhos de bloco e sinais.
Saida em /tmp/flactest: N.flac (so os quadros), N.be (PCM esperado, big-endian) e manifest.txt"""
import os, subprocess, tempfile, wave, itertools
import numpy as np
OUT="/tmp/flactest"; os.makedirs(OUT,exist_ok=True)
def sig(kind,n,seed):
    t=np.arange(n); r=np.random.RandomState(seed)
    if kind=="music": l=8000*np.sin(t*0.02)+3000*np.sin(t*0.171)+r.randn(n)*150; rr=7000*np.sin(t*0.025+0.4)+2500*np.sin(t*0.13)+r.randn(n)*150
    elif kind=="noise": l=r.randint(-32768,32768,n).astype(float); rr=r.randint(-32768,32768,n).astype(float)
    elif kind=="silence": l=np.zeros(n); rr=np.zeros(n); l[n//2:]=1000*np.sin(t[n//2:]*0.3); rr[n//2:]=l[n//2:]
    elif kind=="square": l=np.where((t//200)%2==0,32767,-32768).astype(float); rr=-l
    else: l=3000*np.sin(t*0.01); rr=l.copy()   # mono (L=R)
    a=np.empty(n*2,dtype='<i2'); a[0::2]=np.clip(l,-32768,32767).astype('<i2'); a[1::2]=np.clip(rr,-32768,32767).astype('<i2'); return a
k=0; man=open(OUT+"/manifest.txt","w")
combos=[(lvl,ch,fs) for lvl in (0,1,2,5,8,12) for ch in ("indep","mid_side","left_side","right_side") for fs in (1176,4608)]
for kind in ("music","noise","silence","square","mono"):
    for (lvl,ch,fs) in combos[::2] if kind!="music" else combos:
        n=4704+ (kind=="noise")*0; a=sig(kind,n,k)
        with tempfile.TemporaryDirectory() as d:
            w=wave.open(d+"/i.wav","wb"); w.setnchannels(2); w.setsampwidth(2); w.setframerate(44100); w.writeframes(a.tobytes()); w.close()
            r=subprocess.run(["ffmpeg","-y","-loglevel","error","-i",d+"/i.wav","-c:a","flac","-compression_level",str(lvl),"-ch_mode",ch,"-frame_size",str(fs),d+"/o.flac"],capture_output=True)
            if r.returncode: continue
            b=open(d+"/o.flac","rb").read()
        p=4
        while True:
            h=b[p]; ln=int.from_bytes(b[p+1:p+4],"big"); p+=4+ln
            if h&0x80: break
        open(f"{OUT}/{k}.flac","wb").write(b[p:])
        be=a.astype('<i2').byteswap().tobytes(); open(f"{OUT}/{k}.be","wb").write(be)
        man.write(f"{k} {n} {kind} lvl={lvl} ch={ch} fs={fs}\n"); k+=1
man.close(); print(k,"vetores")
