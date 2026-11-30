from capstone import *

md = Cs(CS_ARCH_RISCV, CS_MODE_RISCV32 | CS_MODE_RISCVC)
md.detail = True

def dec(h):
    try:
        return next(md.disasm(bytes([h & 255, h >> 8]), 0))
    except StopIteration:
        return None

def sx(v, bits):
    sign = 1 << (bits - 1)
    return (v & (sign - 1)) - sign if v & sign else v

def imm_of(ins):
    vals = [o.imm for o in ins.operands if o.type == CS_OP_IMM]
    return vals[-1] if vals else None

def check(label, mnemonic, formula, bits=None):
    bad = []
    n = 0
    for h in range(0x10000):
        ins = dec(h)
        if not ins or ins.mnemonic != mnemonic:
            continue
        want = imm_of(ins)
        if want is None:
            continue
        got = formula(h)
        if bits:
            got = sx(got, bits)
        n += 1
        if (got & 0xFFFFFFFF) != (want & 0xFFFFFFFF):
            bad.append((hex(h), got, want, ins.op_str))
    print(f'{label:12} {"OK" if not bad else "BAD":3} checked={n:5} bad={len(bad):5}')
    for b in bad[:6]:
        print('   ', b)

def jformula(h):
    return ((h >> 1) & 0x800) | ((h >> 1) & 0x300) | ((h << 2) & 0x400) | \
           ((h << 1) & 0x080) | ((h >> 1) & 0x040) | ((h << 3) & 0x020) | \
           ((h >> 7) & 0x010) | ((h >> 2) & 0x00E)

def branchformula(h):
    return ((h >> 4) & 0x100) | ((h >> 7) & 0x018) | ((h << 1) & 0x0C0) | \
           ((h << 3) & 0x020) | ((h >> 2) & 0x006)

def addi16sp(h):
    return ((h >> 3) & 0x200) | ((h << 4) & 0x180) | ((h << 1) & 0x040) | \
           ((h << 3) & 0x020) | ((h >> 2) & 0x010)

def cim(h):
    return ((h >> 7) & 0x20) | ((h >> 2) & 0x1F)

check('c.addi4spn', 'c.addi4spn', lambda h: ((h >> 1) & 0x3C0) | ((h >> 7) & 0x030) | ((h >> 2) & 0x008) | ((h >> 4) & 0x004))
check('c.lw', 'c.lw', lambda h: ((h << 1) & 0x40) | ((h >> 4) & 0x04) | ((h >> 7) & 0x38))
check('c.sw', 'c.sw', lambda h: ((h << 1) & 0x40) | ((h >> 4) & 0x04) | ((h >> 7) & 0x38))
check('c.addi', 'c.addi', cim, 6)
check('c.jal', 'c.jal', jformula, 12)
check('c.li', 'c.li', cim, 6)
check('c.addi16sp', 'c.addi16sp', addi16sp, 10)
# Capstone muestra el inmediato de c.lui antes del desplazamiento << 12,
# asi que se compara la extension de signo de 6 vs 20 bits.
bad_lui = []
n_lui = 0
for h in range(0x10000):
    ins = dec(h)
    if not ins or ins.mnemonic != 'c.lui':
        continue
    want_raw = imm_of(ins)
    if want_raw is None:
        continue
    got = sx(cim(h), 6)
    want = sx(want_raw, 20)
    n_lui += 1
    if got != want:
        bad_lui.append((hex(h), got, want, ins.op_str))
print(f'{"c.lui":12} {"OK" if not bad_lui else "BAD":3} checked={n_lui:5} bad={len(bad_lui):5}')
for b in bad_lui[:6]:
    print('   ', b)
check('c.srli', 'c.srli', lambda h: ((h >> 7) & 0x20) | ((h >> 2) & 0x1F))
check('c.srai', 'c.srai', lambda h: ((h >> 7) & 0x20) | ((h >> 2) & 0x1F))
check('c.andi', 'c.andi', lambda h: sx(cim(h), 6), None)
check('c.sub', 'c.sub', None)
check('c.j', 'c.j', jformula, 12)
check('c.beqz', 'c.beqz', branchformula, 9)
check('c.bnez', 'c.bnez', branchformula, 9)
check('c.slli', 'c.slli', lambda h: ((h >> 7) & 0x20) | ((h >> 2) & 0x1F))
check('c.lwsp', 'c.lwsp', lambda h: ((h & 0x000C) << 4) | ((h >> 2) & 0x1C) | ((h >> 7) & 0x20))
check('c.swsp', 'c.swsp', lambda h: ((h >> 1) & 0xC0) | ((h >> 7) & 0x3C))
