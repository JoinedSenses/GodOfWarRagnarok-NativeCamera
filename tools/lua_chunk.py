"""Local parser for the supported float-based Lua 5.2 chunk."""
import struct

U32=lambda n: struct.pack('<I',n)
HEADER=bytes.fromhex("1b4c7561520001040804040019930d0a1a0a")
OFFSET=0x5125f45
SIZE=549874
WAD_SHA="c82253c2c376af3bc8f246636c74181df826c7702df299caea5b5d556bf3539a"
OP="MOVE LOADK LOADKX LOADBOOL LOADNIL GETUPVAL GETTABUP GETTABLE SETTABUP SETUPVAL SETTABLE NEWTABLE SELF ADD SUB MUL DIV MOD POW UNM NOT LEN CONCAT JMP EQ LT LE TEST TESTSET CALL TAILCALL RETURN FORLOOP FORPREP TFORCALL TFORLOOP SETLIST CLOSURE VARARG EXTRAARG".split()
def fnv(b):
    h=14695981039346656037
    for x in b: h=((h^x)*1099511628211)&0xffffffffffffffff
    return h

class Reader:
    def __init__(self,b): self.b=b; self.pos=0
    def take(self,n):
        if self.pos+n>len(self.b): raise ValueError("Truncated Lua chunk")
        v=self.b[self.pos:self.pos+n]; self.pos+=n; return v
    def u8(self): return self.take(1)[0]
    def u32(self): return struct.unpack('<I',self.take(4))[0]
    def string(self):
        n=struct.unpack('<Q',self.take(8))[0]
        return self.take(n)
    def constant(self):
        t=self.u8()
        if t==0: return None
        if t==1: return bool(self.u8())
        if t==3: return struct.unpack('<f',self.take(4))[0]
        if t==4: return self.string()[:-1].decode('utf8', 'replace')
        raise ValueError("Unsupported constant tag")
    def function(self):
        p={'start':self.pos}
        p['function_header']=self.take(10); p['stack']=self.u8()
        p['code_count']=self.pos; n=self.u32()
        p['code_start']=self.pos; p['code']=list(struct.unpack('<%dI'%n,self.take(4*n)))
        p['const_count']=self.pos
        p['const']=[self.constant() for _ in range(self.u32())]
        p['const_end']=self.pos
        p['proto_count']=self.pos; p['protos']=[self.function() for _ in range(self.u32())]
        p['proto_end']=self.pos; p['upvalues']=[tuple(self.take(2)) for _ in range(self.u32())]; self.string()
        p['line_count']=self.pos; n=self.u32()
        p['lines']=list(struct.unpack('<%dI'%n,self.take(4*n)))
        p['line_end']=self.pos
        for _ in range(self.u32()): self.string(); self.take(8)
        p['upnames']=[self.string().rstrip(b'\0').decode() for _ in range(self.u32())]
        return p
    def chunk(self):
        assert self.take(18)==HEADER
        p=self.function()
        assert self.pos==len(self.b)
        return p

def encode_constant(x):
    if isinstance(x,str):
        s=x.encode()+b'\0'
        return b'\x04'+struct.pack('<Q',len(s))+s
    return b'\x03'+struct.pack('<f',float(x))

