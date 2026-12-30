"""Writes noted.h: our own change of 0x5E40B4 in the wardrobe script ("may the piece noted for this layer come along?").
Starts from our first version of it (noted_start.txt) and lets it cover one-piece clothes too: before only group 0 (tops) was refused, now all but group 1 (bottoms).
   python noted.py          writes noted.h
   python noted.py check    only compares: is noted.h what this makes, and are all changed places in the script as expected?"""
import os,re,sys
HERE=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,os.path.join(HERE,'..','tools','script'))
import vm
from vm import K,LEN,OP,DV
AT,SIZE,FLAG=0x5E40B4,544,104
ENC={OP[w]:w for w in range(65536)}
SHORT={157,159,160,161,163}; LONG={156,162,164}|set(range(165,197))     # jumps: from the operand on, 1 or 4 bytes
def ins(o,a=b''):
    assert len(a)==LEN[o],(o,a); w=ENC[o]; return bytes([w&255,w>>8])+bytes(((b*101)&255)^K[i%8] for i,b in enumerate(a))
def read(c):
    out=[]; p=0
    while p<len(c):
        o=OP[c[p]|c[p+1]<<8]; n=LEN[o]; a=bytes(DV[i%8][c[p+2+i]] for i in range(n)); t=None
        if o in SHORT or o in LONG: t=AT+p+2+int.from_bytes(a,'little',signed=True)
        out.append([AT+p,o,a,t]); p+=2+n
    return out
def write(l):
    at={}; p=AT
    for x in l:
        if x[0] is not None: at[x[0]]=p
        p+=2+LEN[x[1]]
    b=b''; p=AT
    for x in l:
        a=x[2]
        if x[3] is not None: a=(at[x[3]]-(p+2)).to_bytes(LEN[x[1]],'little',signed=True)
        b+=ins(x[1],a); p+=2+LEN[x[1]]
    return b
def make():
    t=open(os.path.join(HERE,'noted_start.txt'),encoding='utf8').read()
    B=lambda n:bytes(map(int,re.search(r'\b%s\[\]=\{([\d,]+)\}'%n,t)[1].split(',')))
    before,old=B('b14'),B('a14'); assert before==vm.code[AT:AT+SIZE]
    old=old[:338]+ins(48,bytes(8))+old[348:]                             # the page's address, still empty
    l=read(old); assert write(l)==old                                    # taking it apart and putting it together changes nothing
    i=next(i for i,x in enumerate(l) if x[0]==0x5E413A)                  # v8 = 0, go to "return v8"  ->  return 0 (7 bytes free)
    assert [x[1] for x in l[i:i+3]]==[33,23,156] and l[i+2][3]==0x5E42BC
    l[i+1:i+3]=[[None,145,b'',None]]
    i=next(i for i,x in enumerate(l) if x[0]==0x5E41F0)                  # if group goto ok  ->  if group == 1 goto ok (5 bytes more)
    assert [x[1] for x in l[i:i+2]]==[14,163] and l[i+1][3]==0x5E421A
    l[i+1:i+2]=[[None,34,b'',None],[None,165,b'',0x5E421A]]
    l.append([None,0,b'',None]); new=write(l); assert len(new)==SIZE,len(new)
    starts={AT+0}; p=AT
    for x in read(new): starts.add(x[0])
    assert all(x[3] in starts for x in read(new) if x[3] is not None)    # every jump lands on an instruction
    a=[x for x in read(new) if x[1]==48]; assert len(a)==1
    return before,new,a[0][0]-AT
def check():
    before,new,addr=make(); t=open(os.path.join(HERE,'noted.h'),encoding='utf8').read()
    B=lambda n:bytes(map(int,re.search(n+r'\[\] = \{([\d,]+)\}',t)[1].split(',')))
    assert B('kNotedBefore')==before and B('kNotedAfter')==new and 'kNotedAddress = %d,'%addr in t,'noted.h is old: python noted.py'
    for a in (0x5E6D47,0x5E6D5E,0x5E6FDC):                               # "return 0": the number, then the return
        assert vm.code[a:a+2]==bytes((0xDD,0x0B)) and vm.op_at(a)==33 and vm.op_at(a+2)==145,hex(a)
    assert OP[0x1A|0x90<<8]==34                                          # the number 1
    print('noted.h and the places in the script are right')
if sys.argv[1:]==['check']: check()
elif __name__=='__main__':
    before,new,addr=make(); f=lambda b:','.join(map(str,b))
    open(os.path.join(HERE,'noted.h'),'w',newline='\n').write('''// Written by noted.py. Our own change of 0x5E40B4 in the wardrobe script ("may the piece noted for this layer come along?").
// New answer: no, if it isn't worn, is a top (no jacket) or a one-piece, and kNotedFlag bytes into our page there is a 1.
// The page's address goes in at kNotedAddress.
static const uint32_t kNoted = %d; static const int kNotedLen = %d, kNotedAddress = %d, kNotedFlag = %d;
static const uint8_t kNotedBefore[] = {%s};
static const uint8_t kNotedAfter[] = {%s};
'''%(AT,SIZE,addr,FLAG,f(before),f(new)))
    print('noted.h written, address at',addr)
