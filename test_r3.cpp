// Pruebas headless del nucleo Arduino Uno R3 / ATmega328P. No abre ventana SDL.
#define SDL_MAIN_HANDLED 1
#define main r3_gui_main
#include "r3v1.cpp"
#undef main

#include <cstdio>
#include <fstream>
#include <string>

static int fallos = 0;

#define CHECK(cond, msg) do {                                              \
    if (!(cond)) {                                                         \
        std::printf("  FALLO: %s (linea %d)\n", msg, __LINE__);            \
        ++fallos;                                                          \
    }                                                                      \
} while (0)

static const char* RUTA_BLINK = "C:\\Users\\Carlos\\Desktop\\emumcu\\emucpp\\Blink.ino.hex";

static void stepN(ATmega328P& m, int n) {
    for (int i = 0; i < n; ++i) m.step();
}

static void ejecuta(ATmega328P& m, uint16_t inst) {
    for (int i = 0; i < 16384; ++i) m.flash[i] = 0xFFFFu;
    m.flash[0] = inst;
    m.flash[1] = 0x0000u;
    m.pc = 0;
    m.programLoaded = true;
    m.step();
}

static void testCarga() {
    ATmega328P m;
    CHECK(m.loadHex(RUTA_BLINK), "carga de Blink.ino.hex");
    CHECK(m.programLoaded, "programLoaded despues de cargar");
    CHECK(m.flash[0] == 0x940Cu && m.flash[1] == 0x005Cu, "vector RESET = JMP 0x005C");
    CHECK(m.loadedFileName == "Blink.ino.hex", "nombre de archivo cargado");
    CHECK(m.pc == 0 && m.cycles == 0, "reset al cargar");

    uint16_t f0 = m.flash[0];
    for (int i = 0; i < 1000; ++i) m.step();
    m.reset();
    CHECK(m.flash[0] == f0 && m.programLoaded && m.pc == 0,
          "reset conserva FLASH y firmware cargado");

    const char* malo = "C:\\Users\\Carlos\\AppData\\Local\\Temp\\opencode\\r3_bad.hex";
    {
        std::ofstream f(malo);
        f << ":100000000C945C000C946E000C946E000C946E0055\n";
    }
    CHECK(!m.loadHex(malo), "HEX con checksum incorrecto debe rechazarse");
    CHECK(m.lastLoadError.find("checksum") != std::string::npos, "mensaje de checksum");
    std::printf("  CARGA HEX: OK\n");
}

static void testFlags() {
    ATmega328P m;
    m.sram[SREG_ADDR] = 0;
    ejecuta(m, 0x9478u); // SEI
    CHECK(m.getFlag(FLAG_I), "SEI activa el flag I");
    ejecuta(m, 0x94F8u); // CLI
    CHECK(!m.getFlag(FLAG_I), "CLI limpia el flag I");
    ejecuta(m, 0x9408u); // SEC
    CHECK(m.getFlag(FLAG_C), "SEC activa C");
    ejecuta(m, 0x9488u); // CLC
    CHECK(!m.getFlag(FLAG_C), "CLC limpia C");
    m.flash[0] = 0x9478u;
    int width = 1;
    CHECK(m.disassembleAt(0, width) == "0000: 9478  SEI", "disassemble SEI");
    std::printf("  SEx/CLx: OK\n");
}

static void testAdiwSbiw() {
    ATmega328P m;
    m.sram[24] = 0xFF;
    m.sram[25] = 0x00;
    ejecuta(m, 0x9601u); // ADIW R25:R24,1
    CHECK(m.sram[24] == 0x00 && m.sram[25] == 0x01, "ADIW R25:R24,1");
    CHECK(!m.getFlag(FLAG_Z), "ADIW no pone Z cuando el resultado no es 0");

    m.sram[24] = 0x00;
    m.sram[25] = 0x01;
    ejecuta(m, 0x9701u); // SBIW R25:R24,1
    CHECK(m.sram[24] == 0xFF && m.sram[25] == 0x00, "SBIW R25:R24,1");

    m.sram[24] = 0x00;
    m.sram[25] = 0x00;
    ejecuta(m, 0x9641u); // ADIW R25:R24,17 (inmediato con bits 7:6)
    CHECK(m.sram[24] == 0x11 && m.sram[25] == 0x00, "ADIW con K>15");
    std::printf("  ADIW/SBIW: OK\n");
}

static void testVectores() {
    ATmega328P m;
    m.programLoaded = true;
    for (int i = 0; i < 16384; ++i) m.flash[i] = 0xFFFFu;

    // TIMER0_OVF debe saltar a la palabra 0x0020, no a 0x0010.
    m.sram[SREG_ADDR] = 0x80;
    m.sram[TIMSK0_ADDR] = 0x01;
    m.sram[TIFR0_ADDR] = 0x01;
    m.step();
    CHECK(m.pc == VEC_TIMER0_OVF, "vector TIMER0_OVF = 0x0020");
    CHECK(!m.getFlag(FLAG_I), "I se limpia al entrar a ISR");

    // RETI restaura SREG (incluido I) desde la pila.
    m.setSP(0x08FC);
    m.sram[0x08FD] = 0x00; // PC bajo
    m.sram[0x08FE] = 0x00; // PC alto
    m.sram[0x08FF] = 0x80; // SREG guardado con I=1
    m.flash[VEC_TIMER0_OVF] = 0x9518u; // RETI
    m.pc = VEC_TIMER0_OVF;
    m.step();
    CHECK(m.getFlag(FLAG_I), "RETI restaura I desde SREG apilado");
    CHECK(m.pc == 0, "RETI vuelve a la direccion apilada");
    std::printf("  VECTORES/RETI: OK (TIMER0_OVF=0x%04X)\n", VEC_TIMER0_OVF);
}

static void testEeprom() {
    ATmega328P m;
    m.sram[EEARL_ADDR] = 0x10;
    m.sram[EEARH_ADDR] = 0x00;
    m.sram[EEDR_ADDR] = 0xA5;
    m.writeData(EECR_ADDR, (1 << 2) | (1 << 1)); // EEMPE+EEPE
    CHECK(m.eeprom[0x10] == 0xA5, "EEPROM escribe con EEMPE+EEPE");

    m.sram[EEDR_ADDR] = 0x00;
    m.writeData(EECR_ADDR, (1 << 0)); // EERE
    CHECK(m.readData(EEDR_ADDR) == 0xA5, "EEPROM lee con EERE");

    m.reset();
    CHECK(m.eeprom[0x10] == 0xA5, "EEPROM se conserva en reset");
    std::printf("  EEPROM: OK\n");
}

static void testTimers() {
    ATmega328P m;
    m.programLoaded = true;
    // Timer0 CTC + COMPA + pin OC0A (D6/PD6).
    m.sram[DDRD_ADDR] |= (1 << 6);
    m.sram[OCR0A_ADDR] = 10;
    m.sram[TCCR0A_ADDR] = (1 << 6) | (1 << 1); // COM0A toggle, WGM01 CTC
    m.sram[TCCR0B_ADDR] = (1 << 0);             // prescaler 1
    stepN(m, 20);
    CHECK((m.readData(TIFR0_ADDR) & (1 << 1)) != 0u, "Timer0 levanta OCF0A en CTC");
    CHECK(((m.readData(PIND_ADDR) >> 6) & 1u) != 0u, "Timer0 togglea OC0A en D6");

    // Timer1 Fast PWM en OCR1A (D9/PB1), duty ~25% con OCR1A=64, TOP=0x00FF.
    m = ATmega328P();
    m.programLoaded = true;
    m.sram[DDRB_ADDR] |= (1 << 1);
    m.writeData(OCR1AL_ADDR, 64);
    m.writeData(OCR1AH_ADDR, 0);
    m.sram[TCCR1A_ADDR] = (1 << 7) | (1 << 0); // COM1A clear, WGM10
    m.sram[TCCR1B_ADDR] = (1 << 3) | (1 << 0); // WGM12, prescaler 1
    CHECK(m.getPwmDutyPercent(9) == 25, "PWM Timer1 D9 reporta ~25%");
    stepN(m, 300);
    CHECK((m.readData(TIFR1_ADDR) & (1 << 1)) != 0u, "Timer1 levanta OCF1A");
    CHECK((m.readData(TIFR1_ADDR) & (1 << 0)) != 0u, "Timer1 levanta TOV1");

    // Timer2 Fast PWM en OCR2B (D3/PD3).
    m = ATmega328P();
    m.programLoaded = true;
    m.sram[DDRD_ADDR] |= (1 << 3);
    m.sram[OCR2B_ADDR] = 128;
    m.sram[TCCR2A_ADDR] = (1 << 5) | (1 << 1) | (1 << 0); // COM2B clear, fast PWM
    m.sram[TCCR2B_ADDR] = (1 << 0);
    CHECK(m.getPwmDutyPercent(3) == 50, "PWM Timer2 D3 reporta ~50%");
    stepN(m, 300);
    CHECK((m.readData(TIFR2_ADDR) & (1 << 2)) != 0u, "Timer2 levanta OCF2B");
    CHECK((m.readData(TIFR2_ADDR) & (1 << 0)) != 0u, "Timer2 levanta TOV2");
    std::printf("  TIMERS/PWM: OK\n");
}

static void testBlink() {
    ATmega328P m;
    CHECK(m.loadHex(RUTA_BLINK), "carga Blink para prueba de parpadeo");

    uint8_t last = (m.readData(PINB_ADDR) >> 5) & 1u; // estado inicial (LED apagado)
    int changes = 0;
    uint64_t cycleAtSecondChange = 0;
    for (int i = 0; i < 17000000; ++i) {
        m.step();
        uint8_t b = (m.readData(PINB_ADDR) >> 5) & 1u;
        if (b != last) {
            last = b;
            ++changes;
            if (changes == 2) cycleAtSecondChange = m.cycles;
            if (changes >= 3) break;
        }
    }
    CHECK(changes >= 2, "Blink enciende y apaga PB5");
    // delay(1000) a 16 MHz con prescaler 64 -> ~16.000.000 ciclos.
    CHECK(cycleAtSecondChange > 15000000ull && cycleAtSecondChange < 17000000ull,
          "delay(1000) tarda ~16M ciclos");
    std::printf("  BLINK 1s: OK (cambios=%d, 2o cambio en %llu ciclos)\n",
                changes, (unsigned long long)cycleAtSecondChange);
}

static void testSerial() {
    ATmega328P m;
    m.programLoaded = true;
    m.injectSerialByte('A');
    CHECK((m.readData(UCSR0A_ADDR) & 0x80u) == 0u, "RXC0 no se levanta inmediatamente (temporizado)");
    stepN(m, 200);
    CHECK((m.readData(UCSR0A_ADDR) & 0x80u) != 0u, "RXC0 se levanta tras 10 bits de UART");
    CHECK(m.readData(UDR0_ADDR) == 'A', "UDR0 devuelve el byte recibido");
    CHECK((m.readData(UCSR0A_ADDR) & 0x80u) == 0u, "RXC0 se limpia al leer UDR0");

    // TX temporizado: escribir UDR0 con TXEN0 debe limpiar UDRE0/TXC0 y reponerlos luego.
    m.sram[UCSR0B_ADDR] |= (1 << 3); // TXEN0
    m.sram[UCSR0A_ADDR] |= (1 << 5) | (1 << 6);
    m.writeData(UDR0_ADDR, 'X');
    CHECK((m.readData(UCSR0A_ADDR) & (1 << 5)) == 0u, "UDRE0 se limpia al escribir UDR0 con TXEN0");
    stepN(m, 200);
    CHECK((m.readData(UCSR0A_ADDR) & (1 << 5)) != 0u, "UDRE0 se repone tras enviar byte");
    CHECK((m.readData(UCSR0A_ADDR) & (1 << 6)) != 0u, "TXC0 se levanta tras enviar byte");
    std::printf("  SERIAL RX/TX: OK\n");
}

int main() {
    std::printf("============================================================\n");
    std::printf("  TESTS ARDUINO UNO R3 (headless)\n");
    std::printf("============================================================\n");

    testCarga();
    testFlags();
    testAdiwSbiw();
    testVectores();
    testSerial();
    testEeprom();
    testTimers();
    testBlink();

    std::printf("============================================================\n");
    if (fallos == 0) {
        std::printf("  ARDUINO UNO R3: TODO CORRECTO\n");
    } else {
        std::printf("  ARDUINO UNO R3: %d FALLOS\n", fallos);
    }
    std::printf("============================================================\n");
    return fallos ? 1 : 0;
}
