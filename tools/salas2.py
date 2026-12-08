"""Resumen de capas, tilesets y tamanos de registro de un data.win de GameMaker Studio 2.0-2.2. Uso: salas2.py data.win [sala]"""
import struct,sys
from collections import Counter
b=open(sys.argv[1],'rb').read();u=lambda o:struct.unpack_from('<I',b,o)[0];i=lambda o:struct.unpack_from('<i',b,o)[0];f=lambda o:struct.unpack_from('<f',b,o)[0];st=lambda o:b[o:b.index(b'\0',o)].decode('utf8','replace') if o else '';ch={};o=8
while o<len(b)-8: ch[b[o:o+4].decode('latin1')]=(o+8,u(o+4));o+=8+u(o+4)
P=lambda q:[u(q+4+4*k) for k in range(u(q))]
print({k:v[1] for k,v in ch.items()})
R=P(ch['ROOM'][0]);g=ch['GEN8'][0];print('orden de salas',[st(u(R[x])) for x in P(g+128)][:12]);k=g+128;k+=4+4*u(k);print('resto GEN8',b[k:k+60].hex())
S=P(ch['SPRT'][0]);print('sprites: version/tipo',Counter((i(q+56),u(q+60),u(q+64),u(q+72)) for q in S));print('velocidades',Counter((round(f(q+68),3),u(q+72)) for q in S).most_common(8))
ob=[st(u(q)) for q in P(ch['OBJT'][0])]
for q in P(ch['BGND'][0])[:200]:print('tileset',st(u(q)),[u(q+20+4*k) for k in range(9)],u(q+56))
T=Counter();strd=Counter()
for q in R:
    I=P(u(q+48));strd[tuple(sorted(Counter(y-x for x,y in zip(I,I[1:])).items()))[:2]]+=1
    for l in P(u(q+88)):T[u(l+8)]+=1
print('capas por tipo',T,'paso de instancias',strd.most_common(3))
for q in R:
    if len(sys.argv)>2 and st(u(q))==sys.argv[2]:
        print('sala',st(u(q)),[u(q+8+4*k) for k in range(8)],'vistas',[struct.unpack_from('<14i',b,v) for v in P(u(q+44))][:2],'instancias',u(u(q+48)),'fondos',u(u(q+40)),'tiles',u(u(q+52)))
        for l in P(u(q+88)):
            t=u(l+8);d=l+36;x='';
            if t==2:x=u(d)
            if t==4:x=(i(d),u(d+4),u(d+8))
            if t==1:x=struct.unpack_from('<IIiIIIIffI',b,d)
            if t==3:x=(u(u(d)),u(u(d+4)))
            print('  capa',st(u(l)),u(l+4),'tipo',t,'prof',i(l+12),struct.unpack_from('<4fI',b,l+16),x)
