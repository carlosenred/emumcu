// esp32w_core.h - Nucleo Xtensa LX6 + perifericos para ESP-WROOM-32.
// Diseno: ejecucion instruction a instruction (subconjunto LX6 usado por
// Arduino/ESP-IDF), memoria plana con MMIO GPIO/UART y hooks opcionales para
// funciones de biblioteca. No depende de SDL, asi que los tests son headless.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <unordered_map>
#include <vector>

struct Esp32wPin {
    int number;   // -1 = no GPIO
    const char *name;
};

// ESP-WROOM-32 modulo, 38 pads (orden fisico 1..38).
static const Esp32wPin kEsp32wPins[38] = {
    {-1, "GND"}, {-1, "3V3"}, {-1, "EN"}, {36, "IO36"}, {39, "IO39"},
    {34, "IO34"}, {35, "IO35"}, {32, "IO32"}, {33, "IO33"}, {25, "IO25"},
    {26, "IO26"}, {27, "IO27"}, {14, "IO14"}, {12, "IO12"}, {-1, "GND"},
    {13, "IO13"}, {9, "IO9(flash)"}, {10, "IO10(flash)"}, {11, "IO11(flash)"},
    {6, "IO6(flash)"}, {7, "IO7(flash)"}, {8, "IO8(flash)"}, {15, "IO15"},
    {2, "IO2"}, {0, "IO0(BOOT)"}, {4, "IO4"}, {16, "IO16"}, {17, "IO17"},
    {5, "IO5"}, {18, "IO18"}, {19, "IO19"}, {-1, "NC"}, {21, "IO21"},
    {3, "IO3(RX)"}, {1, "IO1(TX)"}, {22, "IO22"}, {23, "IO23"}, {-1, "GND"}
};

class Esp32wSim {
public:
    static constexpr uint32_t kMemBase = 0x3F000000u;
    static constexpr size_t kMemSize  = 0x01400000u;  // hasta 0x40400000
    static constexpr uint32_t kRtcBase = 0x50000000u; // RTC slow + trampolin
    static constexpr size_t kRtcSize  = 0x2000u;      // 8 KB como el ESP32

    struct Core {
        uint32_t ar[64]{};        // 16 ventanas x 4 registros
        uint32_t pc = 0;
        uint32_t ps = 0;          // INTLEVEL/EXCM/UM/WOE/CALLINC/OWB
        uint32_t sar = 0;
        uint32_t windowbase = 0;
        uint32_t windowstart = 1; // ventana 0 viva
        uint32_t sr[256]{};       // special registers
        uint64_t cycles = 0;
        bool halted = false;
        bool waiti = false;
        char stopmsg[160]{};
    };

    Core core;
    bool runningSim = true;

    // --- estado de perifericos -------------------------------------------------
    std::vector<uint8_t> mem{std::vector<uint8_t>(kMemSize, 0)};
    uint8_t rtcMem[kRtcSize]{};
    bool arduinoTrampoline = false;
    uint32_t gpioOut = 0;      // GPIO_OUT_REG   : GPIO0..31
    uint32_t gpioOut1 = 0;     // GPIO_OUT1_REG  : GPIO32..39
    uint32_t gpioEnable = 0;   // GPIO_ENABLE_REG
    uint32_t gpioEnable1 = 0;  // GPIO_ENABLE1_REG
    uint32_t gpioInput = 0;
    bool gpioLevel[40]{};
    double adcValue[8]{};
    uint16_t touchValue[10]{};
    int pwmChannelPin[8] = {2, 4, 5, 12, 13, 14, 15, 25};
    uint32_t pwmDuty[8]{};
    std::string serialOut;
    std::vector<std::pair<double, bool>> gpio2Changes;

    bool wifiDetected = false, bleDetected = false;
    bool wifiActive = false, bleActive = false;
    double clockHz = 1'000'000.0;

    std::string loadedPath;
    std::string loadInfo;
    std::unordered_map<std::string, uint32_t> symbols;
    std::string lastError;

    Esp32wSim() { resetState(); }

    // ---_accessors--------------------------------------------------------------
    uint32_t A(int i) const { return core.ar[(core.windowbase * 4u + (i & 15)) & 63u]; }
    void setA(int i, uint32_t v) { core.ar[(core.windowbase * 4u + (i & 15)) & 63u] = v; }

    uint32_t hookArg(int n) const {
        int ci = (core.ps >> 16) & 3;
        return core.ar[((core.windowbase + ci) * 4u + (n & 15)) & 63u];
    }
    void setHookArg(int n, uint32_t v) {
        int ci = (core.ps >> 16) & 3;
        core.ar[((core.windowbase + ci) * 4u + (n & 15)) & 63u] = v;
    }

    bool isRtcAddr(uint32_t a) const { return a >= kRtcBase && (a - kRtcBase) < kRtcSize; }
    bool validAddr(uint32_t a) const {
        return isRtcAddr(a) || (a >= kMemBase && (a - kMemBase) < kMemSize);
    }
    size_t offset(uint32_t a) const { return static_cast<size_t>(a - kMemBase); }

    uint8_t read8(uint32_t a) const {
        if (isRtcAddr(a)) return rtcMem[a - kRtcBase];
        if (!validAddr(a)) return 0;
        return mem[offset(a)];
    }
    void write8(uint32_t a, uint8_t v) {
        if (isRtcAddr(a)) { rtcMem[a - kRtcBase] = v; return; }
        if (!validAddr(a)) return;
        if (a == 0x3FF40024u) { serialOut.push_back(static_cast<char>(v)); return; }
        mem[offset(a)] = v;
    }
    uint16_t read16(uint32_t a) const {
        return static_cast<uint16_t>(read8(a)) | (static_cast<uint16_t>(read8(a + 1)) << 8);
    }
    void write16(uint32_t a, uint16_t v) {
        write8(a, static_cast<uint8_t>(v));
        write8(a + 1, static_cast<uint8_t>(v >> 8));
    }
    uint32_t read32(uint32_t a) const {
        return static_cast<uint32_t>(read8(a)) | (static_cast<uint32_t>(read8(a + 1)) << 8) |
               (static_cast<uint32_t>(read8(a + 2)) << 16) | (static_cast<uint32_t>(read8(a + 3)) << 24);
    }
    void write32(uint32_t a, uint32_t v) {
        if (a == 0x3FF44004u) {          // GPIO_OUT_REG
            gpioWrite(v);
        } else if (a == 0x3FF44008u) {   // GPIO_OUT_W1TS_REG
            gpioWrite(gpioOut | v);
        } else if (a == 0x3FF4400Cu) {   // GPIO_OUT_W1TC_REG
            gpioWrite(gpioOut & ~v);
        } else if (a == 0x3FF44010u) {   // GPIO_OUT1_REG (GPIO32..39)
            gpioWrite1(v);
        } else if (a == 0x3FF44014u) {   // GPIO_OUT1_W1TS_REG
            gpioWrite1(gpioOut1 | v);
        } else if (a == 0x3FF44018u) {   // GPIO_OUT1_W1TC_REG
            gpioWrite1(gpioOut1 & ~v);
        } else if (a == 0x3FF44020u) {   // GPIO_ENABLE_REG
            gpioEnable = v;
        } else if (a == 0x3FF44024u) {   // GPIO_ENABLE_W1TS_REG
            gpioEnable |= v;
        } else if (a == 0x3FF44028u) {   // GPIO_ENABLE_W1TC_REG
            gpioEnable &= ~v;
        } else if (a == 0x3FF4402Cu) {   // GPIO_ENABLE1_REG (GPIO32..39)
            gpioEnable1 = v;
        } else if (a == 0x3FF44030u) {   // GPIO_ENABLE1_W1TS_REG
            gpioEnable1 |= v;
        } else if (a == 0x3FF44034u) {   // GPIO_ENABLE1_W1TC_REG
            gpioEnable1 &= ~v;
        } else if (a == 0x3FF40024u) {   // UART0 TX FIFO
            for (int i = 0; i < 4 && ((v >> (i * 8)) & 0xFF); ++i)
                serialOut.push_back(static_cast<char>((v >> (i * 8)) & 0xFF));
            return;
        }
        write8(a, static_cast<uint8_t>(v));
        write8(a + 1, static_cast<uint8_t>(v >> 8));
        write8(a + 2, static_cast<uint8_t>(v >> 16));
        write8(a + 3, static_cast<uint8_t>(v >> 24));
    }

    uint32_t gpioInputReg() const {
        uint32_t in = gpioInput;
        uint32_t driven = gpioOut & gpioEnable;
        return (in & ~driven) | driven;
    }

    // GPIO34..39 son solo entrada en el ESP32: nunca reflejan el registro
    // de salida. GPIO32/33 si pueden ser salida (GPIO_OUT1_REG).
    static bool pinCanOutput(int pin) {
        return pin >= 0 && (pin <= 31 || pin == 32 || pin == 33);
    }

    bool pinOutputValue(int pin) const {
        if (pin < 0 || pin >= 40) return false;
        if (pin < 32) return ((gpioOut >> pin) & 1u) != 0;
        return ((gpioOut1 >> (pin - 32)) & 1u) != 0;
    }

    bool pinOutputEnabled(int pin) const {
        if (pin < 0 || pin >= 40) return false;
        if (pin < 32) return ((gpioEnable >> pin) & 1u) != 0;
        return ((gpioEnable1 >> (pin - 32)) & 1u) != 0;
    }

    void refreshPinLevels() {
        for (int pin = 0; pin < 40; ++pin)
            gpioLevel[pin] = pinCanOutput(pin) && pinOutputValue(pin);
    }

    void recordGpio2(uint32_t oldOut) {
        if (((oldOut >> 2) & 1u) != ((gpioOut >> 2) & 1u))
            gpio2Changes.emplace_back(seconds(), ((gpioOut >> 2) & 1u) != 0);
    }

    void gpioWrite(uint32_t v) {
        uint32_t old = gpioOut;
        gpioOut = v;
        refreshPinLevels();
        recordGpio2(old);
        write8(0x3FF44004u, static_cast<uint8_t>(gpioOut));
        write8(0x3FF44005u, static_cast<uint8_t>(gpioOut >> 8));
        write8(0x3FF44006u, static_cast<uint8_t>(gpioOut >> 16));
        write8(0x3FF44007u, static_cast<uint8_t>(gpioOut >> 24));
    }

    void gpioWrite1(uint32_t v) {
        gpioOut1 = v;
        refreshPinLevels();
        write8(0x3FF44010u, static_cast<uint8_t>(gpioOut1));
        write8(0x3FF44011u, static_cast<uint8_t>(gpioOut1 >> 8));
        write8(0x3FF44012u, static_cast<uint8_t>(gpioOut1 >> 16));
        write8(0x3FF44013u, static_cast<uint8_t>(gpioOut1 >> 24));
    }

    // Cambia una salida concreta sin tocar los demas pines. Evita los
    // desplazamientos >= 32 que hacian que GPIO34 copiase GPIO2.
    void setPinOutput(int pin, bool high) {
        if (pin < 0 || pin >= 40) return;
        if (pin < 32) {
            uint32_t old = gpioOut;
            uint32_t mask = 1u << pin;
            gpioOut = high ? (gpioOut | mask) : (gpioOut & ~mask);
            refreshPinLevels();
            recordGpio2(old);
        } else {
            uint32_t mask = 1u << (pin - 32);
            gpioOut1 = high ? (gpioOut1 | mask) : (gpioOut1 & ~mask);
            refreshPinLevels();
        }
    }

    void setPinDirection(int pin, bool output) {
        if (pin < 0 || pin >= 40) return;
        if (pin < 32) {
            uint32_t mask = 1u << pin;
            gpioEnable = output ? (gpioEnable | mask) : (gpioEnable & ~mask);
        } else {
            uint32_t mask = 1u << (pin - 32);
            gpioEnable1 = output ? (gpioEnable1 | mask) : (gpioEnable1 & ~mask);
        }
    }

    double seconds() const { return static_cast<double>(core.cycles) / clockHz; }

    // --- carga de firmware -----------------------------------------------------
    void resetState() {
        core = Core{};
        core.ps = 0;  // WOE=0: ventanas circulares, sin excepciones de spill
        core.windowstart = 1;
        std::fill(rtcMem, rtcMem + kRtcSize, 0);
        arduinoTrampoline = false;
        std::fill(gpioLevel, gpioLevel + 40, false);
        std::fill(adcValue, adcValue + 8, 0.0);
        std::fill(touchValue, touchValue + 10, 0);
        std::fill(pwmDuty, pwmDuty + 8, 0);
        gpioOut = gpioOut1 = gpioEnable = gpioEnable1 = gpioInput = 0;
        serialOut.clear();
        gpio2Changes.clear();
        symbols.clear();
        loadInfo.clear();
        wifiDetected = bleDetected = false;
        wifiActive = bleActive = false;
        lastError.clear();
        hooks.clear();
    }

    void reset() {
        bool wasRunning = runningSim;
        std::string path = loadedPath;
        uint32_t base = loadBase;
        uint32_t entry = loadEntry;
        bool elf = loadedIsElf;
        std::string info = loadInfo;
        resetState();
        if (!path.empty()) {
            if (elf) loadElf(path);
            else loadBin(path, base, entry);
            loadInfo = info;
        }
        runningSim = wasRunning || true;  // igual que esp32.exe: reset deja corriendo
    }

    static std::string siblingElf(const std::string &binPath) {
        if (binPath.size() < 4 || binPath.substr(binPath.size() - 4) != ".bin") return {};
        return binPath.substr(0, binPath.size() - 4) + ".elf";
    }

    bool loadBin(const std::string &path, uint32_t base = 0x400D0000u,
                 uint32_t entry = 0x400D0004u) {
        std::ifstream f(path, std::ios::binary);
        if (!f) { lastError = "No se pudo abrir " + path; return false; }
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());

        // Un .bin generado por arduino-cli es una imagen ESP-IDF con cabecera,
        // no codigo plano. No contiene simbolos: si el ELF hermano existe,
        // cargarlo da acceso a setup()/loop() y hooks reales.
        if (data.size() > 4 && data[0] == 0xE9u) {
            std::string elfPath = siblingElf(path);
            if (!elfPath.empty()) {
                std::ifstream ef(elfPath, std::ios::binary);
                if (ef) {
                    std::vector<uint8_t> ed((std::istreambuf_iterator<char>(ef)),
                                            std::istreambuf_iterator<char>());
                    if (loadElfBytes(ed, elfPath)) {
                        loadInfo = "BIN ESP-IDF redirigido a ELF con simbolos";
                        return true;
                    }
                }
            }
            lastError = "BIN ESP-IDF sin simbolos: usa el .elf hermano o carga el .elf desde la GUI";
            return false;
        }

        // blink_gpio2.bin/.py.bin tienen literales antes del codigo; su entry
        // real es +8. Detectar la firma evita ejecutar los literales como
        // instrucciones cuando se carga desde la GUI sin parametros.
        bool gpioLiteralAt4 = data.size() >= 8 && data[4] == 0x04 && data[5] == 0x40 &&
                              data[6] == 0xF4 && data[7] == 0x3F;
        bool delayLiteralAt0 = data.size() >= 4 && data[0] == 0x88 && data[1] == 0x13 &&
                               data[2] == 0x00 && data[3] == 0x00;
        bool pyVariant = data.size() >= 8 && data[0] == 0x04 && data[1] == 0x40 &&
                         data[2] == 0xF4 && data[3] == 0x3F;
        if (gpioLiteralAt4 && delayLiteralAt0) entry = 0x400D0008u;
        else if (pyVariant) entry = 0x400D0004u;
        return loadBinBytes(data, base, entry, path);
    }

    bool loadBinBytes(const std::vector<uint8_t> &data, uint32_t base, uint32_t entry,
                      const std::string &path = std::string()) {
        if (data.empty()) { lastError = "BIN vacio"; return false; }
        for (size_t i = 0; i < data.size(); ++i) write8(base + static_cast<uint32_t>(i), data[i]);
        core.pc = entry;
        loadedPath = path;
        loadBase = base;
        loadEntry = entry;
        loadedIsElf = false;
        {
            char buf[32];
            std::snprintf(buf, sizeof(buf), "BIN plano @ 0x%08X", entry);
            loadInfo = buf;
        }
        detectRadios(data);
        buildHooks();
        return true;
    }

    bool loadElf(const std::string &path) {
        std::ifstream f(path, std::ios::binary);
        if (!f) { lastError = "No se pudo abrir " + path; return false; }
        std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        return loadElfBytes(d, path);
    }

    template <typename T> static T get(const std::vector<uint8_t> &d, size_t off) {
        if (off + sizeof(T) > d.size()) return T{};
        T v{};
        std::memcpy(&v, d.data() + off, sizeof(T));
        return v;
    }

    // Trampolin en RTC RAM: l32r/callx0 setup; bucle l32r/callx0 loop.
    // Evita ejecutar el bootROM/FreeRTOS de ESP-IDF y llama directamente al
    // sketch Arduino compilado, instruction a instruction.
    void installArduinoTrampoline(uint32_t setupAddr, uint32_t loopAddr) {
        auto put32 = [&](size_t o, uint32_t v) {
            for (int i = 0; i < 4; ++i) rtcMem[o + static_cast<size_t>(i)] = (v >> (8 * i)) & 0xFFu;
        };
        auto putInsn = [&](size_t o, uint32_t insn) {
            rtcMem[o]     = insn & 0xFFu;
            rtcMem[o + 1] = (insn >> 8) & 0xFFu;
            rtcMem[o + 2] = (insn >> 16) & 0xFFu;
        };
        put32(0, setupAddr);      // literal para la primera L32R
        put32(4, loopAddr);       // literal para la segunda L32R
        putInsn(8,  0xFFFE31u);   // l32r a3, [RTC+0]
        putInsn(11, 0x0003C0u);   // callx0 a3
        putInsn(14, 0xFFFD31u);   // l32r a3, [RTC+4]
        putInsn(17, 0x0003C0u);   // callx0 a3
        putInsn(20, 0xFFFD86u);   // j RTC+0x0E
        arduinoTrampoline = true;
    }

    // Para ELF, los sectores de texto del core contienen cadenas "wifi"/
    // "bluetooth" aunque el sketch no use esos modulos. Solo los simbolos
    // enlazados indican que el firmware realmente activa la radio.
    void detectRadiosFromSymbols() {
        wifiDetected = bleDetected = false;
        for (const auto &kv : symbols) {
            std::string n = kv.first;
            std::transform(n.begin(), n.end(), n.begin(), ::tolower);
            // Solo llamadas de aplicacion: el core del ESP32 enlaza simbolos
            // internos como InitWiFiStack o s_set_default_wifi_log_level aunque
            // el sketch no active la radio.
            if (n.find("esp_wifi_init") != std::string::npos ||
                n.find("esp_wifi_start") != std::string::npos ||
                n.find("esp_wifi_set_mode") != std::string::npos ||
                n.find("wificlass") != std::string::npos ||
                n.find("wifi.begin") != std::string::npos ||
                n.find("wifi_begin") != std::string::npos)
                wifiDetected = true;
            if (n.find("bledevice") != std::string::npos ||
                n.find("bleadvert") != std::string::npos ||
                n.find("esp_ble_gap") != std::string::npos ||
                n.find("esp_ble_gatts") != std::string::npos ||
                n.find("ble.begin") != std::string::npos ||
                n.find("nimble_port") != std::string::npos)
                bleDetected = true;
        }
        wifiActive = wifiDetected;
        bleActive = bleDetected;
    }

    bool loadElfBytes(const std::vector<uint8_t> &d, const std::string &path = std::string()) {
        if (d.size() < 52 || d[0] != 0x7F || d[1] != 'E' || d[2] != 'L' || d[3] != 'F') {
            lastError = "No es un ELF valido"; return false;
        }
        if (d[4] != 1 || d[5] != 1) { lastError = "Solo ELF32 little-endian"; return false; }
        uint32_t e_entry = get<uint32_t>(d, 24);
        uint32_t e_phoff = get<uint32_t>(d, 28);
        uint32_t e_shoff = get<uint32_t>(d, 32);
        uint16_t e_phentsize = get<uint16_t>(d, 42);
        uint16_t e_phnum = get<uint16_t>(d, 44);
        uint16_t e_shentsize = get<uint16_t>(d, 46);
        uint16_t e_shnum = get<uint16_t>(d, 48);

        for (uint16_t i = 0; i < e_phnum; ++i) {
            size_t p = e_phoff + i * e_phentsize;
            uint32_t type = get<uint32_t>(d, p);
            uint32_t off = get<uint32_t>(d, p + 4);
            uint32_t vaddr = get<uint32_t>(d, p + 8);
            uint32_t filesz = get<uint32_t>(d, p + 16);
            if (type != 1 || off + filesz > d.size()) continue;  // PT_LOAD
            for (uint32_t k = 0; k < filesz; ++k) write8(vaddr + k, d[off + k]);
        }

        symbols.clear();
        for (uint16_t i = 0; i < e_shnum; ++i) {
            size_t s = e_shoff + i * e_shentsize;
            uint32_t type = get<uint32_t>(d, s + 4);
            if (type != 2 && type != 11) continue;  // SYMTAB / DYNSYM
            uint32_t off = get<uint32_t>(d, s + 16);
            uint32_t size = get<uint32_t>(d, s + 20);
            uint32_t link = get<uint32_t>(d, s + 24);
            uint32_t entsize = get<uint32_t>(d, s + 36);
            if (entsize < 16) entsize = 16;
            size_t stroff = 0, strsize = 0;
            if (link < e_shnum) {
                size_t ss = e_shoff + link * e_shentsize;
                stroff = get<uint32_t>(d, ss + 16);
                strsize = get<uint32_t>(d, ss + 20);
            }
            for (uint32_t o = 0; o + 16 <= size; o += entsize) {
                uint32_t nameOff = get<uint32_t>(d, off + o);
                uint32_t value = get<uint32_t>(d, off + o + 4);
                if (nameOff >= strsize) continue;
                size_t n = stroff + nameOff;
                size_t end = n;
                while (end < d.size() && d[end] && end < stroff + strsize) ++end;
                std::string name(reinterpret_cast<const char *>(d.data() + n), end - n);
                if (!name.empty()) symbols[name] = value & ~1u;
            }
        }

        auto pick = [&](std::initializer_list<const char *> names, uint32_t fallback) {
            for (auto n : names) {
                auto it = symbols.find(n);
                if (it != symbols.end()) return it->second;
            }
            return fallback;
        };
        uint32_t setupAddr = pick({"setup", "_Z5setupv"}, 0u);
        uint32_t loopAddr = pick({"loop", "_Z4loopv"}, 0u);
        if (setupAddr && loopAddr) {
            // Sketch Arduino IDE: entrar por setup() y repetir loop().
            installArduinoTrampoline(setupAddr, loopAddr);
            core.pc = kRtcBase + 8u;
        } else {
            // Bare-metal / ESP-IDF: entrada normal del ELF.
            core.pc = pick({"app_main", "setup", "_Z5setupv", "loop", "_Z4loopv"}, e_entry);
        }
        loadedPath = path;
        loadedIsElf = true;
        loadInfo = arduinoTrampoline ? "Arduino setup()/loop() desde RTC" : "ELF Xtensa";
        detectRadiosFromSymbols();
        buildHooks();
        return true;
    }

    bool load(const std::string &path) {
        std::string lower = path;
        std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
        if (lower.size() >= 4 && lower.compare(lower.size() - 4, 4, ".elf") == 0) return loadElf(path);
        if (lower.size() >= 4 && lower.compare(lower.size() - 4, 4, ".bin") == 0) return loadBin(path);
        lastError = "Formato desconocido (usa .bin o .elf)";
        return false;
    }

    void detectRadios(const std::vector<uint8_t> &d) {
        std::string s(reinterpret_cast<const char *>(d.data()), d.size());
        std::transform(s.begin(), s.end(), s.begin(), ::tolower);
        wifiDetected = s.find("wifi") != std::string::npos;
        bleDetected = s.find("bluetooth") != std::string::npos ||
                      s.find("bledevice") != std::string::npos ||
                      s.find("bleadvert") != std::string::npos;
        for (const auto &kv : symbols) {
            std::string n = kv.first;
            std::transform(n.begin(), n.end(), n.begin(), ::tolower);
            if (n.find("wifi") != std::string::npos) wifiDetected = true;
            if (n.find("ble") != std::string::npos) bleDetected = true;
        }
        wifiActive = wifiDetected;
        bleActive = bleDetected;
    }

    // --- hooks de biblioteca ---------------------------------------------------
    std::unordered_map<uint32_t, std::string> hooks;

    void buildHooks() {
        hooks.clear();
        static const char *names[] = {
            "digitalWrite", "digitalRead", "pinMode", "delay", "delayMicroseconds",
            "millis", "micros", "analogRead", "analogWrite", "touchRead",
            "ledcWrite", "Serial.write", "WiFi.begin", "BLEDevice::init"
        };
        for (auto name : names)
            for (const auto &kv : symbols)
                if (kv.first.find(name) != std::string::npos) hooks[kv.second] = name;
    }

    void returnFromHook(uint32_t pc) {
        int ci = (core.ps >> 16) & 3;
        uint32_t a0 = core.ar[((core.windowbase + ci) * 4u) & 63u];
        if (ci) {
            core.pc = (pc & 0xC0000000u) | (a0 & 0x3FFFFFFFu);
            core.ps &= ~(3u << 16);
        } else {
            core.pc = a0;
        }
        ++core.cycles;
    }

    bool callHook(uint32_t pc) {
        auto it = hooks.find(pc);
        if (it == hooks.end()) return false;
        const std::string &n = it->second;
        if (n.find("digitalWrite") != std::string::npos) {
            int pin = static_cast<int>(hookArg(2));
            bool high = hookArg(3) != 0;
            setPinOutput(pin, high);
        } else if (n.find("digitalRead") != std::string::npos) {
            int pin = static_cast<int>(hookArg(2));
            bool lvl = false;
            if (pin >= 0 && pin < 32) lvl = ((gpioInputReg() >> pin) & 1u) != 0;
            else if (pin >= 32 && pin < 40) lvl = pinOutputEnabled(pin) && pinOutputValue(pin);
            setHookArg(2, lvl ? 1u : 0u);
        } else if (n.find("pinMode") != std::string::npos) {
            int pin = static_cast<int>(hookArg(2));
            setPinDirection(pin, hookArg(3) != 0);
        } else if (n == "delay" || n.find("delayMicroseconds") != std::string::npos) {
            double units = static_cast<double>(hookArg(2));
            double ticks = (n == "delay") ? units * clockHz / 1000.0 : units * clockHz / 1'000'000.0;
            core.cycles += static_cast<uint64_t>(std::max(0.0, ticks));
        } else if (n == "millis") {
            setHookArg(2, static_cast<uint32_t>(core.cycles * 1000ull / static_cast<uint64_t>(clockHz)));
        } else if (n == "micros") {
            setHookArg(2, static_cast<uint32_t>(core.cycles * 1'000'000ull / static_cast<uint64_t>(clockHz)));
        } else if (n.find("analogRead") != std::string::npos) {
            int ch = static_cast<int>(hookArg(2)) & 7;
            setHookArg(2, static_cast<uint32_t>(adcValue[ch] * 4095.0));
        } else if (n.find("analogWrite") != std::string::npos || n.find("ledcWrite") != std::string::npos) {
            int ch = static_cast<int>(hookArg(2)) & 7;
            uint32_t duty = hookArg(3) & 255u;
            pwmDuty[ch] = duty;
            int pin = pwmChannelPin[ch];
            setPinDirection(pin, true);
            setPinOutput(pin, duty >= 128);
        } else if (n.find("touchRead") != std::string::npos) {
            int ch = static_cast<int>(hookArg(2)) % 10;
            setHookArg(2, touchValue[ch]);
        } else if (n.find("Serial.write") != std::string::npos) {
            uint32_t buf = hookArg(2), len = std::min<uint32_t>(hookArg(3), 4096);
            for (uint32_t i = 0; i < len; ++i) serialOut.push_back(static_cast<char>(read8(buf + i)));
            setHookArg(2, len);
        } else if (n.find("WiFi.begin") != std::string::npos) {
            wifiActive = true;
        } else if (n.find("BLEDevice::init") != std::string::npos) {
            bleActive = true;
        }
        returnFromHook(pc);
        return true;
    }

    // --- ejecucion -------------------------------------------------------------
    static int32_t sext(uint32_t v, int bits) {
        if (bits < 32) v &= (1u << bits) - 1u;
        uint32_t m = 1u << (bits - 1);
        return static_cast<int32_t>(v ^ m) - static_cast<int32_t>(m);
    }

    void trap(uint32_t insn, const char *why) {
        core.halted = true;
        std::snprintf(core.stopmsg, sizeof(core.stopmsg), "%s: insn=%06x pc=%08x cyc=%llu",
                      why, insn, core.pc, static_cast<unsigned long long>(core.cycles));
    }

    void retw() {
        uint32_t a0 = A(0);
        int dec = (a0 >> 30) & 3;
        if (dec) {
            core.windowstart &= ~(1u << core.windowbase);
            core.windowbase = (core.windowbase - dec) & 15;
        }
        core.pc = (core.pc & 0xC0000000u) | (a0 & 0x3FFFFFFFu);
    }

    bool step() {
        if (core.halted) return false;
        if (callHook(core.pc)) return true;

        uint32_t pc = core.pc;
        uint8_t b0 = read8(pc);
        int len = (b0 & 0x8u) ? 2 : 3;
        uint32_t insn = read8(pc) | (static_cast<uint32_t>(read8(pc + 1)) << 8) |
                        (len == 3 ? (static_cast<uint32_t>(read8(pc + 2)) << 16) : 0u);
        uint32_t npc = pc + static_cast<uint32_t>(len);

        int op0 = static_cast<int>(insn & 0xF);
        int t = static_cast<int>((insn >> 4) & 0xF);
        int s = static_cast<int>((insn >> 8) & 0xF);
        int r = static_cast<int>((insn >> 12) & 0xF);
        int op1 = static_cast<int>((insn >> 16) & 0xF);
        int op2 = static_cast<int>((insn >> 20) & 0xF);
        uint32_t imm8 = (insn >> 16) & 0xFFu;
        uint32_t imm12 = (insn >> 12) & 0xFFFu;
        uint32_t imm16 = (insn >> 8) & 0xFFFFu;

        auto next = [&]() { core.pc = npc; ++core.cycles; };

        switch (op0) {
        case 0x0: {  // QRST
            if (op1 == 4 || op1 == 5) {  // EXTUI
                int sa = ((op1 & 1) << 4) | s;
                uint32_t mask = (op2 + 1 >= 32) ? 0xFFFFFFFFu : ((1u << (op2 + 1)) - 1u);
                setA(r, A(t) >> sa & mask); next(); return true;
            }
            if (op1 == 0) {
                if (op2 == 0) {  // ST0
                    if (r == 0) {
                        int m = (t >> 2) & 3, n = t & 3;
                        if (m == 3) {  // CALLX
                            uint32_t target = A(s);
                            if (n == 0) { setA(0, npc); core.pc = target; ++core.cycles; return true; }
                            core.ar[((core.windowbase + n) * 4u) & 63u] =
                                (npc & 0x3FFFFFFFu) | (static_cast<uint32_t>(n) << 30);
                            core.ps = (core.ps & ~(3u << 16)) | (static_cast<uint32_t>(n) << 16);
                            core.pc = target; ++core.cycles; return true;
                        }
                        if (m == 2) {
                            if (n == 0) { core.pc = A(0); ++core.cycles; return true; }  // RET
                            if (n == 1) { retw(); ++core.cycles; return true; }          // RETW
                            core.pc = A(s); ++core.cycles; return true;                  // JX
                        }
                        if (insn == 0) { trap(insn, "ILL"); return false; }
                        trap(insn, "ST0?"); return false;
                    }
                    if (r == 1) { setA(t, A(s)); next(); return true; }  // MOVSP
                    if (r == 2 || r == 3) { next(); return true; }       // SYNC / RFI
                    if (r == 6) { setA(t, core.ps); core.ps = (core.ps & ~0xF) | static_cast<uint32_t>(s); next(); return true; }
                    if (r == 7) { core.ps = (core.ps & ~0xF) | static_cast<uint32_t>(s); core.waiti = true; next(); return true; }
                    trap(insn, "ST0?"); return false;
                }
                if (op2 == 1) { setA(r, A(s) & A(t)); next(); return true; }
                if (op2 == 2) { setA(r, A(s) | A(t)); next(); return true; }
                if (op2 == 3) { setA(r, A(s) ^ A(t)); next(); return true; }
                if (op2 == 4) {  // ST1
                    switch (r) {
                    case 0: core.sar = A(s) & 31u; break;
                    case 1: core.sar = 32u - (A(s) & 31u); break;
                    case 2: core.sar = (A(s) & 3u) << 3; break;
                    case 3: core.sar = 32u - ((A(s) & 3u) << 3); break;
                    case 4: core.sar = (static_cast<uint32_t>(s) | ((t & 1) << 4)) & 31u; break;
                    case 8: core.windowbase = (core.windowbase + ((t & 8) ? (t - 16) : t)) & 15; break;
                    case 14: { int32_t v = static_cast<int32_t>(A(s));
                               setA(t, (v == 0 || v == -1) ? 31u :
                                    static_cast<uint32_t>(v < 0 ? __builtin_clz(~static_cast<uint32_t>(v)) : __builtin_clz(static_cast<uint32_t>(v))) - 1u);
                               break; }
                    case 15: setA(t, A(s) ? static_cast<uint32_t>(__builtin_clz(A(s))) : 32u); break;
                    default: break;
                    }
                    next(); return true;
                }
                if (op2 == 5 || op2 == 7) { next(); return true; }  // TLB no-op
                if (op2 == 6) { setA(r, s == 0 ? 0u - A(t) : (static_cast<int32_t>(A(t)) < 0 ? 0u - A(t) : A(t))); next(); return true; }
                if (op2 >= 8) {  // ADD/ADDX2/4/8/SUB/SUBX2/4/8
                    uint32_t x = op2 == 8 || op2 == 12 ? A(s)
                               : op2 == 9 || op2 == 13 ? (A(s) << 1)
                               : op2 == 10 || op2 == 14 ? (A(s) << 2)
                                                        : (A(s) << 3);
                    setA(r, (op2 <= 11) ? (x + A(t)) : (x - A(t)));
                    next(); return true;
                }
            }
            if (op1 == 1) {  // RST1
                if (op2 == 0 || op2 == 1) { int sa = ((op2 & 1) << 4) | t; setA(r, A(s) << ((32 - sa) & 31)); next(); return true; }
                if (op2 == 2 || op2 == 3) { int sa = ((op2 & 1) << 4) | s; setA(r, static_cast<uint32_t>(static_cast<int32_t>(A(t)) >> (sa & 31))); next(); return true; }
                if (op2 == 4) { setA(r, A(t) >> (s & 31)); next(); return true; }
                if (op2 == 6) {  // XSR
                    int sr = (r << 4) | s;
                    uint32_t old = (sr == 0xEA) ? static_cast<uint32_t>(core.cycles) : core.sr[sr];
                    if (sr == 0xE6) old = core.ps;
                    setA(t, old);
                    uint32_t nv = A(t);
                    core.sr[sr] = nv;
                    if (sr == 0xE6) core.ps = nv;
                    next(); return true;
                }
                if (op2 == 8) { uint64_t v = (static_cast<uint64_t>(A(s)) << 32) | A(t); setA(r, static_cast<uint32_t>(v >> (core.sar & 63))); next(); return true; }
                if (op2 == 9) { setA(r, A(t) >> (core.sar & 31)); next(); return true; }
                if (op2 == 10) { int sh = 32 - static_cast<int>(core.sar & 63); setA(r, sh <= 0 ? A(s) : (sh >= 32 ? 0u : A(s) << sh)); next(); return true; }
                if (op2 == 11) { setA(r, static_cast<uint32_t>(static_cast<int32_t>(A(t)) >> (core.sar & 31))); next(); return true; }
                if (op2 == 12) { setA(r, (A(s) & 0xFFFFu) * (A(t) & 0xFFFFu)); next(); return true; }
                if (op2 == 13) { setA(r, static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(A(s))) * static_cast<int32_t>(static_cast<int16_t>(A(t))))); next(); return true; }
                trap(insn, "RST1?"); return false;
            }
            if (op1 == 2) {  // RST2
                if (op2 == 6) { setA(r, A(s) < A(t) ? 1u : 0u); next(); return true; }
                if (op2 == 7) { setA(r, static_cast<int32_t>(A(s)) < static_cast<int32_t>(A(t)) ? 1u : 0u); next(); return true; }
                if (op2 == 8) { setA(r, A(s) * A(t)); next(); return true; }
                if (op2 == 10) { setA(r, static_cast<uint32_t>((static_cast<uint64_t>(A(s)) * A(t)) >> 32)); next(); return true; }
                if (op2 == 11) { setA(r, static_cast<uint32_t>((static_cast<int64_t>(static_cast<int32_t>(A(s))) * static_cast<int32_t>(A(t))) >> 32)); next(); return true; }
                if (op2 == 12) { setA(r, A(t) ? A(s) / A(t) : 0u); next(); return true; }
                if (op2 == 13) { setA(r, A(t) ? static_cast<uint32_t>(static_cast<int32_t>(A(s)) / static_cast<int32_t>(A(t))) : 0u); next(); return true; }
                if (op2 == 14) { setA(r, A(t) ? A(s) % A(t) : 0u); next(); return true; }
                if (op2 == 15) { setA(r, A(t) ? static_cast<uint32_t>(static_cast<int32_t>(A(s)) % static_cast<int32_t>(A(t))) : 0u); next(); return true; }
                trap(insn, "RST2?"); return false;
            }
            if (op1 == 3) {  // RST3
                int sr = (r << 4) | s;
                if (op2 == 0) {
                    uint32_t v = (sr == 0xEA) ? static_cast<uint32_t>(core.cycles) : core.sr[sr];
                    if (sr == 0xE6) v = core.ps;
                    setA(t, v); next(); return true;
                }
                if (op2 == 1) {
                    core.sr[sr] = A(t);
                    if (sr == 0xE6) core.ps = A(t);
                    next(); return true;
                }
                if (op2 == 2) { int b = t + 7; setA(r, static_cast<uint32_t>(sext(A(s), b + 1))); next(); return true; }
                if (op2 == 4) { setA(r, static_cast<int32_t>(A(s)) < static_cast<int32_t>(A(t)) ? A(s) : A(t)); next(); return true; }
                if (op2 == 5) { setA(r, static_cast<int32_t>(A(s)) > static_cast<int32_t>(A(t)) ? A(s) : A(t)); next(); return true; }
                if (op2 == 6) { setA(r, A(s) < A(t) ? A(s) : A(t)); next(); return true; }
                if (op2 == 7) { setA(r, A(s) > A(t) ? A(s) : A(t)); next(); return true; }
                if (op2 == 8) { if (A(t) == 0) setA(r, A(s)); next(); return true; }
                if (op2 == 9) { if (A(t) != 0) setA(r, A(s)); next(); return true; }
                if (op2 == 10) { if (static_cast<int32_t>(A(t)) < 0) setA(r, A(s)); next(); return true; }
                if (op2 == 11) { if (static_cast<int32_t>(A(t)) >= 0) setA(r, A(s)); next(); return true; }
                trap(insn, "RST3?"); return false;
            }
            if (op1 == 9) {  // L32E/S32E
                int32_t off = (static_cast<int32_t>(r) << 2) - 64;
                uint32_t ea = A(s) + static_cast<uint32_t>(off);
                if (op2 == 0) setA(t, read32(ea));
                else if (op2 == 4) write32(ea, A(t));
                else { trap(insn, "L32E?"); return false; }
                next(); return true;
            }
            trap(insn, "QRST?"); return false;
        }

        case 0x1: {  // L32R
            int32_t off = (static_cast<int32_t>(imm16) - 0x10000) << 2;
            uint32_t ea = ((pc + 3) & ~3u) + static_cast<uint32_t>(off);
            setA(t, read32(ea)); next(); return true;
        }

        case 0x2: {  // LSAI
            uint32_t base = A(s);
            switch (r) {
            case 0: setA(t, read8(base + imm8)); next(); return true;
            case 1: setA(t, read16(base + (imm8 << 1))); next(); return true;
            case 2: setA(t, read32(base + (imm8 << 2))); next(); return true;
            case 4: write8(base + imm8, static_cast<uint8_t>(A(t))); next(); return true;
            case 5: write16(base + (imm8 << 1), static_cast<uint16_t>(A(t))); next(); return true;
            case 6: write32(base + (imm8 << 2), A(t)); next(); return true;
            case 9: setA(t, static_cast<uint32_t>(static_cast<int16_t>(read16(base + (imm8 << 1))))); next(); return true;
            case 10: setA(t, static_cast<uint32_t>(sext((insn & 0xF00u) | imm8, 12))); next(); return true;
            case 11: setA(t, A(s) + static_cast<uint32_t>(sext((insn & 0xF00u) | imm8, 12))); next(); return true;
            case 12: setA(t, A(s) + static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(imm8)))); next(); return true;
            case 13: setA(t, A(s) + (static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(imm8))) << 8)); next(); return true;
            case 14: { uint32_t addr = base + (imm8 << 2), old = read32(addr);
                       if (old == core.sr[0x0C]) write32(addr, A(t));
                       setA(t, old); next(); return true; }
            case 15: next(); return true;
            default: break;
            }
            trap(insn, "LSAI?"); return false;
        }

        case 0x3: {  // LSCI (FPU) - carga simple, suficiente para memcpy de float
            uint32_t ea = A(s) + (imm8 << 2);
            switch (r) {
            case 0: core.sr[0x40 + t] = read32(ea); next(); return true;
            case 4: write32(ea, core.sr[0x40 + t]); next(); return true;
            case 8: core.sr[0x40 + t] = read32(ea); setA(s, ea); next(); return true;
            case 12: write32(ea, core.sr[0x40 + t]); setA(s, ea); next(); return true;
            default: trap(insn, "LSCI?"); return false;
            }
        }

        case 0x4: next(); return true;  // MAC16 (no modelado en detalle)

        case 0x5: {  // CALL0/4/8/12
            int inc = (insn >> 4) & 3;
            int32_t off = sext(insn >> 6, 18);
            uint32_t target = ((pc + 4) & ~3u) + static_cast<uint32_t>(off << 2);
            if (inc == 0) { setA(0, npc); core.pc = target; ++core.cycles; return true; }
            core.ar[((core.windowbase + inc) * 4u) & 63u] =
                (npc & 0x3FFFFFFFu) | (static_cast<uint32_t>(inc) << 30);
            core.ps = (core.ps & ~(3u << 16)) | (static_cast<uint32_t>(inc) << 16);
            core.pc = target; ++core.cycles; return true;
        }

        case 0x6: {  // SI
            int n = (insn >> 4) & 3, m = (insn >> 6) & 3;
            if (n == 0) {  // J: offset en BYTES (CALL0, en cambio, usa palabras)
                int32_t off = sext(insn >> 6, 18);
                core.pc = pc + 4 + static_cast<uint32_t>(off);
                ++core.cycles; return true;
            }
            if (n == 1) {
                int32_t off = sext((insn >> 12) & 0xFFFu, 12);
                int32_t v = static_cast<int32_t>(A(s));
                bool take = m == 0 ? v == 0 : m == 1 ? v != 0 : m == 2 ? v < 0 : v >= 0;
                core.pc = take ? pc + 4 + static_cast<uint32_t>(off) : npc;
                ++core.cycles; return true;
            }
            if (n == 2) {
                static const int32_t b4c[16] = {-1,1,2,3,4,5,6,7,8,10,12,16,32,64,128,256};
                int32_t imm = b4c[r], off = sext(imm8, 8), v = static_cast<int32_t>(A(s));
                bool take = m == 0 ? v == imm : m == 1 ? v != imm : m == 2 ? v < imm : v >= imm;
                core.pc = take ? pc + 4 + static_cast<uint32_t>(off) : npc;
                ++core.cycles; return true;
            }
            if (m == 0) {  // ENTRY
                int callinc = (core.ps >> 16) & 3;
                uint32_t newsp = A(s) - (imm12 << 3);
                if (callinc) {
                    core.windowbase = (core.windowbase + callinc) & 15;
                    core.ps &= ~(3u << 16);
                }
                setA(s, newsp);
                core.windowstart |= 1u << core.windowbase;
                next(); return true;
            }
            if (m == 1) {
                if (r == 0 || r == 1) {
                    bool take = (static_cast<int>((core.sr[0x04] >> s) & 1u)) == r;
                    core.pc = take ? pc + 4 + imm8 : npc;
                    ++core.cycles; return true;
                }
                if (r == 8 || r == 9 || r == 10) {
                    uint32_t lend = pc + 4 + imm8;
                    int32_t v = static_cast<int32_t>(A(s));
                    uint32_t lbeg = npc;
                    core.sr[0x00] = lbeg; core.sr[0x01] = lend;
                    if ((r == 9 && v == 0) || (r == 10 && v <= 0)) { core.sr[0x02] = 0; core.pc = lend; ++core.cycles; return true; }
                    core.sr[0x02] = static_cast<uint32_t>(v - 1);
                    next(); return true;
                }
                trap(insn, "SI.n3m1?"); return false;
            }
            if (m == 2 || m == 3) {
                static const uint32_t b4cu[16] = {0x8000,0x10000,2,3,4,5,6,7,8,10,12,16,32,64,128,256};
                uint32_t imm = b4cu[r], v = A(s);
                bool take = m == 2 ? v < imm : v >= imm;
                core.pc = take ? pc + 4 + imm8 : npc;
                ++core.cycles; return true;
            }
            trap(insn, "SI?"); return false;
        }

        case 0x7: {  // B (comparacion de registros)
            int32_t off = sext(imm8, 8);
            uint32_t sa = A(s), ta = A(t);
            bool take = false;
            switch (r) {
            case 0: take = (sa & ta) == 0; break;
            case 1: take = sa == ta; break;
            case 2: take = static_cast<int32_t>(sa) < static_cast<int32_t>(ta); break;
            case 3: take = sa < ta; break;
            case 4: take = (sa & ta) == ta; break;
            case 5: take = (sa & (1u << (ta & 31))) == 0; break;
            case 6: case 7: take = (sa & (1u << ((((r & 1) << 4) | t) & 31))) == 0; break;
            case 8: take = (sa & ta) != 0; break;
            case 9: take = sa != ta; break;
            case 10: take = static_cast<int32_t>(sa) >= static_cast<int32_t>(ta); break;
            case 11: take = sa >= ta; break;
            case 12: take = (sa & ta) != ta; break;
            case 13: take = (sa & (1u << (ta & 31))) != 0; break;
            case 14: case 15: take = (sa & (1u << ((((r & 1) << 4) | t) & 31))) != 0; break;
            default: break;
            }
            core.pc = take ? pc + 4 + static_cast<uint32_t>(off) : npc;
            ++core.cycles; return true;
        }

        // --- instrucciones densas (16 bits) ------------------------------------
        case 0x8: { uint32_t ea = A(s) + (static_cast<uint32_t>(r) << 2); setA(t, read32(ea)); next(); return true; }
        case 0x9: { uint32_t ea = A(s) + (static_cast<uint32_t>(r) << 2); write32(ea, A(t)); next(); return true; }
        case 0xA: setA(r, A(s) + A(t)); next(); return true;
        case 0xB: { int32_t im = t == 0 ? -1 : t; setA(r, A(s) + static_cast<uint32_t>(im)); next(); return true; }
        case 0xC: {
            if ((t & 8) == 0) {
                int v = (t << 4) | r;
                if (v >= 96) v -= 128;
                setA(s, static_cast<uint32_t>(v)); next(); return true;
            }
            uint32_t off = r | ((t & 3) << 4);
            bool take = (t & 4) ? (A(s) != 0) : (A(s) == 0);
            core.pc = take ? pc + 4 + off : npc;
            ++core.cycles; return true;
        }
        case 0xD: {
            if (r == 0) { setA(t, A(s)); next(); return true; }  // MOV.N
            if (r == 0xF) {
                if (t == 0) { core.pc = A(0); ++core.cycles; return true; }
                if (t == 1) { retw(); ++core.cycles; return true; }
                next(); return true;  // NOP.N / BREAK.N
            }
            next(); return true;
        }
        default: break;
        }

        trap(insn, "op0?");
        return false;
    }

    void run(uint64_t maxCycles) {
        uint64_t start = core.cycles;
        while (!core.halted && core.cycles - start < maxCycles) step();
    }

private:
    std::string loadedPathPrivate;
    uint32_t loadBase = 0x400D0000u;
    uint32_t loadEntry = 0x400D0004u;
    bool loadedIsElf = false;
};
