import numpy as np, sys
from PIL import Image
P=['#0b1020','#1d2a4f','#3b4f80','#8a88b4','#7d9ac4','#c3d4ea','#f4f8fd','#eba06a','#0a232e','#174554','#2b6e7e','#2f421c','#6f8a3a','#4a2f22','#d9573a','#f2c46a']
P=[tuple(int(p[i:i+2],16) for i in (1,3,5)) for p in P]; L={c:i for i,c in enumerate(P)}
def enc(data, minm=3, maxm=258, win=65535):
    # token: control bytes with 8 flags; literal byte; match: 2-byte offset-1, 1-byte len-minm
    out=bytearray(); i=0; n=len(data); head={}
    ctrl_pos=None; bit=8
    def flag(b):
        nonlocal ctrl_pos,bit
        if bit==8: ctrl_pos=len(out); out.append(0); bit=0
        if b: out[ctrl_pos]|=1<<bit
        bit+=1
    while i<n:
        best=0;bo=0
        if i+minm<=n:
            k=bytes(data[i:i+minm]); cands=head.get(k,[])
            for p in reversed(cands[-64:]):
                if i-p>win: break
                l=0
                while l<maxm and i+l<n and data[p+l]==data[i+l]: l+=1
                if l>best: best=l;bo=i-p
        if best>=minm:
            flag(1); out+=bytes([(bo-1)&255,(bo-1)>>8,best-minm])
            for j in range(i,i+best):
                if j+minm<=n: head.setdefault(bytes(data[j:j+minm]),[]).append(j)
            i+=best
        else:
            flag(0); out.append(data[i])
            if i+minm<=n: head.setdefault(bytes(data[i:i+minm]),[]).append(i)
            i+=1
    return out
for f in sys.argv[1:]:
    a=np.array(Image.open(f).convert('RGB'))
    idx=np.array([[L[tuple(p)] for p in r] for r in a],np.uint8)
    pk=(idx[:,0::2]<<4|idx[:,1::2]).tobytes()
    print(f,len(enc(pk)))
