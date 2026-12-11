"""Read-only DEX evidence, standard library only; not a Dalvik executor."""
import hashlib
import struct


def method_code(data, class_name, method_name="apply"):
    def u16(p): return struct.unpack_from('<H', data, p)[0]
    def u32(p): return struct.unpack_from('<I', data, p)[0]
    def leb(p):
        value = shift = 0
        while True:
            b = data[p]; p += 1
            value |= (b & 127) << shift
            if b < 128: return value, p
            shift += 7
    strings = []
    for i in range(u32(56)):
        start = u32(u32(60) + 4*i)
        _, start = leb(start)
        # All identifiers used below are ASCII, so modified UTF-8 is immaterial.
        strings.append(data[start:data.index(b'\0', start)].decode('utf-8', errors='replace'))
    types = [strings[u32(u32(68) + 4*i)] for i in range(u32(64))]
    methods = []
    for i in range(u32(88)):
        pos = u32(92) + 8*i
        methods.append((types[u16(pos)], strings[u32(pos+4)]))
    target = 'Lcom/google/ux/material/libmonet/dynamiccolor/'+class_name+';'
    code = None
    for i in range(u32(96)):
        pos = u32(100) + 32*i
        if types[u32(pos)] != target: continue
        pos = u32(pos+24)
        sizes = []
        for _ in range(4):
            n, pos = leb(pos); sizes.append(n)
        for _ in range(sizes[0] + sizes[1]):
            _, pos = leb(pos); _, pos = leb(pos)
        for count in sizes[2:]:
            index = 0
            for _ in range(count):
                diff, pos = leb(pos); index += diff
                _, pos = leb(pos); offset, pos = leb(pos)
                if methods[index] == (target, method_name): code = offset
    if code is None: raise RuntimeError('ColorSpec2021.getTone code not found')
    size = u32(code+12)
    units = [u16(code+16+2*i) for i in range(size)]
    fields=[]
    for i in range(u32(80)):
        p=u32(84)+i*8;fields.append(strings[u32(p+4)])
    return {'offset':code,'registers':u16(code),'fields':fields,'methods':methods,'units':units,'method_sha256':hashlib.sha256(data[code+16:code+16+size*2]).hexdigest()}

# Restricted evidence interpreter for the nine dependency-free 2021 surface
# tone callbacks only. Not a VM, not linked into the engine; unknown opcodes fail.
SURFACES={
    'surface':(13,20),'background':(3,18),'surface_dim':(3,26),
    'surface_bright':(6,15),'surface_container':(3,13),
    'surface_container_high':(1,13),'surface_container_highest':(1,20),
    'surface_container_low':(13,24),'surface_container_lowest':(6,19)}
def surface_tone(method,case,dark,contrast):
    import math
    u=method['units'];registers=method['registers'];fields=method['fields'];methods=method['methods']
    regs={registers-2:{'$r8$classId':case},registers-1:{'isDark':dark,'contrastLevel':contrast}}
    pc=0;last=None
    def signed(x,n):return x-(1<<n) if x&(1<<(n-1)) else x
    def double(bits):return struct.unpack('<d',struct.pack('<Q',bits&((1<<64)-1)))[0]
    for _ in range(1000):
        w=u[pc];op=w&255;a=w>>8;b=a>>4;a4=a&15
        if op in (0x08,0x05):regs[a]=regs[u[pc+1]];pc+=2
        elif op in (0x04,0x07):regs[a4]=regs[b];pc+=1
        elif op in (0x0a,0x0b,0x0c):regs[a]=last;pc+=1
        elif op==0x11:return regs[a]
        elif op==0x12:regs[a4]=signed(b,4);pc+=1
        elif op==0x13:regs[a]=signed(u[pc+1],16);pc+=2
        elif op==0x16:regs[a]=double(signed(u[pc+1],16));pc+=2
        elif op==0x18:regs[a]=double(sum(u[pc+i+1]<<(16*i) for i in range(4)));pc+=5
        elif op==0x19:regs[a]=double(u[pc+1]<<48);pc+=2
        elif op==0x1f:pc+=2
        elif op in (0x52,0x53,0x55):regs[a4]=regs[b][fields[u[pc+1]]];pc+=2
        elif op==0x62:regs[a]=fields[u[pc+1]];pc+=2
        elif op==0x2b:
            table=pc+signed(u[pc+1]+(u[pc+2]<<16),32);assert u[table]==0x100
            first=signed(u[table+2]+(u[table+3]<<16),32);index=regs[a]-first
            pc+=signed(u[table+4+2*index]+(u[table+5+2*index]<<16),32) if 0<=index<u[table+1] else 3
        elif op in (0x2f,0x30):
            x,y=regs[u[pc+1]&255],regs[u[pc+1]>>8];regs[a]=(x>y)-(x<y);pc+=2
        elif 0x32<=op<=0x3d:
            x=regs[a4] if op<0x38 else regs[a];y=regs[b] if op<0x38 else 0
            conditions=[x==y,x!=y,x<y,x>=y,x>y,x<=y]
            pc+=signed(u[pc+1],16) if conditions[(op-0x32)%6] else 2
        elif op==0x28:pc+=signed(a,8)
        elif op==0x29:pc+=signed(u[pc+1],16)
        elif op in (0x71,0x77):
            owner,name=methods[u[pc+1]];first=(u[pc+2]&15) if op==0x71 else u[pc+2]
            if name=='valueOf':last=regs[first]
            elif name=='lerp':
                x,y,t=regs[first],regs[first+2],regs[first+4];last=t*y+(1.0-t)*x
            else:raise RuntimeError('unexpected surface invoke '+name)
            pc+=3
        elif op in (0xab,0xac,0xad,0xae):
            x,y=regs[u[pc+1]&255],regs[u[pc+1]>>8];regs[a]=[lambda:x+y,lambda:x-y,lambda:x*y,lambda:x/y][op-0xab]();pc+=2
        elif op in (0xcb,0xcc,0xcd,0xce):
            x,y=regs[a4],regs[b];regs[a4]=[lambda:x+y,lambda:x-y,lambda:x*y,lambda:x/y][op-0xcb]();pc+=1
        else:raise RuntimeError(f'unsupported surface opcode {op:x} at {pc:x}')
    raise RuntimeError('surface evidence did not terminate')

def verify_repairs(data):
    # The Fidelity loop's two short exits go to the actual return, not back to
    # its head. Primary2025's non-yellow/non-cyan path uses initial T98.
    a=method_code(data,'ColorSpec2021$$ExternalSyntheticLambda11');u=a['units']
    assert u[0x1ca:0x1ce]==[0x0b3d,3,0x0f28,0x57cc]
    assert u[0x1d9:0x1dd]==[0x073b,4,0xd704,0x1f28]
    assert u[0x1fb:0x200]==[0x2071,0x65f9,0x0087,0x000c,0x0011]
    b=method_code(data,'ColorSpec2025$$ExternalSyntheticLambda2');u=b['units']
    assert u[0x33a:0x345]==[0x3e04,0x0b28,0xb053,0x6df1,0x2071,0x6548,0x0010,0x000a,0x0038,0xfff8,0x0e19]
    # global v3 = 98 is confirmed in the method preamble.
    assert [0x0318,0,0,0x8000,0x4058] == u[4:9]
    return {'secondary_fidelity':{'offset':a['offset'],'method_sha256':a['method_sha256'],'exit_pc':'0x1db -> 0x1fb'},'primary_2025':{'offset':b['offset'],'method_sha256':b['method_sha256'],'join_pc':'0x342 -> 0x33a; v3 T98'}}
