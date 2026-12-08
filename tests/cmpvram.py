import sys,struct
def load(p):
    d=open(p,'rb').read(); return struct.unpack('<%dH'%(len(d)//2),d)
a=load(sys.argv[1]); b=load(sys.argv[2])
n=len(a); diff=0; maxd=0; big=0; s=0
for x,y in zip(a,b):
    if x!=y:
        diff+=1
        dr=abs((x&31)-(y&31)); dg=abs(((x>>5)&31)-((y>>5)&31)); db=abs(((x>>10)&31)-((y>>10)&31)); m=max(dr,dg,db)
        if (x>>15)!=(y>>15): m=99
        maxd=max(maxd,m)
        if m>1: big+=1
print("%s: pixels diferentes=%d (%.4f%%) maior diferenca/canal(5bit)=%d, diferencas >1 nivel=%d"%(sys.argv[3] if len(sys.argv)>3 else '',diff,100.0*diff/n,maxd,big))
