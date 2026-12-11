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
    target = 'Lcom/google/ux/material/libmonet/dynamiccolor/ColorSpec2021;'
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
                if methods[index] == (target, 'getTone'): code = offset
    if code is None: raise RuntimeError('ColorSpec2021.getTone code not found')
    size = u32(code+12)
    units = [u16(code+16+2*i) for i in range(size)]
    # Field names for the sget-object instructions at the polarity decision.
    fields = []
    for addr in (0x33, 0x37, 0x3d):
        if units[addr] & 255 != 0x62: raise RuntimeError('expected sget-object')
        index = units[addr+1]; pos = u32(84) + index*8
        fields.append({'address': hex(addr), 'owner': types[u16(pos)],
                       'name': strings[u32(pos+4)]})
    def nearer_a(polarity, dark):
        regs = {9: polarity, 4: int(dark)}
        pc = 0x33
        for _ in range(32):
            if pc == 0x47: return bool(regs[9])
            word = units[pc]; op = word & 255
            if op == 0x62: # sget-object
                pos = u32(84) + units[pc+1]*8
                regs[word >> 8] = strings[u32(pos+4)]; pc += 2
            elif op in (0x32, 0x33): # if-eq/if-ne
                same = regs[(word >> 8) & 15] == regs[word >> 12]
                pc += units[pc+1] if same == (op == 0x32) else 2
            elif op in (0x38, 0x39): # if-eqz/if-nez
                zero = regs[word >> 8] == 0
                pc += units[pc+1] if zero == (op == 0x38) else 2
            elif op == 0x28: pc += word >> 8 # forward goto in this slice
            elif op == 0x12: # const/4 (0 or 1 in this slice)
                regs[(word >> 8) & 15] = word >> 12; pc += 1
            else: raise RuntimeError(f'unsupported polarity opcode {op:x}')
        raise RuntimeError('polarity slice did not terminate')
    truth = {p: [nearer_a(p, False), nearer_a(p, True)] for p in
             ('DARKER', 'LIGHTER', 'RELATIVE_DARKER', 'RELATIVE_LIGHTER', 'NEARER', 'FARTHER')}
    return {'dex_sha256': hashlib.sha256(data).hexdigest(), 'class': target,
            'method': 'getTone', 'code_item_offset': code, 'registers': u16(code),
            'instruction_units': size,
            'method_insns_sha256': hashlib.sha256(data[code+16:code+16+size*2]).hexdigest(),
            'polarity_units_0033_0047': [f'{x:04x}' for x in units[0x33:0x47]],
            'polarity_fields': fields, 'nearer_a_light_dark': truth}
