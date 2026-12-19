# Instruction-by-instruction model of control_asm.s (32-bit two's complement, N/Z/C/V flags)
import random
M=0xFFFFFFFF
def s32(x): x&=M; return x-(1<<32) if x>>31 else x
class CPU:
    def cmp(s,a,b):
        r=(a-b)&M; s.N=r>>31; s.Z=int(r==0); s.C=int((a&M)>=(b&M))
        s.V=int(((a^b)&(a^r))>>31 &1)
    lt=property(lambda s:s.N!=s.V); ge=property(lambda s:s.N==s.V)
    gt=property(lambda s:(not s.Z) and s.N==s.V); le=property(lambda s:s.Z or s.N!=s.V)

def ma_asm(mem):  # mem: dict of struct words list [sum,idx,count,len,buf0..7]
    c=CPU(); r2,r3,r4,r5=mem[0],mem[1],mem[2],mem[3]
    def run(sample):
        nonlocal r2,r3,r4,r5
        r1=sample&M
        r2,r3,r4,r5=mem[0],mem[1],mem[2],mem[3]
        c.cmp(r4,r5)
        r12 = 0 if c.lt else mem[4+r3]
        r2=(r2-r12)&M; mem[4+r3]=r1; r2=(r2+r1)&M
        r3=(r3+1)&M; c.cmp(r3,r5)
        if c.ge: r3=0
        c.cmp(r4,r5)
        if c.lt: r4=(r4+1)&M
        mem[0],mem[1],mem[2]=r2,r3,r4
        return r2//r4
    return run

def pi_asm(st,e):  # st=[kp,ki,integ,min,max] as u32
    c=CPU(); r1=e&M
    r2=(st[0]*r1)&M; r3=(st[1]*r1)&M; r4=st[2]; r5=(r4+r3)&M
    r6,r7=st[3],st[4]
    r12=(r6<<10)&M; c.cmp(r5,r12)
    if c.lt: r5=r12
    r12=(r7<<10)&M; c.cmp(r5,r12)
    if c.gt: r5=r12
    r3=(r2+r5)&M; r3=(s32(r3)>>10)&M
    c.cmp(r3,r7)
    commit=True
    if not c.le:
        r3=r7; c.cmp(r1,0)
        if c.gt: commit=False
    else:
        c.cmp(r3,r6)
        if not c.ge:
            r3=r6; c.cmp(r1,0)
            if c.lt: commit=False
    if commit: st[2]=r5
    return s32(r3)

# C-semantics reference (what control.h documents)
def pi_ref(st,e):
    kp,ki,integ,lo,hi=st
    p=kp*e; i_try=integ+ki*e
    i_try=max(lo<<10,min(hi<<10,i_try))
    u=(p+i_try)>>10
    if u>hi:
        u=hi
        if e<=0: st[2]=i_try
    elif u<lo:
        u=lo
        if e>=0: st[2]=i_try
    else: st[2]=i_try
    return u

random.seed(1); bad=0
for trial in range(20000):
    kp=random.randint(0,400); ki=random.randint(0,200)
    integ=random.randint(0,1000)<<10
    a=[kp,ki,integ&M,0,1000]; b=[kp,ki,integ,0,1000]
    for k in range(5):
        e=random.randint(-9990,9990)
        ua=pi_asm(a,e); ub=pi_ref(b,e)
        if ua!=ub or s32(a[2])!=b[2]: bad+=1
print("PI mismatches:",bad)

bad=0
for trial in range(3000):
    L=random.randint(1,8); mem=[0,0,0,L]+[0]*8; run=ma_asm(mem); hist=[]
    for k in range(30):
        x=random.randint(1,200000); hist.append(x)
        got=run(x); w=hist[-L:]; exp=sum(w)//len(w)
        if got!=exp: bad+=1
print("MA mismatches:",bad)
