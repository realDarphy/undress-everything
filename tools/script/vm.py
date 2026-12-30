import json,struct,pickle,os
D=os.path.dirname(os.path.abspath(__file__)).replace('\\','/')+'/'; DATA=D+'../data/'
tab=json.load(open(D+'tab.json')); _l=json.load(open(D+'len.json'))
LEN={int(k):(v[0] if len(v)==1 and v[0] is not None else None) for k,v in _l.items()}
LEN.update({133:5,134:3,135:6,136:4,137:3,399:7,127:5,400:6,140:4,141:5,142:2,144:0,145:0,146:1,156:4,157:1,158:8,159:4,160:1,161:4,162:4,163:1,164:4,467:0,468:1,505:16})
for o in range(165,197): LEN[o]=4
sco=open(DATA+'wardrobe.sco','rb').read(); code=sco[0x180:0x180+10298695]; N=len(code)
OP=[(w*0x3315)&0xffff for w in range(65536)]
INV=pow(101,-1,256); K=[133^((17*i)&255) for i in range(16)]
DV=[bytes(((b^k)*INV)&255 for b in range(256)) for k in K]
def operand(p,n): return bytes(DV[i%8][code[p+i]] if i<8 else DV[i-8][code[p+i]] for i in range(n))
def op_at(p): return OP[code[p]|code[p+1]<<8]
def sweep(p,end):
    out=[]
    while p<end-1:
        o=op_at(p); n=LEN.get(o)
        if n is None: return out,(p,o)
        out.append((p,o,n)); p+=2+n
    return out,None
