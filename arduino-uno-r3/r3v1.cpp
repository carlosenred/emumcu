#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace fs = std::filesystem;

// ============================================================================
// Direcciones clave en el espacio de datos del ATmega328P
// ============================================================================
constexpr uint16_t PINB_ADDR    = 0x23;
constexpr uint16_t DDRB_ADDR    = 0x24;
constexpr uint16_t PORTB_ADDR   = 0x25;

constexpr uint16_t PINC_ADDR    = 0x26;
constexpr uint16_t DDRC_ADDR    = 0x27;
constexpr uint16_t PORTC_ADDR   = 0x28;

constexpr uint16_t PIND_ADDR    = 0x29;
constexpr uint16_t DDRD_ADDR    = 0x2A;
constexpr uint16_t PORTD_ADDR   = 0x2B;

constexpr uint16_t TIFR0_ADDR   = 0x35;
constexpr uint16_t TIFR1_ADDR   = 0x36;
constexpr uint16_t TIFR2_ADDR   = 0x37;
constexpr uint16_t PCIFR_ADDR   = 0x3B;
constexpr uint16_t EIFR_ADDR    = 0x3C;
constexpr uint16_t EIMSK_ADDR   = 0x3D;
constexpr uint16_t PCICR_ADDR   = 0x68;

// EEPROM: registros IO 0x1F..0x22 -> direcciones de datos +0x20.
constexpr uint16_t EECR_ADDR    = 0x3F;
constexpr uint16_t EEDR_ADDR    = 0x40;
constexpr uint16_t EEARL_ADDR   = 0x41;
constexpr uint16_t EEARH_ADDR   = 0x42;
constexpr uint16_t GTCCR_ADDR   = 0x43;

constexpr uint16_t TCCR0A_ADDR  = 0x44;
constexpr uint16_t TCCR0B_ADDR  = 0x45;
constexpr uint16_t TCNT0_ADDR   = 0x46;
constexpr uint16_t OCR0A_ADDR   = 0x47;
constexpr uint16_t OCR0B_ADDR   = 0x48;

constexpr uint16_t SPL_ADDR     = 0x5D;
constexpr uint16_t SPH_ADDR     = 0x5E;
constexpr uint16_t SREG_ADDR    = 0x5F;

constexpr uint16_t EICRA_ADDR   = 0x69;
constexpr uint16_t PCMSK0_ADDR  = 0x6B;
constexpr uint16_t PCMSK1_ADDR  = 0x6C;
constexpr uint16_t PCMSK2_ADDR  = 0x6D;
constexpr uint16_t TIMSK0_ADDR  = 0x6E;
constexpr uint16_t TIMSK1_ADDR  = 0x6F;
constexpr uint16_t TIMSK2_ADDR  = 0x70;

constexpr uint16_t ADCL_ADDR    = 0x78;
constexpr uint16_t ADCH_ADDR    = 0x79;
constexpr uint16_t ADCSRA_ADDR  = 0x7A;
constexpr uint16_t ADCSRB_ADDR  = 0x7B;
constexpr uint16_t ADMUX_ADDR   = 0x7C;

constexpr uint16_t TCCR1A_ADDR  = 0x80;
constexpr uint16_t TCCR1B_ADDR  = 0x81;
constexpr uint16_t TCNT1L_ADDR  = 0x84;
constexpr uint16_t TCNT1H_ADDR  = 0x85;
constexpr uint16_t ICR1L_ADDR   = 0x86;
constexpr uint16_t ICR1H_ADDR   = 0x87;
constexpr uint16_t OCR1AL_ADDR  = 0x88;
constexpr uint16_t OCR1AH_ADDR  = 0x89;
constexpr uint16_t OCR1BL_ADDR  = 0x8A;
constexpr uint16_t OCR1BH_ADDR  = 0x8B;

constexpr uint16_t TCCR2A_ADDR  = 0xB0;
constexpr uint16_t TCCR2B_ADDR  = 0xB1;
constexpr uint16_t TCNT2_ADDR   = 0xB2;
constexpr uint16_t OCR2A_ADDR   = 0xB3;
constexpr uint16_t OCR2B_ADDR   = 0xB4;

constexpr uint16_t UCSR0A_ADDR  = 0xC0;
constexpr uint16_t UCSR0B_ADDR  = 0xC1;
constexpr uint16_t UCSR0C_ADDR  = 0xC2;
constexpr uint16_t UBRR0L_ADDR  = 0xC4;
constexpr uint16_t UBRR0H_ADDR  = 0xC5;
constexpr uint16_t UDR0_ADDR    = 0xC6;

// Vectores de interrupción del ATmega328P (dirección en PALABRAS de 16 bits).
// Cada vector ocupa 2 palabras (saltos JMP de 32 bits): 0x0000, 0x0002, 0x0004...
// Antes se usaban direcciones de byte / 2, asi TIMER0_OVF saltaba a 0x0010
// (vector de TIMER2_OVF) en vez de 0x0020, y Blink reiniciaba en bucle.
constexpr uint16_t VEC_INT0          = 0x0002;
constexpr uint16_t VEC_INT1          = 0x0004;
constexpr uint16_t VEC_PCINT0        = 0x0006;
constexpr uint16_t VEC_PCINT1        = 0x0008;
constexpr uint16_t VEC_PCINT2        = 0x000A;
constexpr uint16_t VEC_WDT           = 0x000C;
constexpr uint16_t VEC_TIMER2_COMPA  = 0x000E;
constexpr uint16_t VEC_TIMER2_COMPB  = 0x0010;
constexpr uint16_t VEC_TIMER2_OVF    = 0x0012;
constexpr uint16_t VEC_TIMER1_CAPT   = 0x0014;
constexpr uint16_t VEC_TIMER1_COMPA  = 0x0016;
constexpr uint16_t VEC_TIMER1_COMPB  = 0x0018;
constexpr uint16_t VEC_TIMER1_OVF    = 0x001A;
constexpr uint16_t VEC_TIMER0_COMPA  = 0x001C;
constexpr uint16_t VEC_TIMER0_COMPB  = 0x001E;
constexpr uint16_t VEC_TIMER0_OVF    = 0x0020;
constexpr uint16_t VEC_SPI_STC       = 0x0022;
constexpr uint16_t VEC_USART_RX      = 0x0024;
constexpr uint16_t VEC_USART_UDRE    = 0x0026;
constexpr uint16_t VEC_USART_TX      = 0x0028;
constexpr uint16_t VEC_ADC           = 0x002A;
constexpr uint16_t VEC_EE_READY      = 0x002C;
constexpr uint16_t VEC_ANALOG_COMP   = 0x002E;
constexpr uint16_t VEC_TWI           = 0x0030;
constexpr uint16_t VEC_SPM_READY     = 0x0032;

constexpr uint32_t DEFAULT_CLOCK_MHZ = 16;
constexpr uint32_t MIN_CLOCK_MHZ     = 4;
constexpr uint32_t MAX_CLOCK_MHZ     = 20;

enum SregFlags {
    FLAG_C = 0,
    FLAG_Z = 1,
    FLAG_N = 2,
    FLAG_V = 3,
    FLAG_S = 4,
    FLAG_H = 5,
    FLAG_T = 6,
    FLAG_I = 7
};

// ============================================================================
// Núcleo del Microcontrolador ATmega328P + ADC + PWM + INT0/INT1 + Timer0
// ============================================================================
class ATmega328P {
public:
    uint16_t flash[16384];
    uint8_t sram[2304];
    uint16_t analogValues[6]; // Valores 0..1023 para A0..A5
    uint8_t rxFifo[64];       // Buffer de recepcion serial (USART_RX)
    uint8_t rxHead = 0;
    uint8_t rxTail = 0;
    uint16_t pc;
    uint64_t cycles;
    uint32_t timer0PrescalerAcc;
    uint32_t timer1PrescalerAcc;
    uint32_t timer2PrescalerAcc;
    bool timer0Up = true;
    bool timer1Up = true;
    bool timer2Up = true;
    uint8_t eeprom[1024];      // se conserva a traves de reset(), como en silicio
    uint16_t tcnt1Temp = 0;    // registro temporal de acceso a TCNT1 de 16 bits

    struct RxPending { uint8_t byte; uint64_t due; };
    RxPending rxPending[64];
    uint8_t rxPendingHead = 0;
    uint8_t rxPendingTail = 0;
    bool uartTxActive = false;
    uint64_t uartTxDoneCycle = 0;
    bool ocLevel[3][2] = {{false, false}, {false, false}, {false, false}};

    uint32_t clockMhz;
    std::string serialLog;
    std::string loadedFileName;
    std::string lastLoadError;
    bool programLoaded;

    ATmega328P() {
        std::memset(eeprom, 0xFF, sizeof(eeprom));
        for (int i = 0; i < 6; ++i) analogValues[i] = 512;
        clockMhz = DEFAULT_CLOCK_MHZ;
        clearFlash();
        programLoaded = false;
        loadedFileName = "NINGUNO (FLASH VACIA)";
        reset();
    }

    uint64_t getClockHz() const {
        return static_cast<uint64_t>(clockMhz) * 1000000ULL;
    }

    void setClockMhz(uint32_t mhz) {
        clockMhz = std::clamp(mhz, MIN_CLOCK_MHZ, MAX_CLOCK_MHZ);
    }

    void reset() {
        std::memset(sram, 0, sizeof(sram));
        pc = 0x0000;
        cycles = 0;
        timer0PrescalerAcc = 0;
        timer1PrescalerAcc = 0;
        timer2PrescalerAcc = 0;
        timer0Up = true;
        timer1Up = true;
        timer2Up = true;
        tcnt1Temp = 0;
        serialLog.clear();
        rxHead = 0;
        rxTail = 0;
        rxPendingHead = 0;
        rxPendingTail = 0;
        uartTxActive = false;
        uartTxDoneCycle = 0;
        std::memset(ocLevel, 0, sizeof(ocLevel));

        sram[SPL_ADDR] = 0xFF;
        sram[SPH_ADDR] = 0x08;
        sram[UCSR0A_ADDR] = (1 << 5);
        sram[ADCSRA_ADDR] = (1 << 7);
    }

    void clearFlash() {
        std::memset(flash, 0xFF, sizeof(flash));
        programLoaded = false;
        loadedFileName = "NINGUNO (FLASH VACIA)";
        lastLoadError.clear();
    }

    bool loadHex(const std::string& filename) {
        std::ifstream file(filename);
        if (!file.is_open()) {
            lastLoadError = "No se puede abrir el archivo";
            return false;
        }

        clearFlash();
        std::string line;
        uint32_t upperAddr = 0;
        int dataRecords = 0;

        auto nibble = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            return -1;
        };
        auto hexByte = [&](size_t pos) -> int {
            if (pos + 1 >= line.size()) return -1;
            int hi = nibble(line[pos]);
            int lo = nibble(line[pos + 1]);
            return (hi < 0 || lo < 0) ? -1 : (hi * 16 + lo);
        };

        while (std::getline(file, line)) {
            while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' ')) {
                line.pop_back();
            }
            if (line.empty() || line[0] != ':') continue;

            int byteCount = hexByte(1);
            if (byteCount < 0 || line.size() < static_cast<size_t>(11 + byteCount * 2)) {
                lastLoadError = "HEX malformado (linea corta)";
                return false;
            }

            int checksum = 0;
            for (size_t p = 1; p < static_cast<size_t>(1 + (byteCount + 5) * 2); p += 2) {
                int v = hexByte(p);
                if (v < 0) {
                    lastLoadError = "HEX malformado (caracter no hexadecimal)";
                    return false;
                }
                checksum += v;
            }
            if ((checksum & 0xFF) != 0) {
                lastLoadError = "HEX corrupto (checksum incorrecto)";
                return false;
            }

            int addr       = (hexByte(3) << 8) | hexByte(5);
            int recordType = hexByte(7);

            if (recordType == 0x00) {
                ++dataRecords;
                for (int i = 0; i < byteCount; i += 2) {
                    int lowByte  = hexByte(9 + i * 2);
                    int highByte = (i + 1 < byteCount) ? hexByte(9 + (i + 1) * 2) : 0xFF;
                    uint32_t fullByteAddr = upperAddr + static_cast<uint32_t>(addr) + static_cast<uint32_t>(i);
                    if (fullByteAddr / 2 < 16384) {
                        flash[fullByteAddr / 2] = static_cast<uint16_t>((highByte << 8) | lowByte);
                    }
                }
            } else if (recordType == 0x01) {
                break;
            } else if (recordType == 0x02) {
                upperAddr = static_cast<uint32_t>((hexByte(9) << 8) | hexByte(11)) << 4;
            } else if (recordType == 0x04) {
                upperAddr = static_cast<uint32_t>((hexByte(9) << 8) | hexByte(11)) << 16;
            }
        }

        if (dataRecords == 0) {
            lastLoadError = "HEX sin datos de programa";
            return false;
        }

        reset();
        programLoaded = true;
        loadedFileName = fs::path(filename).filename().string();
        return true;
    }

    uint8_t readData(uint16_t addr) {
        if (addr >= 2304) return 0;
        if (addr == UDR0_ADDR && rxHead != rxTail) {
            uint8_t value = rxFifo[rxTail];
            rxTail = static_cast<uint8_t>((rxTail + 1) & 63);
            if (rxHead == rxTail) sram[UCSR0A_ADDR] &= ~(1 << 7); // RXC0 se limpia al leer UDR0
            return value;
        }
        return sram[addr];
    }

    void updateAdcConversion() {
        uint8_t ch = sram[ADMUX_ADDR] & 0x07;
        uint16_t raw = (ch < 6) ? (analogValues[ch] & 0x03FF) : 0;
        bool leftAdjust = ((sram[ADMUX_ADDR] & (1 << 5)) != 0);

        if (leftAdjust) {
            uint16_t shifted = static_cast<uint16_t>(raw << 6);
            sram[ADCL_ADDR] = shifted & 0xFF;
            sram[ADCH_ADDR] = (shifted >> 8) & 0xFF;
        } else {
            sram[ADCL_ADDR] = raw & 0xFF;
            sram[ADCH_ADDR] = (raw >> 8) & 0x03;
        }

        sram[ADCSRA_ADDR] &= ~(1 << 6);
        sram[ADCSRA_ADDR] |= (1 << 4);
    }

    void writeData(uint16_t addr, uint8_t val) {
        if (addr >= 2304) return;
        sram[addr] = val;

        if (addr == TIFR0_ADDR || addr == TIFR1_ADDR || addr == TIFR2_ADDR ||
            addr == EIFR_ADDR || addr == PCIFR_ADDR) {
            // Escribir un 1 en un flag lo limpia (write-1-to-clear).
            sram[addr] = static_cast<uint8_t>(sram[addr] & ~val);
            return;
        } else if (addr == TCCR0B_ADDR || addr == TCCR1B_ADDR || addr == TCCR2B_ADDR) {
            // Cambiar el prescaler reinicia el contador del prescaler.
            if (addr == TCCR0B_ADDR) timer0PrescalerAcc = 0;
            else if (addr == TCCR1B_ADDR) timer1PrescalerAcc = 0;
            else timer2PrescalerAcc = 0;
        } else if (addr == GTCCR_ADDR) {
            if (val & (1 << 0)) {
                timer0PrescalerAcc = 0;
                timer1PrescalerAcc = 0;
            }
            if (val & (1 << 1)) timer2PrescalerAcc = 0;
        } else if (addr == TCNT1L_ADDR || addr == TCNT1H_ADDR ||
                   addr == ICR1L_ADDR || addr == ICR1H_ADDR ||
                   addr == OCR1AL_ADDR || addr == OCR1AH_ADDR ||
                   addr == OCR1BL_ADDR || addr == OCR1BH_ADDR) {
            // Acceso a registros de 16 bits: escribir bajo llena el temporal,
            // escribir alto copia el temporal al byte bajo (como en silicio).
            if ((addr & 1) == 0) tcnt1Temp = val;
            else sram[addr - 1] = tcnt1Temp;
        } else if (addr == EECR_ADDR) {
            uint16_t eeAddr = static_cast<uint16_t>(sram[EEARL_ADDR] |
                (static_cast<uint16_t>(sram[EEARH_ADDR] & 0x03) << 8));
            if (val & (1 << 0)) { // EERE: dispara lectura
                sram[EEDR_ADDR] = (eeAddr < sizeof(eeprom)) ? eeprom[eeAddr] : 0xFF;
                val &= ~(1 << 0);
            }
            if (val & (1 << 1)) { // EEPE: requiere EEMPE en la misma escritura
                if ((val & (1 << 2)) && eeAddr < sizeof(eeprom)) {
                    eeprom[eeAddr] = sram[EEDR_ADDR];
                }
                val &= ~(1 << 1);  // EEPE se auto-limpia al terminar
                val &= ~(1 << 2);  // EEMPE solo dura 4 ciclos
            }
            sram[EECR_ADDR] = val;
            return;
        } else if (addr == PORTB_ADDR || addr == DDRB_ADDR) {
            sram[PINB_ADDR] = (sram[PINB_ADDR] & ~sram[DDRB_ADDR]) | (sram[PORTB_ADDR] & sram[DDRB_ADDR]);
            reapplyOcOutputs();
        } else if (addr == PORTC_ADDR || addr == DDRC_ADDR) {
            sram[PINC_ADDR] = (sram[PINC_ADDR] & ~sram[DDRC_ADDR]) | (sram[PORTC_ADDR] & sram[DDRC_ADDR]);
        } else if (addr == PORTD_ADDR || addr == DDRD_ADDR) {
            sram[PIND_ADDR] = (sram[PIND_ADDR] & ~sram[DDRD_ADDR]) | (sram[PORTD_ADDR] & sram[DDRD_ADDR]);
            reapplyOcOutputs();
        } else if (addr == UCSR0A_ADDR) {
            // TXC0 se limpia escribiendo 1; RXC0 no se puede escribir.
            sram[UCSR0A_ADDR] = static_cast<uint8_t>(val & ~(1 << 7));
        } else if (addr == UDR0_ADDR) {
            char c = static_cast<char>(val);
            if (c == '\r') return;
            if (c == '\n' || (c >= 32 && c <= 126) || c == '\t') {
                serialLog.push_back(c);
                if (serialLog.size() > 1024) {
                    serialLog.erase(0, serialLog.size() - 1024);
                }
            }
            if (sram[UCSR0B_ADDR] & (1 << 3)) { // TXEN0: temporiza 10 bits
                sram[UCSR0A_ADDR] &= ~((1 << 5) | (1 << 6)); // UDRE0 + TXC0
                uartTxActive = true;
                uartTxDoneCycle = cycles + 10ULL * uartBitCycles();
            } else {
                sram[UCSR0A_ADDR] |= (1 << 5) | (1 << 6);
            }
        } else if (addr == ADCSRA_ADDR) {
            if ((val & (1 << 7)) && (val & (1 << 6))) {
                updateAdcConversion();
            }
        }
    }

    void injectSerialByte(uint8_t b) {
        // Un byte serial tarda 10 bits en recibirse (start + 8 datos + stop).
        uint8_t next = static_cast<uint8_t>((rxPendingHead + 1) & 63);
        if (next == rxPendingTail) rxPendingTail = static_cast<uint8_t>((rxPendingTail + 1) & 63);
        rxPending[rxPendingHead].byte = b;
        rxPending[rxPendingHead].due = cycles + 10ULL * uartBitCycles();
        rxPendingHead = next;
    }

    void togglePinInput(uint16_t pinAddr, uint8_t bit) {
        if (pinAddr >= 2304 || bit >= 8) return;
        bool prevHigh = ((sram[pinAddr] >> bit) & 1) != 0;
        sram[pinAddr] ^= (1 << bit);
        bool nowHigh = ((sram[pinAddr] >> bit) & 1) != 0;

        if (pinAddr == PIND_ADDR && (sram[PCICR_ADDR] & (1 << 2)) &&
            (sram[PCMSK2_ADDR] & (1 << bit)) && (prevHigh != nowHigh)) {
            sram[PCIFR_ADDR] |= (1 << 2); // PCIF2
        }

        if (pinAddr == PIND_ADDR && bit == 2) {
            uint8_t isc0 = sram[EICRA_ADDR] & 0x03;
            bool trig = (isc0 == 0) ||
                        (isc0 == 1 && (prevHigh != nowHigh)) ||
                        (isc0 == 2 && prevHigh && !nowHigh) ||
                        (isc0 == 3 && !prevHigh && nowHigh);
            if (trig) sram[EIFR_ADDR] |= (1 << 0);
        } else if (pinAddr == PIND_ADDR && bit == 3) {
            uint8_t isc1 = (sram[EICRA_ADDR] >> 2) & 0x03;
            bool trig = (isc1 == 0) ||
                        (isc1 == 1 && (prevHigh != nowHigh)) ||
                        (isc1 == 2 && prevHigh && !nowHigh) ||
                        (isc1 == 3 && !prevHigh && nowHigh);
            if (trig) sram[EIFR_ADDR] |= (1 << 1);
        }
    }

    // Devuelve el ciclo util (0..100) de la salida PWM de un pin Arduino,
    // o -1 si el pin no esta configurado como salida de comparacion.
    int getPwmDutyPercent(int arduinoPin) const {
        uint8_t timer;
        uint8_t channel;
        uint8_t com;
        uint16_t ocr;
        uint16_t top;
        bool phase;
        bool fast;
        uint16_t pinAddr;
        uint8_t bit;

        if (arduinoPin == 6)       { timer = 0; channel = 0; pinAddr = PIND_ADDR; bit = 6; }
        else if (arduinoPin == 5)  { timer = 0; channel = 1; pinAddr = PIND_ADDR; bit = 5; }
        else if (arduinoPin == 9)  { timer = 1; channel = 0; pinAddr = PINB_ADDR; bit = 1; }
        else if (arduinoPin == 10) { timer = 1; channel = 1; pinAddr = PINB_ADDR; bit = 2; }
        else if (arduinoPin == 11) { timer = 2; channel = 0; pinAddr = PINB_ADDR; bit = 3; }
        else if (arduinoPin == 3)  { timer = 2; channel = 1; pinAddr = PIND_ADDR; bit = 3; }
        else return -1;

        if ((sram[pinAddr + 1] & (1 << bit)) == 0) return -1; //no es salida
        uint8_t shift = (channel == 0) ? 6 : 4;
        if (timer == 0) {
            com = (sram[TCCR0A_ADDR] >> shift) & 3;
            uint8_t wgm = timer01Wgm(false);
            top = timer01Top(false, wgm);
            ocr = (channel == 0) ? sram[OCR0A_ADDR] : sram[OCR0B_ADDR];
            phase = isPhaseCorrect(wgm, false);
            fast = isFastPwm(wgm, false);
        } else if (timer == 1) {
            com = (sram[TCCR1A_ADDR] >> shift) & 3;
            uint8_t wgm = timer01Wgm(true);
            top = timer01Top(true, wgm);
            ocr = read16(channel == 0 ? OCR1AL_ADDR : OCR1BL_ADDR);
            phase = isPhaseCorrect(wgm, true);
            fast = isFastPwm(wgm, true);
        } else {
            com = (sram[TCCR2A_ADDR] >> shift) & 3;
            uint8_t wgm = static_cast<uint8_t>(((sram[TCCR2B_ADDR] >> 3) & 1) << 2 | (sram[TCCR2A_ADDR] & 3));
            top = (wgm == 2 || wgm == 5 || wgm == 6 || wgm == 7) ? sram[OCR2A_ADDR] : 0xFF;
            ocr = (channel == 0) ? sram[OCR2A_ADDR] : sram[OCR2B_ADDR];
            phase = isPhaseCorrect(wgm, false);
            fast = isFastPwm(wgm, false);
        }
        if (com == 0 || top == 0) return -1;
        if (!phase && !fast) return 50; // CTC: toggle al comparar
        uint32_t percent = static_cast<uint32_t>((static_cast<uint64_t>(ocr) * 100ULL) / top);
        if (com == 3) percent = 100 - percent; // salida invertida
        return static_cast<int>(std::min<uint32_t>(100, percent));
    }

    uint8_t getPinEffectiveBrightness(int arduinoPin) const {
        int duty = getPwmDutyPercent(arduinoPin);
        if (duty >= 0) {
            return static_cast<uint8_t>(std::clamp<int>(255 * duty / 100, 0, 255));
        }

        bool high = false;
        if (arduinoPin >= 8 && arduinoPin <= 13) {
            high = ((sram[PINB_ADDR] >> (arduinoPin - 8)) & 1) != 0;
        } else if (arduinoPin >= 0 && arduinoPin <= 7) {
            high = ((sram[PIND_ADDR] >> arduinoPin) & 1) != 0;
        }
        return high ? 255 : 0;
    }

    void setFlag(SregFlags flag, bool state) {
        if (state) sram[SREG_ADDR] |= (1 << flag);
        else sram[SREG_ADDR] &= ~(1 << flag);
    }

    bool getFlag(SregFlags flag) const {
        return ((sram[SREG_ADDR] >> flag) & 1) != 0;
    }

    uint16_t getSP() const {
        return (static_cast<uint16_t>(sram[SPH_ADDR]) << 8) | sram[SPL_ADDR];
    }

    void setSP(uint16_t sp) {
        sram[SPL_ADDR] = sp & 0xFF;
        sram[SPH_ADDR] = (sp >> 8) & 0xFF;
    }

    void pushByte(uint8_t val) {
        uint16_t sp = getSP();
        writeData(sp, val);
        setSP(sp - 1);
    }

    uint8_t popByte() {
        uint16_t sp = getSP() + 1;
        setSP(sp);
        return readData(sp);
    }

    void pushPC(uint16_t addr) {
        pushByte(addr & 0xFF);
        pushByte((addr >> 8) & 0xFF);
    }

    uint16_t popPC() {
        uint8_t high = popByte();
        uint8_t low  = popByte();
        return (static_cast<uint16_t>(high) << 8) | low;
    }

    uint16_t getPointer(uint8_t regLow) const {
        return (static_cast<uint16_t>(sram[regLow + 1]) << 8) | sram[regLow];
    }

    void setPointer(uint8_t regLow, uint16_t val) {
        sram[regLow]     = val & 0xFF;
        sram[regLow + 1] = (val >> 8) & 0xFF;
    }

    uint32_t getTimer0Prescaler() const {
        uint8_t cs = sram[TCCR0B_ADDR] & 0x07;
        switch (cs) {
            case 1: return 1;
            case 2: return 8;
            case 3: return 64;
            case 4: return 256;
            case 5: return 1024;
            default: return 0;
        }
    }

    uint16_t read16(uint16_t loAddr) const {
        return static_cast<uint16_t>(sram[loAddr] | (static_cast<uint16_t>(sram[loAddr + 1]) << 8));
    }

    void write16(uint16_t loAddr, uint16_t value) {
        sram[loAddr]     = value & 0xFF;
        sram[loAddr + 1] = (value >> 8) & 0xFF;
    }

    static uint32_t csToPrescaler(uint8_t cs, bool timer2) {
        if (!timer2) {
            switch (cs) {
                case 1: return 1;
                case 2: return 8;
                case 3: return 64;
                case 4: return 256;
                case 5: return 1024;
                default: return 0;
            }
        }
        switch (cs) {
            case 1: return 1;
            case 2: return 8;
            case 3: return 32;
            case 4: return 64;
            case 5: return 128;
            case 6: return 256;
            case 7: return 1024;
            default: return 0;
        }
    }

    // wgm completo: bit2 = WGMn2 (TCCRnB.3), bits1:0 = WGMn1:0 (TCCRnA).
    uint8_t timer01Wgm(bool isTimer1) const {
        uint8_t ctlA = isTimer1 ? sram[TCCR1A_ADDR] : sram[TCCR0A_ADDR];
        uint8_t ctlB = isTimer1 ? sram[TCCR1B_ADDR] : sram[TCCR0B_ADDR];
        return static_cast<uint8_t>(((ctlB >> 3) & 1) << 2 | (ctlA & 0x03));
    }

    uint16_t timer01Top(bool isTimer1, uint8_t wgm) const {
        if (isTimer1) {
            switch (wgm) {
                case 1: return 0x00FF;
                case 2: return 0x01FF;
                case 3: return 0x03FF;
                case 5: return 0x00FF;
                case 6: return 0x01FF;
                case 7: return 0x03FF;
                case 4: case 9: case 11: case 15:
                    return read16(OCR1AL_ADDR);
                case 8: case 10: case 12: case 13: case 14:
                    return read16(ICR1L_ADDR);
                default: return 0xFFFF;
            }
        }
        if (wgm == 2 || wgm == 5 || wgm == 6 || wgm == 7) return sram[OCR0A_ADDR];
        return 0xFF;
    }

    static bool isPhaseCorrect(uint8_t wgm, bool isTimer1) {
        if (isTimer1) return wgm == 1 || wgm == 2 || wgm == 3 || wgm == 8 || wgm == 9 || wgm == 10 || wgm == 11;
        return wgm == 1 || wgm == 5;
    }

    static bool isFastPwm(uint8_t wgm, bool isTimer1) {
        if (isTimer1) return wgm == 5 || wgm == 6 || wgm == 7 || wgm == 14 || wgm == 15;
        return wgm == 3 || wgm == 7;
    }

    // Senal fisica de los pines OC0A/OC0B/OC1A/OC1B/OC2A/OC2B.
    void setOcLevel(uint8_t timer, uint8_t channel, bool high) {
        uint16_t pinAddr;
        uint8_t bit;
        if (timer == 0)      { pinAddr = PIND_ADDR; bit = (channel == 0) ? 6 : 5; } // D6 / D5
        else if (timer == 1) { pinAddr = PINB_ADDR; bit = (channel == 0) ? 1 : 2; } // D9 / D10
        else                 { pinAddr = (channel == 0) ? PINB_ADDR : PIND_ADDR;    // D11 / D3
                               bit = (channel == 0) ? 3 : 3; }
        uint16_t ddrAddr = pinAddr + 1; // PINx -> DDRx -> PORTx
        ocLevel[timer][channel] = high;
        if ((sram[ddrAddr] & (1 << bit)) == 0) return; // el pin es entrada
        if (high) sram[pinAddr] |= (1 << bit);
        else      sram[pinAddr] &= ~(1 << bit);
    }

    void reapplyOcOutputs() {
        for (int t = 0; t < 3; ++t) {
            for (int c = 0; c < 2; ++c) setOcLevel(static_cast<uint8_t>(t), static_cast<uint8_t>(c), ocLevel[t][c]);
        }
    }

    void ocAction(uint8_t timer, uint8_t channel, uint8_t com, bool match,
                  bool bottom, bool up, bool phase, bool fast) {
        if (com == 0) return;
        bool high;
        if (phase) {
            // PWM de fase correcta: COM=2 borra subiendo y pone bajando.
            high = (com == 2) ? !up : up;
            if (match) setOcLevel(timer, channel, high);
        } else if (fast) {
            // Fast PWM: se pone en BOTTOM y se borra en la comparacion.
            if (bottom) setOcLevel(timer, channel, com == 2);
            if (match)  setOcLevel(timer, channel, com == 3);
        } else if (match) {
            // CTC / normal con salida de comparacion: conmuta.
            uint16_t pinAddr = (timer == 0) ? PIND_ADDR : (timer == 1 ? PINB_ADDR :
                               (channel == 0 ? PINB_ADDR : PIND_ADDR));
            uint8_t bit = (timer == 0) ? ((channel == 0) ? 6 : 5) :
                          (timer == 1 ? ((channel == 0) ? 1 : 2) : 3);
            uint16_t ddrAddr = pinAddr + 1;
            if (sram[ddrAddr] & (1 << bit)) sram[pinAddr] ^= (1 << bit);
        }
    }

    void tickTimer0(uint32_t ticks) {
        uint32_t prescaler = getTimer0Prescaler();
        if (prescaler == 0) return;
        timer0PrescalerAcc += ticks;
        uint8_t wgm = timer01Wgm(false);
        uint16_t top = timer01Top(false, wgm);
        bool phase = isPhaseCorrect(wgm, false);
        bool fast = isFastPwm(wgm, false);
        uint8_t ocrA = sram[OCR0A_ADDR];
        uint8_t ocrB = sram[OCR0B_ADDR];
        uint8_t comA = (sram[TCCR0A_ADDR] >> 6) & 3;
        uint8_t comB = (sram[TCCR0A_ADDR] >> 4) & 3;

        while (timer0PrescalerAcc >= prescaler) {
            timer0PrescalerAcc -= prescaler;
            uint8_t c = sram[TCNT0_ADDR];
            bool mA = (c == ocrA);
            bool mB = (c == ocrB);
            if (mA) sram[TIFR0_ADDR] |= (1 << 1);
            if (mB) sram[TIFR0_ADDR] |= (1 << 2);
            bool bottom = false;
            if (phase) {
                if (c == top) { c = static_cast<uint8_t>(top - 1); timer0Up = false; }
                else if (c == 0) { bottom = true; timer0Up = true; sram[TIFR0_ADDR] |= (1 << 0); }
                else if (timer0Up) ++c;
                else --c;
            } else if (c >= top) {
                c = 0;
                bottom = true;
                sram[TIFR0_ADDR] |= (1 << 0);
            } else {
                ++c;
            }
            sram[TCNT0_ADDR] = c;
            ocAction(0, 0, comA, mA, bottom, timer0Up, phase, fast);
            ocAction(0, 1, comB, mB, bottom, timer0Up, phase, fast);
        }
    }

    void tickTimer1(uint32_t ticks) {
        uint32_t prescaler = csToPrescaler(sram[TCCR1B_ADDR] & 0x07, false);
        if (prescaler == 0) return;
        timer1PrescalerAcc += ticks;
        uint8_t wgm = timer01Wgm(true);
        uint16_t top = timer01Top(true, wgm);
        bool phase = isPhaseCorrect(wgm, true);
        bool fast = isFastPwm(wgm, true);
        uint16_t ocrA = read16(OCR1AL_ADDR);
        uint16_t ocrB = read16(OCR1BL_ADDR);
        uint8_t comA = (sram[TCCR1A_ADDR] >> 6) & 3;
        uint8_t comB = (sram[TCCR1A_ADDR] >> 4) & 3;

        while (timer1PrescalerAcc >= prescaler) {
            timer1PrescalerAcc -= prescaler;
            uint16_t c = read16(TCNT1L_ADDR);
            bool mA = (c == ocrA);
            bool mB = (c == ocrB);
            if (mA) sram[TIFR1_ADDR] |= (1 << 1);
            if (mB) sram[TIFR1_ADDR] |= (1 << 2);
            bool bottom = false;
            if (phase) {
                if (c == top) { c = static_cast<uint16_t>(top - 1); timer1Up = false; }
                else if (c == 0) { bottom = true; timer1Up = true; sram[TIFR1_ADDR] |= (1 << 0); }
                else if (timer1Up) ++c;
                else --c;
            } else if (c >= top) {
                c = 0;
                bottom = true;
                sram[TIFR1_ADDR] |= (1 << 0);
            } else {
                ++c;
            }
            write16(TCNT1L_ADDR, c);
            ocAction(1, 0, comA, mA, bottom, timer1Up, phase, fast);
            ocAction(1, 1, comB, mB, bottom, timer1Up, phase, fast);
        }
    }

    void tickTimer2(uint32_t ticks) {
        uint32_t prescaler = csToPrescaler(sram[TCCR2B_ADDR] & 0x07, true);
        if (prescaler == 0) return;
        timer2PrescalerAcc += ticks;
        uint8_t wgm = timer01Wgm(false);
        // Timer2 usa sus propios registros, no los de Timer0.
        wgm = static_cast<uint8_t>(((sram[TCCR2B_ADDR] >> 3) & 1) << 2 | (sram[TCCR2A_ADDR] & 0x03));
        uint16_t top = (wgm == 2 || wgm == 5 || wgm == 6 || wgm == 7) ? sram[OCR2A_ADDR] : 0xFF;
        bool phase = isPhaseCorrect(wgm, false);
        bool fast = isFastPwm(wgm, false);
        uint8_t ocrA = sram[OCR2A_ADDR];
        uint8_t ocrB = sram[OCR2B_ADDR];
        uint8_t comA = (sram[TCCR2A_ADDR] >> 6) & 3;
        uint8_t comB = (sram[TCCR2A_ADDR] >> 4) & 3;

        while (timer2PrescalerAcc >= prescaler) {
            timer2PrescalerAcc -= prescaler;
            uint8_t c = sram[TCNT2_ADDR];
            bool mA = (c == ocrA);
            bool mB = (c == ocrB);
            if (mA) sram[TIFR2_ADDR] |= (1 << 1);
            if (mB) sram[TIFR2_ADDR] |= (1 << 2);
            bool bottom = false;
            if (phase) {
                if (c == top) c = static_cast<uint8_t>(top - 1);
                else if (c == 0) { bottom = true; timer2Up = true; sram[TIFR2_ADDR] |= (1 << 0); }
                else if (timer2Up) ++c;
                else --c;
            } else if (c >= top) {
                c = 0;
                bottom = true;
                sram[TIFR2_ADDR] |= (1 << 0);
            } else {
                ++c;
            }
            sram[TCNT2_ADDR] = c;
            ocAction(2, 0, comA, mA, bottom, timer2Up, phase, fast);
            ocAction(2, 1, comB, mB, bottom, timer2Up, phase, fast);
        }
    }

    uint64_t uartBitCycles() const {
        uint64_t ubrr = static_cast<uint64_t>(sram[UBRR0L_ADDR] | (static_cast<uint16_t>(sram[UBRR0H_ADDR]) << 8));
        uint64_t factor = ((sram[UCSR0A_ADDR] & (1 << 1)) != 0) ? 8ULL : 16ULL;
        return factor * (ubrr + 1ULL); // 10 bits por byte: 1 start + 8 datos + 1 stop
    }

    void updateUart() {
        if (uartTxActive && cycles >= uartTxDoneCycle) {
            uartTxActive = false;
            sram[UCSR0A_ADDR] |= (1 << 5) | (1 << 6); // UDRE0 + TXC0
        }
        while (rxPendingTail != rxPendingHead && cycles >= rxPending[rxPendingTail].due) {
            uint8_t f = static_cast<uint8_t>((rxHead + 1) & 63);
            if (f == rxTail) rxTail = static_cast<uint8_t>((rxTail + 1) & 63);
            rxFifo[rxHead] = rxPending[rxPendingTail].byte;
            rxHead = f;
            sram[UCSR0A_ADDR] |= (1 << 7); // RXC0
            rxPendingTail = static_cast<uint8_t>((rxPendingTail + 1) & 63);
        }
    }

    void triggerInterruptVector(uint16_t vectorWordAddr) {
        // El hardware guarda SREG (con I=1) antes de entrar a la ISR; RETI lo
        // restaura. Asi se recuperan C/Z/N/V y se vuelve a habilitar I.
        pushByte(sram[SREG_ADDR]);
        setFlag(FLAG_I, false);
        pushPC(pc);
        pc = vectorWordAddr;
        cycles += 4;
    }

    void updateTimersAndInterrupts(uint32_t elapsedCycles) {
        tickTimer0(elapsedCycles);
        tickTimer1(elapsedCycles);
        tickTimer2(elapsedCycles);
        updateUart();

        if (!getFlag(FLAG_I)) return;

        // Se despachan en orden de vector (prioridad hardware).
        if ((sram[EIMSK_ADDR] & (1 << 0)) && (sram[EIFR_ADDR] & (1 << 0))) {
            sram[EIFR_ADDR] &= ~(1 << 0);
            triggerInterruptVector(VEC_INT0);
            return;
        }
        if ((sram[EIMSK_ADDR] & (1 << 1)) && (sram[EIFR_ADDR] & (1 << 1))) {
            sram[EIFR_ADDR] &= ~(1 << 1);
            triggerInterruptVector(VEC_INT1);
            return;
        }
        if ((sram[PCICR_ADDR] & (1 << 2)) && (sram[PCIFR_ADDR] & (1 << 2))) {
            sram[PCIFR_ADDR] &= ~(1 << 2);
            triggerInterruptVector(VEC_PCINT2);
            return;
        }
        if ((sram[TIMSK2_ADDR] & (1 << 1)) && (sram[TIFR2_ADDR] & (1 << 1))) {
            sram[TIFR2_ADDR] &= ~(1 << 1);
            triggerInterruptVector(VEC_TIMER2_COMPA);
            return;
        }
        if ((sram[TIMSK2_ADDR] & (1 << 2)) && (sram[TIFR2_ADDR] & (1 << 2))) {
            sram[TIFR2_ADDR] &= ~(1 << 2);
            triggerInterruptVector(VEC_TIMER2_COMPB);
            return;
        }
        if ((sram[TIMSK2_ADDR] & (1 << 0)) && (sram[TIFR2_ADDR] & (1 << 0))) {
            sram[TIFR2_ADDR] &= ~(1 << 0);
            triggerInterruptVector(VEC_TIMER2_OVF);
            return;
        }
        if ((sram[TIMSK1_ADDR] & (1 << 5)) && (sram[TIFR1_ADDR] & (1 << 5))) {
            sram[TIFR1_ADDR] &= ~(1 << 5);
            triggerInterruptVector(VEC_TIMER1_CAPT);
            return;
        }
        if ((sram[TIMSK1_ADDR] & (1 << 1)) && (sram[TIFR1_ADDR] & (1 << 1))) {
            sram[TIFR1_ADDR] &= ~(1 << 1);
            triggerInterruptVector(VEC_TIMER1_COMPA);
            return;
        }
        if ((sram[TIMSK1_ADDR] & (1 << 2)) && (sram[TIFR1_ADDR] & (1 << 2))) {
            sram[TIFR1_ADDR] &= ~(1 << 2);
            triggerInterruptVector(VEC_TIMER1_COMPB);
            return;
        }
        if ((sram[TIMSK1_ADDR] & (1 << 0)) && (sram[TIFR1_ADDR] & (1 << 0))) {
            sram[TIFR1_ADDR] &= ~(1 << 0);
            triggerInterruptVector(VEC_TIMER1_OVF);
            return;
        }
        if ((sram[TIMSK0_ADDR] & (1 << 1)) && (sram[TIFR0_ADDR] & (1 << 1))) {
            sram[TIFR0_ADDR] &= ~(1 << 1);
            triggerInterruptVector(VEC_TIMER0_COMPA);
            return;
        }
        if ((sram[TIMSK0_ADDR] & (1 << 2)) && (sram[TIFR0_ADDR] & (1 << 2))) {
            sram[TIFR0_ADDR] &= ~(1 << 2);
            triggerInterruptVector(VEC_TIMER0_COMPB);
            return;
        }
        if ((sram[TIMSK0_ADDR] & (1 << 0)) && (sram[TIFR0_ADDR] & (1 << 0))) {
            sram[TIFR0_ADDR] &= ~(1 << 0);
            triggerInterruptVector(VEC_TIMER0_OVF);
            return;
        }
        // USART recepcion: RXC0 se limpia dentro de la ISR al leer UDR0.
        if ((sram[UCSR0B_ADDR] & (1 << 7)) && (sram[UCSR0A_ADDR] & (1 << 7))) {
            triggerInterruptVector(VEC_USART_RX);
            return;
        }
        if ((sram[UCSR0B_ADDR] & (1 << 5)) && (sram[UCSR0A_ADDR] & (1 << 5))) {
            triggerInterruptVector(VEC_USART_UDRE);
            return;
        }
        if ((sram[UCSR0B_ADDR] & (1 << 6)) && (sram[UCSR0A_ADDR] & (1 << 6))) {
            sram[UCSR0A_ADDR] &= ~(1 << 6); // TXC0 se limpia al entrar a la ISR
            triggerInterruptVector(VEC_USART_TX);
            return;
        }
        // ADC: ADIF se limpia escribiendo un 1 logico ( aqui directamente ).
        if ((sram[ADCSRA_ADDR] & (1 << 3)) && (sram[ADCSRA_ADDR] & (1 << 4))) {
            sram[ADCSRA_ADDR] &= ~(1 << 4);
            triggerInterruptVector(VEC_ADC);
            return;
        }
        // EEPROM ready es nivel: EERIE=1 mientras EEPE=0. No tiene flag propio.
        if ((sram[EECR_ADDR] & (1 << 3)) && !(sram[EECR_ADDR] & (1 << 1))) {
            triggerInterruptVector(VEC_EE_READY);
            return;
        }
    }

    void updateAddFlags(uint8_t rd, uint8_t rr, uint8_t res) {
        bool r7 = (rd >> 7) & 1;
        bool m7 = (rr >> 7) & 1;
        bool q7 = (res >> 7) & 1;
        bool r3 = (rd >> 3) & 1;
        bool m3 = (rr >> 3) & 1;
        bool q3 = (res >> 3) & 1;

        setFlag(FLAG_H, (r3 && m3) || (m3 && !q3) || (!q3 && r3));
        setFlag(FLAG_V, (r7 && m7 && !q7) || (!r7 && !m7 && q7));
        setFlag(FLAG_N, q7);
        setFlag(FLAG_Z, res == 0);
        setFlag(FLAG_C, (r7 && m7) || (m7 && !q7) || (!q7 && r7));
        setFlag(FLAG_S, getFlag(FLAG_N) ^ getFlag(FLAG_V));
    }

    void updateSubFlags(uint8_t rd, uint8_t rr, uint8_t res) {
        bool r7 = (rd >> 7) & 1;
        bool m7 = (rr >> 7) & 1;
        bool q7 = (res >> 7) & 1;
        bool r3 = (rd >> 3) & 1;
        bool m3 = (rr >> 3) & 1;
        bool q3 = (res >> 3) & 1;

        setFlag(FLAG_H, (!r3 && m3) || (m3 && q3) || (q3 && !r3));
        setFlag(FLAG_V, (r7 && !m7 && !q7) || (!r7 && m7 && q7));
        setFlag(FLAG_N, q7);
        setFlag(FLAG_Z, res == 0);
        setFlag(FLAG_C, (!r7 && m7) || (m7 && q7) || (q7 && !r7));
        setFlag(FLAG_S, getFlag(FLAG_N) ^ getFlag(FLAG_V));
    }

    void updateLogicFlags(uint8_t res) {
        setFlag(FLAG_V, false);
        setFlag(FLAG_N, (res & 0x80) != 0);
        setFlag(FLAG_Z, res == 0);
        setFlag(FLAG_S, getFlag(FLAG_N));
    }

    bool shouldSkipNextInstruction(uint16_t nextOp) const {
        return ((nextOp & 0xFE0E) == 0x940C) ||
               ((nextOp & 0xFE0E) == 0x940E) ||
               ((nextOp & 0xFE0F) == 0x9000) ||
               ((nextOp & 0xFE0F) == 0x9200);
    }

    std::string disassembleAt(uint16_t wordAddr, int& wordWidth) const {
        wordWidth = 1;
        uint16_t op = flash[wordAddr & 0x3FFF];
        char line[64];

        if (op == 0x0000) {
            std::snprintf(line, sizeof(line), "%04X: %04X  NOP", wordAddr, op);
            return line;
        }
        if ((op & 0xF000) == 0xE000) {
            uint8_t d = 16 + ((op >> 4) & 0x0F);
            uint8_t k = ((op & 0x0F00) >> 4) | (op & 0x000F);
            std::snprintf(line, sizeof(line), "%04X: %04X  LDI R%d,0x%02X", wordAddr, op, d, k);
            return line;
        }
        if ((op & 0xF800) == 0xB800) {
            uint8_t r = (op >> 4) & 0x1F;
            uint8_t a = ((op & 0x0600) >> 5) | (op & 0x000F);
            std::snprintf(line, sizeof(line), "%04X: %04X  OUT 0x%02X,R%d", wordAddr, op, a, r);
            return line;
        }
        if ((op & 0xF800) == 0xB000) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t a = ((op & 0x0600) >> 5) | (op & 0x000F);
            std::snprintf(line, sizeof(line), "%04X: %04X  IN R%d,0x%02X", wordAddr, op, d, a);
            return line;
        }
        if ((op & 0xFF00) == 0x9A00) {
            uint8_t a = (op >> 3) & 0x1F;
            uint8_t b = op & 0x07;
            std::snprintf(line, sizeof(line), "%04X: %04X  SBI 0x%02X,%d", wordAddr, op, a, b);
            return line;
        }
        if ((op & 0xFF00) == 0x9800) {
            uint8_t a = (op >> 3) & 0x1F;
            uint8_t b = op & 0x07;
            std::snprintf(line, sizeof(line), "%04X: %04X  CBI 0x%02X,%d", wordAddr, op, a, b);
            return line;
        }
        if ((op & 0xF000) == 0xC000) {
            int16_t k = op & 0x0FFF;
            if (k & 0x0800) k |= 0xF000;
            std::snprintf(line, sizeof(line), "%04X: %04X  RJMP %+d", wordAddr, op, k);
            return line;
        }
        if ((op & 0xFE0E) == 0x940C) {
            wordWidth = 2;
            uint16_t low = flash[(wordAddr + 1) & 0x3FFF];
            std::snprintf(line, sizeof(line), "%04X: %04X  JMP %04X", wordAddr, op, low);
            return line;
        }
        if ((op & 0xFE0E) == 0x940E) {
            wordWidth = 2;
            uint16_t low = flash[(wordAddr + 1) & 0x3FFF];
            std::snprintf(line, sizeof(line), "%04X: %04X  CALL %04X", wordAddr, op, low);
            return line;
        }
        if (op == 0x9508) {
            std::snprintf(line, sizeof(line), "%04X: %04X  RET", wordAddr, op);
            return line;
        }
        if (op == 0x9518) {
            std::snprintf(line, sizeof(line), "%04X: %04X  RETI", wordAddr, op);
            return line;
        }
        if ((op & 0xFC00) == 0x0C00) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t r = ((op & 0x0200) >> 5) | (op & 0x000F);
            std::snprintf(line, sizeof(line), "%04X: %04X  ADD R%d,R%d", wordAddr, op, d, r);
            return line;
        }
        if ((op & 0xFC00) == 0x1800) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t r = ((op & 0x0200) >> 5) | (op & 0x000F);
            std::snprintf(line, sizeof(line), "%04X: %04X  SUB R%d,R%d", wordAddr, op, d, r);
            return line;
        }
        if ((op & 0xFC00) == 0x2C00) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t r = ((op & 0x0200) >> 5) | (op & 0x000F);
            std::snprintf(line, sizeof(line), "%04X: %04X  MOV R%d,R%d", wordAddr, op, d, r);
            return line;
        }
        if ((op & 0xFF0F) == 0x9408) {
            static const char* names[8] = {"C", "Z", "N", "V", "S", "H", "T", "I"};
            uint8_t bit = (op >> 4) & 0x07;
            const char* mn = ((op & 0x0080) != 0) ? "CL" : "SE";
            std::snprintf(line, sizeof(line), "%04X: %04X  %s%s", wordAddr, op, mn, names[bit]);
            return line;
        }
        if ((op & 0xFE00) == 0x9600) {
            uint8_t reg = 24 + 2 * ((op >> 4) & 0x03);
            uint8_t k = static_cast<uint8_t>((((op & 0x00C0) >> 6) << 4) | (op & 0x000F));
            const char* mn = ((op & 0x0100) == 0) ? "ADIW" : "SBIW";
            std::snprintf(line, sizeof(line), "%04X: %04X  %s R%d:R%d,0x%02X",
                          wordAddr, op, mn, reg + 1, reg, k);
            return line;
        }
        if ((op & 0xFE0F) == 0x9405 || (op & 0xFE0F) == 0x9406 ||
            (op & 0xFE0F) == 0x9407 || (op & 0xFE0F) == 0x9402) {
            static const char* mn = (op & 0x000F) == 0x05 ? "ASR" :
                                    (op & 0x000F) == 0x06 ? "LSR" :
                                    (op & 0x000F) == 0x07 ? "ROR" : "SWAP";
            std::snprintf(line, sizeof(line), "%04X: %04X  %s R%d", wordAddr, op, mn, (op >> 4) & 0x1F);
            return line;
        }
        if ((op & 0xFC00) == 0x9C00) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t r = ((op & 0x0200) >> 5) | (op & 0x000F);
            std::snprintf(line, sizeof(line), "%04X: %04X  MUL R%d,R%d", wordAddr, op, d, r);
            return line;
        }
        if ((op & 0xFE0F) == 0x9000 || (op & 0xFE0F) == 0x9200) {
            wordWidth = 2;
            uint16_t k = flash[(wordAddr + 1) & 0x3FFF];
            if ((op & 0xFE0F) == 0x9000)
                std::snprintf(line, sizeof(line), "%04X: %04X  LDS R%d,0x%04X", wordAddr, op, (op >> 4) & 0x1F, k);
            else
                std::snprintf(line, sizeof(line), "%04X: %04X  STS 0x%04X,R%d", wordAddr, op, k, (op >> 4) & 0x1F);
            return line;
        }
        if ((op & 0xF000) == 0xD000) {
            int16_t k = op & 0x0FFF;
            if (k & 0x0800) k |= 0xF000;
            std::snprintf(line, sizeof(line), "%04X: %04X  RCALL %+d", wordAddr, op, k);
            return line;
        }
        if ((op & 0xFF08) == 0xFC00 || (op & 0xFF08) == 0xFE00) {
            const char* mn = ((op & 0x0100) != 0) ? "SBRS" : "SBRC";
            std::snprintf(line, sizeof(line), "%04X: %04X  %s R%d,%d",
                          wordAddr, op, mn, (op >> 4) & 0x1F, op & 0x07);
            return line;
        }

        std::snprintf(line, sizeof(line), "%04X: %04X  WORD", wordAddr, op);
        return line;
    }

    void step() {
        if (!programLoaded) return;

        uint64_t prevCycles = cycles;
        if (pc >= 16384) pc = 0;
        uint16_t op = flash[pc];
        pc = (pc + 1) & 0x3FFF;
        cycles += 1;

        if (op == 0x0000) {
            goto end_step;
        }
        if ((op & 0xFF00) == 0x0100) {
            uint8_t d = ((op >> 4) & 0x0F) * 2;
            uint8_t r = (op & 0x0F) * 2;
            sram[d]     = sram[r];
            sram[d + 1] = sram[r + 1];
            goto end_step;
        }
        if ((op & 0xFC00) == 0x0400) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t r = ((op & 0x0200) >> 5) | (op & 0x000F);
            uint8_t borrow = getFlag(FLAG_C) ? 1 : 0;
            uint8_t res = sram[d] - sram[r] - borrow;
            bool zPrev = getFlag(FLAG_Z); // CPC: Z = Z anterior AND (res==0)
            updateSubFlags(sram[d], sram[r], res);
            setFlag(FLAG_Z, zPrev && res == 0);
            goto end_step;
        }
        if ((op & 0xFC00) == 0x0800) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t r = ((op & 0x0200) >> 5) | (op & 0x000F);
            uint8_t borrow = getFlag(FLAG_C) ? 1 : 0;
            uint8_t res = sram[d] - sram[r] - borrow;
            bool zPrev = getFlag(FLAG_Z); // SBC: Z = Z anterior AND (res==0)
            updateSubFlags(sram[d], sram[r], res);
            setFlag(FLAG_Z, zPrev && res == 0);
            sram[d] = res;
            goto end_step;
        }
        if ((op & 0xFC00) == 0x0C00) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t r = ((op & 0x0200) >> 5) | (op & 0x000F);
            uint8_t res = sram[d] + sram[r];
            updateAddFlags(sram[d], sram[r], res);
            sram[d] = res;
            goto end_step;
        }
        if ((op & 0xFC00) == 0x1000) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t r = ((op & 0x0200) >> 5) | (op & 0x000F);
            if (sram[d] == sram[r]) {
                uint16_t skipped = flash[pc];
                pc = (pc + (shouldSkipNextInstruction(skipped) ? 2 : 1)) & 0x3FFF;
                cycles += shouldSkipNextInstruction(skipped) ? 2 : 1;
            }
            goto end_step;
        }
        if ((op & 0xFC00) == 0x1400) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t r = ((op & 0x0200) >> 5) | (op & 0x000F);
            uint8_t res = sram[d] - sram[r];
            updateSubFlags(sram[d], sram[r], res);
            goto end_step;
        }
        if ((op & 0xFC00) == 0x1800) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t r = ((op & 0x0200) >> 5) | (op & 0x000F);
            uint8_t res = sram[d] - sram[r];
            updateSubFlags(sram[d], sram[r], res);
            sram[d] = res;
            goto end_step;
        }
        if ((op & 0xFC00) == 0x1C00) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t r = ((op & 0x0200) >> 5) | (op & 0x000F);
            uint8_t carry = getFlag(FLAG_C) ? 1 : 0;
            uint8_t res = sram[d] + sram[r] + carry;
            updateAddFlags(sram[d], sram[r], res);
            sram[d] = res;
            goto end_step;
        }
        if ((op & 0xFC00) == 0x2000) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t r = ((op & 0x0200) >> 5) | (op & 0x000F);
            uint8_t res = sram[d] & sram[r];
            updateLogicFlags(res);
            sram[d] = res;
            goto end_step;
        }
        if ((op & 0xFC00) == 0x2400) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t r = ((op & 0x0200) >> 5) | (op & 0x000F);
            uint8_t res = sram[d] ^ sram[r];
            updateLogicFlags(res);
            sram[d] = res;
            goto end_step;
        }
        if ((op & 0xFC00) == 0x2800) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t r = ((op & 0x0200) >> 5) | (op & 0x000F);
            uint8_t res = sram[d] | sram[r];
            updateLogicFlags(res);
            sram[d] = res;
            goto end_step;
        }
        if ((op & 0xFC00) == 0x2C00) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t r = ((op & 0x0200) >> 5) | (op & 0x000F);
            sram[d] = sram[r];
            goto end_step;
        }
        if ((op & 0xF000) == 0x3000) {
            uint8_t d = 16 + ((op >> 4) & 0x0F);
            uint8_t k = ((op & 0x0F00) >> 4) | (op & 0x000F);
            uint8_t res = sram[d] - k;
            updateSubFlags(sram[d], k, res);
            goto end_step;
        }
        if ((op & 0xF000) == 0x4000) {
            uint8_t d = 16 + ((op >> 4) & 0x0F);
            uint8_t k = ((op & 0x0F00) >> 4) | (op & 0x000F);
            uint8_t borrow = getFlag(FLAG_C) ? 1 : 0;
            uint8_t res = sram[d] - k - borrow;
            bool zPrev = getFlag(FLAG_Z); // SBCI: Z = Z anterior AND (res==0)
            updateSubFlags(sram[d], k, res);
            setFlag(FLAG_Z, zPrev && res == 0);
            sram[d] = res;
            goto end_step;
        }
        if ((op & 0xF000) == 0x5000) {
            uint8_t d = 16 + ((op >> 4) & 0x0F);
            uint8_t k = ((op & 0x0F00) >> 4) | (op & 0x000F);
            uint8_t res = sram[d] - k;
            updateSubFlags(sram[d], k, res);
            sram[d] = res;
            goto end_step;
        }
        if ((op & 0xF000) == 0x6000) {
            uint8_t d = 16 + ((op >> 4) & 0x0F);
            uint8_t k = ((op & 0x0F00) >> 4) | (op & 0x000F);
            uint8_t res = sram[d] | k;
            updateLogicFlags(res);
            sram[d] = res;
            goto end_step;
        }
        if ((op & 0xF000) == 0x7000) {
            uint8_t d = 16 + ((op >> 4) & 0x0F);
            uint8_t k = ((op & 0x0F00) >> 4) | (op & 0x000F);
            uint8_t res = sram[d] & k;
            updateLogicFlags(res);
            sram[d] = res;
            goto end_step;
        }
        if ((op & 0xD000) == 0x8000) {
            uint8_t d = (op >> 4) & 0x1F;
            bool isStore = ((op & 0x0200) != 0);
            bool useZ    = ((op & 0x0008) != 0);
            uint8_t q    = ((op & 0x2000) >> 8) | ((op & 0x0C00) >> 7) | (op & 0x0007);
            uint16_t addr = (useZ ? getPointer(30) : getPointer(28)) + q;
            if (isStore) writeData(addr, sram[d]);
            else sram[d] = readData(addr);
            cycles += 1;
            goto end_step;
        }
        if ((op & 0xFE0F) == 0x9000) {
            uint8_t d = (op >> 4) & 0x1F;
            uint16_t k = flash[pc];
            pc = (pc + 1) & 0x3FFF;
            sram[d] = readData(k);
            cycles += 1;
            goto end_step;
        }
        if ((op & 0xFE0F) == 0x9001 || (op & 0xFE0F) == 0x9002) {
            uint8_t d = (op >> 4) & 0x1F;
            uint16_t z = getPointer(30);
            if ((op & 0x000F) == 0x0002) z--;
            sram[d] = readData(z);
            if ((op & 0x000F) == 0x0001) z++;
            setPointer(30, z);
            cycles += 1;
            goto end_step;
        }
        if ((op & 0xFE0F) == 0x9009 || (op & 0xFE0F) == 0x900A) {
            uint8_t d = (op >> 4) & 0x1F;
            uint16_t y = getPointer(28);
            if ((op & 0x000F) == 0x000A) y--;
            sram[d] = readData(y);
            if ((op & 0x000F) == 0x0009) y++;
            setPointer(28, y);
            cycles += 1;
            goto end_step;
        }
        if ((op & 0xFE0F) == 0x900C || (op & 0xFE0F) == 0x900D || (op & 0xFE0F) == 0x900E) {
            uint8_t d = (op >> 4) & 0x1F;
            uint16_t x = getPointer(26);
            if ((op & 0x000F) == 0x000E) x--;
            sram[d] = readData(x);
            if ((op & 0x000F) == 0x000D) x++;
            setPointer(26, x);
            cycles += 1;
            goto end_step;
        }
        if ((op & 0xFE0F) == 0x900F) {
            uint8_t d = (op >> 4) & 0x1F;
            sram[d] = popByte();
            cycles += 1;
            goto end_step;
        }
        if ((op & 0xFE0F) == 0x9200) {
            uint8_t r = (op >> 4) & 0x1F;
            uint16_t k = flash[pc];
            pc = (pc + 1) & 0x3FFF;
            writeData(k, sram[r]);
            cycles += 1;
            goto end_step;
        }
        if ((op & 0xFE0F) == 0x9201 || (op & 0xFE0F) == 0x9202) {
            uint8_t r = (op >> 4) & 0x1F;
            uint16_t z = getPointer(30);
            if ((op & 0x000F) == 0x0002) z--;
            writeData(z, sram[r]);
            if ((op & 0x000F) == 0x0001) z++;
            setPointer(30, z);
            cycles += 1;
            goto end_step;
        }
        if ((op & 0xFE0F) == 0x9209 || (op & 0xFE0F) == 0x920A) {
            uint8_t r = (op >> 4) & 0x1F;
            uint16_t y = getPointer(28);
            if ((op & 0x000F) == 0x000A) y--;
            writeData(y, sram[r]);
            if ((op & 0x000F) == 0x0009) y++;
            setPointer(28, y);
            cycles += 1;
            goto end_step;
        }
        if ((op & 0xFE0F) == 0x920C || (op & 0xFE0F) == 0x920D || (op & 0xFE0F) == 0x920E) {
            uint8_t r = (op >> 4) & 0x1F;
            uint16_t x = getPointer(26);
            if ((op & 0x000F) == 0x000E) x--;
            writeData(x, sram[r]);
            if ((op & 0x000F) == 0x000D) x++;
            setPointer(26, x);
            cycles += 1;
            goto end_step;
        }
        if ((op & 0xFE0F) == 0x920F) {
            uint8_t r = (op >> 4) & 0x1F;
            pushByte(sram[r]);
            cycles += 1;
            goto end_step;
        }
        if ((op & 0xFE0F) == 0x9400) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t res = ~sram[d];
            sram[d] = res;
            updateLogicFlags(res);
            setFlag(FLAG_C, true);
            goto end_step;
        }
        if ((op & 0xFE0F) == 0x9401) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t orig = sram[d];
            uint8_t res = static_cast<uint8_t>(-static_cast<int8_t>(orig));
            sram[d] = res;
            setFlag(FLAG_H, ((res >> 3) | (orig >> 3)) & 1);
            setFlag(FLAG_V, res == 0x80);
            setFlag(FLAG_N, (res & 0x80) != 0);
            setFlag(FLAG_Z, res == 0);
            setFlag(FLAG_C, res != 0);
            setFlag(FLAG_S, getFlag(FLAG_N) ^ getFlag(FLAG_V));
            goto end_step;
        }
        if ((op & 0xFE0F) == 0x9403) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t res = sram[d] + 1;
            sram[d] = res;
            setFlag(FLAG_V, res == 0x80);
            setFlag(FLAG_N, (res & 0x80) != 0);
            setFlag(FLAG_Z, res == 0);
            setFlag(FLAG_S, getFlag(FLAG_N) ^ getFlag(FLAG_V));
            goto end_step;
        }
        if ((op & 0xFE0F) == 0x940A) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t res = sram[d] - 1;
            sram[d] = res;
            setFlag(FLAG_V, res == 0x7F);
            setFlag(FLAG_N, (res & 0x80) != 0);
            setFlag(FLAG_Z, res == 0);
            setFlag(FLAG_S, getFlag(FLAG_N) ^ getFlag(FLAG_V));
            goto end_step;
        }
        if ((op & 0xFE00) == 0x9600) {
            // ADIW / SBIW: R25:R24, R27:R26, R29:R28 o R31:R30.
            bool add = (op & 0x0100) == 0;
            uint8_t reg = static_cast<uint8_t>(24 + 2 * ((op >> 4) & 0x03));
            uint8_t k = static_cast<uint8_t>((((op & 0x00C0) >> 6) << 4) | (op & 0x000F));
            uint16_t before = static_cast<uint16_t>((static_cast<uint16_t>(sram[reg + 1]) << 8) | sram[reg]);
            uint16_t after = add ? static_cast<uint16_t>(before + k) : static_cast<uint16_t>(before - k);
            sram[reg]     = after & 0xFF;
            sram[reg + 1] = after >> 8;
            bool b15Before = (before & 0x8000) != 0;
            bool b15After  = (after & 0x8000) != 0;
            setFlag(FLAG_N, b15After);
            setFlag(FLAG_Z, after == 0);
            if (add) {
                setFlag(FLAG_C, !b15Before && b15After);
                setFlag(FLAG_V, b15Before && !b15After);
                setFlag(FLAG_H, ((before & 0x0F) + (k & 0x0F)) > 0x0F);
            } else {
                setFlag(FLAG_C, b15Before && !b15After);
                setFlag(FLAG_V, !b15Before && b15After);
                setFlag(FLAG_H, (before & 0x0F) < (k & 0x0F));
            }
            setFlag(FLAG_S, getFlag(FLAG_N) ^ getFlag(FLAG_V));
            cycles += 1;
            goto end_step;
        }
        if ((op & 0xFE0F) == 0x9405 || (op & 0xFE0F) == 0x9406 ||
            (op & 0xFE0F) == 0x9407 || (op & 0xFE0F) == 0x9402) {
            // ASR / LSR / ROR / SWAP (faltaban y se usan en librerias Arduino).
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t orig = sram[d];
            uint8_t res = orig;
            bool carryOut = false;
            if ((op & 0xFE0F) == 0x9405) { // ASR
                carryOut = (orig & 1) != 0;
                res = static_cast<uint8_t>((orig >> 1) | (orig & 0x80));
            } else if ((op & 0xFE0F) == 0x9406) { // LSR
                carryOut = (orig & 1) != 0;
                res = orig >> 1;
            } else if ((op & 0xFE0F) == 0x9407) { // ROR
                carryOut = (orig & 1) != 0;
                res = static_cast<uint8_t>((orig >> 1) | (getFlag(FLAG_C) ? 0x80 : 0));
            } else { // SWAP: no toca flags
                res = static_cast<uint8_t>((orig << 4) | (orig >> 4));
                sram[d] = res;
                goto end_step;
            }
            setFlag(FLAG_C, carryOut);
            setFlag(FLAG_N, (res & 0x80) != 0);
            setFlag(FLAG_Z, res == 0);
            setFlag(FLAG_V, getFlag(FLAG_N) ^ getFlag(FLAG_C));
            setFlag(FLAG_S, getFlag(FLAG_N) ^ getFlag(FLAG_V));
            sram[d] = res;
            goto end_step;
        }
        if ((op & 0xFC00) == 0x9C00) {
            // MUL Rd,Rr -> R1:R0. N/V/S/H no se afectan.
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t r = ((op & 0x0200) >> 5) | (op & 0x000F);
            uint16_t product = static_cast<uint16_t>(sram[d]) * static_cast<uint16_t>(sram[r]);
            sram[0] = product & 0xFF;
            sram[1] = product >> 8;
            setFlag(FLAG_Z, product == 0);
            setFlag(FLAG_C, (product & 0x8000) != 0);
            cycles += 1;
            goto end_step;
        }
        if (op == 0x9409 || op == 0x9509) {
            // IJMP / ICALL a la direccion de palabra contenida en Z.
            uint16_t target = getPointer(30) & 0x3FFF;
            if (op == 0x9509) pushPC(pc);
            pc = target;
            cycles += (op == 0x9509) ? 3 : 2;
            goto end_step;
        }
        if ((op & 0xFE0E) == 0x940C) {
            uint16_t lowWord = flash[pc];
            uint32_t target = ((static_cast<uint32_t>(op & 0x01F0) << 13) |
                               (static_cast<uint32_t>(op & 0x0001) << 16) |
                               lowWord);
            pc = target & 0x3FFF;
            cycles += 2;
            goto end_step;
        }
        if ((op & 0xFE0E) == 0x940E) {
            uint16_t lowWord = flash[pc];
            uint16_t retAddr = (pc + 1) & 0x3FFF;
            pushPC(retAddr);
            uint32_t target = ((static_cast<uint32_t>(op & 0x01F0) << 13) |
                               (static_cast<uint32_t>(op & 0x0001) << 16) |
                               lowWord);
            pc = target & 0x3FFF;
            cycles += 3;
            goto end_step;
        }
        if (op == 0x9508 || op == 0x9518) {
            pc = popPC() & 0x3FFF;
            if (op == 0x9518) sram[SREG_ADDR] = popByte(); // RETI restaura SREG
            cycles += (op == 0x9518) ? 4 : 3;
            goto end_step;
        }
        if (op == 0x95C8) {
            uint16_t z = getPointer(30);
            uint16_t word = flash[(z >> 1) & 0x3FFF];
            sram[0] = (z & 1) ? (word >> 8) : (word & 0xFF);
            cycles += 2;
            goto end_step;
        }
        if ((op & 0xFE0E) == 0x9004) {
            uint8_t d = (op >> 4) & 0x1F;
            uint16_t z = getPointer(30);
            uint16_t word = flash[(z >> 1) & 0x3FFF];
            sram[d] = (z & 1) ? (word >> 8) : (word & 0xFF);
            if (op & 0x0001) setPointer(30, z + 1);
            cycles += 2;
            goto end_step;
        }
        if ((op & 0xFF00) == 0x9800) {
            uint8_t a = (op >> 3) & 0x1F;
            uint8_t b = op & 0x07;
            writeData(0x20 + a, readData(0x20 + a) & ~(1 << b));
            cycles += 1;
            goto end_step;
        }
        if ((op & 0xFF00) == 0x9A00) {
            uint8_t a = (op >> 3) & 0x1F;
            uint8_t b = op & 0x07;
            writeData(0x20 + a, readData(0x20 + a) | (1 << b));
            cycles += 1;
            goto end_step;
        }
        if ((op & 0xFF00) == 0x9900) {
            uint8_t a = (op >> 3) & 0x1F;
            uint8_t b = op & 0x07;
            if (((readData(0x20 + a) >> b) & 1) == 0) {
                uint16_t skipped = flash[pc];
                pc = (pc + (shouldSkipNextInstruction(skipped) ? 2 : 1)) & 0x3FFF;
                cycles += shouldSkipNextInstruction(skipped) ? 2 : 1;
            }
            goto end_step;
        }
        if ((op & 0xFF00) == 0x9B00) {
            uint8_t a = (op >> 3) & 0x1F;
            uint8_t b = op & 0x07;
            if (((readData(0x20 + a) >> b) & 1) != 0) {
                uint16_t skipped = flash[pc];
                pc = (pc + (shouldSkipNextInstruction(skipped) ? 2 : 1)) & 0x3FFF;
                cycles += shouldSkipNextInstruction(skipped) ? 2 : 1;
            }
            goto end_step;
        }
        if ((op & 0xF800) == 0xB000) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t a = ((op & 0x0600) >> 5) | (op & 0x000F);
            sram[d] = readData(0x20 + a);
            goto end_step;
        }
        if ((op & 0xF800) == 0xB800) {
            uint8_t r = (op >> 4) & 0x1F;
            uint8_t a = ((op & 0x0600) >> 5) | (op & 0x000F);
            writeData(0x20 + a, sram[r]);
            goto end_step;
        }
        if ((op & 0xF000) == 0xC000) {
            int16_t k = op & 0x0FFF;
            if (k & 0x0800) k |= 0xF000;
            pc = (pc + k) & 0x3FFF;
            cycles += 1;
            goto end_step;
        }
        if ((op & 0xF000) == 0xD000) {
            int16_t k = op & 0x0FFF;
            if (k & 0x0800) k |= 0xF000;
            pushPC(pc);
            pc = (pc + k) & 0x3FFF;
            cycles += 2;
            goto end_step;
        }
        if ((op & 0xF000) == 0xE000) {
            uint8_t d = 16 + ((op >> 4) & 0x0F);
            uint8_t k = ((op & 0x0F00) >> 4) | (op & 0x000F);
            sram[d] = k;
            goto end_step;
        }
        if ((op & 0xFC00) == 0xF000) {
            uint8_t bit = op & 0x07;
            int8_t k = (op >> 3) & 0x7F;
            if (k & 0x40) k |= 0x80;
            if (((sram[SREG_ADDR] >> bit) & 1) != 0) {
                pc = (pc + k) & 0x3FFF;
                cycles += 1;
            }
            goto end_step;
        }
        if ((op & 0xFC00) == 0xF400) {
            uint8_t bit = op & 0x07;
            int8_t k = (op >> 3) & 0x7F;
            if (k & 0x40) k |= 0x80;
            if (((sram[SREG_ADDR] >> bit) & 1) == 0) {
                pc = (pc + k) & 0x3FFF;
                cycles += 1;
            }
            goto end_step;
        }
        // CLC/SEC/CLZ/SEZ/CLN/SEN/CLV/SEV/CLS/SES/CLH/SEH/CLT/SET/CLI/SEI
        // 1001 0100 ssss 1000: ssss<2:0> = flag, bit7 = 1 -> clear, 0 -> set.
        // El mask anterior (0xFF8F) no reconocia SEI (0x9478).
        if ((op & 0xFF0F) == 0x9408) {
            uint8_t bit = (op >> 4) & 0x07;
            bool clear = ((op & 0x0080) != 0);
            setFlag(static_cast<SregFlags>(bit), !clear);
            goto end_step;
        }
        // SBRC = 1111 1100 ddddd 0bbb / SBRS = 1111 1110 ddddd 0bbb
        if ((op & 0xFF08) == 0xFC00 || (op & 0xFF08) == 0xFE00) {
            uint8_t d = (op >> 4) & 0x1F;
            uint8_t b = op & 0x07;
            bool bitSet = ((sram[d] >> b) & 1) != 0;
            bool skipWhenSet = ((op & 0x0100) != 0);
            if (bitSet == skipWhenSet) {
                uint16_t skipped = flash[pc];
                pc = (pc + (shouldSkipNextInstruction(skipped) ? 2 : 1)) & 0x3FFF;
                cycles += shouldSkipNextInstruction(skipped) ? 2 : 1;
            }
            goto end_step;
        }

    end_step:
        updateTimersAndInterrupts(static_cast<uint32_t>(cycles - prevCycles));
    }
};

// ============================================================================
// Fuente Bitmap 8x8 embebida para SDL3 (ASCII 32..126)
// ============================================================================
const uint8_t FONT8X8[95][8] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, {0x18,0x18,0x18,0x18,0x18,0x00,0x18,0x00},
    {0x6C,0x6C,0x24,0x00,0x00,0x00,0x00,0x00}, {0x6C,0x6C,0xFE,0x6C,0xFE,0x6C,0x6C,0x00},
    {0x18,0x7E,0xC0,0x7C,0x06,0xFC,0x18,0x00}, {0xC6,0xCC,0x18,0x30,0x66,0xC6,0x00,0x00},
    {0x38,0x6C,0x38,0x76,0xDC,0xCC,0x76,0x00}, {0x18,0x18,0x30,0x00,0x00,0x00,0x00,0x00},
    {0x0C,0x18,0x30,0x30,0x30,0x18,0x0C,0x00}, {0x30,0x18,0x0C,0x0C,0x0C,0x18,0x30,0x00},
    {0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00}, {0x00,0x18,0x18,0x7E,0x18,0x18,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30}, {0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00}, {0x06,0x0C,0x18,0x30,0x60,0xC0,0x00,0x00},
    {0x7C,0xCE,0xDE,0xF6,0xE6,0xC6,0x7C,0x00}, {0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00},
    {0x7C,0xC6,0x06,0x1C,0x30,0x60,0xFE,0x00}, {0x7C,0xC6,0x06,0x3C,0x06,0xC6,0x7C,0x00},
    {0x1C,0x3C,0x6C,0xCC,0xFE,0x0C,0x0C,0x00}, {0xFE,0xC0,0xFC,0x06,0x06,0xC6,0x7C,0x00},
    {0x38,0x60,0xC0,0xFC,0xC6,0xC6,0x7C,0x00}, {0xFE,0xC6,0x0C,0x18,0x30,0x30,0x30,0x00},
    {0x7C,0xC6,0xC6,0x7C,0xC6,0xC6,0x7C,0x00}, {0x7C,0xC6,0xC6,0x7E,0x06,0x0C,0x78,0x00},
    {0x00,0x18,0x18,0x00,0x18,0x18,0x00,0x00}, {0x00,0x18,0x18,0x00,0x18,0x18,0x30,0x00},
    {0x0C,0x18,0x30,0x60,0x30,0x18,0x0C,0x00}, {0x00,0x00,0x7E,0x00,0x7E,0x00,0x00,0x00},
    {0x60,0x30,0x18,0x0C,0x18,0x30,0x60,0x00}, {0x7C,0xC6,0x0C,0x18,0x18,0x00,0x18,0x00},
    {0x7C,0xC6,0xDE,0xDE,0xDE,0xC0,0x7C,0x00}, {0x38,0x6C,0xC6,0xFE,0xC6,0xC6,0xC6,0x00},
    {0xFC,0x66,0x66,0x7C,0x66,0x66,0xFC,0x00}, {0x7C,0xC6,0xC0,0xC0,0xC0,0xC6,0x7C,0x00},
    {0xF8,0x6C,0x66,0x66,0x66,0x6C,0xF8,0x00}, {0xFE,0x60,0x60,0x7C,0x60,0x60,0xFE,0x00},
    {0xFE,0x60,0x60,0x7C,0x60,0x60,0x60,0x00}, {0x7C,0xC6,0xC0,0xCE,0xC6,0xC6,0x7E,0x00},
    {0xC6,0xC6,0xC6,0xFE,0xC6,0xC6,0xC6,0x00}, {0x7E,0x18,0x18,0x18,0x18,0x18,0x7E,0x00},
    {0x1F,0x06,0x06,0x06,0xC6,0xC6,0x7C,0x00}, {0xC6,0xCC,0xD8,0xF0,0xD8,0xCC,0xC6,0x00},
    {0x60,0x60,0x60,0x60,0x60,0x60,0xFE,0x00}, {0xC6,0xEE,0xFE,0xFE,0xD6,0xC6,0xC6,0x00},
    {0xC6,0xE6,0xF6,0xDE,0xCE,0xC6,0xC6,0x00}, {0x7C,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00},
    {0xFC,0x66,0x66,0x7C,0x60,0x60,0x60,0x00}, {0x7C,0xC6,0xC6,0xC6,0xD6,0xCC,0x76,0x00},
    {0xFC,0x66,0x66,0x7C,0x6C,0x66,0xE6,0x00}, {0x7C,0xC6,0x60,0x38,0x0C,0xC6,0x7C,0x00},
    {0xFE,0x18,0x18,0x18,0x18,0x18,0x18,0x00}, {0xC6,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00},
    {0xC6,0xC6,0xC6,0xC6,0xC6,0x6C,0x38,0x00}, {0xC6,0xC6,0xD6,0xFE,0xFE,0xEE,0xC6,0x00},
    {0xC6,0xC6,0x6C,0x38,0x6C,0xC6,0xC6,0x00}, {0x66,0x66,0x66,0x3C,0x18,0x18,0x18,0x00},
    {0xFE,0x0C,0x18,0x30,0x60,0xC0,0xFE,0x00}, {0x3C,0x30,0x30,0x30,0x30,0x30,0x3C,0x00},
    {0xC0,0x60,0x30,0x18,0x0C,0x06,0x00,0x00}, {0x3C,0x0C,0x0C,0x0C,0x0C,0x0C,0x3C,0x00},
    {0x10,0x38,0x6C,0xC6,0x00,0x00,0x00,0x00}, {0x00,0x00,0x00,0x00,0x00,0x00,0xFF,0x00},
    {0x30,0x18,0x0C,0x00,0x00,0x00,0x00,0x00}, {0x00,0x00,0x78,0x0C,0x7C,0xCC,0x76,0x00},
    {0xE0,0x60,0x7C,0x66,0x66,0x66,0xDC,0x00}, {0x00,0x00,0x7C,0xC6,0xC0,0xC6,0x7C,0x00},
    {0x1C,0x0C,0x7C,0xCC,0xCC,0xCC,0x76,0x00}, {0x00,0x00,0x7C,0xC6,0xFE,0xC0,0x7C,0x00},
    {0x38,0x6C,0x60,0xF0,0x60,0x60,0x60,0x00}, {0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0x78},
    {0xE0,0x60,0x7C,0x66,0x66,0x66,0x66,0x00}, {0x18,0x00,0x38,0x18,0x18,0x18,0x7E,0x00},
    {0x0C,0x00,0x1C,0x0C,0x0C,0xCC,0xCC,0x78}, {0xE0,0x60,0x66,0x6C,0x78,0x6C,0x66,0x00},
    {0x38,0x18,0x18,0x18,0x18,0x18,0x7E,0x00}, {0x00,0x00,0xEC,0xFE,0xFE,0xD6,0xC6,0x00},
    {0x00,0x00,0xDC,0x66,0x66,0x66,0x66,0x00}, {0x00,0x00,0x7C,0xC6,0xC6,0xC6,0x7C,0x00},
    {0x00,0x00,0xDC,0x66,0x66,0x7C,0x60,0x60}, {0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0x0C},
    {0x00,0x00,0xDC,0x76,0x60,0x60,0x60,0x00}, {0x00,0x00,0x7C,0xC0,0x7C,0x06,0xFC,0x00},
    {0x30,0x30,0xFC,0x30,0x30,0x36,0x1C,0x00}, {0x00,0x00,0xCC,0xCC,0xCC,0xCC,0x76,0x00},
    {0x00,0x00,0xC6,0xC6,0xC6,0x6C,0x38,0x00}, {0x00,0x00,0xC6,0xD6,0xFE,0xFE,0x6C,0x00},
    {0x00,0x00,0xC6,0x6C,0x38,0x6C,0xC6,0x00}, {0x00,0x00,0xC6,0xC6,0xCC,0x7C,0x0C,0x78},
    {0x00,0x00,0xFE,0x18,0x30,0x60,0xFE,0x00}, {0x0E,0x18,0x18,0x70,0x18,0x18,0x0E,0x00},
    {0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x00}, {0x70,0x18,0x18,0x0E,0x18,0x18,0x70,0x00},
    {0x76,0xDC,0x00,0x00,0x00,0x00,0x00,0x00}
};

void drawText(SDL_Renderer* ren, const std::string& text, float x, float y, float scale, Uint8 r, Uint8 g, Uint8 b) {
    SDL_SetRenderDrawColor(ren, r, g, b, 255);
    float cursorX = x;
    float cursorY = y;
    for (char ch : text) {
        if (ch == '\n') {
            cursorX = x;
            cursorY += 9.0f * scale;
            continue;
        }
        if (ch >= 32 && ch <= 126) {
            const uint8_t* glyph = FONT8X8[ch - 32];
            for (int row = 0; row < 8; ++row) {
                for (int col = 0; col < 8; ++col) {
                    if ((glyph[row] >> (7 - col)) & 1) {
                        SDL_FRect px = {
                            cursorX + col * scale,
                            cursorY + row * scale,
                            scale,
                            scale
                        };
                        SDL_RenderFillRect(ren, &px);
                    }
                }
            }
        }
        cursorX += 8.0f * scale;
    }
}

void drawBox(SDL_Renderer* ren, float x, float y, float w, float h, Uint8 r, Uint8 g, Uint8 b) {
    SDL_FRect rect = {x, y, w, h};
    SDL_SetRenderDrawColor(ren, r, g, b, 255);
    SDL_RenderFillRect(ren, &rect);
}

void drawOutline(SDL_Renderer* ren, float x, float y, float w, float h, Uint8 r, Uint8 g, Uint8 b) {
    SDL_FRect rect = {x, y, w, h};
    SDL_SetRenderDrawColor(ren, r, g, b, 255);
    SDL_RenderRect(ren, &rect);
}

// ============================================================================
// Callback para diálogo nativo de selección de archivo .HEX en SDL3
// ============================================================================
struct DialogContext {
    ATmega328P* mcu;
    bool* paused;
    std::string* statusMsg;
};

static void SDLCALL onHexFileSelected(void* userdata, const char* const* filelist, int filter) {
    (void)filter;
    DialogContext* ctx = static_cast<DialogContext*>(userdata);
    if (!ctx) return;

    if (filelist && filelist[0] && filelist[0][0] != '\0') {
        std::string chosenPath = filelist[0];
        if (ctx->mcu->loadHex(chosenPath)) {
            *(ctx->paused) = false;
            *(ctx->statusMsg) = "CARGADO: " + ctx->mcu->loadedFileName;
        } else {
            *(ctx->statusMsg) = "ERROR AL ABRIR: " + chosenPath +
                                (ctx->mcu->lastLoadError.empty() ? "" : " (" + ctx->mcu->lastLoadError + ")");
        }
    } else {
        *(ctx->statusMsg) = "SELECCION CANCELADA.";
    }
}

// ============================================================================
// Bucle Principal
// ============================================================================
int main(int argc, char* argv[]) {
    ATmega328P mcu;
    bool paused = true;
    int clockMultiplier = 1;
    uint64_t cycleRemainder = 0;
    uint64_t lastTickNs = 0;
    std::string statusMsg = "SIN FIRMWARE. PULSA 'CARGAR .HEX' PARA EMPEZAR.";

    // Permite abrir un HEX desde la linea de comandos o arrastrandolo
    // al icono del ejecutable, igual que los otros emuladores de la carpeta.
    if (argc > 1 && argv[1] && argv[1][0] != '\0') {
        if (mcu.loadHex(argv[1])) {
            paused = false;
            statusMsg = "CARGADO: " + mcu.loadedFileName;
        } else {
            statusMsg = "ERROR AL ABRIR: " + std::string(argv[1]) +
                        (mcu.lastLoadError.empty() ? "" : " (" + mcu.lastLoadError + ")");
        }
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "Error SDL_Init: " << SDL_GetError() << "\n";
        return 1;
    }

    SDL_Window* win = SDL_CreateWindow(
        "Emulador Arduino Uno R3 (ATmega328P) - SDL3",
        1200, 660,
        0
    );
    if (!win) {
        std::cerr << "Error SDL_CreateWindow: " << SDL_GetError() << "\n";
        SDL_Quit();
        return 1;
    }
    SDL_SetWindowPosition(win, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);

    SDL_Renderer* ren = SDL_CreateRenderer(win, nullptr);
    if (!ren) {
        std::cerr << "Error SDL_CreateRenderer: " << SDL_GetError() << "\n";
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }

    DialogContext dialogCtx{&mcu, &paused, &statusMsg};

    // Fila superior alineada dentro de x: 28..632 (ancho total 604px)
    const SDL_FRect btnLoadHex   = {28.0f,  58.0f, 118.0f, 28.0f};
    const SDL_FRect btnPlayPause = {152.0f, 58.0f, 76.0f,  28.0f};
    const SDL_FRect btnStep      = {234.0f, 58.0f, 64.0f,  28.0f};
    const SDL_FRect btnReset     = {304.0f, 58.0f, 70.0f,  28.0f};
    const SDL_FRect btnInjectRx  = {380.0f, 58.0f, 134.0f, 28.0f};
    const SDL_FRect btnClkMinus  = {520.0f, 58.0f, 50.0f,  28.0f};
    const SDL_FRect btnClkPlus   = {576.0f, 58.0f, 50.0f,  28.0f};

    lastTickNs = SDL_GetTicksNS();
    bool running = true;
    SDL_Event e;

    while (running) {
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) {
                running = false;
            } else if (e.type == SDL_EVENT_KEY_DOWN) {
                uint8_t activeAdcCh = mcu.readData(ADMUX_ADDR) & 0x07;
                switch (e.key.key) {
                    case SDLK_SPACE:
                        if (mcu.programLoaded) paused = !paused;
                        break;
                    case SDLK_S:
                        if (mcu.programLoaded && paused) mcu.step();
                        break;
                    case SDLK_R: {
                        bool estabaPausado = paused;
                        mcu.reset();
                        paused = estabaPausado; // si estaba corriendo, sigue corriendo
                        statusMsg = paused ? "RESET (PAUSA)" : "RESET (CORRIENDO)";
                        break;
                    }
                    case SDLK_T:
                        mcu.togglePinInput(PIND_ADDR, 2);
                        break;
                    case SDLK_Y:
                        mcu.togglePinInput(PIND_ADDR, 3);
                        break;
                    case SDLK_M:
                        mcu.injectSerialByte('O');
                        mcu.injectSerialByte('K');
                        mcu.injectSerialByte('\n');
                        break;
                    case SDLK_A:
                        if (activeAdcCh < 6) {
                            mcu.analogValues[activeAdcCh] = std::min<uint16_t>(1023, mcu.analogValues[activeAdcCh] + 64);
                        }
                        break;
                    case SDLK_Z:
                        if (activeAdcCh < 6) {
                            mcu.analogValues[activeAdcCh] = (mcu.analogValues[activeAdcCh] >= 64)
                                ? (mcu.analogValues[activeAdcCh] - 64) : 0;
                        }
                        break;
                    case SDLK_Q:
                        mcu.setClockMhz(mcu.clockMhz - 1);
                        statusMsg = "CLOCK AJUSTADO A " + std::to_string(mcu.clockMhz) + " MHZ";
                        break;
                    case SDLK_W:
                        mcu.setClockMhz(mcu.clockMhz + 1);
                        statusMsg = "CLOCK AJUSTADO A " + std::to_string(mcu.clockMhz) + " MHZ";
                        break;
                    case SDLK_UP:
                        clockMultiplier = std::min(16, clockMultiplier * 2);
                        break;
                    case SDLK_DOWN:
                        clockMultiplier = std::max(1, clockMultiplier / 2);
                        break;
                }
            } else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT) {
                float mx = e.button.x;
                float my = e.button.y;

                if (mx >= btnLoadHex.x && mx <= btnLoadHex.x + btnLoadHex.w &&
                    my >= btnLoadHex.y && my <= btnLoadHex.y + btnLoadHex.h) {
                    SDL_DialogFileFilter filters[2] = {
                        {"Archivos Intel HEX", "hex"},
                        {"Todos los archivos", "*"}
                    };
                    SDL_ShowOpenFileDialog(onHexFileSelected, &dialogCtx, win, filters, 2, nullptr, false);
                } else if (mx >= btnPlayPause.x && mx <= btnPlayPause.x + btnPlayPause.w &&
                           my >= btnPlayPause.y && my <= btnPlayPause.y + btnPlayPause.h) {
                    if (mcu.programLoaded) paused = !paused;
                } else if (mx >= btnStep.x && mx <= btnStep.x + btnStep.w &&
                           my >= btnStep.y && my <= btnStep.y + btnStep.h) {
                    if (mcu.programLoaded) {
                        paused = true;
                        mcu.step();
                    }
                } else if (mx >= btnReset.x && mx <= btnReset.x + btnReset.w &&
                           my >= btnReset.y && my <= btnReset.y + btnReset.h) {
                    bool estabaPausado = paused;
                    mcu.reset();
                    paused = estabaPausado;
                    statusMsg = paused ? "RESET (PAUSA)" : "RESET (CORRIENDO)";
                } else if (mx >= btnInjectRx.x && mx <= btnInjectRx.x + btnInjectRx.w &&
                           my >= btnInjectRx.y && my <= btnInjectRx.y + btnInjectRx.h) {
                    mcu.injectSerialByte('O');
                    mcu.injectSerialByte('K');
                    mcu.injectSerialByte('\n');
                } else if (mx >= btnClkMinus.x && mx <= btnClkMinus.x + btnClkMinus.w &&
                           my >= btnClkMinus.y && my <= btnClkMinus.y + btnClkMinus.h) {
                    mcu.setClockMhz(mcu.clockMhz - 1);
                    statusMsg = "CLOCK AJUSTADO A " + std::to_string(mcu.clockMhz) + " MHZ";
                } else if (mx >= btnClkPlus.x && mx <= btnClkPlus.x + btnClkPlus.w &&
                           my >= btnClkPlus.y && my <= btnClkPlus.y + btnClkPlus.h) {
                    mcu.setClockMhz(mcu.clockMhz + 1);
                    statusMsg = "CLOCK AJUSTADO A " + std::to_string(mcu.clockMhz) + " MHZ";
                }

                float d3x = 122.0f + 10 * 34.0f;
                float d2x = 122.0f + 11 * 34.0f;
                float dy  = 140.0f;
                if (mx >= d2x && mx <= d2x + 20.0f && my >= dy && my <= dy + 20.0f) {
                    mcu.togglePinInput(PIND_ADDR, 2);
                } else if (mx >= d3x && mx <= d3x + 20.0f && my >= dy && my <= dy + 20.0f) {
                    mcu.togglePinInput(PIND_ADDR, 3);
                }

                for (int i = 0; i < 6; ++i) {
                    float ax = 355.0f + i * 34.0f;
                    float ay = 324.0f;
                    if (mx >= ax && mx <= ax + 20.0f && my >= ay && my <= ay + 20.0f) {
                        uint8_t muxTop = mcu.readData(ADMUX_ADDR) & 0xF8;
                        mcu.writeData(ADMUX_ADDR, muxTop | (i & 0x07));
                        uint32_t nextVal = mcu.analogValues[i] + 128;
                        mcu.analogValues[i] = static_cast<uint16_t>(nextVal > 1023 ? 0 : nextVal);
                    }
                }
            }
        }

        uint64_t nowNs = SDL_GetTicksNS();
        uint64_t dtNs = (nowNs > lastTickNs) ? (nowNs - lastTickNs) : 0;
        lastTickNs = nowNs;
        dtNs = std::min<uint64_t>(dtNs, 100000000ULL);

        if (!paused && mcu.programLoaded) {
            uint64_t effectiveHz = mcu.getClockHz() * static_cast<uint64_t>(clockMultiplier);
            uint64_t num = dtNs * effectiveHz + cycleRemainder;
            uint64_t targetCycles = num / 1000000000ULL;
            cycleRemainder = num % 1000000000ULL;

            targetCycles = std::min<uint64_t>(targetCycles, 500000ULL);
            for (uint64_t c = 0; c < targetCycles; ++c) {
                mcu.step();
            }
        }

        SDL_SetRenderDrawColor(ren, 18, 22, 28, 255);
        SDL_RenderClear(ren);

        // ====================================================================
        // Panel Superior Izquierdo (x: 20..640, y: 20..390): Placa Arduino Uno
        // ====================================================================
        drawBox(ren, 20, 20, 620, 370, 24, 29, 36);
        drawOutline(ren, 20, 20, 620, 370, 65, 80, 100);
        char headerBuf[96];
        std::snprintf(headerBuf, sizeof(headerBuf), "ARDUINO UNO REV3 (%uMHZ)", mcu.clockMhz);
        drawText(ren, headerBuf, 34, 32, 1.45f, 130, 210, 255);

        drawBox(ren, btnLoadHex.x, btnLoadHex.y, btnLoadHex.w, btnLoadHex.h, 35, 125, 190);
        drawOutline(ren, btnLoadHex.x, btnLoadHex.y, btnLoadHex.w, btnLoadHex.h, 195, 225, 255);
        drawText(ren, "CARGAR .HEX", btnLoadHex.x + 10, btnLoadHex.y + 9, 1.2f, 255, 255, 255);

        drawBox(ren, btnPlayPause.x, btnPlayPause.y, btnPlayPause.w, btnPlayPause.h,
                paused ? 45 : 195, paused ? 155 : 125, paused ? 90 : 30);
        drawOutline(ren, btnPlayPause.x, btnPlayPause.y, btnPlayPause.w, btnPlayPause.h, 235, 240, 245);
        drawText(ren, paused ? "PLAY" : "PAUSE", btnPlayPause.x + 14, btnPlayPause.y + 9, 1.2f, 255, 255, 255);

        drawBox(ren, btnStep.x, btnStep.y, btnStep.w, btnStep.h, 55, 105, 175);
        drawOutline(ren, btnStep.x, btnStep.y, btnStep.w, btnStep.h, 225, 235, 250);
        drawText(ren, "STEP", btnStep.x + 12, btnStep.y + 9, 1.2f, 255, 255, 255);

        drawBox(ren, btnReset.x, btnReset.y, btnReset.w, btnReset.h, 190, 55, 55);
        drawOutline(ren, btnReset.x, btnReset.y, btnReset.w, btnReset.h, 250, 220, 220);
        drawText(ren, "RESET", btnReset.x + 11, btnReset.y + 9, 1.2f, 255, 255, 255);

        drawBox(ren, btnInjectRx.x, btnInjectRx.y, btnInjectRx.w, btnInjectRx.h, 65, 125, 95);
        drawOutline(ren, btnInjectRx.x, btnInjectRx.y, btnInjectRx.w, btnInjectRx.h, 190, 240, 210);
        drawText(ren, "ENV RX 'OK'", btnInjectRx.x + 10, btnInjectRx.y + 9, 1.2f, 255, 255, 255);

        drawBox(ren, btnClkMinus.x, btnClkMinus.y, btnClkMinus.w, btnClkMinus.h, 85, 85, 130);
        drawOutline(ren, btnClkMinus.x, btnClkMinus.y, btnClkMinus.w, btnClkMinus.h, 210, 215, 245);
        drawText(ren, "M-", btnClkMinus.x + 14, btnClkMinus.y + 9, 1.25f, 255, 255, 255);

        drawBox(ren, btnClkPlus.x, btnClkPlus.y, btnClkPlus.w, btnClkPlus.h, 85, 85, 130);
        drawOutline(ren, btnClkPlus.x, btnClkPlus.y, btnClkPlus.w, btnClkPlus.h, 210, 215, 245);
        drawText(ren, "M+", btnClkPlus.x + 14, btnClkPlus.y + 9, 1.25f, 255, 255, 255);

        // PCB Azul de Arduino
        drawBox(ren, 52, 100, 556, 266, 0, 102, 130);
        drawOutline(ren, 52, 100, 556, 266, 180, 220, 230);

        // Pines Digitales D13..D0 con soporte PWM
        const char* dLabels[14] = {"13","12","11","10","9","8","7","6","5","4","3","2","1","0"};
        for (int i = 0; i < 14; ++i) {
            int pinNum = 13 - i;
            uint8_t bright = mcu.getPinEffectiveBrightness(pinNum);
            float px = 122.0f + i * 34.0f;
            float py = 140.0f;
            drawText(ren, dLabels[i], px + 2, py - 14, 1.25f, 240, 248, 255);
            if (bright > 0) {
                drawBox(ren, px, py, 20, 20, bright, static_cast<uint8_t>(bright * 0.28f), static_cast<uint8_t>(bright * 0.28f));
            } else {
                drawBox(ren, px, py, 20, 20, 40, 44, 52);
            }
            drawOutline(ren, px, py, 20, 20, 225, 230, 235);
        }

        // Chip ATmega328P
        drawBox(ren, 175, 188, 240, 68, 30, 32, 38);
        drawOutline(ren, 175, 188, 240, 68, 145, 150, 160);
        drawText(ren, "ATMEGA328P-PU", 215, 206, 1.75f, 225, 230, 240);
        drawText(ren, "ADC 10B | PWM | INT0/1 | T0", 184, 230, 1.15f, 155, 168, 185);

        // LED ON y LED L (Pin 13 / PB5)
        drawBox(ren, 455, 198, 14, 12, 40, 235, 90);
        drawText(ren, "ON", 476, 199, 1.35f, 225, 250, 225);

        uint8_t lBright = mcu.getPinEffectiveBrightness(13);
        drawBox(ren, 455, 226, 14, 12,
                lBright > 0 ? 255 : 70,
                lBright > 0 ? static_cast<uint8_t>(165 * (lBright / 255.0f)) : 48,
                lBright > 0 ? 0 : 12);
        drawText(ren, "L(13)", 476, 227, 1.35f, 255, 220, 140);

        // Pines Analógicos A0..A5
        uint8_t activeCh = mcu.readData(ADMUX_ADDR) & 0x07;
        for (int i = 0; i < 6; ++i) {
            bool isSelected = (activeCh == i);
            float px = 355.0f + i * 34.0f;
            float py = 324.0f;
            drawText(ren, "A" + std::to_string(i), px + 3, py - 14, 1.25f,
                     isSelected ? 255 : 240, isSelected ? 225 : 248, isSelected ? 110 : 255);
            uint8_t v = static_cast<uint8_t>((mcu.analogValues[i] * 255) / 1023);
            drawBox(ren, px, py, 20, 20, 35, static_cast<uint8_t>(60 + (v * 150) / 255), static_cast<uint8_t>(75 + (v * 180) / 255));
            drawOutline(ren, px, py, 20, 20, isSelected ? 255 : 225, isSelected ? 220 : 230, isSelected ? 90 : 235);
        }

        // ====================================================================
        // Panel Inferior Izquierdo (x: 20..640, y: 402..640): Estado + UART0
        // ====================================================================
        drawBox(ren, 20, 402, 620, 238, 24, 29, 36);
        drawOutline(ren, 20, 402, 620, 238, 65, 80, 100);

        drawText(ren, "HEX: " + mcu.loadedFileName, 36, 412, 1.2f, 150, 230, 175);
        drawText(ren, statusMsg, 36, 428, 1.1f, 255, 215, 110);
        drawText(ren, "[SPC] Play/Pause [S] Step [R] Reset [Q/W] 4-20MHz [A/Z] ADC [UP/DN] Vel",
                 36, 444, 1.0f, 165, 180, 200);

        drawBox(ren, 34, 462, 592, 164, 13, 16, 21);
        drawOutline(ren, 34, 462, 592, 164, 55, 68, 85);
        drawText(ren, "MONITOR SERIE (UART0)", 46, 470, 1.3f, 110, 225, 165);

        std::string visibleLog = mcu.serialLog.size() > 260
            ? mcu.serialLog.substr(mcu.serialLog.size() - 260)
            : mcu.serialLog;
        drawText(ren, visibleLog, 46, 490, 1.2f, 225, 235, 245);

        // ====================================================================
        // Panel Derecho (x: 655..1180, y: 20..640): CPU, Desensamblador y RAM
        // ====================================================================
        drawBox(ren, 655, 20, 525, 620, 24, 29, 36);
        drawOutline(ren, 655, 20, 525, 620, 65, 80, 100);

        char buf[160];
        std::snprintf(buf, sizeof(buf), "PC:%04X  SP:%04X  CLK:%uMHz  VEL:%dx",
                      mcu.pc, mcu.getSP(), mcu.clockMhz, clockMultiplier);
        drawText(ren, buf, 672, 32, 1.35f, 255, 225, 120);

        std::snprintf(buf, sizeof(buf), "I:%d Z:%d C:%d N:%d V:%d  CICLOS:%llu",
                      mcu.getFlag(FLAG_I) ? 1 : 0,
                      mcu.getFlag(FLAG_Z) ? 1 : 0,
                      mcu.getFlag(FLAG_C) ? 1 : 0,
                      mcu.getFlag(FLAG_N) ? 1 : 0,
                      mcu.getFlag(FLAG_V) ? 1 : 0,
                      static_cast<unsigned long long>(mcu.cycles));
        drawText(ren, buf, 672, 54, 1.2f, 155, 225, 255);

        uint16_t ptrX = mcu.getPointer(26);
        uint16_t ptrY = mcu.getPointer(28);
        uint16_t ptrZ = mcu.getPointer(30);
        uint16_t adcVal = (activeCh < 6) ? mcu.analogValues[activeCh] : 0;
        std::snprintf(buf, sizeof(buf), "X:%04X  Y:%04X  Z:%04X  ADC%u:%04u",
                      ptrX, ptrY, ptrZ, activeCh, adcVal);
        drawText(ren, buf, 672, 74, 1.2f, 175, 240, 175);

        drawText(ren, "DESENSAMBLADOR (DESDE PC):", 672, 98, 1.25f, 255, 195, 95);
        uint16_t disAddr = mcu.pc;
        for (int lineIdx = 0; lineIdx < 6; ++lineIdx) {
            int w = 1;
            std::string asmLine = mcu.disassembleAt(disAddr, w);
            float ly = 116.0f + lineIdx * 16.0f;
            drawText(ren, asmLine, 672, ly, 1.2f,
                     lineIdx == 0 ? 255 : 195,
                     lineIdx == 0 ? 235 : 205,
                     lineIdx == 0 ? 110 : 215);
            disAddr = (disAddr + w) & 0x3FFF;
        }

        drawText(ren, "REGISTROS R00..R31:", 672, 220, 1.25f, 245, 180, 100);
        for (int r = 0; r < 32; ++r) {
            int col = r / 8;
            int row = r % 8;
            float rx = 672.0f + col * 124.0f;
            float ry = 238.0f + row * 19.0f;
            std::snprintf(buf, sizeof(buf), "R%02d:%02X", r, mcu.readData(r));
            drawText(ren, buf, rx, ry, 1.2f, 215, 222, 232);
        }

        drawText(ren, "STACK (SP+1..08FF):", 672, 404, 1.25f, 140, 210, 255);
        uint16_t sp = mcu.getSP();
        for (int i = 0; i < 6; ++i) {
            uint16_t stackAddr = static_cast<uint16_t>(sp + 1 + i);
            float sy = 422.0f + i * 16.0f;
            if (stackAddr <= 0x08FF) {
                std::snprintf(buf, sizeof(buf), "[0x%04X] = 0x%02X", stackAddr, mcu.readData(stackAddr));
            } else {
                std::snprintf(buf, sizeof(buf), "[0x%04X] = -- (TOPE)", stackAddr);
            }
            drawText(ren, buf, 672, sy, 1.2f, 195, 205, 220);
        }

        std::snprintf(buf, sizeof(buf), "PWM OCR0A:%02X OCR0B:%02X",
                      mcu.readData(OCR0A_ADDR), mcu.readData(OCR0B_ADDR));
        drawText(ren, buf, 672, 534, 1.25f, 175, 235, 195);

        char stateBuf[96];
        if (!mcu.programLoaded) {
            std::snprintf(stateBuf, sizeof(stateBuf), "ESTADO: ESPERANDO .HEX");
        } else if (paused) {
            std::snprintf(stateBuf, sizeof(stateBuf), "ESTADO: PAUSADO (%uMHZ)", mcu.clockMhz);
        } else {
            std::snprintf(stateBuf, sizeof(stateBuf), "ESTADO: EJECUTANDO (%uMHZ)", mcu.clockMhz);
        }
        drawText(ren, stateBuf, 672, 566, 1.45f,
                 !mcu.programLoaded ? 255 : (paused ? 255 : 110),
                 !mcu.programLoaded ? 140 : (paused ? 190 : 235),
                 !mcu.programLoaded ? 140 : (paused ? 90 : 145));

        SDL_RenderPresent(ren);
    }

    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}