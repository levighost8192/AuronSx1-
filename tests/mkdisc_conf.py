import struct,sys
ev=int(sys.argv[1]); out=sys.argv[2]
def R(op,rs,rt,imm): return (op<<26)|(rs<<21)|(rt<<16)|(imm&0xffff)
def Rr(rs,rt,rd,fn,sh=0): return (rs<<21)|(rt<<16)|(rd<<11)|(sh<<6)|fn
Z=0;A0,A1,A2,A3=4,5,6,7;T0,T1,T2=8,9,10;S0,S1,S2=16,17,18;V0,V1=2,3
code=[]
def e(x): code.append(x&0xffffffff)
e(R(0x0f,0,S0,0x8010))            #0 lui s0,0x8010
e(R(9,0,S1,0))                    #1 addiu s1,0,0
e(R(9,0,S2,0))                    #2 addiu s2,0,0
loop=len(code)
e(R(0x0f,0,A0,0xf000))            # lui a0,0xf000
e(Rr(A0,S2,A0,0x21))              # addu a0,a0,s2
e(R(9,0,A1,0x20)); e(R(9,0,A2,0x2000)); e(R(9,0,A3,0))
e(R(9,0,T2,0xb0)); e(R(9,0,T1,8))
e(Rr(T2,0,31,0x09)); e(0)         # jalr t2 ; nop
e(R(9,0,V1,-1))
bpos=len(code); e(0); e(0)        # beq v0,v1,skip ; nop (patched)
e(R(9,S1,S1,1))
skip=len(code)
code[bpos]=R(4,V0,V1,skip-(bpos+1))
e(R(9,S2,S2,1))
e(R(0x0a,S2,T0,40))               # slti t0,s2,40
e(R(5,T0,0,loop-(len(code)+1))); e(0)   # bne t0,0,loop
e(R(0x2b,S0,S1,0x1000))           # sw s1,0x1000(s0)
e(R(4,0,0,-1)); e(0)              # b .
text=b''.join(struct.pack('<I',x) for x in code); text+=b'\0'*((-len(text))%2048)
hdr=bytearray(2048); hdr[0:8]=b'PS-X EXE'
struct.pack_into('<IIIIIIII',hdr,0x10,0x80100000,0,0x80100000,len(text),0,0,0,0)
struct.pack_into('<II',hdr,0x30,0x801fff00,0)
exe=bytes(hdr)+text
cnf=("BOOT = cdrom:\\TEST.EXE;1\r\nTCB = 4\r\nEVENT = %d\r\nSTACK = 801FFFF0\r\n"%ev).encode()
N=64; img=bytearray(N*2048)
lic=b"          Licensed  by          Sony Computer Entertainment Amer  ica "
img[4*2048:4*2048+len(lic)]=lic
pvd=bytearray(2048); pvd[0]=1; pvd[1:6]=b'CD001'; pvd[6]=1
def rec(name,lba,size,isdir):
    nm=name.encode(); l=33+len(nm); l+=l%2
    r=bytearray(l); r[0]=l; struct.pack_into('<I',r,2,lba); struct.pack_into('>I',r,6,lba); struct.pack_into('<I',r,10,size); struct.pack_into('>I',r,14,size)
    r[18:25]=bytes([96,1,1,0,0,0,0]); r[25]=2 if isdir else 0; struct.pack_into('<H',r,28,1); struct.pack_into('>H',r,30,1); r[32]=len(nm); r[33:33+len(nm)]=nm; return bytes(r)
pvd[156:156+34]=rec('\0',20,2048,True)[:34]
struct.pack_into('<I',pvd,80,N); pvd[0x78:0x7c]=struct.pack('<HH',1,0)[:4]
struct.pack_into('<I',pvd,132,10); struct.pack_into('>I',pvd,136,10); struct.pack_into('<I',pvd,140,19); struct.pack_into('>I',pvd,148,19)
pt=bytearray(10); pt[0]=1; struct.pack_into('<I',pt,2,20); struct.pack_into('<H',pt,6,1); img[19*2048:19*2048+10]=pt
img[16*2048:17*2048]=pvd
img[17*2048]=255; img[17*2048+1:17*2048+6]=b'CD001'
d=rec('\0',20,2048,True)+rec('\1',20,2048,True)+rec('SYSTEM.CNF;1',21,len(cnf),False)+rec('TEST.EXE;1',22,len(exe),False)
img[20*2048:20*2048+len(d)]=d
img[21*2048:21*2048+len(cnf)]=cnf
img[22*2048:22*2048+len(exe)]=exe
open(out,'wb').write(img)
print('disco',out,'exe bytes',len(exe))
