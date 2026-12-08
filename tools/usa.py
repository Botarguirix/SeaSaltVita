# Codigos que contienen una funcion o variable: usa.py game.vsd nombre [vsdinfo]  (via vsdinfo code no: lee data.win)
import struct,sys
b=open(sys.argv[1],'rb').read();u=lambda o:struct.unpack_from('<I',b,o)[0];i=lambda o:struct.unpack_from('<i',b,o)[0]
st=lambda p:b[p:b.index(b'\0',p)].decode('utf8','replace')
C={};o=8
while o<len(b)-8:C[b[o:o+4].decode('latin1')]=o+8;o+=8+u(o+4)
c=C['CODE'];L=[]
for k in range(u(c)):
    p=u(c+4+4*k);L.append((p+12+i(p+12),u(p+4),st(u(p))))
L=[x for x in L if x[1]];L.sort();import bisect
K=[x[0] for x in L]
def en(a):
    j=bisect.bisect_right(K,a)-1;return L[j][2],(a-L[j][0])//4
for n in sys.argv[2:]:
    R=[]
    f=C['FUNC']
    for k in range(u(f)):
        q=f+4+12*k
        if st(u(q))==n:
            a=u(q+8)
            for _ in range(u(q+4)):R.append(en(a)[0]);a+=u(a+4)&0x7ffffff
    f=C['VARI']+12
    while f+20<=C['VARI']+u(C['VARI']-4):
        if st(u(f))==n:
            a=u(f+16)
            for _ in range(u(f+12)):R.append(en(a)[0]);a+=u(a+4)&0x7ffffff
        f+=20
    print(n,len(R),sorted(set(R))[:40])
