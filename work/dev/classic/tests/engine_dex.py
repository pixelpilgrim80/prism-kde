"""Read-only DEX evidence, standard library only; not a Dalvik executor."""
import hashlib
import struct


def evidence(data):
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
    target = 'Lcom/google/ux/material/libmonet/dynamiccolor/ColorSpec2021$$ExternalSyntheticLambda3;'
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
                if methods[index] == (target, 'apply'): code = offset
    if code is None: raise RuntimeError('ColorSpec2021.getTone code not found')
    size = u32(code+12)
    units = [u16(code+16+2*i) for i in range(size)]
    # case 26 target = packed-switch pc 0x12 + 0x30 = 0x42.
    assert units[0x12:0x15] == [0x002b,0x0244,0]
    assert units[0x28e:0x290] == [0x30,0]
    # const-wide v19,75; if-gez v2,+10 -> move-wide/from16 v9,v19;
    # common return boxes v9. No read of an uninitialized interpolation value.
    assert units[0x7a:0x81] == [0x1318,0,0,0xc000,0x4052,0x023b,0x000a]
    assert units[0x89:0x8f] == [0x0905,0x0013,0x2071,0x65f9,0x00a9,0x000c]
    return {'code_item_offset':hex(code),'case26_pc':'0x42',
            'high_branch_pc':'0x7a..0x8f',
            'high_constant':75,'high_return_register':9,
            'dex_sha256':hashlib.sha256(data).hexdigest(),
            'method_sha256':hashlib.sha256(data[code+16:code+16+size*2]).hexdigest()}
