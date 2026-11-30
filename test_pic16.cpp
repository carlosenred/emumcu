// Pruebas headless del nucleo PIC16F84. No abre ventana SDL.
#define SDL_MAIN_HANDLED 1
#define main pic16_gui_main
#include "pic16.cpp"
#undef main

#include <cstdio>
#include <string>

static int fallos = 0;

#define CHECK(cond, msg) do {                                              \
    if (!(cond)) {                                                         \
        std::printf("  FALLO: %s (linea %d)\n", msg, __LINE__);            \
        ++fallos;                                                          \
    }                                                                      \
} while (0)

static bool cargar(PIC16F84& pic, const char* nombre) {
    std::string ruta = std::string("C:\\Users\\Carlos\\Desktop\\emumcu\\emucpp\\") + nombre;
    if (!loadIntelHex(pic, ruta)) {
        std::printf("  FALLO: no se pudo cargar %s\n", nombre);
        ++fallos;
        return false;
    }
    return true;
}

static void testFlashBorrada() {
    PIC16F84 pic;
    for (int i = 0; i < PIC16F84::FLASH_SIZE; ++i) {
        if (pic.flash[i] != 0x3FFFu) {
            std::printf("  FALLO: flash[%04X]=0x%04X, esperado 0x3FFF\n",
                        i, pic.flash[i]);
            ++fallos;
            return;
        }
    }
    CHECK(pic.configWord == 0x3FFFu, "CONFIG por defecto");
    std::printf("  FLASH BORRADA: OK (0x3FFF en 1024 palabras)\n");
}

static void testLedHex() {
    PIC16F84 pic;
    if (!cargar(pic, "led.hex")) return;

    const uint16_t esperado[16] = {
        0x3000, 0x008A, 0x2804, 0x0000, 0x0803, 0x391F, 0x0083, 0x3000,
        0x1683, 0x0085, 0x0185, 0x301F, 0x1283, 0x0085, 0x280E, 0x0063
    };
    for (int i = 0; i < 16; ++i) CHECK(pic.flash[i] == esperado[i], "decodificacion led.hex");
    CHECK(pic.flash[16] == 0x3FFFu, "led.hex no debe ensuciar la flash tras el programa");
    CHECK(pic.configWord == 0x3FF1u, "CONFIG de led.hex");
    CHECK(!pic.isWdtEnabled(), "led.hex tiene WDT desactivado");

    for (int i = 0; i < 30; ++i) pic.step(1000000.0);
    CHECK(pic.pc == 0x000Eu, "led.hexPC final");
    CHECK(pic.readPortAPins() == 0x1Fu, "led.hex deja PORTA=0x1F");
    CHECK((pic.ram[PIC16F84::TRISA] & 0x1F) == 0x00u, "led.hex deja TRISA=0");
    std::printf("  LED.HEX: OK (PC=0x%04X PORTA=0x%02X CONFIG=0x%04X)\n",
                pic.pc, pic.readPortAPins(), pic.configWord);
}

static void testLedsHex() {
    PIC16F84 pic;
    if (!cargar(pic, "leds.hex")) return;

    bool vioHigh = false;
    bool vioLow = false;
    uint8_t anterior = pic.readPortBPins();
    for (int i = 0; i < 1400000; ++i) {
        pic.step(1000000.0);
        uint8_t actual = pic.readPortBPins();
        if (actual != anterior) {
            if (actual == 0xFFu) vioHigh = true;
            if (actual == 0x00u && vioHigh) vioLow = true;
            anterior = actual;
        }
        if (vioHigh && vioLow) break;
    }
    CHECK(vioHigh && vioLow, "leds.hex debe encender y apagar PORTB");
    CHECK(!pic.stackOverflow, "leds.hex desbordamiento de pila");
    CHECK(pic.readPortBPins() == 0x00u || pic.readPortBPins() == 0xFFu,
          "leds.hex PORTB estable");
    std::printf("  LEDS.HEX: OK (HIGH=%d LOW=%d ciclos=%llu pila=%d)\n",
                vioHigh ? 1 : 0, vioLow ? 1 : 0,
                (unsigned long long)pic.cycles, pic.stackDepth);
}

static void testPortsHex() {
    PIC16F84 pic;
    if (!cargar(pic, "ports.hex")) return;

    CHECK(pic.isWdtEnabled(), "ports.hex tiene WDT activado");
    // El firmware deja PORTA como entrada y copia los pines fisicos a PORTB.
    for (int bit = 0; bit < 5; ++bit) pic.setExternalInput(false, bit, true);
    for (int i = 0; i < 8; ++i) pic.step(1000000.0);
    CHECK(pic.readPortAPins() == 0x1Fu, "ports.hex PORTA=0x1F (entradas altas)");
    CHECK(pic.readPortBPins() == 0x1Fu, "ports.hex PORTB refleja PORTA");
    CHECK((pic.ram[PIC16F84::TRISA] & 0x1F) == 0x1Fu, "ports.hex TRISA=0x1F");
    CHECK(pic.ram[PIC16F84::TRISB] == 0u, "ports.hex TRISB=0");
    std::printf("  PORTS.HEX: OK (PORTA=0x%02X PORTB=0x%02X)\n",
                pic.readPortAPins(), pic.readPortBPins());
}

static void testResetConserva() {
    PIC16F84 pic;
    if (!cargar(pic, "led.hex")) return;

    pic.eeprom[3] = 0x5Au;
    for (int i = 0; i < 25; ++i) pic.step(1000000.0);
    CHECK(pic.pc == 0x000Eu, "PC antes del reset");

    pic.powerOnResetKeepFlashAndEeprom();
    CHECK(pic.pc == 0u, "RESET lleva el PC a 0");
    CHECK(pic.cycles == 0u, "RESETpone cycles a 0");
    CHECK(pic.flash[0] == 0x3000u, "RESET conserva la flash");
    CHECK(pic.flash[16] == 0x3FFFu, "RESET conserva la flash borrada");
    CHECK(pic.eeprom[3] == 0x5Au, "RESET conserva la EEPROM");
    CHECK(pic.ram[PIC16F84::STATUS] == (PIC16F84::BIT_PD | PIC16F84::BIT_TO),
          "RESET STATUS=TO|PD");
    CHECK(pic.ram[PIC16F84::TRISA] == 0x1Fu, "RESET deja TRISA como entrada");
    CHECK(pic.ram[PIC16F84::TRISB] == 0xFFu, "RESET deja TRISB como entrada");
    std::printf("  RESET PIC: OK (flash y EEPROM conservadas)\n");
}

static void testWdt() {
    PIC16F84 pic;
    if (!cargar(pic, "ports.hex")) return;

    bool disparo = false;
    for (int i = 0; i < 3200000; ++i) {
        pic.step(1000000.0);
        if (pic.wdtTriggeredFlag) { disparo = true; break; }
    }
    CHECK(disparo, "WDT debe disparar con ports.hex y prescaler 1:128");
    CHECK(pic.pc == 0u, "WDT reinicia el PC");
    CHECK((pic.ram[PIC16F84::STATUS] & PIC16F84::BIT_TO) == 0u, "WDT deja TO=0");
    std::printf("  WDT: OK (disparo=%d ciclos=%llu)\n",
                disparo ? 1 : 0, (unsigned long long)pic.cycles);
}

static void testRbif() {
    PIC16F84 pic;
    for (int bit = 4; bit < 8; ++bit) {
        pic.setExternalInput(true, bit, true);
        CHECK((pic.ram[PIC16F84::INTCON] & 0x01u) != 0u, "RBIF al cambiar RB4..RB7");
    }
    std::printf("  RBIF: OK\n");
}

static void ejecutaInstruccion(PIC16F84& pic, uint16_t inst, uint8_t wInicial) {
    for (int i = 0; i < PIC16F84::FLASH_SIZE; ++i) pic.flash[i] = 0x3FFFu;
    pic.flash[0] = inst;
    pic.pc = 0;
    pic.w = wInicial;
    pic.sleeping = false;
    pic.step(1000000.0);
}

static void testInstruccionesLiteral() {
    PIC16F84 pic;

    ejecutaInstruccion(pic, 0x390Fu, 0xF0); // ANDLW 0x0F
    CHECK(pic.w == 0x00u, "ANDLW calcula W");
    CHECK((pic.ram[PIC16F84::STATUS] & PIC16F84::BIT_Z) != 0u, "ANDLW pone Z");
    CHECK(disassemble(0x391Fu, false) == "ANDLW 0x1F", "disassemble ANDLW");

    ejecutaInstruccion(pic, 0x3A0Fu, 0xF0); // XORLW 0x0F
    CHECK(pic.w == 0xFFu, "XORLW calcula W");
    CHECK((pic.ram[PIC16F84::STATUS] & PIC16F84::BIT_Z) == 0u, "XORLW limpia Z");
    CHECK(disassemble(0x3A0Fu, false) == "XORLW 0x0F", "disassemble XORLW");

    ejecutaInstruccion(pic, 0x3C05u, 0x02); // SUBLW 0x05 -> 3
    CHECK(pic.w == 0x03u, "SUBLW calcula k-W");
    CHECK((pic.ram[PIC16F84::STATUS] & PIC16F84::BIT_C) != 0u, "SUBLW lleva C");
    CHECK((pic.ram[PIC16F84::STATUS] & PIC16F84::BIT_DC) != 0u, "SUBLW lleva DC");
    CHECK(disassemble(0x3C05u, false) == "SUBLW 0x05", "disassemble SUBLW");

    ejecutaInstruccion(pic, 0x3E05u, 0x02); // ADDLW 0x05
    CHECK(pic.w == 0x07u, "ADDLW calcula W");

    ejecutaInstruccion(pic, 0x380Fu, 0xF0); // IORLW 0x0F
    CHECK(pic.w == 0xFFu, "IORLW calcula W");
    std::printf("  LITERAL OPS: OK (ANDLW/XORLW/SUBLW/ADDLW/IORLW)\n");
}

static void testClrwYNop() {
    PIC16F84 pic;

    pic.ram[0x10] = 0xAAu;
    ejecutaInstruccion(pic, 0x0110u, 0x55); // CLRW con f=0x10 (don't care)
    CHECK(pic.w == 0x00u, "CLRW limpia W");
    CHECK((pic.ram[PIC16F84::STATUS] & PIC16F84::BIT_Z) != 0u, "CLRW pone Z");
    CHECK(pic.ram[0x10] == 0xAAu, "CLRW no debe borrar GPR 0x10");
    CHECK(disassemble(0x0110u, false) == "CLRW", "disassemble CLRW");

    ejecutaInstruccion(pic, 0x0020u, 0x55); // NOP variante
    CHECK(pic.w == 0x55u, "NOP no toca W");
    CHECK(disassemble(0x0020u, false) == "NOP", "disassemble NOP variante");
    std::printf("  CLRW/NOP: OK\n");
}

static void testPclathStatus() {
    PIC16F84 pic;

    pic.ram[PIC16F84::PCLATH] = 0x02u;
    pic.writeReg(PIC16F84::PCL, 0x34u);
    CHECK(pic.pc == 0x0234u, "PCL usa PCLATH<1:0>");

    pic.ram[PIC16F84::STATUS] = PIC16F84::BIT_PD | PIC16F84::BIT_TO;
    pic.writeReg(PIC16F84::STATUS, 0x00u);
    CHECK(pic.ram[PIC16F84::STATUS] == (PIC16F84::BIT_PD | PIC16F84::BIT_TO),
          "TO/PD no escribibles");
    std::printf("  PCLATH/STATUS: OK (PC=0x%04X STATUS=0x%02X)\n",
                pic.pc, pic.ram[PIC16F84::STATUS]);
}

static void testSleep() {
    PIC16F84 pic;

    ejecutaInstruccion(pic, 0x0063u, 0x00); // SLEEP
    CHECK(pic.sleeping, "SLEEP pone el nucleus dormido");

    pic.flash[1] = 0x3001u; // MOVLW 0x01: no debe ejecutarse dormido
    pic.pc = 1;
    pic.step(1000000.0);
    CHECK(pic.w == 0x00u, "SLEEP no fetchea instrucciones");

    pic.ram[PIC16F84::OPT_REG] = 0x07u; // PSA=0 -> WDT sin prescaler, ~18 ms
    bool disparo = false;
    for (int i = 0; i < 100000; ++i) {
        pic.step(1000000.0);
        if (pic.wdtTriggeredFlag) { disparo = true; break; }
    }
    CHECK(disparo, "WDT despierta/resetea desde SLEEP");
    CHECK(!pic.sleeping && pic.pc == 0u, "WDT limpia SLEEP y PC");
    std::printf("  SLEEP: OK (disparo=%d)\n", disparo ? 1 : 0);
}

static void testRechazaAvr() {
    PIC16F84 pic;
    std::string ruta = "C:\\Users\\Carlos\\Desktop\\emumcu\\emucpp\\Blink.ino.hex";
    bool aceptado = loadIntelHex(pic, ruta);
    CHECK(!aceptado, "Blink.ino.hex es AVR y debe rechazarse");
    CHECK(pic.lastLoadError.find("NO PIC16F84") != std::string::npos,
          "el rechazo debe explicar el motivo");
    std::printf("  HEX AVR RECHAZADO: OK (%s)\n", pic.lastLoadError.c_str());
}

int main() {
    std::printf("============================================================\n");
    std::printf("  TESTS PIC16F84 (headless)\n");
    std::printf("============================================================\n");
    testFlashBorrada();
    testLedHex();
    testLedsHex();
    testPortsHex();
    testResetConserva();
    testWdt();
    testRbif();
    testInstruccionesLiteral();
    testClrwYNop();
    testPclathStatus();
    testSleep();
    testRechazaAvr();
    std::printf("============================================================\n");
    if (fallos == 0) std::printf("  PIC16F84: TODO CORRECTO\n");
    else std::printf("  PIC16F84: %d FALLOS\n", fallos);
    std::printf("============================================================\n");
    return fallos == 0 ? 0 : 1;
}
