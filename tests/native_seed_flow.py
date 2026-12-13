"""15.23 weapon melding: interpret local machine-code slices as DATA, never execute the game.
Resource pickers, extra weapon fields, OS locks and the save-singleton accessor have synthetic
stand-ins. The caller control flow, persisted getter/stepper, scalar seed ctor and nrand are actual
instructions from text_1523.bin. No save file/process/network access. Requires local capstone."""
from pathlib import Path
import functools, os, struct, sys
import capstone as C
from capstone import x86_const as X
DEFAULT_TEXT = Path(__file__).resolve().parent / "../../../mhw_semantic/index_final/text_1523.bin"
TEXT = Path(os.environ.get("MHW_TEXT_BIN") or DEFAULT_TEXT)
BASE=0x140000000; ORIGIN=BASE+0x1000; MASK=(1<<64)-1
UI=0x6000000000; SAVE=0x6100000000; STACK=0x6200000000; STSEED=(0x26a3fc,0x26a540,0x26a544)
CALLER=0x141105b98; END=0x141105d3c; FILTER=0x141105c56; STEP=0x14135dad0; GET=0x141355140
CTOR=0x142174ce0; SRAND=0x142174dc0; NRAND=0x142174e30
D=C.Cs(C.CS_ARCH_X86,C.CS_MODE_64);D.detail=True
DATA=TEXT.read_bytes()
# Reject a mismatch instead of silently interpreting a different build.
def sig(start,n,h):
 v=2166136261
 for c in DATA[start-ORIGIN:start-ORIGIN+n]:v=(v^c)*16777619&0xffffffff
 assert v==h,hex(start)
sig(0x141105ba0,0x196,0xc95d822b);sig(GET,0x2e,0x5ddcdb5b);sig(STEP,0xa4,0x0c02e682)
@functools.lru_cache(None)
def ins(pc):
 assert ORIGIN<=pc<ORIGIN+len(DATA)
 return next(D.disasm(DATA[pc-ORIGIN:pc-ORIGIN+15],pc,count=1))
ALIAS={}
for a in ('ax','bx','cx','dx','si','di','bp','sp'):
 for n in ('e'+a,'r'+a,a):ALIAS[n]='r'+a
for j in range(8,16):
 for suff in ('','d','w'):ALIAS['r'+str(j)+suff]='r'+str(j)
class VM:
 def __init__(self,branch,rolls,override):
  self.g={};self.x={};self.mem={};self.changed=[];self.rolls=[];self.locks=[];self.steps=[];self.seed_reads=[];self.save_writes=[]
  self.branch=branch;self.override=override;self.pc=0;self.flags=0;self.remaining=20000
  self.g.update(rdi=UI,r13=branch,rbp=0,rsp=STACK,rdx=BASE)
  self.st(UI+0x28f4,4,6);self.st(UI+0x2904,4,branch);self.st(UI+0x8858+24*branch,4,branch)
  self.st(UI+0xa678,4,rolls);self.st(BASE+0x3edec5c+16*branch,4,1701+branch);self.st(0x145013950,8,0x6600000000)
  for a,s in zip(STSEED,(0x12345678,0xfee1fbad,0x76543210)):self.st(SAVE+a,4,s)
  self.save_writes.clear()
 def ld(self,a,n):
  if a-SAVE in STSEED and self.pc in (0x14135dafb,0x14135db0b):self.seed_reads.append((self.pc,a-SAVE))
  return sum(self.mem.get(a+i,0)<<(i*8) for i in range(n))
 def st(self,a,n,v):
  for i in range(n):self.mem[a+i]=(v>>(8*i))&255
  if a-SAVE in STSEED:self.save_writes.append((self.pc,a-SAVE,v&0xffffffff))
 def reg(self,s):
  if s.startswith('xmm'):return self.x.get(s,0)
  return self.g.get(ALIAS.get(s,s),0)
 def setreg(self,s,size,v):
  v&=(1<<(size*8))-1
  if s.startswith('xmm'):self.x[s]=v;return
  nm=ALIAS.get(s,s);self.g[nm]=v if size>=4 else ((self.g.get(nm,0)&~((1<<(size*8))-1))|v)
 def addr(self,i,o):
  m=o.mem;nm=i.reg_name(m.base) if m.base else '';base=i.address+i.size if nm=='rip' else self.reg(nm)
  return (base+(self.reg(i.reg_name(m.index))*m.scale if m.index else 0)+m.disp)&MASK
 def val(self,i,o):
  if o.type==X.X86_OP_IMM:return o.imm&((1<<(o.size*8))-1)
  if o.type==X.X86_OP_REG:return self.reg(i.reg_name(o.reg))&((1<<(o.size*8))-1)
  assert o.type==X.X86_OP_MEM
  return self.ld(self.addr(i,o),o.size)
 def put(self,i,o,v):
  if o.type==X.X86_OP_REG:self.setreg(i.reg_name(o.reg),o.size,v)
  else:self.st(self.addr(i,o),o.size,v)
 def seeds(self):return tuple(self.ld(SAVE+a,4) for a in STSEED)
 def call(self,i,op):
  pc=i.address
  if op.type==X.X86_OP_MEM:
   assert pc in (0x14135daf1,0x14135db5e) and self.reg('rcx')==SAVE+8;self.locks.append(pc);return
  dst=op.imm;g=self.g
  if dst==0x142174d50: return # default ctor completely overwritten by the following native srand
  if dst==0x141b8dbb0:g['rax']=SAVE;return
  if dst in (0x1418bcfa0,0x1418bd3c0):
   # Synthetic successful selector, with a nonempty pool. Use native nrand by value as in stock.
   out1,out2,temp=self.reg('rdx'),self.reg('r8'),self.reg('r9')
   vals=[]
   for _ in range(2):g['rcx']=temp;self.run(NRAND);vals.append(g['rax'])
   self.st(out1,4,vals[0]%14);self.st(out2,4,vals[1]%1000);return
  if dst in (0x14197f950,0x14197d690):g['rax']=7;return # native per-weapon additional metadata, not a persisted seed input
  assert dst in (GET,STEP,CTOR,SRAND,NRAND), (hex(pc),hex(dst))
  if dst==STEP:
   assert (g['rcx'],g['rdx'])==(SAVE,self.branch);before=self.seeds()
  temp=g['rcx'];g['rsp']-=8;self.st(g['rsp'],8,pc+i.size);self.run(dst);g['rsp']+=8
  if dst==STEP:self.steps.append((before,self.seeds()))
  if pc==FILTER:
   assert temp==STACK+0x30
   orig=g['rax'];sub=self.override(len(self.rolls),orig) if self.override else orig
   if sub!=orig:
    self.st(temp+12,4,sub or 0x6d2b79f5);g['rax']=sub;self.changed.append(temp+12)
   self.rolls.append((orig,sub))
 def run(self,pc,stop=0):
  while pc!=stop:
   self.remaining-=1;assert self.remaining>=0
   self.pc=pc;i=ins(pc);m=i.mnemonic;o=i.operands;pc+=i.size;v=lambda j:self.val(i,o[j]);put=lambda x:self.put(i,o[0],x)
   if m in ('nop','movd','pshufd'):continue # simulated CPU deliberately takes the non-SIMD scalar loop
   if m=='ret':break
   if m in ('mov','movaps','movups'):put(v(1))
   elif m=='lea':put(self.addr(i,o[1]))
   elif m=='push':x=v(0);self.g['rsp']-=8;self.st(self.g['rsp'],8,x)
   elif m=='pop':put(self.ld(self.g['rsp'],8));self.g['rsp']+=8
   elif m in ('add','sub','xor','imul','shr','shl'):
    a,b=v(0),v(1)
    if m=='add':x=a+b
    elif m=='sub':x=a-b
    elif m=='xor':x=a^b
    elif m=='imul':x=a*b
    elif m=='shr':x=a>>b
    else:x=a<<b
    put(x)
   elif m in ('inc','dec'):put(v(0)+(1 if m=='inc' else -1))
   elif m in ('cmp','test'):
    a,b=v(0),v(1);self.flags=(a-b) if m=='cmp' else a&b
   elif m in ('jmp','jne','je','jb','jbe','jae','jl'):
    if m=='jmp' or (m=='jne' and self.flags!=0) or (m=='je' and self.flags==0) or (m in ('jb','jl') and self.flags<0) or (m=='jbe' and self.flags<=0) or (m=='jae' and self.flags>=0):pc=v(0)
   elif m=='call':self.call(i,o[0])
   else:raise AssertionError((hex(i.address),m))
def next_seed(s):
 m=0xffffffff;s^=0x665926ca;x=123456789*s&m;w=88675123*s&m;t=(x^(x<<15))&m
 return (w^t^((t^(w>>17))>>4))&m
def verify():
 cases=0;count=0
 for b in range(3):
  for n in (1,2,3):
   base=VM(b,n,None);base.run(CALLER,END)
   assert len(base.steps)==len(base.rolls)==n and not base.changed
   # Every nonempty slot-mask: all multi-slot replacements and interleaved natural results.
   for mask in range(1,1<<n):
    for raw in (0,1,0xdeadbeef):
     test=VM(b,n,lambda j,orig:(raw if mask&(1<<j) else orig));test.run(CALLER,END)
     assert test.steps==base.steps and test.seeds()==base.seeds() and len(test.save_writes)==n
     assert all(out==(raw if mask&(1<<j) else orig) for j,(orig,out) in enumerate(test.rolls))
     assert all(orig!=raw for j,(orig,out) in enumerate(test.rolls) if mask&(1<<j))
     assert test.changed==[STACK+0x30+12]*bin(mask).count('1') and [r for r,_ in test.rolls]==[r for r,_ in base.rolls]
     assert len(test.locks)==2*n and len(test.seed_reads)==n
     for (old,new),(pc,field,v) in zip(test.steps,test.save_writes):
      assert field==STSEED[b] and pc==(0x14135db3a if not b else 0x14135db53)
      assert new[b]==next_seed(old[b])==v and new[b]!=old[b]
      assert all(new[j]==old[j] for j in range(3) if j!=b)
     cases+=1;count+=n
 print(f'PASS {cases} interpreted 15.23 A/B variants; {count} slot transitions, all persisted seed trajectories equal and naturally advanced.')
if __name__=='__main__':verify()
