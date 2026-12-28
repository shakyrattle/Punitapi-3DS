#!/usr/bin/env python3
"""u'nSP 2.0 disassembler / flow tracer for GPL951xx flash dumps.
usage: unspdis.py ROM start_hex [count]      linear listing
       unspdis.py ROM --io                   every I/O register the code names
Addresses are CPU word addresses; flash offset 0 is mapped at word 0x9000."""
import sys, struct, collections
R=['sp','r1','r2','r3','r4','bp','sr','pc','r8','r9','r10','r11','r12','r13','r14','r15']
A=['+=','+=C','-=','-=C','cmp','?5','=-','?7','^=','=','|=','&=','test','store','?e','?f']
J=['jb','jae','jge','jl','jne','je','jpl','jmi','jbe','ja','jle','jg','jvc','jvs','jmp']
B=['tstb','setb','clrb','invb']
FX={0x40:'int off',0x41:'int irq',0x42:'int fiq',0x43:'int fiq,irq',0x44:'fir_mov on',0x45:'fir_mov off',0x46:'fraction off',
0x47:'fraction on',0x48:'irq off',0x49:'irq on',0x4a:'secbank off',0x4b:'secbank on',0x4c:'fiq off',0x4d:'irqnest off',0x4e:'fiq on',0x4f:'irqnest on'}
class Rom:
    def __init__(s,path):
        d=open(path,'rb').read(); s.w=struct.unpack('<%dH'%(len(d)//2),d)
    def __getitem__(s,a): return s.w[a-0x9000] if 0<=a-0x9000<len(s.w) else 0
def dis(m,a):
    """returns (length, text, kind, target)"""
    op=m[a]; n=m[a+1]; o0=op>>12; oa=op>>9&7; o1=op>>6&7; on=op>>3&7; ob=op&7
    if o0==15:
        if op&0xf3c0==0xf040: t=(op&63)<<16|n; return 2,'call %06x'%t,'call',t
        if op&0xffc0==0xfe80: t=(op&63)<<16|n; return 2,'goto %06x'%t,'jmp',t
        if op&0xffc0==0xfec0: return 1,'goto mr','end',None
        if op&0xffc0==0xfe00: return 1,'ds = %02x'%(op&63),'',None
        if op&0xf1f8==0xf020: return 1,'%s = ds'%R[ob],'',None
        if op&0xf1f8==0xf028: return 1,'ds = %s'%R[ob],'',None
        if op&0xf1f8==0xf030: return 1,'%s = fr'%R[ob],'',None
        if op&0xf1f8==0xf038: return 1,'fr = %s'%R[ob],'',None
        if op&0xf3c0==0xf240: return 2,'%s %s[%04x],%d'%(B[op>>4&3],'ds:' if op&0x400 else '',n,op&15),'',None
        if op&0xf1f8==0xf008: return 1,'mr = %s*%s,us'%(R[oa],R[ob]),'',None
        if op&0xf1f8==0xf108: return 1,'mr = %s*%s,ss'%(R[oa],R[ob]),'',None
        if op==0xff80:
            x=n; k=x>>4&31; f=x>>12; ra=(x>>9&7)|(x>>5&8); rb=x&15; rx=(x>>9&7)+8
            if k in(0,16): return 2,'%s %s %s'%(R[ra],A[f],R[rb]),'',None
            if k==2: return 2,('push' if x&0x8000 else 'pop')+' %s n=%d [%s]'%(R[rx],f&7 or 8,R[rb]),'',None
            if k in(4,20): return 3,'%s = %s %s %04x'%(R[ra],R[rb],A[f],m[a+2]),'',None
            if k in(6,22): return 3,'%s = %s %s [%04x]'%(R[ra],R[rb],A[f],m[a+2]),'',None
            if k in(7,23): return 3,'[%04x] = %s %s %s'%(m[a+2],R[ra],A[f],R[rb]),'',None
            if 8<=k<=11: return 2,'%s %s %s[%s]'%(R[rx],A[f],'ds:' if x&32 else '',['%s','%s--','%s++','++%s'][x>>3&3]%R[(x&7)+8]),'',None
            if k>=0x1c: return 2,'%s %s [%02x]'%(R[rx],A[f],x&63),'',None
            if k>=0x18: return 2,'%s %s %02x'%(R[rx],A[f],x&63),'',None
            if k>=0x0c: return 2,'%s %s [bp+%02x]'%(R[rx],A[f],x&63),'',None
            return 2,'ext? %04x'%x,'',None
        if o1==5:
            if op&0x3f in range(0x20): return 1,FX.get(op&0x7f,'f?%04x'%op),'',None
            k=op&7; return 1,['break','call mr','divs','divq','exp','nop','?','?'][k],'',None
        if o1 in(2,3,6,7): return 1,'muls %s,%s,%d,%s'%(R[oa],R[ob],((op>>3)&15) or 16,'ss' if op&0x100 else 'us'),'',None
        return 1,'?%04x'%op,'',None
    if oa==7 and o1<2 and o0<15:
        t=a+1+(op&63 if o1==0 else -(op&63)); return 1,'%s %06x'%(J[o0],t),'jmp' if o0==14 else 'br',t
    if o0==14:
        if op&0xf1c8==0xe000: return 1,'%s %s,%s'%(B[op>>4&3],R[oa],R[ob]),'',None
        if op&0xf1c0==0xe040: return 1,'%s %s,%d'%(B[op>>4&3],R[oa],op&15),'',None
        if op&0xf180==0xe180: return 1,'%s %s[%s],%d'%(B[op>>4&3],'ds:' if op&64 else '',R[oa],op&15),'',None
        if op&0xf188==0xe100: return 1,'%s %s[%s],%s'%(B[op>>4&3],'ds:' if op&64 else '',R[oa],R[ob]),'',None
        if op&0xf1f8==0xe008: return 1,'mr = %s*%s,uu'%(R[oa],R[ob]),'',None
        if op&0xf188==0xe108: return 1,'%s = %s %s %s'%(R[oa],R[oa],['asr','asror','lsl','lslor','lsr','lsror','rol','ror'][op>>4&7],R[ob]),'',None
        return 1,'muls-uu? %04x'%op,'',None
    lo=o1<<4|o0
    if lo==0x2d: return 1,'push %s n=%d [%s]'%(R[oa],on,R[ob]),'',None
    if op==0x9a90: return 1,'retf','end',None
    if op==0x9a98: return 1,'reti','end',None
    if lo==0x29: return 1,'pop %s n=%d [%s]'%(R[(oa+1)&7],on,R[ob]),'end' if oa+1<=7<=oa+on else '',None
    L=1
    if o1==0: s='[bp+%02x]'%(op&63)
    elif o1==1: s='%02x'%(op&63)
    elif o1==3: s=('ds:' if on&4 else '')+'['+['%s','%s--','%s++','++%s'][on&3]%R[ob]+']'
    elif o1==4:
        if on==0: s=R[ob]
        elif on==1: L=2; s='%s:%04x'%(R[ob],n) if ob!=oa else '%04x'%n
        elif on==2: L=2; s='%s:[%04x]'%(R[ob],n) if ob!=oa else '[%04x]'%n
        elif on==3: L=2; return 2,'[%04x] = %s'%(n,R[oa]) if o0==13 else '[%04x] = %s %s %s'%(n,R[ob],A[o0],R[oa]),'',None
        else: s='%s asr %d'%(R[ob],on-3)
    elif o1==5: s='%s %s %d'%(R[ob],'lsr' if on&4 else 'lsl',(on&3)+1)
    elif o1==6: s='%s %s %d'%(R[ob],'ror' if on&4 else 'rol',(on&3)+1)
    elif o1==7: s='[%02x]'%(op&63)
    else: s='?'
    if o0==13: return L,'%s = %s'%(s,R[oa]),'',None
    return L,'%s %s %s'%(R[oa],A[o0],s),'end' if oa==7 and o0==9 else '',None
if __name__=='__main__':
    m=Rom(sys.argv[1])
    if sys.argv[2]=='--io':
        c=collections.defaultdict(lambda:[0,0]);
        a=0x903f
        while a<0x9000+0x6c000//2:
            L,t,_,_=dis(m,a)
            for i in range(1,L):
                v=m[a+i]
                if 0x7000<=v<0x8000 and '[%04x]'%v in t: c[v][1 if t.startswith('[') or 'setb' in t or 'clrb' in t else 0]+=1
            a+=L
        for k in sorted(c): print('%04x r%d w%d'%(k,*c[k]))
    else:
        a=int(sys.argv[2],16)
        for _ in range(int(sys.argv[3]) if len(sys.argv)>3 else 60):
            L,t,k,_=dis(m,a); print('%06x: %-15s %s'%(a,' '.join('%04x'%m[a+i] for i in range(L)),t)); a+=L
