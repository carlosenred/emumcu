#!/usr/bin/env python3
"""Genera un firmware Xtensa LX6 minimo para probar esp32w.exe.

El firmware no usa toolchain Xtensa: ensambla a mano las instrucciones que
necesita el emulador (L32R, MOVI, S32I, ADDI.N, BNEZ). Escribe GPIO2 alto y
bajo con un retardo por软件 de ~1 s cuando el nucleo corre a 1 MHz.

Salidas (alternativa al firmware ensamblado con xtensa-esp32-elf-gcc):
  blink_gpio2_py.bin  - literal + codigo, cargable en 0x400D0000
  blink_gpio2_py.elf  - ELF32 Xtensa con simbolos setup/loop/app_main
  blink_gpio2_py.lst  - listado legible para depuracion
"""

import struct
from pathlib import Path

BASE = 0x400D0000
GPIO_OUT_REG = 0x3FF44004
CLOCK_HZ = 400_000
INNER = 2000
OUTER = 100

# --- ensamblador minimo -------------------------------------------------------
def u32le(v: int) -> bytes:
    return struct.pack("<I", v & 0xFFFFFFFF)

def imm12(v: int) -> int:
    if not -2048 <= v <= 2047:
        raise ValueError(f"MOVI fuera de rango: {v}")
    return v & 0xFFF

def movi(at: int, value: int) -> bytes:
    """MOVI at, value -> op0=2, r=0xA, imm12 repartido en s[3:0]|imm8."""
    v = imm12(value)
    s = (v >> 8) & 0xF
    imm8 = v & 0xFF
    insn = 0x2 | (at << 4) | (s << 8) | (0xA << 12) | (imm8 << 16)
    return insn.to_bytes(3, "little")

def l32r(at: int, literal_addr: int, pc: int) -> bytes:
    """L32R at, literal. Base = (pc+3)&~3; offset siempre negativo en Xtensa."""
    base = (pc + 3) & ~3
    delta = literal_addr - base
    if delta % 4 or delta > 0 or delta < -0x40000:
        raise ValueError(f"L32R fuera de rango: pc={pc:#x} lit={literal_addr:#x}")
    imm16 = 0x10000 + (delta >> 2)
    insn = 0x1 | (at << 4) | (imm16 << 8)
    return insn.to_bytes(3, "little")

def s32i(value_reg: int, base_reg: int, off_words: int) -> bytes:
    if not 0 <= off_words <= 255:
        raise ValueError("S32I offset fuera de rango")
    insn = 0x2 | (value_reg << 4) | (base_reg << 8) | (0x6 << 12) | (off_words << 16)
    return insn.to_bytes(3, "little")

def addin(dst: int, src: int, imm: int) -> bytes:
    """ADDI.N de 16 bits; t=0 significa -1."""
    if imm != -1:
        raise ValueError("Este generador solo usa ADDI.N -1")
    insn = 0xB | (dst << 4) | (src << 8) | (0 << 12)
    return insn.to_bytes(2, "little")

def bnez(reg: int, target: int, pc: int) -> bytes:
    """BNEZ de 12 bits. El hardware calcula target = pc + 4 + off."""
    off = target - (pc + 4)
    if not -2048 <= off <= 2047:
        raise ValueError(f"BNEZ fuera de rango: pc={pc:#x} target={target:#x}")
    insn = 0x6 | (0x1 << 4) | (0x1 << 6) | (reg << 8) | ((off & 0xFFF) << 12)
    return insn.to_bytes(3, "little")

# --- programa -----------------------------------------------------------------
# Layout del .bin: [0] literal de 4 bytes, [4] codigo. Entrada = BASE+4.
code = bytearray()
labels = {}
insns = []

def emit(name: str, data: bytes) -> None:
    at = BASE + 4 + len(code)
    if name:
        labels[name] = at  # direccion absoluta de la etiqueta
    insns.append((at, data))
    code.extend(data)

def here() -> int:
    return BASE + 4 + len(code)

code_pc = BASE + 4
emit("start", l32r(2, BASE, code_pc))                 # a2 = GPIO_OUT_REG
emit(None, movi(3, 4))                                # a3 = bit GPIO2
emit("delay_hi_ready", movi(6, OUTER))                # a6 = contador externo
emit("high", s32i(3, 2, 0))                           # GPIO2 = 1
emit("inner1", movi(5, INNER))                        # a5 = contador interno
emit("loop1", addin(5, 5, -1))
emit(None, bnez(5, labels["loop1"], here()))
emit(None, addin(6, 6, -1))
emit(None, bnez(6, labels["inner1"], here()))
emit("low", movi(3, 0))
emit(None, s32i(3, 2, 0))                             # GPIO2 = 0
emit("delay_lo_ready", movi(6, OUTER))
emit("inner2", movi(5, INNER))
emit("loop2", addin(5, 5, -1))
emit(None, bnez(5, labels["loop2"], here()))
emit(None, addin(6, 6, -1))
emit(None, bnez(6, labels["inner2"], here()))
emit(None, movi(3, 4))
emit(None, bnez(3, labels["start"], here()))

payload = u32le(GPIO_OUT_REG) + bytes(code)
entry = BASE + 4

out = Path(__file__).resolve().parent
(out / "blink_gpio2_py.bin").write_bytes(payload)

# --- ELF32 --------------------------------------------------------------------
EHDR = 52
PHDR = 32
SHDR = 40
SYMENT = 16

shstr = b"\0.text\0.symtab\0.strtab\0.shstrtab\0"
sh_text = 1
sh_symtab = 2
sh_strtab = 3
sh_shstrtab = 4

symnames = [b"", b"setup", b"loop", b"app_main", b"gpio_out_addr"]
strtab = b"\0"
symoffs = []
for n in symnames:
    symoffs.append(len(strtab))
    strtab += n + b"\0"

symbols = bytearray()
# st_name, st_value, st_size, st_info, st_other, st_shndx
symbols += struct.pack("<IIIBBH", 0, 0, 0, 0, 0, 0)
symbols += struct.pack("<IIIBBH", symoffs[1], entry, len(code), 0x12, 0, sh_text)
symbols += struct.pack("<IIIBBH", symoffs[2], entry, len(code), 0x12, 0, sh_text)
symbols += struct.pack("<IIIBBH", symoffs[3], entry, len(code), 0x12, 0, sh_text)
symbols += struct.pack("<IIIBBH", symoffs[4], BASE, 4, 0x11, 0, sh_text)

phoff = EHDR
text_off = phoff + PHDR
code_off = text_off + 4       # el primer dword del payload es el literal
sym_off = text_off + len(payload)
str_off = sym_off + len(symbols)
shstr_off = str_off + len(strtab)
shoff = (shstr_off + len(shstr) + 3) & ~3

ehdr = struct.pack(
    "<16sHHIIIIIHHHHHH",
    b"\x7fELF\x01\x01\x01" + b"\0" * 9,
    2,       # ET_EXEC
    94,      # EM_XTENSA
    1,       # EV_CURRENT
    entry,
    phoff,
    shoff,
    0,       # flags
    EHDR,
    PHDR,
    1,       # e_phnum
    SHDR,
    5,       # e_shnum (null + 4)
    sh_shstrtab,
)

phdr = struct.pack(
    "<IIIIIIII",
    1,                 # PT_LOAD
    0,                 # offset
    BASE,              # vaddr
    BASE,              # paddr
    len(payload),      # filesz
    len(payload) + 4096,  # memsz (stack simple)
    5,                 # R|X
    4,
)

sections = [
    (0, 0, 0, 0, 0, 0, 0),                                          # null (no usado)
    (1, 1, 0x6, BASE, code_off, len(code), 0, 0, 4),                 # .text
    (2, 2, 0, 0, sym_off, len(symbols), sh_strtab, 1, 4),             # .symtab
    (3, 3, 0, 0, str_off, len(strtab), 0, 0, 1),                     # .strtab
    (4, 4, 0, 0, shstr_off, len(shstr), 0, 0, 1),                    # .shstrtab
]

elf = bytearray(ehdr + phdr + payload + symbols + strtab + shstr)
elf.extend(b"\0" * (shoff - len(elf)))
for i, sec in enumerate(sections):
    if i == 0:
        elf.extend(struct.pack("<IIIIIIIIII", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0))
    else:
        name, typ, flags, addr, off, size, link, info, align = sec
        # El nombre va en .shstrtab; calculamos el offset real.
        needle = shstr.split(b"\0")[name] if name < len(shstr.split(b"\0")) else b""
        name_off = shstr.find(needle + b"\0") if needle else 0
        elf.extend(struct.pack("<IIIIIIIIII", name_off, typ, flags, addr, off,
                               size, link, info, align, SYMENT if typ == 2 else 0))
(out / "blink_gpio2_py.elf").write_bytes(bytes(elf))

# --- listado -------------------------------------------------------------------
def sext(v: int, bits: int) -> int:
    m = 1 << (bits - 1)
    return ((v ^ m) - m)

lines = [
    "; firmware sintetico para esp32w.exe",
    f"; BASE      = {BASE:#010x}",
    f"; ENTRY     = {entry:#010x}",
    f"; GPIO_OUT  = {GPIO_OUT_REG:#010x}",
    f"; CLOCK_HZ  = {CLOCK_HZ}",
    f"; INNER     = {INNER}",
    f"; OUTER     = {OUTER}",
    f"; retardo  ~= {INNER * OUTER * 2 / CLOCK_HZ:.3f} s por nivel",
    "",
]

for pc, raw in insns:
    if len(raw) == 2:
        insn = int.from_bytes(raw, "little")
        dst = (insn >> 4) & 0xF
        src = (insn >> 8) & 0xF
        imm = -1 if ((insn >> 12) & 0xF) == 0 else ((insn >> 12) & 0xF)
        lines.append(f"{pc:08x}:    {insn:04x}     addi.n a{dst}, a{src}, {imm}")
        continue
    insn = int.from_bytes(raw, "little")
    op0 = insn & 0xF
    t = (insn >> 4) & 0xF
    s = (insn >> 8) & 0xF
    r = (insn >> 12) & 0xF
    if op0 == 1:
        txt = f"l32r   a{t}, {BASE:#010x}"
    elif op0 == 2 and r == 0xA:
        val = sext((insn & 0xF00) | ((insn >> 16) & 0xFF), 12)
        txt = f"movi   a{t}, {val}"
    elif op0 == 2 and r == 0x6:
        txt = f"s32i   a{t}, a{s}, {((insn >> 16) & 0xFF) * 4}"
    elif op0 == 6:
        off12 = sext((insn >> 12) & 0xFFF, 12)
        txt = f"bnez   a{s}, {pc + 4 + off12:#010x} (off {off12})"
    else:
        txt = f"? op0={op0:x} raw={insn:06x}"
    lines.append(f"{pc:08x}:  {insn:06x}  {txt}")

(out / "blink_gpio2_py.lst").write_text("\n".join(lines) + "\n", encoding="utf-8")
print(f"Generado: blink_gpio2_py.bin ({len(payload)} bytes), blink_gpio2_py.elf, blink_gpio2_py.lst")
print(f"Entrada {entry:#010x}, GPIO2 toggles cada ~{INNER * OUTER * 2 / CLOCK_HZ:.3f} s a {CLOCK_HZ} Hz")
