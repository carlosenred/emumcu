#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>

struct PIC16F84 {
    static constexpr uint16_t FLASH_SIZE  = 1024;
    static constexpr uint16_t RAM_SIZE    = 256;
    static constexpr uint16_t EEPROM_SIZE = 64;

    static constexpr uint8_t INDF    = 0x00;
    static constexpr uint8_t TMR0    = 0x01;
    static constexpr uint8_t PCL     = 0x02;
    static constexpr uint8_t STATUS  = 0x03;
    static constexpr uint8_t FSR     = 0x04;
    static constexpr uint8_t PORTA   = 0x05;
    static constexpr uint8_t PORTB   = 0x06;
    static constexpr uint8_t EEDATA  = 0x08;
    static constexpr uint8_t EEADR   = 0x09;
    static constexpr uint8_t PCLATH  = 0x0A;
    static constexpr uint8_t INTCON  = 0x0B;
    static constexpr uint8_t OPT_REG = 0x81;
    static constexpr uint8_t TRISA   = 0x85;
    static constexpr uint8_t TRISB   = 0x86;
    static constexpr uint8_t EECON1  = 0x88;
    static constexpr uint8_t EECON2  = 0x89;

    static constexpr uint8_t BIT_C  = 0x01;
    static constexpr uint8_t BIT_DC = 0x02;
    static constexpr uint8_t BIT_Z  = 0x04;
    static constexpr uint8_t BIT_PD = 0x08;
    static constexpr uint8_t BIT_TO = 0x10;

    uint16_t flash[FLASH_SIZE];
    bool     breakpoints[FLASH_SIZE];
    uint8_t  ram[RAM_SIZE];
    uint8_t  eeprom[EEPROM_SIZE];
    uint16_t configWord = 0x3FFF; // 0x2007
    std::string lastLoadError; // motivo por el que se rechazo el ultimo HEX

    uint16_t stack[8];
    uint8_t  sp = 0;
    uint8_t  stackDepth = 0;
    bool     stackOverflow = false;

    uint16_t pc = 0;
    uint8_t  w  = 0;
    uint64_t cycles = 0;

    uint8_t  extPorta = 0;
    uint8_t  extPortb = 0;
    uint8_t  prevPortbPins = 0;
    uint16_t prescalerCount = 0;
    uint8_t  tmr0Inhibit = 0;
    uint8_t  eeUnlockStep = 0;
    bool     hasProgram = false;

    // Watchdog Timer (periodo nominal ~18 ms)
    double   wdtAccumMs = 0.0;
    bool     wdtTriggeredFlag = false;
    bool     wdtJustReset = false; // el WDT disparo dentro del step actual
    bool     sleeping = false;     // SLEEP detiene el fetch de instrucciones

    PIC16F84() {
        std::memset(breakpoints, 0, sizeof(breakpoints));
        std::memset(eeprom, 0xFF, sizeof(eeprom));
        fullReset();
    }

    void fullReset() {
        // memset(flash, 0x3FFF, ...) es incorrecto: rellena BYTES con 0xFF,
        // dejando 0xFFFF en vez de la instruccion borrada 0x3FFF.
        for (uint16_t i = 0; i < FLASH_SIZE; ++i) flash[i] = 0x3FFFu;
        std::memset(eeprom, 0xFF, sizeof(eeprom));
        configWord = 0x3FFF;
        hasProgram = false;
        powerOnResetKeepFlashAndEeprom();
    }

    void powerOnResetKeepFlashAndEeprom() {
        std::memset(ram, 0, sizeof(ram));
        std::memset(stack, 0, sizeof(stack));
        sp = 0;
        stackDepth = 0;
        stackOverflow = false;
        pc = 0;
        w  = 0;
        cycles = 0;
        extPorta = 0;
        extPortb = 0;
        prescalerCount = 0;
        tmr0Inhibit = 0;
        eeUnlockStep = 0;
        wdtAccumMs = 0.0;
        wdtTriggeredFlag = false;
        wdtJustReset = false;
        sleeping = false;

        ram[STATUS]  = BIT_PD | BIT_TO; // POR: TO=1, PD=1
        ram[OPT_REG] = 0xFF;
        ram[TRISA]   = 0x1F;
        ram[TRISB]   = 0xFF;
        prevPortbPins = readPortBPins();
    }

    void wdtReset() {
        // En hardware real: WDT Reset pone TO=0, PD=1, reinicia PC=0 y TRIS=1, conservando RAM y EEPROM
        std::memset(stack, 0, sizeof(stack));
        sp = 0;
        stackDepth = 0;
        stackOverflow = false;
        pc = 0;
        prescalerCount = 0;
        tmr0Inhibit = 0;
        eeUnlockStep = 0;
        wdtAccumMs = 0.0;
        wdtTriggeredFlag = true;
        wdtJustReset = true;
        sleeping = false;

        ram[PCL]     = 0x00;
        ram[PCLATH]  = 0x00;
        ram[INTCON] &= 0x01; // Solo RBIF se conserva en WDT reset
        ram[OPT_REG] = 0xFF;
        ram[TRISA]   = 0x1F;
        ram[TRISB]   = 0xFF;
        ram[EECON1] &= 0x10; // Conserva EEIF
        ram[STATUS]  = (ram[STATUS] & 0x07) | BIT_PD; // TO = 0, PD = 1
    }

    bool isWdtEnabled() const {
        return (configWord & 0x0004) != 0; // Bit 2 de CONFIG = WDTE
    }

    bool isPwrteEnabled() const {
        return (configWord & 0x0008) == 0; // Bit 3 de CONFIG = /PWRTE (0 = activo)
    }

    bool isCodeProtected() const {
        return (configWord & 0x0010) == 0; // Bit 4 de CONFIG = /CP
    }

    const char* foscModeName() const {
        switch (configWord & 0x0003) {
            case 0: return "LP";
            case 1: return "XT";
            case 2: return "HS";
            default: return "RC";
        }
    }

    uint8_t rp0() const {
        return (ram[STATUS] & 0x20) ? 0x80 : 0x00;
    }

    uint8_t readPortAPins() const {
        uint8_t tris = ram[TRISA] & 0x1F;
        return ((ram[PORTA] & ~tris) | (extPorta & tris)) & 0x1F;
    }

    uint8_t readPortBPins() const {
        uint8_t tris = ram[TRISB];
        return (ram[PORTB] & ~tris) | (extPortb & tris);
    }

    void setExternalInput(bool isPortB, int bit, bool high) {
        uint8_t mask = static_cast<uint8_t>(1u << bit);
        uint8_t oldB = readPortBPins();
        uint8_t oldA = readPortAPins();

        if (isPortB) {
            if (high) extPortb |= mask;
            else extPortb &= ~mask;
        } else {
            if (high) extPorta |= mask;
            else extPorta &= ~mask;
        }

        uint8_t newB = readPortBPins();
        if (((oldB ^ newB) & 0x01) != 0) {
            bool risingEdge = (ram[OPT_REG] & 0x40) != 0;
            bool isRising   = (newB & 0x01) != 0;
            if (risingEdge == isRising) {
                ram[INTCON] |= 0x02;
            }
        }
        // RBIF: cambio en RB4..RB7 configurados como entrada.
        uint8_t cambiaron = static_cast<uint8_t>((oldB ^ newB) & 0xF0u);
        if ((cambiaron & (ram[TRISB] & 0xF0u)) != 0u) {
            ram[INTCON] |= 0x01;
        }

        // RA4/T0CKI: flanco segun T0SE (OPTION<4>) con T0CS=1 (OPTION<5>).
        uint8_t newA = readPortAPins();
        if (!isPortB && bit == 4 && (ram[OPT_REG] & 0x20u) != 0u &&
            ((oldA ^ newA) & 0x10u) != 0u && tmr0Inhibit == 0u) {
            bool rising = (ram[OPT_REG] & 0x10u) == 0u;
            bool isRising = (newA & 0x10u) != 0u;
            if (rising == isRising) clockTmr0();
        }
        prevPortbPins = newB;
    }

    uint16_t effectiveAddr(uint8_t f7) const {
        if (f7 == 0x00) {
            uint8_t fsrVal = ram[FSR];
            if ((fsrVal & 0x7F) == 0x00) return 0x00;
            return (fsrVal & 0x7F) | ((fsrVal & 0x80) ? 0x80 : 0x00);
        }
        if (f7 == PCL || f7 == STATUS || f7 == FSR || f7 == PCLATH || f7 == INTCON) {
            return f7;
        }
        if (f7 >= 0x0C && f7 <= 0x4F) {
            return f7;
        }
        return (f7 & 0x7F) | rp0();
    }

    uint8_t readReg(uint8_t f7) const {
        uint16_t addr = effectiveAddr(f7);
        if (addr == INDF) return 0;
        if (addr == PORTA) return readPortAPins();
        if (addr == PORTB) return readPortBPins();
        if (addr == EECON2) return 0;
        return ram[addr & 0xFF];
    }

    void writeReg(uint8_t f7, uint8_t val) {
        uint16_t addr = effectiveAddr(f7);
        if (addr == INDF) return;
        if (addr == TMR0) {
            ram[TMR0] = val;
            if ((ram[OPT_REG] & 0x08) == 0) {
                prescalerCount = 0;
            }
            tmr0Inhibit = 2;
            return;
        }
        if (addr == PCL) {
            // Al escribir PCL, PCLATH<4:0> reemplaza PC<12:8>. En el 16F84A
            // solo importan los 2 bits bajos porque la flash es de 1K.
            pc = static_cast<uint16_t>((((ram[PCLATH] & 0x1Fu) << 8) | val) & 0x03FFu);
            ram[PCL] = pc & 0xFF;
            return;
        }
        if (addr == STATUS) {
            // TO(4) y PD(3) son solo lectura.
            ram[STATUS] = static_cast<uint8_t>((ram[STATUS] & 0x18u) | (val & ~0x18u));
            return;
        }
        if (addr == OPT_REG) {
            ram[OPT_REG] = val;
            if ((val & 0x08u) == 0u) prescalerCount = 0; // PSA=0 -> prescaler a TMR0
            return;
        }
        if (addr == PORTA) {
            ram[PORTA] = val & 0x1F;
            return;
        }
        if (addr == TRISA) {
            ram[TRISA] = val & 0x1F;
            return;
        }
        if (addr == EEADR) {
            ram[EEADR] = val & 0x3F;
            return;
        }
        if (addr == EECON2) {
            if (val == 0x55) eeUnlockStep = 1;
            else if (val == 0xAA && eeUnlockStep == 1) eeUnlockStep = 2;
            else eeUnlockStep = 0;
            return;
        }
        if (addr == EECON1) {
            // EEIF (bit 4) debe poder limpiarse por software.
            ram[EECON1] = static_cast<uint8_t>(val & 0x1Fu);
            if ((val & 0x01) != 0) {
                ram[EEDATA] = eeprom[ram[EEADR] & 0x3F];
                ram[EECON1] &= ~0x01;
            }
            if ((val & 0x02) != 0 && (val & 0x04) != 0 && eeUnlockStep == 2) {
                eeprom[ram[EEADR] & 0x3F] = ram[EEDATA];
                ram[EECON1] &= ~0x02;
                ram[EECON1] |= 0x10;
            }
            eeUnlockStep = 0;
            return;
        }
        ram[addr & 0xFF] = val;
    }

    void setZ(uint8_t val) {
        if (val == 0) ram[STATUS] |= BIT_Z;
        else ram[STATUS] &= ~BIT_Z;
    }

    void setAddFlags(uint8_t a, uint8_t b, uint16_t sum) {
        if (sum > 0xFF) ram[STATUS] |= BIT_C;
        else ram[STATUS] &= ~BIT_C;

        if (((a & 0x0F) + (b & 0x0F)) > 0x0F) ram[STATUS] |= BIT_DC;
        else ram[STATUS] &= ~BIT_DC;

        setZ(static_cast<uint8_t>(sum & 0xFF));
    }

    void setSubFlags(uint8_t fVal, uint8_t wVal) {
        if (fVal >= wVal) ram[STATUS] |= BIT_C;
        else ram[STATUS] &= ~BIT_C;

        if ((fVal & 0x0F) >= (wVal & 0x0F)) ram[STATUS] |= BIT_DC;
        else ram[STATUS] &= ~BIT_DC;

        setZ(static_cast<uint8_t>(fVal - wVal));
    }

    void pushStack(uint16_t addr) {
        if (stackDepth >= 8) {
            stackOverflow = true;
        } else {
            stackDepth++;
        }
        stack[sp & 0x07] = addr & 0x1FFF;
        sp = (sp + 1) & 0x07;
    }

    uint16_t popStack() {
        if (stackDepth > 0) {
            stackDepth--;
        }
        sp = (sp + 7) & 0x07;
        return stack[sp & 0x07];
    }

    void storeByteOp(uint8_t f7, bool toF, uint8_t res) {
        if (!toF) { w = res; return; }
        if (f7 == STATUS) {
            // Los flag Z/DC/C ya fueron calculados por setZ/setAddFlags/
            // setSubFlags; el resultado ALU no debe sobrescribirlos.
            uint8_t flags = ram[STATUS] & 0x07u;
            writeReg(STATUS, static_cast<uint8_t>((ram[STATUS] & 0x07u) |
                                                  (res & ~0x07u)));
            ram[STATUS] = static_cast<uint8_t>((ram[STATUS] & ~0x07u) | flags);
            return;
        }
        writeReg(f7, res);
    }

    // Un flanco/reloj de TMR0 con el prescaler que corresponda.
    void clockTmr0() {
        bool psaWdt = (ram[OPT_REG] & 0x08) != 0;
        if (psaWdt) {
            if (ram[TMR0] == 0xFF) ram[INTCON] |= 0x04;
            ram[TMR0]++;
            return;
        }
        uint8_t psBits = ram[OPT_REG] & 0x07;
        uint16_t div   = static_cast<uint16_t>(1u << (psBits + 1)); // 1:2 .. 1:256
        prescalerCount++;
        if (prescalerCount >= div) {
            prescalerCount = 0;
            if (ram[TMR0] == 0xFF) ram[INTCON] |= 0x04;
            ram[TMR0]++;
        }
    }

    void tickCycle(double fcyHz) {
        cycles++;

        // Avance del Watchdog Timer si WDTE=1
        if (isWdtEnabled() && fcyHz > 0.0) {
            double cycleMs = 1000.0 / fcyHz;
            wdtAccumMs += cycleMs;
            bool psaWdt = (ram[OPT_REG] & 0x08) != 0;
            uint16_t wdtDiv = psaWdt ? static_cast<uint16_t>(1u << (ram[OPT_REG] & 0x07)) : 1u;
            double wdtTimeoutMs = 18.0 * static_cast<double>(wdtDiv);
            if (wdtAccumMs >= wdtTimeoutMs) {
                wdtReset();
                return;
            }
        }

        if (tmr0Inhibit > 0) {
            tmr0Inhibit--;
            return;
        }
        if ((ram[OPT_REG] & 0x20) != 0) return; // T0CS=1: reloj externo RA4/T0CKI
        clockTmr0();
    }

    bool checkInterrupts(double fcyHz) {
        uint8_t intcon = ram[INTCON];
        if ((intcon & 0x80) == 0) return false;

        bool t0ie   = (intcon & 0x20) != 0;
        bool inte   = (intcon & 0x10) != 0;
        bool rbie   = (intcon & 0x08) != 0;
        bool t0if   = (intcon & 0x04) != 0;
        bool intf   = (intcon & 0x02) != 0;
        bool rbif   = (intcon & 0x01) != 0;
        bool eeie   = (ram[EECON1] & 0x10) != 0 && (intcon & 0x40) != 0;

        if ((t0ie && t0if) || (inte && intf) || (rbie && rbif) || eeie) {
            ram[INTCON] &= ~0x80;
            pushStack(pc);
            pc = 0x0004;
            ram[PCL] = 0x04;
            tickCycle(fcyHz); if (wdtJustReset) return true;
            tickCycle(fcyHz); if (wdtJustReset) return true;
            return true;
        }
        return false;
    }

    void step(double fcyHz) {
        wdtJustReset = false;
        if (sleeping) {
            // En SLEEP no se fetchea: solo avanza el WDT o despierta una IRQ.
            if (checkInterrupts(fcyHz)) { sleeping = false; return; }
            tickCycle(fcyHz); if (wdtJustReset) return;
            return;
        }
        if (checkInterrupts(fcyHz)) return;

        uint16_t inst = flash[pc & 0x03FF];
        pc = (pc + 1) & 0x1FFF;
        ram[PCL] = pc & 0xFF;
        tickCycle(fcyHz); if (wdtJustReset) return;

        if ((inst & 0x3800) == 0x2800) {
            pc = ((ram[PCLATH] & 0x18) << 8) | (inst & 0x07FF);
            ram[PCL] = pc & 0xFF;
            tickCycle(fcyHz); if (wdtJustReset) return;
            return;
        }
        if ((inst & 0x3800) == 0x2000) {
            pushStack(pc);
            pc = ((ram[PCLATH] & 0x18) << 8) | (inst & 0x07FF);
            ram[PCL] = pc & 0xFF;
            tickCycle(fcyHz); if (wdtJustReset) return;
            return;
        }

        if ((inst & 0x3000) == 0x1000) {
            uint8_t bit  = (inst >> 7) & 0x07;
            uint8_t f7   = inst & 0x7F;
            uint8_t mask = static_cast<uint8_t>(1u << bit);
            uint8_t op   = (inst >> 10) & 0x03;
            uint8_t val  = readReg(f7);

            if (op == 0) writeReg(f7, static_cast<uint8_t>(val & ~mask));
            else if (op == 1) writeReg(f7, static_cast<uint8_t>(val | mask));
            else if (op == 2 && (val & mask) == 0) {
                pc = (pc + 1) & 0x1FFF;
                ram[PCL] = pc & 0xFF;
                tickCycle(fcyHz); if (wdtJustReset) return;
            } else if (op == 3 && (val & mask) != 0) {
                pc = (pc + 1) & 0x1FFF;
                ram[PCL] = pc & 0xFF;
                tickCycle(fcyHz); if (wdtJustReset) return;
            }
            return;
        }

        if ((inst & 0x3000) == 0x3000) {
            uint8_t k8 = inst & 0x00FF;
            uint8_t op8 = static_cast<uint8_t>(inst >> 8);
            if (op8 == 0x30 || op8 == 0x31) { w = k8; }                    // MOVLW
            else if (op8 == 0x34 || op8 == 0x35) {                          // RETLW
                w = k8;
                pc = popStack();
                ram[PCL] = pc & 0xFF;
                tickCycle(fcyHz); if (wdtJustReset) return;
            } else if (op8 == 0x38) { w = static_cast<uint8_t>(w | k8); setZ(w); } // IORLW
            else if (op8 == 0x39) { w = static_cast<uint8_t>(w & k8); setZ(w); } // ANDLW
            else if (op8 == 0x3A) { w = static_cast<uint8_t>(w ^ k8); setZ(w); } // XORLW
            else if (op8 == 0x3C || op8 == 0x3D) {                          // SUBLW: k - W
                setSubFlags(k8, w);
                w = static_cast<uint8_t>(k8 - w);
            } else if (op8 == 0x3E || op8 == 0x3F) {                        // ADDLW
                uint16_t s = static_cast<uint16_t>(w) + static_cast<uint16_t>(k8);
                setAddFlags(w, k8, s);
                w = static_cast<uint8_t>(s & 0xFF);
            }
            return;
        }

        if (inst == 0x0008) {
            pc = popStack();
            ram[PCL] = pc & 0xFF;
            tickCycle(fcyHz); if (wdtJustReset) return;
            return;
        }
        if (inst == 0x0009) {
            ram[INTCON] |= 0x80;
            pc = popStack();
            ram[PCL] = pc & 0xFF;
            tickCycle(fcyHz); if (wdtJustReset) return;
            return;
        }
        if (inst == 0x0064) { // CLRWDT
            wdtAccumMs = 0.0;
            if ((ram[OPT_REG] & 0x08) != 0) prescalerCount = 0;
            ram[STATUS] |= (BIT_TO | BIT_PD);
            return;
        }
        if (inst == 0x0063) { // SLEEP: el CPU se detiene hasta WDT o interrupcion
            wdtAccumMs = 0.0;
            if ((ram[OPT_REG] & 0x08) != 0) prescalerCount = 0;
            ram[STATUS] = (ram[STATUS] | BIT_TO) & ~BIT_PD;
            sleeping = true;
            return;
        }
        // CLRW es 0x0100..0x017F (los bits f son "don't care").
        if ((inst & 0x3F80u) == 0x0100u) { w = 0; setZ(0); return; }
        // NOP con bits f arbitrarios: 0x0000/0x0020/0x0040/0x0060...
        if ((inst & 0x3F80u) == 0x0000u) return;

        uint8_t op6 = (inst >> 8) & 0x3F;
        bool toF    = ((inst >> 7) & 0x01) != 0;
        uint8_t f7  = inst & 0x7F;
        uint8_t val = readReg(f7);

        switch (op6) {
            case 0x00:
                // MOVWF siempre tiene d=1; las variantes d=0 ya se trataron
                // como CLRW/NOP/RETURN/RETFIE/SLEEP/CLRWDT antes del switch.
                if (toF) writeReg(f7, w);
                break;
            case 0x01: writeReg(f7, 0); setZ(0); break;
            case 0x02: setSubFlags(val, w); storeByteOp(f7, toF, static_cast<uint8_t>(val - w)); break;
            case 0x03: { uint8_t r = static_cast<uint8_t>(val - 1); setZ(r); storeByteOp(f7, toF, r); break; }
            case 0x04: { uint8_t r = static_cast<uint8_t>(val | w); setZ(r); storeByteOp(f7, toF, r); break; }
            case 0x05: { uint8_t r = static_cast<uint8_t>(val & w); setZ(r); storeByteOp(f7, toF, r); break; }
            case 0x06: { uint8_t r = static_cast<uint8_t>(val ^ w); setZ(r); storeByteOp(f7, toF, r); break; }
            case 0x07: {
                uint16_t s = static_cast<uint16_t>(val) + static_cast<uint16_t>(w);
                setAddFlags(val, w, s);
                storeByteOp(f7, toF, static_cast<uint8_t>(s & 0xFF));
                break;
            }
            case 0x08: setZ(val); if (toF) writeReg(f7, val); else w = val; break;
            case 0x09: { uint8_t r = static_cast<uint8_t>(~val); setZ(r); storeByteOp(f7, toF, r); break; }
            case 0x0A: { uint8_t r = static_cast<uint8_t>(val + 1); setZ(r); storeByteOp(f7, toF, r); break; }
            case 0x0B: {
                uint8_t r = static_cast<uint8_t>(val - 1);
                storeByteOp(f7, toF, r);
                if (r == 0) { pc = (pc + 1) & 0x1FFF; ram[PCL] = pc & 0xFF; tickCycle(fcyHz); if (wdtJustReset) return; }
                break;
            }
            case 0x0C: {
                uint8_t cIn = (ram[STATUS] & BIT_C) ? 0x80 : 0x00;
                uint8_t cOut = val & 0x01;
                if (cOut) ram[STATUS] |= BIT_C; else ram[STATUS] &= ~BIT_C;
                storeByteOp(f7, toF, static_cast<uint8_t>((val >> 1) | cIn));
                break;
            }
            case 0x0D: {
                uint8_t cIn = (ram[STATUS] & BIT_C) ? 0x01 : 0x00;
                uint8_t cOut = (val & 0x80) ? 1 : 0;
                if (cOut) ram[STATUS] |= BIT_C; else ram[STATUS] &= ~BIT_C;
                storeByteOp(f7, toF, static_cast<uint8_t>(((val << 1) & 0xFE) | cIn));
                break;
            }
            case 0x0E: {
                uint8_t r = static_cast<uint8_t>(((val & 0x0F) << 4) | ((val & 0xF0) >> 4));
                storeByteOp(f7, toF, r);
                break;
            }
            case 0x0F: {
                uint8_t r = static_cast<uint8_t>(val + 1);
                storeByteOp(f7, toF, r);
                if (r == 0) { pc = (pc + 1) & 0x1FFF; ram[PCL] = pc & 0xFF; tickCycle(fcyHz); if (wdtJustReset) return; }
                break;
            }
            default: break;
        }
    }
};

static std::string regName(uint8_t f7, bool bank1) {
    switch (f7) {
        case 0x00: return "INDF";
        case 0x01: return bank1 ? "OPTION" : "TMR0";
        case 0x02: return "PCL";
        case 0x03: return "STATUS";
        case 0x04: return "FSR";
        case 0x05: return bank1 ? "TRISA" : "PORTA";
        case 0x06: return bank1 ? "TRISB" : "PORTB";
        case 0x08: return bank1 ? "EECON1" : "EEDATA";
        case 0x09: return bank1 ? "EECON2" : "EEADR";
        case 0x0A: return "PCLATH";
        case 0x0B: return "INTCON";
        default: {
            char buf[16];
            std::snprintf(buf, sizeof(buf), "0x%02X", f7);
            return buf;
        }
    }
}

static std::string disassemble(uint16_t inst, bool bank1) {
    char buf[64];
    if ((inst & 0x3F80u) == 0x0000u) return "NOP";
    if ((inst & 0x3F80u) == 0x0100u) return "CLRW";
    if (inst == 0x0008) return "RETURN";
    if (inst == 0x0009) return "RETFIE";
    if (inst == 0x0063) return "SLEEP";
    if (inst == 0x0064) return "CLRWDT";
    if (inst == 0x3FFF) return "---";

    if ((inst & 0x3800) == 0x2800) {
        std::snprintf(buf, sizeof(buf), "GOTO 0x%03X", inst & 0x07FF);
        return buf;
    }
    if ((inst & 0x3800) == 0x2000) {
        std::snprintf(buf, sizeof(buf), "CALL 0x%03X", inst & 0x07FF);
        return buf;
    }

    if ((inst & 0x3000) == 0x1000) {
        uint8_t bit = (inst >> 7) & 0x07;
        uint8_t f7  = inst & 0x7F;
        uint8_t op  = (inst >> 10) & 0x03;
        const char* mnem[] = {"BCF", "BSF", "BTFSC", "BTFSS"};
        std::snprintf(buf, sizeof(buf), "%s %s, %u", mnem[op], regName(f7, bank1).c_str(), bit);
        return buf;
    }

    if ((inst & 0x3000) == 0x3000) {
        uint8_t k8 = inst & 0x00FF;
        uint8_t op8 = static_cast<uint8_t>(inst >> 8);
        if (op8 == 0x30 || op8 == 0x31) { std::snprintf(buf, sizeof(buf), "MOVLW 0x%02X", k8); return buf; }
        if (op8 == 0x34 || op8 == 0x35) { std::snprintf(buf, sizeof(buf), "RETLW 0x%02X", k8); return buf; }
        if (op8 == 0x38) { std::snprintf(buf, sizeof(buf), "IORLW 0x%02X", k8); return buf; }
        if (op8 == 0x39) { std::snprintf(buf, sizeof(buf), "ANDLW 0x%02X", k8); return buf; }
        if (op8 == 0x3A) { std::snprintf(buf, sizeof(buf), "XORLW 0x%02X", k8); return buf; }
        if (op8 == 0x3C || op8 == 0x3D) { std::snprintf(buf, sizeof(buf), "SUBLW 0x%02X", k8); return buf; }
        if (op8 == 0x3E || op8 == 0x3F) { std::snprintf(buf, sizeof(buf), "ADDLW 0x%02X", k8); return buf; }
    }

    uint8_t op6 = (inst >> 8) & 0x3F;
    bool toF    = ((inst >> 7) & 0x01) != 0;
    uint8_t f7  = inst & 0x7F;
    char dest   = toF ? 'F' : 'W';
    std::string rn = regName(f7, bank1);

    switch (op6) {
        case 0x00:
            if (toF) std::snprintf(buf, sizeof(buf), "MOVWF %s", rn.c_str());
            else std::snprintf(buf, sizeof(buf), "DW 0x%04X", inst);
            return buf;
        case 0x01: std::snprintf(buf, sizeof(buf), "CLRF %s", rn.c_str()); return buf;
        case 0x02: std::snprintf(buf, sizeof(buf), "SUBWF %s, %c", rn.c_str(), dest); return buf;
        case 0x03: std::snprintf(buf, sizeof(buf), "DECF %s, %c", rn.c_str(), dest); return buf;
        case 0x04: std::snprintf(buf, sizeof(buf), "IORWF %s, %c", rn.c_str(), dest); return buf;
        case 0x05: std::snprintf(buf, sizeof(buf), "ANDWF %s, %c", rn.c_str(), dest); return buf;
        case 0x06: std::snprintf(buf, sizeof(buf), "XORWF %s, %c", rn.c_str(), dest); return buf;
        case 0x07: std::snprintf(buf, sizeof(buf), "ADDWF %s, %c", rn.c_str(), dest); return buf;
        case 0x08: std::snprintf(buf, sizeof(buf), "MOVF %s, %c", rn.c_str(), dest); return buf;
        case 0x09: std::snprintf(buf, sizeof(buf), "COMF %s, %c", rn.c_str(), dest); return buf;
        case 0x0A: std::snprintf(buf, sizeof(buf), "INCF %s, %c", rn.c_str(), dest); return buf;
        case 0x0B: std::snprintf(buf, sizeof(buf), "DECFSZ %s, %c", rn.c_str(), dest); return buf;
        case 0x0C: std::snprintf(buf, sizeof(buf), "RRF %s, %c", rn.c_str(), dest); return buf;
        case 0x0D: std::snprintf(buf, sizeof(buf), "RLF %s, %c", rn.c_str(), dest); return buf;
        case 0x0E: std::snprintf(buf, sizeof(buf), "SWAPF %s, %c", rn.c_str(), dest); return buf;
        case 0x0F: std::snprintf(buf, sizeof(buf), "INCFSZ %s, %c", rn.c_str(), dest); return buf;
        default:   std::snprintf(buf, sizeof(buf), "DW 0x%04X", inst); return buf;
    }
}

static uint8_t hexByte(const std::string& s, size_t pos) {
    return static_cast<uint8_t>(std::strtoul(s.substr(pos, 2).c_str(), nullptr, 16));
}

bool loadIntelHex(PIC16F84& pic, const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) return false;

    pic.fullReset();
    pic.lastLoadError.clear();

    std::string line;
    uint32_t upperAddr = 0;
    bool pareceAvr = false;

    while (std::getline(file, line)) {
        line.erase(std::remove(line.begin(), line.end(), '\r'), line.end());
        line.erase(std::remove(line.begin(), line.end(), '\n'), line.end());
        if (line.empty() || line[0] != ':' || line.size() < 11) continue;

        uint8_t byteCount = hexByte(line, 1);
        size_t esperado = 1u + 2u * (static_cast<size_t>(byteCount) + 5u);
        if (line.size() < esperado) {
            pic.lastLoadError = "HEX malformado (linea corta)";
            return false;
        }
        uint8_t checksum = 0;
        for (size_t p = 1; p < esperado; p += 2) checksum += hexByte(line, p);
        if (checksum != 0) {
            pic.lastLoadError = "HEX corrupto (checksum incorrecto)";
            return false;
        }

        uint16_t addr     = static_cast<uint16_t>((hexByte(line, 3) << 8) | hexByte(line, 5));
        uint8_t recType   = hexByte(line, 7);

        if (recType == 0x01) break;
        if (recType == 0x04 && byteCount == 2) {
            upperAddr = (static_cast<uint32_t>((hexByte(line, 9) << 8) | hexByte(line, 11))) << 16;
            continue;
        }
        if (recType != 0x00) continue;

        uint32_t fullAddr = upperAddr + addr;
        for (uint8_t i = 0; i + 1 < byteCount; i += 2) {
            uint8_t lo = hexByte(line, 9 + i * 2);
            uint8_t hi = hexByte(line, 9 + (i + 1) * 2);
            uint16_t rawWord = static_cast<uint16_t>((hi << 8) | lo);
            uint16_t word14 = static_cast<uint16_t>(rawWord & 0x3FFF);
            uint32_t wordAddr = (fullAddr + i) / 2;

            if (wordAddr < PIC16F84::FLASH_SIZE) {
                // Un HEX PIC16F84 codifica palabras de 14 bits: el byte alto
                // nunca pasa de 0x3F. Los HEX de AVR (por ejemplo Blink.ino.hex)
                // traen bytes altos 0x80..0x9F: no son instrucciones PIC.
                if ((rawWord & 0xC000u) != 0u) pareceAvr = true;
                pic.flash[wordAddr] = word14;
                pic.hasProgram = true;
            } else if (wordAddr == 0x2007) {
                pic.configWord = word14;
            } else if (wordAddr >= 0x2100 && wordAddr < 0x2100 + PIC16F84::EEPROM_SIZE) {
                pic.eeprom[wordAddr - 0x2100] = lo;
            }
        }
    }
    if (pareceAvr) {
        pic.lastLoadError = "HEX NO PIC16F84: palabras de 16 bits (parece AVR). Usa un HEX de PIC.";
        return false;
    }
    return true;
}

bool exportEepromFile(const PIC16F84& pic, const std::string& path) {
    // Si termina en .hex exporta en formato Intel HEX (dirección base 0x2100 -> 0x4200 byte), si no en binario crudo de 64B
    bool asHex = (path.size() >= 4 &&
                  (path.substr(path.size() - 4) == ".hex" || path.substr(path.size() - 4) == ".HEX"));

    if (asHex) {
        std::ofstream out(path);
        if (!out.is_open()) return false;
        out << ":020000040000FA\n";
        for (int row = 0; row < 4; ++row) {
            uint16_t byteAddr = static_cast<uint16_t>(0x4200 + row * 32);
            uint8_t count = 32;
            uint8_t hi = (byteAddr >> 8) & 0xFF;
            uint8_t lo = byteAddr & 0xFF;
            uint32_t sum = count + hi + lo;

            char line[128];
            int pos = std::snprintf(line, sizeof(line), ":%02X%04X00", count, byteAddr);
            for (int i = 0; i < 16; ++i) {
                uint8_t val = pic.eeprom[row * 16 + i];
                pos += std::snprintf(line + pos, sizeof(line) - pos, "%02X00", val);
                sum += val;
            }
            uint8_t cksum = static_cast<uint8_t>((~sum + 1) & 0xFF);
            std::snprintf(line + pos, sizeof(line) - pos, "%02X\n", cksum);
            out << line;
        }
        out << ":00000001FF\n";
        return true;
    } else {
        std::ofstream out(path, std::ios::binary);
        if (!out.is_open()) return false;
        out.write(reinterpret_cast<const char*>(pic.eeprom), PIC16F84::EEPROM_SIZE);
        return out.good();
    }
}

struct PinRect {
    SDL_FRect rect;
    bool isPortB;
    int bit;
};

enum class EditTarget {
    NONE,
    REG_W,
    REG_TMR0,
    RAM_BYTE,
    EEPROM_BYTE
};

struct HexEditorState {
    EditTarget target = EditTarget::NONE;
    uint8_t address = 0;
    std::string inputBuf;
};

struct EditableCell {
    SDL_FRect rect;
    EditTarget target;
    uint8_t address;
};

struct FileDialogState {
    std::string pendingPath;
    bool hasPendingOpen = false;
    bool hasPendingSave = false;
};

static void SDLCALL onHexFileChosen(void* userdata, const char* const* filelist, int filter) {
    (void)filter;
    auto* state = static_cast<FileDialogState*>(userdata);
    if (filelist && filelist[0] && filelist[0][0] != '\0') {
        state->pendingPath = filelist[0];
        state->hasPendingOpen = true;
    }
}

static void SDLCALL onSaveEepromChosen(void* userdata, const char* const* filelist, int filter) {
    (void)filter;
    auto* state = static_cast<FileDialogState*>(userdata);
    if (filelist && filelist[0] && filelist[0][0] != '\0') {
        state->pendingPath = filelist[0];
        state->hasPendingSave = true;
    }
}

static std::string shortFileName(const std::string& fullPath) {
    size_t pos = fullPath.find_last_of("\\/");
    return (pos == std::string::npos) ? fullPath : fullPath.substr(pos + 1);
}

static void drawPortSection(SDL_Renderer* r, const char* prefix, const char* portLabel,
                            float x0, float y0, int count,
                            uint8_t portLatch, uint8_t trisReg, uint8_t extIn,
                            bool isPortB, PinRect* outPins, int& outCount) {
    char header[96];
    uint8_t activePort = isPortB
        ? ((portLatch & ~trisReg) | (extIn & trisReg))
        : (((portLatch & ~(trisReg & 0x1F)) | (extIn & (trisReg & 0x1F))) & 0x1F);

    std::snprintf(header, sizeof(header), "%s: 0x%02X   TRIS: 0x%02X",
                  portLabel, activePort, trisReg & (isPortB ? 0xFF : 0x1F));
    SDL_SetRenderDrawColor(r, 215, 225, 240, 255);
    SDL_RenderDebugText(r, x0, y0 - 14.0f, header);

    for (int i = 0; i < count; ++i) {
        float px = x0 + i * 68.0f;
        SDL_FRect box{px, y0, 58.0f, 46.0f};

        bool isInput = ((trisReg >> i) & 1) != 0;
        uint8_t pinBitVal = isInput ? ((extIn >> i) & 1) : ((portLatch >> i) & 1);

        if (pinBitVal) {
            SDL_SetRenderDrawColor(r, 32, 195, 85, 255);
        } else if (isInput) {
            SDL_SetRenderDrawColor(r, 52, 88, 138, 255);
        } else {
            SDL_SetRenderDrawColor(r, 48, 54, 68, 255);
        }
        SDL_RenderFillRect(r, &box);

        SDL_SetRenderDrawColor(r, 230, 235, 245, 255);
        SDL_RenderRect(r, &box);

        SDL_FRect dirBar{px + 2.0f, y0 + 32.0f, 54.0f, 12.0f};
        if (isInput) SDL_SetRenderDrawColor(r, 225, 145, 35, 255);
        else SDL_SetRenderDrawColor(r, 75, 145, 105, 255);
        SDL_RenderFillRect(r, &dirBar);

        char pinText[16];
        std::snprintf(pinText, sizeof(pinText), "%s%d:%d", prefix, i, pinBitVal);
        SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
        SDL_RenderDebugText(r, px + 6.0f, y0 + 8.0f, pinText);

        SDL_SetRenderDrawColor(r, 15, 18, 24, 255);
        SDL_RenderDebugText(r, px + 14.0f, y0 + 34.0f, isInput ? "IN" : "OUT");

        if (outPins && outCount < 16) {
            outPins[outCount++] = PinRect{box, isPortB, i};
        }
    }
}

int main(int argc, char* argv[]) {
    PIC16F84 pic;
    std::string sourceName = "NINGUNO";
    std::string statusMsg  = "Pulsa [O] o arrastra un .HEX";

    bool paused = true;

    if (argc >= 2) {
        if (loadIntelHex(pic, argv[1])) {
            sourceName = shortFileName(argv[1]);
            statusMsg  = "HEX cargado";
        } else {
            statusMsg = pic.lastLoadError.empty() ? "Error al abrir HEX" : pic.lastLoadError;
        }
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::printf("Error SDL_Init: %s\n", SDL_GetError());
        return 1;
    }

    constexpr int LOGICAL_W = 1020;
    constexpr int LOGICAL_H = 630;

    SDL_Window* win = SDL_CreateWindow(
        "Emulador Visual PIC16F84 (Stack, EEPROM Edit, CONFIG/WDT)",
        LOGICAL_W, LOGICAL_H,
        SDL_WINDOW_RESIZABLE
    );
    if (!win) {
        std::printf("Error SDL_CreateWindow: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Renderer* ren = SDL_CreateRenderer(win, nullptr);
    SDL_SetRenderVSync(ren, 1);
    SDL_SetRenderLogicalPresentation(ren, LOGICAL_W, LOGICAL_H, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    FileDialogState dialogState;
    const SDL_DialogFileFilter hexFilters[] = {
        { "Archivos Intel HEX (*.hex)", "hex" },
        { "Todos los archivos (*.*)", "*" }
    };
    const SDL_DialogFileFilter eeSaveFilters[] = {
        { "Binario EEPROM 64B (*.bin)", "bin" },
        { "Intel HEX EEPROM (*.hex)", "hex" }
    };

    HexEditorState editor;

    const int foscOptionsMHz[] = {1, 2, 4, 8, 10, 12, 16, 20};
    constexpr int numFoscOptions = 8;
    int foscIdx = 2; // 4 MHz

    uint64_t lastTickNs = SDL_GetTicksNS();
    double cycleRemainder = 0.0;

    int disasmOffset = 0;
    bool followPc = true;
    bool running = true;

    const SDL_FRect stepBtn  {654.0f, 18.0f, 84.0f, 24.0f};
    const SDL_FRect runBtn   {746.0f, 18.0f, 118.0f, 24.0f};
    const SDL_FRect openBtn  {872.0f, 18.0f, 126.0f, 24.0f};
    const SDL_FRect fMinusBtn{262.0f, 116.0f, 24.0f, 20.0f};
    const SDL_FRect fPlusBtn {292.0f, 116.0f, 24.0f, 20.0f};
    const SDL_FRect expEeBtn {464.0f, 434.0f, 98.0f, 20.0f};

    while (running) {
        uint64_t nowNs = SDL_GetTicksNS();
        double dtSec = static_cast<double>(nowNs - lastTickNs) / 1e9;
        lastTickNs = nowNs;
        if (dtSec > 0.05) dtSec = 0.05;

        if (dialogState.hasPendingOpen) {
            dialogState.hasPendingOpen = false;
            if (loadIntelHex(pic, dialogState.pendingPath)) {
                sourceName = shortFileName(dialogState.pendingPath);
                statusMsg  = "HEX listo en 0x000";
                paused     = true;
                followPc   = true;
                cycleRemainder = 0.0;
                editor.target = EditTarget::NONE;
            } else {
                statusMsg  = pic.lastLoadError.empty() ? "Error leyendo HEX" : pic.lastLoadError;
            }
        }
        if (dialogState.hasPendingSave) {
            dialogState.hasPendingSave = false;
            if (exportEepromFile(pic, dialogState.pendingPath)) {
                statusMsg = "EEPROM exportada a " + shortFileName(dialogState.pendingPath);
            } else {
                statusMsg = "Error al exportar EEPROM";
            }
        }

        PinRect pins[16];
        int pinCount = 0;

        EditableCell editCells[160];
        int editCellCount = 0;

        // Registra celdas editables fijas de W y TMR0 en el encabezado
        editCells[editCellCount++] = EditableCell{{108.0f, 48.0f, 64.0f, 16.0f}, EditTarget::REG_W, 0};
        editCells[editCellCount++] = EditableCell{{22.0f,  70.0f, 84.0f, 16.0f}, EditTarget::REG_TMR0, 0};

        // Registra celdas editables de RAM GPR (0x0C .. 0x4F)
        for (int r = 0; r < 5; ++r) {
            uint8_t baseAddr = static_cast<uint8_t>(0x0C + r * 14);
            for (int c = 0; c < 14 && (baseAddr + c) <= 0x4F; ++c) {
                float cx = 56.0f + c * 35.0f;
                float cy = 324.0f + r * 18.0f;
                editCells[editCellCount++] = EditableCell{{cx - 2.0f, cy - 2.0f, 24.0f, 14.0f},
                                                          EditTarget::RAM_BYTE,
                                                          static_cast<uint8_t>(baseAddr + c)};
            }
        }

        // Registra celdas editables de EEPROM (0x00 .. 0x3F)
        for (int r = 0; r < 8; ++r) {
            uint8_t baseEe = static_cast<uint8_t>(r * 8);
            for (int c = 0; c < 8; ++c) {
                float bx = 62.0f + c * 42.0f;
                float by = 460.0f + r * 15.0f;
                editCells[editCellCount++] = EditableCell{{bx - 3.0f, by - 2.0f, 24.0f, 13.0f},
                                                          EditTarget::EEPROM_BYTE,
                                                          static_cast<uint8_t>(baseEe + c)};
            }
        }

        int foscMHz = foscOptionsMHz[foscIdx];
        double fcyHz = (static_cast<double>(foscMHz) * 1e6) / 4.0;

        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            SDL_ConvertEventToRenderCoordinates(ren, &ev);

            if (ev.type == SDL_EVENT_QUIT) {
                running = false;
            } else if (ev.type == SDL_EVENT_DROP_FILE) {
                if (ev.drop.data && loadIntelHex(pic, ev.drop.data)) {
                    sourceName = shortFileName(ev.drop.data);
                    statusMsg  = "HEX cargado (Drag & Drop)";
                    paused     = true;
                    followPc   = true;
                    cycleRemainder = 0.0;
                    editor.target = EditTarget::NONE;
                } else {
                    statusMsg  = pic.lastLoadError.empty() ? "Error al abrir archivo"
                                                           : pic.lastLoadError;
                }
            } else if (ev.type == SDL_EVENT_MOUSE_WHEEL) {
                followPc = false;
                disasmOffset -= static_cast<int>(ev.wheel.y * 2.0f);
                if (disasmOffset < 0) disasmOffset = 0;
                if (disasmOffset > PIC16F84::FLASH_SIZE - 18) disasmOffset = PIC16F84::FLASH_SIZE - 18;
            } else if (ev.type == SDL_EVENT_KEY_DOWN) {
                SDL_Keycode k = ev.key.key;

                // Si estamos editando un byte en caliente con teclado
                if (editor.target != EditTarget::NONE) {
                    if (k == SDLK_ESCAPE) {
                        editor.target = EditTarget::NONE;
                        statusMsg = "Edicion cancelada";
                    } else if (k == SDLK_BACKSPACE) {
                        if (!editor.inputBuf.empty()) editor.inputBuf.pop_back();
                    } else if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
                        if (!editor.inputBuf.empty()) {
                            uint8_t newVal = static_cast<uint8_t>(std::strtoul(editor.inputBuf.c_str(), nullptr, 16));
                            if (editor.target == EditTarget::REG_W) pic.w = newVal;
                            else if (editor.target == EditTarget::REG_TMR0) pic.ram[PIC16F84::TMR0] = newVal;
                            else if (editor.target == EditTarget::RAM_BYTE) pic.ram[editor.address] = newVal;
                            else if (editor.target == EditTarget::EEPROM_BYTE) pic.eeprom[editor.address & 0x3F] = newVal;
                            statusMsg = "Valor actualizado";
                        }
                        editor.target = EditTarget::NONE;
                    } else {
                        char hexCh = 0;
                        if (k >= SDLK_0 && k <= SDLK_9) hexCh = static_cast<char>('0' + (k - SDLK_0));
                        else if (k >= SDLK_KP_0 && k <= SDLK_KP_9) hexCh = static_cast<char>('0' + (k - SDLK_KP_0));
                        else if (k >= SDLK_A && k <= SDLK_F) hexCh = static_cast<char>('A' + (k - SDLK_A));

                        if (hexCh != 0) {
                            if (editor.inputBuf.size() >= 2) editor.inputBuf.clear();
                            editor.inputBuf.push_back(hexCh);
                        }
                    }
                    continue;
                }

                if (k == SDLK_SPACE) {
                    if (!pic.hasProgram) {
                        statusMsg = "Carga primero un .HEX [O]";
                    } else {
                        paused = !paused;
                        cycleRemainder = 0.0;
                        if (!paused) followPc = true;
                    }
                } else if (k == SDLK_S) {
                    paused = true;
                    followPc = true;
                    pic.step(fcyHz);
                } else if (k == SDLK_R) {
                    bool estabaPausado = paused;
                    pic.powerOnResetKeepFlashAndEeprom();
                    paused = estabaPausado; // si estaba corriendo, sigue corriendo
                    followPc = true;
                    cycleRemainder = 0.0;
                    statusMsg = paused ? "Reset (EEPROM conservada, PAUSA)"
                                       : "Reset (EEPROM conservada, CORRIENDO)";
                } else if (k == SDLK_O) {
                    SDL_ShowOpenFileDialog(onHexFileChosen, &dialogState, win, hexFilters, 2, nullptr, false);
                } else if (k == SDLK_E) {
                    SDL_ShowSaveFileDialog(onSaveEepromChosen, &dialogState, win, eeSaveFilters, 2, "eeprom.bin");
                } else if (k == SDLK_B) {
                    uint16_t cur = pic.pc & 0x3FF;
                    pic.breakpoints[cur] = !pic.breakpoints[cur];
                } else if (k == SDLK_UP || k == SDLK_PLUS || k == SDLK_KP_PLUS) {
                    if (foscIdx < numFoscOptions - 1) foscIdx++;
                } else if (k == SDLK_DOWN || k == SDLK_MINUS || k == SDLK_KP_MINUS) {
                    if (foscIdx > 0) foscIdx--;
                } else if (k == SDLK_PAGEUP) {
                    followPc = false;
                    disasmOffset = std::max(0, disasmOffset - 12);
                } else if (k == SDLK_PAGEDOWN) {
                    followPc = false;
                    disasmOffset = std::min(PIC16F84::FLASH_SIZE - 18, disasmOffset + 12);
                }
            } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                float mx = ev.button.x;
                float my = ev.button.y;

                auto inside = [](float x, float y, const SDL_FRect& rc) {
                    return x >= rc.x && x <= rc.x + rc.w && y >= rc.y && y <= rc.y + rc.h;
                };

                if (ev.button.button == SDL_BUTTON_LEFT) {
                    if (ev.button.clicks >= 2) {
                        for (int i = 0; i < editCellCount; ++i) {
                            if (inside(mx, my, editCells[i].rect)) {
                                editor.target = editCells[i].target;
                                editor.address = editCells[i].address;
                                editor.inputBuf.clear();
                                paused = true;
                                statusMsg = "Escribe 2 digitos HEX y ENTER";
                                break;
                            }
                        }
                    } else {
                        if (inside(mx, my, openBtn)) {
                            SDL_ShowOpenFileDialog(onHexFileChosen, &dialogState, win, hexFilters, 2, nullptr, false);
                        } else if (inside(mx, my, expEeBtn)) {
                            SDL_ShowSaveFileDialog(onSaveEepromChosen, &dialogState, win, eeSaveFilters, 2, "eeprom.bin");
                        } else if (inside(mx, my, runBtn)) {
                            if (pic.hasProgram) {
                                paused = !paused;
                                cycleRemainder = 0.0;
                                if (!paused) followPc = true;
                            }
                        } else if (inside(mx, my, stepBtn)) {
                            paused = true;
                            followPc = true;
                            pic.step(fcyHz);
                        } else if (inside(mx, my, fMinusBtn)) {
                            if (foscIdx > 0) foscIdx--;
                        } else if (inside(mx, my, fPlusBtn)) {
                            if (foscIdx < numFoscOptions - 1) foscIdx++;
                        } else {
                            for (int i = 0; i < pinCount; ++i) {
                                if (inside(mx, my, pins[i].rect)) {
                                    uint8_t mask = static_cast<uint8_t>(1u << pins[i].bit);
                                    uint8_t curExt = pins[i].isPortB ? pic.extPortb : pic.extPorta;
                                    pic.setExternalInput(pins[i].isPortB, pins[i].bit, (curExt & mask) == 0);
                                }
                            }
                        }
                    }
                } else if (ev.button.button == SDL_BUTTON_RIGHT) {
                    if (mx >= 584.0f && mx <= 848.0f && my >= 184.0f && my <= 580.0f) {
                        int row = static_cast<int>((my - 184.0f) / 22.0f);
                        if (row >= 0 && row < 18) {
                            uint16_t addr = static_cast<uint16_t>((disasmOffset + row) & 0x3FF);
                            pic.breakpoints[addr] = !pic.breakpoints[addr];
                        }
                    }
                }
            }
        }

        if (!paused && pic.hasProgram) {
            double targetCycles = dtSec * fcyHz + cycleRemainder;
            uint64_t cyclesToRun = static_cast<uint64_t>(targetCycles);
            cycleRemainder = targetCycles - static_cast<double>(cyclesToRun);

            uint64_t endCycle = pic.cycles + cyclesToRun;
            while (pic.cycles < endCycle) {
                pic.step(fcyHz);
                if (pic.wdtTriggeredFlag) {
                    pic.wdtTriggeredFlag = false;
                    paused = true;
                    followPc = true;
                    cycleRemainder = 0.0;
                    statusMsg = "WDT RESET! (TO=0 en STATUS)";
                    break;
                }
                if (pic.breakpoints[pic.pc & 0x3FF]) {
                    paused = true;
                    followPc = true;
                    cycleRemainder = 0.0;
                    statusMsg = "Breakpoint";
                    break;
                }
            }
        }

        if (followPc) {
            int curPc = pic.pc & 0x3FF;
            if (curPc < disasmOffset || curPc >= disasmOffset + 16) {
                disasmOffset = std::max(0, curPc - 3);
            }
        }

        SDL_SetRenderDrawColor(ren, 20, 24, 32, 255);
        SDL_RenderClear(ren);

        // --- PANEL SUPERIOR: REGISTROS, CONFIG/WDT, FRECUENCIA Y BOTONES ---
        SDL_FRect topPanel{14.0f, 10.0f, 992.0f, 134.0f};
        SDL_SetRenderDrawColor(ren, 32, 38, 50, 255);
        SDL_RenderFillRect(ren, &topPanel);
        SDL_SetRenderDrawColor(ren, 85, 98, 122, 255);
        SDL_RenderRect(ren, &topPanel);

        // LED de estado
        SDL_FRect runLed{24.0f, 22.0f, 16.0f, 16.0f};
        if (!pic.hasProgram) SDL_SetRenderDrawColor(ren, 120, 128, 145, 255);
        else if (paused) SDL_SetRenderDrawColor(ren, 235, 185, 45, 255);
        else SDL_SetRenderDrawColor(ren, 45, 215, 100, 255);
        SDL_RenderFillRect(ren, &runLed);

        // Botones superiores
        SDL_SetRenderDrawColor(ren, 64, 76, 98, 255);
        SDL_RenderFillRect(ren, &stepBtn);
        SDL_SetRenderDrawColor(ren, 185, 200, 225, 255);
        SDL_RenderRect(ren, &stepBtn);
        SDL_RenderDebugText(ren, stepBtn.x + 10.0f, stepBtn.y + 8.0f, "PASO [S]");

        if (paused) SDL_SetRenderDrawColor(ren, 45, 145, 85, 255);
        else SDL_SetRenderDrawColor(ren, 195, 135, 35, 255);
        SDL_RenderFillRect(ren, &runBtn);
        SDL_SetRenderDrawColor(ren, 230, 240, 255, 255);
        SDL_RenderRect(ren, &runBtn);
        SDL_RenderDebugText(ren, runBtn.x + 10.0f, runBtn.y + 8.0f, paused ? "CORRER [ESP]" : "PAUSAR [ESP]");

        SDL_SetRenderDrawColor(ren, 52, 115, 185, 255);
        SDL_RenderFillRect(ren, &openBtn);
        SDL_SetRenderDrawColor(ren, 210, 230, 255, 255);
        SDL_RenderRect(ren, &openBtn);
        SDL_RenderDebugText(ren, openBtn.x + 10.0f, openBtn.y + 8.0f, "ABRIR .HEX [O]");

        // Fila 1
        char line1[96];
        std::snprintf(line1, sizeof(line1), "[%s] %.28s - %.32s",
                      !pic.hasProgram ? "VACIO" : (paused ? "PAUSA" : "RUN  "),
                      sourceName.c_str(), statusMsg.c_str());
        SDL_SetRenderDrawColor(ren, 240, 245, 255, 255);
        SDL_RenderDebugText(ren, 48.0f, 26.0f, line1);

        // Fila 2: PC, W (editable), STATUS (incluyendo TO y PD), SP
        uint8_t st = pic.ram[PIC16F84::STATUS];
        int zBit   = (st & PIC16F84::BIT_Z)  ? 1 : 0;
        int cBit   = (st & PIC16F84::BIT_C)  ? 1 : 0;
        int dcBit  = (st & PIC16F84::BIT_DC) ? 1 : 0;
        int pdBit  = (st & PIC16F84::BIT_PD) ? 1 : 0;
        int toBit  = (st & PIC16F84::BIT_TO) ? 1 : 0;
        int rp0Bit = (st & 0x20) ? 1 : 0;

        if (editor.target == EditTarget::REG_W) {
            SDL_FRect wHi{108.0f, 48.0f, 64.0f, 15.0f};
            SDL_SetRenderDrawColor(ren, 195, 125, 30, 255);
            SDL_RenderFillRect(ren, &wHi);
        }

        char line2[160];
        std::snprintf(line2, sizeof(line2),
                      "PC:0x%03X  W:0x%02X  STATUS:0x%02X (Z=%d C=%d DC=%d TO=%d PD=%d RP0=%d)  SP:%u",
                      pic.pc & 0x3FF, pic.w, st, zBit, cBit, dcBit, toBit, pdBit, rp0Bit, pic.sp & 0x07);
        SDL_SetRenderDrawColor(ren, 135, 225, 255, 255);
        SDL_RenderDebugText(ren, 24.0f, 52.0f, line2);

        // Fila 3: TMR0 (editable), FSR, PCLATH, INTCON, OPTION
        if (editor.target == EditTarget::REG_TMR0) {
            SDL_FRect tHi{22.0f, 70.0f, 84.0f, 15.0f};
            SDL_SetRenderDrawColor(ren, 195, 125, 30, 255);
            SDL_RenderFillRect(ren, &tHi);
        }

        char line3[160];
        std::snprintf(line3, sizeof(line3),
                      "TMR0:0x%02X   FSR:0x%02X   PCLATH:0x%02X   INTCON:0x%02X   OPTION:0x%02X",
                      pic.ram[PIC16F84::TMR0], pic.ram[PIC16F84::FSR],
                      pic.ram[PIC16F84::PCLATH], pic.ram[PIC16F84::INTCON],
                      pic.ram[PIC16F84::OPT_REG]);
        SDL_SetRenderDrawColor(ren, 175, 240, 185, 255);
        SDL_RenderDebugText(ren, 24.0f, 74.0f, line3);

        // Fila 4: Palabra CONFIG (0x2007) y estado del Watchdog Timer
        char line4[160];
        std::snprintf(line4, sizeof(line4),
                      "CONFIG(0x2007): 0x%04X [FOSC=%s  WDTE=%s  PWRTE=%s  CP=%s]   WDT: %.1f ms",
                      pic.configWord,
                      pic.foscModeName(),
                      pic.isWdtEnabled() ? "ON" : "OFF",
                      pic.isPwrteEnabled() ? "ON" : "OFF",
                      pic.isCodeProtected() ? "ON" : "OFF",
                      pic.wdtAccumMs);
        SDL_SetRenderDrawColor(ren, 235, 185, 255, 255);
        SDL_RenderDebugText(ren, 24.0f, 96.0f, line4);

        // Fila 5: Frecuencia, botones [-][+], tiempo y ciclos
        char freqText[64];
        std::snprintf(freqText, sizeof(freqText), "Fosc: %2d MHz (%.2f MIPS)", foscMHz, foscMHz / 4.0);
        SDL_SetRenderDrawColor(ren, 245, 215, 130, 255);
        SDL_RenderDebugText(ren, 24.0f, 121.0f, freqText);

        SDL_SetRenderDrawColor(ren, 64, 76, 98, 255);
        SDL_RenderFillRect(ren, &fMinusBtn);
        SDL_SetRenderDrawColor(ren, 200, 215, 235, 255);
        SDL_RenderRect(ren, &fMinusBtn);
        SDL_RenderDebugText(ren, fMinusBtn.x + 8.0f, fMinusBtn.y + 6.0f, "-");

        SDL_SetRenderDrawColor(ren, 64, 76, 98, 255);
        SDL_RenderFillRect(ren, &fPlusBtn);
        SDL_SetRenderDrawColor(ren, 200, 215, 235, 255);
        SDL_RenderRect(ren, &fPlusBtn);
        SDL_RenderDebugText(ren, fPlusBtn.x + 8.0f, fPlusBtn.y + 6.0f, "+");

        double simTimeMs = (static_cast<double>(pic.cycles) / fcyHz) * 1000.0;
        char timeText[96];
        std::snprintf(timeText, sizeof(timeText), "t: %.3f ms   |   Ciclos: %llu   |   [R] Reset",
                      simTimeMs, static_cast<unsigned long long>(pic.cycles));
        SDL_SetRenderDrawColor(ren, 215, 225, 240, 255);
        SDL_RenderDebugText(ren, 336.0f, 121.0f, timeText);

        // --- PANEL CENTRAL: FLASH / DESENSAMBLADOR ---
        SDL_FRect disPanel{584.0f, 152.0f, 264.0f, 444.0f};
        SDL_SetRenderDrawColor(ren, 28, 33, 44, 255);
        SDL_RenderFillRect(ren, &disPanel);
        SDL_SetRenderDrawColor(ren, 85, 98, 122, 255);
        SDL_RenderRect(ren, &disPanel);

        SDL_SetRenderDrawColor(ren, 245, 215, 120, 255);
        SDL_RenderDebugText(ren, 594.0f, 162.0f, "FLASH (Clic der=BP)");

        bool bank1 = (rp0Bit == 1);
        for (int row = 0; row < 18; ++row) {
            uint16_t addr = static_cast<uint16_t>((disasmOffset + row) & 0x03FF);
            uint16_t word = pic.flash[addr];
            std::string asmText = disassemble(word, bank1);

            float ry = 184.0f + row * 22.0f;
            bool isPc = (addr == (pic.pc & 0x03FF));
            bool isBp = pic.breakpoints[addr];

            if (isPc) {
                SDL_FRect hiBar{590.0f, ry - 3.0f, 252.0f, 18.0f};
                SDL_SetRenderDrawColor(ren, 55, 85, 130, 255);
                SDL_RenderFillRect(ren, &hiBar);
            }
            if (isBp) {
                SDL_FRect bpDot{593.0f, ry + 1.0f, 8.0f, 8.0f};
                SDL_SetRenderDrawColor(ren, 225, 65, 65, 255);
                SDL_RenderFillRect(ren, &bpDot);
            }

            if (isPc) SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
            else SDL_SetRenderDrawColor(ren, 190, 200, 218, 255);

            char asmLine[64];
            std::snprintf(asmLine, sizeof(asmLine), "%s%03X:%04X %s",
                          isPc ? ">" : " ", addr, word, asmText.c_str());
            SDL_RenderDebugText(ren, 604.0f, ry, asmLine);
        }

        // --- PANEL DERECHO: VISOR DE HARDWARE STACK (8 NIVELES) ---
        SDL_FRect stackPanel{856.0f, 152.0f, 150.0f, 444.0f};
        SDL_SetRenderDrawColor(ren, 28, 33, 44, 255);
        SDL_RenderFillRect(ren, &stackPanel);
        SDL_SetRenderDrawColor(ren, pic.stackOverflow ? 235 : 85, pic.stackOverflow ? 70 : 98, pic.stackOverflow ? 70 : 122, 255);
        SDL_RenderRect(ren, &stackPanel);

        SDL_SetRenderDrawColor(ren, 245, 215, 120, 255);
        SDL_RenderDebugText(ren, 866.0f, 162.0f, "STACK (8 NIV)");

        char spHeader[32];
        std::snprintf(spHeader, sizeof(spHeader), "SP:%u  Uso:%u/8", pic.sp & 0x07, pic.stackDepth);
        SDL_SetRenderDrawColor(ren, 145, 225, 255, 255);
        SDL_RenderDebugText(ren, 866.0f, 184.0f, spHeader);

        if (pic.stackOverflow) {
            SDL_FRect ovfBox{864.0f, 202.0f, 134.0f, 18.0f};
            SDL_SetRenderDrawColor(ren, 195, 45, 45, 255);
            SDL_RenderFillRect(ren, &ovfBox);
            SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
            SDL_RenderDebugText(ren, 872.0f, 207.0f, "STACK OVERFLOW!");
        }

        for (int lvl = 0; lvl < 8; ++lvl) {
            float sy = 232.0f + lvl * 28.0f;
            bool isCurrentSp = (lvl == (pic.sp & 0x07));
            if (isCurrentSp) {
                SDL_FRect spBar{864.0f, sy - 4.0f, 134.0f, 20.0f};
                SDL_SetRenderDrawColor(ren, 55, 85, 130, 255);
                SDL_RenderFillRect(ren, &spBar);
                SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
            } else {
                SDL_SetRenderDrawColor(ren, 190, 200, 218, 255);
            }

            char stLine[32];
            std::snprintf(stLine, sizeof(stLine), "%s[%d] 0x%04X",
                          isCurrentSp ? ">" : " ", lvl, pic.stack[lvl] & 0x1FFF);
            SDL_RenderDebugText(ren, 868.0f, sy, stLine);
        }

        // --- PANEL IZQUIERDO: PORTA, PORTB, RAM Y EEPROM ---
        drawPortSection(ren, "RA", "PORTA", 14.0f, 168.0f, 5,
                        pic.ram[PIC16F84::PORTA], pic.ram[PIC16F84::TRISA], pic.extPorta,
                        false, pins, pinCount);

        drawPortSection(ren, "RB", "PORTB", 14.0f, 240.0f, 8,
                        pic.ram[PIC16F84::PORTB], pic.ram[PIC16F84::TRISB], pic.extPortb,
                        true, pins, pinCount);

        // Visor de RAM GPR (0x0C .. 0x4F) con soporte de doble clic para editar
        SDL_FRect ramPanel{14.0f, 298.0f, 556.0f, 126.0f};
        SDL_SetRenderDrawColor(ren, 28, 33, 44, 255);
        SDL_RenderFillRect(ren, &ramPanel);
        SDL_SetRenderDrawColor(ren, 85, 98, 122, 255);
        SDL_RenderRect(ren, &ramPanel);

        SDL_SetRenderDrawColor(ren, 245, 215, 120, 255);
        SDL_RenderDebugText(ren, 24.0f, 306.0f, "RAM GPR (0x0C - 0x4F)   [Doble clic en byte para editar]");

        for (int r = 0; r < 5; ++r) {
            uint8_t baseAddr = static_cast<uint8_t>(0x0C + r * 14);
            float ry = 324.0f + r * 18.0f;

            char prefix[8];
            std::snprintf(prefix, sizeof(prefix), "%02X:", baseAddr);
            SDL_SetRenderDrawColor(ren, 175, 190, 215, 255);
            SDL_RenderDebugText(ren, 24.0f, ry, prefix);

            for (int c = 0; c < 14 && (baseAddr + c) <= 0x4F; ++c) {
                uint8_t addr = static_cast<uint8_t>(baseAddr + c);
                float cx = 56.0f + c * 35.0f;

                bool isEditing = (editor.target == EditTarget::RAM_BYTE && editor.address == addr);
                if (isEditing) {
                    SDL_FRect hi{cx - 2.0f, ry - 2.0f, 24.0f, 14.0f};
                    SDL_SetRenderDrawColor(ren, 195, 125, 30, 255);
                    SDL_RenderFillRect(ren, &hi);
                    SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
                } else {
                    SDL_SetRenderDrawColor(ren, 195, 210, 230, 255);
                }

                char byteStr[8];
                if (isEditing) {
                    std::snprintf(byteStr, sizeof(byteStr), "%-2s", editor.inputBuf.c_str());
                } else {
                    std::snprintf(byteStr, sizeof(byteStr), "%02X", pic.ram[addr]);
                }
                SDL_RenderDebugText(ren, cx, ry, byteStr);
            }
        }

        // Visor de EEPROM INTERNA (64 bytes) con doble clic y botón Exportar
        SDL_FRect eePanel{14.0f, 430.0f, 556.0f, 166.0f};
        SDL_SetRenderDrawColor(ren, 28, 33, 44, 255);
        SDL_RenderFillRect(ren, &eePanel);
        SDL_SetRenderDrawColor(ren, 85, 98, 122, 255);
        SDL_RenderRect(ren, &eePanel);

        char eeHeader[128];
        std::snprintf(eeHeader, sizeof(eeHeader),
                      "EEPROM (64B)  EEADR:0x%02X  EEDATA:0x%02X  EECON1:0x%02X",
                      pic.ram[PIC16F84::EEADR] & 0x3F,
                      pic.ram[PIC16F84::EEDATA],
                      pic.ram[PIC16F84::EECON1]);
        SDL_SetRenderDrawColor(ren, 145, 230, 195, 255);
        SDL_RenderDebugText(ren, 24.0f, 439.0f, eeHeader);

        // Botón Exportar EEPROM [E]
        SDL_SetRenderDrawColor(ren, 45, 125, 95, 255);
        SDL_RenderFillRect(ren, &expEeBtn);
        SDL_SetRenderDrawColor(ren, 195, 240, 220, 255);
        SDL_RenderRect(ren, &expEeBtn);
        SDL_RenderDebugText(ren, expEeBtn.x + 8.0f, expEeBtn.y + 6.0f, "EXP EE [E]");

        uint8_t activeEeAddr = pic.ram[PIC16F84::EEADR] & 0x3F;
        for (int r = 0; r < 8; ++r) {
            uint8_t baseEe = static_cast<uint8_t>(r * 8);
            char eePrefix[16];
            std::snprintf(eePrefix, sizeof(eePrefix), "%02X:", baseEe);
            SDL_SetRenderDrawColor(ren, 175, 190, 215, 255);
            SDL_RenderDebugText(ren, 24.0f, 460.0f + r * 15.0f, eePrefix);

            for (int c = 0; c < 8; ++c) {
                uint8_t idx = static_cast<uint8_t>(baseEe + c);
                float bx = 62.0f + c * 42.0f;
                float by = 460.0f + r * 15.0f;

                bool isEditing = (editor.target == EditTarget::EEPROM_BYTE && editor.address == idx);
                if (isEditing) {
                    SDL_FRect eeHi{bx - 3.0f, by - 2.0f, 24.0f, 13.0f};
                    SDL_SetRenderDrawColor(ren, 195, 125, 30, 255);
                    SDL_RenderFillRect(ren, &eeHi);
                    SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
                } else if (idx == activeEeAddr) {
                    SDL_FRect eeHi{bx - 3.0f, by - 2.0f, 24.0f, 13.0f};
                    SDL_SetRenderDrawColor(ren, 60, 125, 95, 255);
                    SDL_RenderFillRect(ren, &eeHi);
                    SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
                } else if (pic.eeprom[idx] != 0xFF) {
                    SDL_SetRenderDrawColor(ren, 135, 225, 255, 255);
                } else {
                    SDL_SetRenderDrawColor(ren, 150, 165, 185, 255);
                }

                char byteStr[8];
                if (isEditing) {
                    std::snprintf(byteStr, sizeof(byteStr), "%-2s", editor.inputBuf.c_str());
                } else {
                    std::snprintf(byteStr, sizeof(byteStr), "%02X", pic.eeprom[idx]);
                }
                SDL_RenderDebugText(ren, bx, by, byteStr);
            }
        }

        // Pie de ventana
        SDL_SetRenderDrawColor(ren, 155, 165, 185, 255);
        SDL_RenderDebugText(ren, 14.0f, 608.0f,
                            "Doble clic en W/TMR0/RAM/EEPROM edita HEX   [E] Exportar EEPROM   [+/-] Fosc (1-20 MHz)   [B] Breakpoint");

        SDL_RenderPresent(ren);
        SDL_Delay(16);
    }

    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}