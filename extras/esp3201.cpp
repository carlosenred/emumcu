#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// ============================================================================
// Direcciones y regiones de memoria del ESP32-C3 + hooks MMIO visuales
// ============================================================================
constexpr uint32_t MMIO_WIFI_CTRL   = 0x60008000u; // bit0: enable, bits 1..2: 0=OFF,1=STA,2=AP,3=AP+STA
constexpr uint32_t MMIO_BLE_CTRL    = 0x60008004u; // bit0: enable, bits 1..2: 0=OFF,1=ADV,2=CONN

// Registros GPIO reales del ESP32-C3 (GPIO_BASE = 0x60004000)
constexpr uint32_t GPIO_OUT_REG     = 0x60004004u;
constexpr uint32_t GPIO_OUT_W1TS    = 0x60004008u;
constexpr uint32_t GPIO_OUT_W1TC    = 0x6000400Cu;
constexpr uint32_t GPIO_ENABLE_REG  = 0x60004020u;
constexpr uint32_t GPIO_ENABLE_W1TS = 0x60004024u;
constexpr uint32_t GPIO_ENABLE_W1TC = 0x60004028u;
constexpr uint32_t GPIO_IN_REG      = 0x6000403Cu;

// Timers del ESP32-C3 para millis() / micros() / delay()
constexpr uint32_t TIMG0_T0LO_REG   = 0x6001F004u;
constexpr uint32_t TIMG0_T0HI_REG   = 0x6001F008u;
constexpr uint32_t SYSTIMER_LO_REG  = 0x60023040u;
constexpr uint32_t SYSTIMER_HI_REG  = 0x60023044u;

constexpr uint32_t ROM_BASE         = 0x40000000u; // 384 KB ROM interna
constexpr uint32_t DROM_BASE        = 0x3FF00000u; // 128 KB Data ROM
constexpr uint32_t FLASH_DBUS_BASE  = 0x3C000000u; // 8 MB Flash DROM (.rodata)
constexpr uint32_t SRAM_BASE        = 0x3FC80000u; // 384 KB DRAM
constexpr uint32_t IRAM_BASE        = 0x4037C000u; // 400 KB IRAM/DRAM
constexpr uint32_t FLASH_IBUS_BASE  = 0x41800000u; // 16 MB ventana Flash IROM
constexpr uint32_t FLASH_XIP_BASE   = 0x42000000u; // Inicio estandar IROM
constexpr uint32_t RTC_RAM_BASE     = 0x50000000u; // 8 KB RTC FAST Memory
constexpr uint32_t MMIO_BASE        = 0x60000000u; // 1 MB espacio perifericos

struct PinState {
    uint8_t num;
    const char* tag;
    bool dirOut;
    bool pullUp;
    bool pullDown;
    bool level;
    uint16_t adcRaw;
    bool hasAdc;
};

#pragma pack(push, 1)
struct Elf32Ehdr {
    uint8_t  e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint32_t e_entry;
    uint32_t e_phoff;
    uint32_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
};

struct Elf32Phdr {
    uint32_t p_type;
    uint32_t p_offset;
    uint32_t p_vaddr;
    uint32_t p_paddr;
    uint32_t p_filesz;
    uint32_t p_memsz;
    uint32_t p_flags;
    uint32_t p_align;
};

struct Elf32Shdr {
    uint32_t sh_name;
    uint32_t sh_type;
    uint32_t sh_flags;
    uint32_t sh_addr;
    uint32_t sh_offset;
    uint32_t sh_size;
    uint32_t sh_link;
    uint32_t sh_info;
    uint32_t sh_addralign;
    uint32_t sh_entsize;
};

struct Elf32Sym {
    uint32_t st_name;
    uint32_t st_value;
    uint32_t st_size;
    uint8_t  st_info;
    uint8_t  st_other;
    uint16_t st_shndx;
};
#pragma pack(pop)

static inline int32_t signExtend(uint32_t val, int bits) {
    uint32_t mask = 1u << (bits - 1);
    return static_cast<int32_t>((val ^ mask) - mask);
}

class ESP32C3Sim {
public:
    PinState pins[22];
    std::vector<uint8_t> romMem;
    std::vector<uint8_t> dromMem;
    std::vector<uint8_t> flashDbusMem;
    std::vector<uint8_t> flashIbusMem;
    std::vector<uint8_t> sramMem;
    std::vector<uint8_t> iramMem;
    std::vector<uint8_t> rtcMem;
    std::vector<uint8_t> mmioMem;
    uint32_t regs[32];
    uint32_t pc;
    uint64_t cycles;
    uint64_t skippedOps;
    uint64_t gpio8Writes;
    bool wifiEnabled;
    uint8_t wifiMode;
    bool bleEnabled;
    uint8_t bleMode;
    bool programLoaded;
    bool runningSim;
    std::string loadedFileName;
    std::string statusMsg;

    // Simbolos Arduino detectados en ELF (0 = no encontrado)
    uint32_t symSetup;
    uint32_t symLoop;
    uint32_t symDelay;
    uint32_t symPinMode;
    uint32_t symDigitalWrite;
    uint32_t symDigitalRead;
    uint32_t symMillis;
    uint32_t symMicros;
    uint32_t arduinoLoopTrampoline;
    uint32_t delayTicksRemaining;

    ESP32C3Sim() {
        romMem.assign(384u * 1024u, 0x00u);
        dromMem.assign(128u * 1024u, 0x00u);
        flashDbusMem.assign(8u * 1024u * 1024u, 0xFFu);
        flashIbusMem.assign(16u * 1024u * 1024u, 0xFFu);
        sramMem.assign(384u * 1024u, 0x00u);
        iramMem.assign(400u * 1024u, 0x00u);
        rtcMem.assign(8u * 1024u, 0x00u);
        mmioMem.assign(1024u * 1024u, 0x00u);
        programLoaded = false;
        loadedFileName = "NINGUNO (.BIN / .ELF)";
        statusMsg = "CARGA UN .BIN O .ELF DE ARDUINO ESP32-C3.";
        reset();
    }

    void fillRomWithRetStubs() {
        for (size_t i = 0; i + 1 < romMem.size(); i += 2) {
            romMem[i]     = 0x82u;
            romMem[i + 1] = 0x80u;
        }
    }

    void reset() {
        std::memset(regs, 0, sizeof(regs));
        fillRomWithRetStubs();
        std::fill(dromMem.begin(), dromMem.end(), 0x00u);
        std::fill(sramMem.begin(), sramMem.end(), 0x00u);
        std::fill(iramMem.begin(), iramMem.end(), 0x00u);
        std::fill(rtcMem.begin(), rtcMem.end(), 0x00u);
        std::fill(mmioMem.begin(), mmioMem.end(), 0x00u);
        regs[2] = SRAM_BASE + static_cast<uint32_t>(sramMem.size()) - 64u;
        skippedOps = 0;
        gpio8Writes = 0;

        symSetup = 0;
        symLoop = 0;
        symDelay = 0;
        symPinMode = 0;
        symDigitalWrite = 0;
        symDigitalRead = 0;
        symMillis = 0;
        symMicros = 0;
        arduinoLoopTrampoline = 0;
        delayTicksRemaining = 0;

        const char* tags[22] = {
            "ADC1_0", "ADC1_1", "STRAP/A2", "ADC1_3", "ADC1_4", "ADC2_0",
            "GPIO6",  "GPIO7",  "STRAP/LED", "STRAP/BOOT", "GPIO10", "GPIO11",
            "FLASH",  "FLASH",  "FLASH",     "FLASH",      "FLASH",  "FLASH",
            "USB_D-", "USB_D+", "UART0_RX",  "UART0_TX"
        };

        for (int i = 0; i < 22; ++i) {
            pins[i].num = static_cast<uint8_t>(i);
            pins[i].tag = tags[i];
            pins[i].dirOut = false;
            pins[i].pullUp = (i == 9);
            pins[i].pullDown = false;
            pins[i].level = pins[i].pullUp;
            pins[i].adcRaw = 2048;
            pins[i].hasAdc = (i <= 5);
        }

        syncGpioInReg();
        wifiEnabled = false;
        wifiMode = 0;
        bleEnabled = false;
        bleMode = 0;
        pc = FLASH_XIP_BASE;
        cycles = 0;
        runningSim = false;
    }

    void syncGpioInReg() {
        uint32_t inBits = 0;
        for (int i = 0; i < 22; ++i) {
            if (pins[i].level) inBits |= (1u << i);
        }
        uint32_t off = GPIO_IN_REG - MMIO_BASE;
        mmioMem[off]     = static_cast<uint8_t>(inBits & 0xFFu);
        mmioMem[off + 1] = static_cast<uint8_t>((inBits >> 8) & 0xFFu);
        mmioMem[off + 2] = static_cast<uint8_t>((inBits >> 16) & 0xFFu);
        mmioMem[off + 3] = static_cast<uint8_t>((inBits >> 24) & 0xFFu);
    }

    void applyGpioMask(uint32_t mask, bool setLevel, bool isDir) {
        if (mask & (1u << 8)) {
            ++gpio8Writes;
        }
        for (int i = 0; i < 22; ++i) {
            if (mask & (1u << i)) {
                if (isDir) pins[i].dirOut = setLevel;
                else pins[i].level = setLevel;
            }
        }
        syncGpioInReg();
    }

    void writeGpioWord(uint32_t mask, bool isDir) {
        if (mask & (1u << 8)) {
            ++gpio8Writes;
        }
        for (int i = 0; i < 22; ++i) {
            bool bit = ((mask >> i) & 0x1u) != 0;
            if (isDir) pins[i].dirOut = bit;
            else if (pins[i].dirOut) pins[i].level = bit;
        }
        syncGpioInReg();
    }

    uint8_t* mapAddress(uint32_t addr) {
        if (addr >= ROM_BASE && addr < ROM_BASE + romMem.size()) return &romMem[addr - ROM_BASE];
        if (addr >= DROM_BASE && addr < DROM_BASE + dromMem.size()) return &dromMem[addr - DROM_BASE];
        if (addr >= FLASH_DBUS_BASE && addr < FLASH_DBUS_BASE + flashDbusMem.size()) return &flashDbusMem[addr - FLASH_DBUS_BASE];
        if (addr >= FLASH_IBUS_BASE && addr < FLASH_IBUS_BASE + flashIbusMem.size()) return &flashIbusMem[addr - FLASH_IBUS_BASE];
        if (addr >= SRAM_BASE && addr < SRAM_BASE + sramMem.size()) return &sramMem[addr - SRAM_BASE];
        if (addr >= IRAM_BASE && addr < IRAM_BASE + iramMem.size()) return &iramMem[addr - IRAM_BASE];
        if (addr >= RTC_RAM_BASE && addr < RTC_RAM_BASE + rtcMem.size()) return &rtcMem[addr - RTC_RAM_BASE];
        if (addr >= MMIO_BASE && addr < MMIO_BASE + mmioMem.size()) return &mmioMem[addr - MMIO_BASE];
        return nullptr;
    }

    const uint8_t* mapAddressConst(uint32_t addr) const {
        if (addr >= ROM_BASE && addr < ROM_BASE + romMem.size()) return &romMem[addr - ROM_BASE];
        if (addr >= DROM_BASE && addr < DROM_BASE + dromMem.size()) return &dromMem[addr - DROM_BASE];
        if (addr >= FLASH_DBUS_BASE && addr < FLASH_DBUS_BASE + flashDbusMem.size()) return &flashDbusMem[addr - FLASH_DBUS_BASE];
        if (addr >= FLASH_IBUS_BASE && addr < FLASH_IBUS_BASE + flashIbusMem.size()) return &flashIbusMem[addr - FLASH_IBUS_BASE];
        if (addr >= SRAM_BASE && addr < SRAM_BASE + sramMem.size()) return &sramMem[addr - SRAM_BASE];
        if (addr >= IRAM_BASE && addr < IRAM_BASE + iramMem.size()) return &iramMem[addr - IRAM_BASE];
        if (addr >= RTC_RAM_BASE && addr < RTC_RAM_BASE + rtcMem.size()) return &rtcMem[addr - RTC_RAM_BASE];
        if (addr >= MMIO_BASE && addr < MMIO_BASE + mmioMem.size()) return &mmioMem[addr - MMIO_BASE];
        return nullptr;
    }

    uint8_t readByteAt(uint32_t addr) const {
        const uint8_t* p = mapAddressConst(addr);
        return p ? *p : 0x00u;
    }

    void writeByteAt(uint32_t addr, uint8_t val) {
        uint8_t* p = mapAddress(addr);
        if (p) *p = val;
    }

    uint16_t readHalf16(uint32_t addr) const {
        return static_cast<uint16_t>(readByteAt(addr)) |
               (static_cast<uint16_t>(readByteAt(addr + 1)) << 8);
    }

    uint32_t readWord32(uint32_t addr) const {
        if (addr == TIMG0_T0LO_REG || addr == SYSTIMER_LO_REG) {
            return static_cast<uint32_t>(cycles & 0xFFFFFFFFu);
        }
        if (addr == TIMG0_T0HI_REG || addr == SYSTIMER_HI_REG) {
            return static_cast<uint32_t>((cycles >> 32) & 0xFFFFFFFFu);
        }
        return static_cast<uint32_t>(readByteAt(addr)) |
               (static_cast<uint32_t>(readByteAt(addr + 1)) << 8) |
               (static_cast<uint32_t>(readByteAt(addr + 2)) << 16) |
               (static_cast<uint32_t>(readByteAt(addr + 3)) << 24);
    }

    void writeWord32(uint32_t addr, uint32_t val) {
        if (addr == MMIO_WIFI_CTRL) {
            wifiEnabled = (val & 0x1u) != 0;
            wifiMode = static_cast<uint8_t>((val >> 1) & 0x3u);
            if (wifiEnabled && wifiMode == 0) wifiMode = 1;
            if (!wifiEnabled) wifiMode = 0;
            return;
        }
        if (addr == MMIO_BLE_CTRL) {
            bleEnabled = (val & 0x1u) != 0;
            bleMode = static_cast<uint8_t>((val >> 1) & 0x3u);
            if (bleEnabled && bleMode == 0) bleMode = 1;
            if (!bleEnabled) bleMode = 0;
            return;
        }
        if (addr == GPIO_OUT_REG)          { writeGpioWord(val, false); }
        else if (addr == GPIO_OUT_W1TS)    { applyGpioMask(val, true,  false); }
        else if (addr == GPIO_OUT_W1TC)    { applyGpioMask(val, false, false); }
        else if (addr == GPIO_ENABLE_REG)  { writeGpioWord(val, true); }
        else if (addr == GPIO_ENABLE_W1TS) { applyGpioMask(val, true,  true); }
        else if (addr == GPIO_ENABLE_W1TC) { applyGpioMask(val, false, true); }

        writeByteAt(addr,     static_cast<uint8_t>(val & 0xFFu));
        writeByteAt(addr + 1, static_cast<uint8_t>((val >> 8) & 0xFFu));
        writeByteAt(addr + 2, static_cast<uint8_t>((val >> 16) & 0xFFu));
        writeByteAt(addr + 3, static_cast<uint8_t>((val >> 24) & 0xFFu));
    }

    void writeReg(uint32_t rd, uint32_t val) {
        if (rd != 0) regs[rd] = val;
    }

    bool hasExecutableCodeAt(uint32_t addr) const {
        if (arduinoLoopTrampoline != 0u && addr == arduinoLoopTrampoline) return true;
        if (mapAddressConst(addr) == nullptr) return false;
        uint16_t h = readHalf16(addr);
        if (h == 0x0000u || h == 0xFFFFu) return false;
        if ((h & 0x3u) == 0x3u) {
            uint32_t w = readWord32(addr);
            if (w == 0x00000000u || w == 0xFFFFFFFFu) return false;
        }
        return true;
    }

    bool recoverFromEmptyCode(uint32_t badAddr) {
        uint32_t retAddr = regs[1u] & ~1u;
        if (retAddr != badAddr && hasExecutableCodeAt(retAddr)) {
            ++skippedOps;
            writeReg(10u, 0u);
            pc = retAddr;
            return true;
        }
        if (arduinoLoopTrampoline != 0u && symLoop != 0u) {
            ++skippedOps;
            regs[2] = SRAM_BASE + static_cast<uint32_t>(sramMem.size()) - 64u;
            regs[1] = arduinoLoopTrampoline;
            pc = arduinoLoopTrampoline;
            return true;
        }
        return false;
    }

    void parseElfSymbols(const std::vector<uint8_t>& data, const Elf32Ehdr& ehdr) {
        if (ehdr.e_shoff == 0 || ehdr.e_shnum == 0 || ehdr.e_shentsize < sizeof(Elf32Shdr)) return;

        for (uint16_t i = 0; i < ehdr.e_shnum; ++i) {
            size_t shOff = static_cast<size_t>(ehdr.e_shoff) +
                           static_cast<size_t>(i) * static_cast<size_t>(ehdr.e_shentsize);
            if (shOff + sizeof(Elf32Shdr) > data.size()) break;

            Elf32Shdr shdr{};
            std::memcpy(&shdr, data.data() + shOff, sizeof(Elf32Shdr));
            if ((shdr.sh_type != 2u && shdr.sh_type != 11u) || shdr.sh_entsize < sizeof(Elf32Sym)) continue;

            if (shdr.sh_link >= ehdr.e_shnum) continue;
            size_t strShOff = static_cast<size_t>(ehdr.e_shoff) +
                              static_cast<size_t>(shdr.sh_link) * static_cast<size_t>(ehdr.e_shentsize);
            if (strShOff + sizeof(Elf32Shdr) > data.size()) continue;

            Elf32Shdr strShdr{};
            std::memcpy(&strShdr, data.data() + strShOff, sizeof(Elf32Shdr));
            if (strShdr.sh_offset + strShdr.sh_size > data.size()) continue;

            size_t symCount = shdr.sh_size / shdr.sh_entsize;
            for (size_t s = 0; s < symCount; ++s) {
                size_t symOff = static_cast<size_t>(shdr.sh_offset) + s * static_cast<size_t>(shdr.sh_entsize);
                if (symOff + sizeof(Elf32Sym) > data.size()) break;

                Elf32Sym sym{};
                std::memcpy(&sym, data.data() + symOff, sizeof(Elf32Sym));
                if (sym.st_name == 0 || sym.st_value == 0) continue;
                if (static_cast<size_t>(strShdr.sh_offset) + sym.st_name >= data.size()) continue;

                const char* name = reinterpret_cast<const char*>(data.data() + strShdr.sh_offset + sym.st_name);
                uint32_t addr = sym.st_value & ~1u;

                if (std::strcmp(name, "setup") == 0 || std::strcmp(name, "_Z5setupv") == 0) symSetup = addr;
                else if (std::strcmp(name, "loop") == 0 || std::strcmp(name, "_Z4loopv") == 0) symLoop = addr;
                else if (std::strcmp(name, "delay") == 0 || std::strcmp(name, "_Z5delaym") == 0 || std::strcmp(name, "_Z5delayj") == 0) symDelay = addr;
                else if (std::strcmp(name, "pinMode") == 0 || std::strcmp(name, "__pinMode") == 0 || std::strcmp(name, "_Z7pinModehh") == 0) symPinMode = addr;
                else if (std::strcmp(name, "digitalWrite") == 0 || std::strcmp(name, "__digitalWrite") == 0 || std::strcmp(name, "_Z12digitalWritehh") == 0) symDigitalWrite = addr;
                else if (std::strcmp(name, "digitalRead") == 0 || std::strcmp(name, "__digitalRead") == 0 || std::strcmp(name, "_Z11digitalReadh") == 0) symDigitalRead = addr;
                else if (std::strcmp(name, "millis") == 0 || std::strcmp(name, "_Z6millisv") == 0) symMillis = addr;
                else if (std::strcmp(name, "micros") == 0 || std::strcmp(name, "_Z6microsv") == 0) symMicros = addr;
            }
        }
    }

    bool loadBinaryFile(const std::string& path) {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file.is_open()) {
            statusMsg = "ERROR AL ABRIR ARCHIVO: " + path;
            return false;
        }

        std::streamsize sz = file.tellg();
        if (sz <= 0) {
            statusMsg = "ARCHIVO VACIO.";
            return false;
        }
        file.seekg(0, std::ios::beg);
        std::vector<uint8_t> data(static_cast<size_t>(sz));
        if (!file.read(reinterpret_cast<char*>(data.data()), sz)) {
            statusMsg = "ERROR LEYENDO BYTES.";
            return false;
        }

        reset();
        std::fill(flashDbusMem.begin(), flashDbusMem.end(), 0xFFu);
        std::fill(flashIbusMem.begin(), flashIbusMem.end(), 0xFFu);

        // 1. ELF32 RISC-V (.elf)
        if (data.size() >= sizeof(Elf32Ehdr) &&
            data[0] == 0x7Fu && data[1] == 'E' && data[2] == 'L' && data[3] == 'F') {
            Elf32Ehdr ehdr{};
            std::memcpy(&ehdr, data.data(), sizeof(Elf32Ehdr));

            if (ehdr.e_ident[4] != 1) {
                statusMsg = "SOLO SE SOPORTA ELF DE 32 BITS.";
                return false;
            }
            if (ehdr.e_machine != 243u) {
                statusMsg = "ELF NO ES RISC-V (e_machine=" + std::to_string(ehdr.e_machine) + ")";
                return false;
            }

            size_t segs = 0;
            for (uint16_t i = 0; i < ehdr.e_phnum; ++i) {
                size_t phOff = static_cast<size_t>(ehdr.e_phoff) +
                               static_cast<size_t>(i) * static_cast<size_t>(ehdr.e_phentsize);
                if (phOff + sizeof(Elf32Phdr) > data.size()) break;

                Elf32Phdr phdr{};
                std::memcpy(&phdr, data.data() + phOff, sizeof(Elf32Phdr));
                if (phdr.p_type != 1u) continue;

                size_t copySz = std::min<size_t>(phdr.p_filesz,
                                                data.size() > phdr.p_offset ? data.size() - phdr.p_offset : 0);
                uint32_t dest = (phdr.p_paddr != 0) ? phdr.p_paddr : phdr.p_vaddr;
                for (size_t b = 0; b < copySz; ++b) {
                    writeByteAt(dest + static_cast<uint32_t>(b), data[phdr.p_offset + b]);
                }
                for (size_t b = copySz; b < phdr.p_memsz; ++b) {
                    writeByteAt(dest + static_cast<uint32_t>(b), 0x00u);
                }
                if (phdr.p_vaddr != 0 && phdr.p_vaddr != dest) {
                    for (size_t b = 0; b < copySz; ++b) {
                        writeByteAt(phdr.p_vaddr + static_cast<uint32_t>(b), data[phdr.p_offset + b]);
                    }
                    for (size_t b = copySz; b < phdr.p_memsz; ++b) {
                        writeByteAt(phdr.p_vaddr + static_cast<uint32_t>(b), 0x00u);
                    }
                }
                ++segs;
            }

            parseElfSymbols(data, ehdr);

            if (symSetup != 0u && symLoop != 0u) {
                arduinoLoopTrampoline = RTC_RAM_BASE + 0x100u;
                pc = symSetup;
                regs[1] = arduinoLoopTrampoline;
            } else {
                pc = (ehdr.e_entry != 0) ? ehdr.e_entry : FLASH_XIP_BASE;
            }

            programLoaded = true;
            loadedFileName = fs::path(path).filename().string();
            char info[128];
            if (symSetup != 0u) {
                std::snprintf(info, sizeof(info), "ELF ARDUINO: setup=0x%08X loop=0x%08X", symSetup, symLoop);
            } else {
                std::snprintf(info, sizeof(info), "ELF CARGADO (%zu SEG) ENTRY=0x%08X", segs, pc);
            }
            statusMsg = info;
            return true;
        }

        // 2. Binario .BIN con cabecera de imagen ESP-IDF (magic = 0xE9)
        if (data.size() >= 24 && data[0] == 0xE9u) {
            uint8_t segCount = data[1];
            uint32_t entryAddr = static_cast<uint32_t>(data[4]) |
                                 (static_cast<uint32_t>(data[5]) << 8) |
                                 (static_cast<uint32_t>(data[6]) << 16) |
                                 (static_cast<uint32_t>(data[7]) << 24);

            size_t offset = 24;
            size_t loadedSegs = 0;
            for (uint8_t s = 0; s < segCount && offset + 8 <= data.size(); ++s) {
                uint32_t loadAddr = static_cast<uint32_t>(data[offset]) |
                                    (static_cast<uint32_t>(data[offset + 1]) << 8) |
                                    (static_cast<uint32_t>(data[offset + 2]) << 16) |
                                    (static_cast<uint32_t>(data[offset + 3]) << 24);
                uint32_t dataLen  = static_cast<uint32_t>(data[offset + 4]) |
                                    (static_cast<uint32_t>(data[offset + 5]) << 8) |
                                    (static_cast<uint32_t>(data[offset + 6]) << 16) |
                                    (static_cast<uint32_t>(data[offset + 7]) << 24);
                offset += 8;

                if (offset + dataLen > data.size()) break;
                for (uint32_t b = 0; b < dataLen; ++b) {
                    writeByteAt(loadAddr + b, data[offset + b]);
                }
                offset += dataLen;
                ++loadedSegs;
            }

            size_t maxCopy = std::min<size_t>(data.size(), 8u * 1024u * 1024u);
            for (size_t b = 0; b < maxCopy; ++b) {
                writeByteAt(FLASH_XIP_BASE + static_cast<uint32_t>(b), data[b]);
                writeByteAt(FLASH_DBUS_BASE + static_cast<uint32_t>(b), data[b]);
            }

            pc = (entryAddr != 0) ? entryAddr : FLASH_XIP_BASE;
            programLoaded = true;
            loadedFileName = fs::path(path).filename().string();

            char info[128];
            std::snprintf(info, sizeof(info), "BIN ESP-IDF (%zu SEG) ENTRY=0x%08X", loadedSegs, pc);
            statusMsg = info;
            return true;
        }

        // 3. Binario .BIN crudo sin cabecera
        size_t maxCopy = std::min<size_t>(data.size(), 8u * 1024u * 1024u);
        for (size_t b = 0; b < maxCopy; ++b) {
            writeByteAt(FLASH_XIP_BASE + static_cast<uint32_t>(b), data[b]);
        }
        pc = FLASH_XIP_BASE;
        programLoaded = true;
        loadedFileName = fs::path(path).filename().string();

        char info[128];
        std::snprintf(info, sizeof(info), "BIN CARGADO (%zu BYTES) EN 0x%08X", maxCopy, pc);
        statusMsg = info;
        return true;
    }

    void stepInstruction() {
        if (!programLoaded) {
            runningSim = false;
            return;
        }

        if (delayTicksRemaining > 0u) {
            cycles += 1;
            --delayTicksRemaining;
            return;
        }

        if (arduinoLoopTrampoline != 0u && pc == arduinoLoopTrampoline) {
            cycles += 1;
            regs[1] = arduinoLoopTrampoline;
            pc = symLoop;
            return;
        }

        if (symPinMode != 0u && pc == symPinMode) {
            uint32_t pin = regs[10];
            uint32_t mode = regs[11];
            if (pin < 22u) {
                if (pin == 8u) ++gpio8Writes;
                pins[pin].dirOut = (mode == 0x03u || mode == 0x02u || mode == 0x01u);
                if (mode == 0x05u) { pins[pin].pullUp = true; pins[pin].level = true; }
                syncGpioInReg();
            }
            cycles += 1;
            pc = regs[1] & ~1u;
            return;
        }
        if (symDigitalWrite != 0u && pc == symDigitalWrite) {
            uint32_t pin = regs[10];
            uint32_t val = regs[11];
            if (pin < 22u) {
                if (pin == 8u) ++gpio8Writes;
                pins[pin].dirOut = true;
                pins[pin].level = (val != 0u);
                syncGpioInReg();
            }
            cycles += 1;
            pc = regs[1] & ~1u;
            return;
        }
        if (symDigitalRead != 0u && pc == symDigitalRead) {
            uint32_t pin = regs[10];
            writeReg(10u, (pin < 22u && pins[pin].level) ? 1u : 0u);
            cycles += 1;
            pc = regs[1] & ~1u;
            return;
        }
        if (symDelay != 0u && pc == symDelay) {
            uint32_t ms = regs[10];
            delayTicksRemaining = std::min<uint32_t>(ms * 240u, 1200000u);
            cycles += 1;
            pc = regs[1] & ~1u;
            return;
        }
        if (symMillis != 0u && pc == symMillis) {
            writeReg(10u, static_cast<uint32_t>(cycles / 240u));
            cycles += 1;
            pc = regs[1] & ~1u;
            return;
        }
        if (symMicros != 0u && pc == symMicros) {
            writeReg(10u, static_cast<uint32_t>(cycles));
            cycles += 1;
            pc = regs[1] & ~1u;
            return;
        }

        if (mapAddressConst(pc) == nullptr) {
            if (recoverFromEmptyCode(pc)) return;
            runningSim = false;
            char b[128];
            std::snprintf(b, sizeof(b), "DETENIDO: PC FUERA DE RANGO (0x%08X)", pc);
            statusMsg = b;
            return;
        }

        if (pc >= ROM_BASE && pc < ROM_BASE + romMem.size()) {
            cycles += 1;
            writeReg(10u, 0u);
            if (recoverFromEmptyCode(pc)) return;
            runningSim = false;
            char b[128];
            std::snprintf(b, sizeof(b), "ROM RET SIN RA VALIDO EN PC=0x%08X", pc);
            statusMsg = b;
            return;
        }

        uint16_t firstHalf = readHalf16(pc);
        cycles += 1;

        // Instruccion comprimida RV32C (16 bits)
        if ((firstHalf & 0x3u) != 0x3u) {
            if (firstHalf == 0x0000u || firstHalf == 0xFFFFu) {
                if (recoverFromEmptyCode(pc)) return;
                runningSim = false;
                char b[128];
                std::snprintf(b, sizeof(b), "DETENIDO: 0x%04X EN PC=0x%08X", firstHalf, pc);
                statusMsg = b;
                return;
            }

            uint16_t op = firstHalf & 0x3u;
            uint16_t funct3 = (firstHalf >> 13) & 0x7u;
            uint32_t nextPc = pc + 2u;

            if (op == 0x0u && funct3 == 0x0u) {
                uint32_t rd = 8u + ((firstHalf >> 2) & 0x7u);
                uint32_t nzuimm = ((firstHalf >> 1) & 0x3C0u) |
                                  ((firstHalf >> 7) & 0x030u) |
                                  ((firstHalf >> 2) & 0x008u) |
                                  ((firstHalf >> 4) & 0x004u);
                writeReg(rd, regs[2u] + nzuimm);
            } else if (op == 0x0u && funct3 == 0x2u) {
                uint32_t rd = 8u + ((firstHalf >> 2) & 0x7u);
                uint32_t rs1 = 8u + ((firstHalf >> 7) & 0x7u);
                uint32_t uimm = ((firstHalf << 1) & 0x40u) |
                                ((firstHalf >> 7) & 0x38u) |
                                ((firstHalf >> 4) & 0x04u);
                writeReg(rd, readWord32(regs[rs1] + uimm));
            } else if (op == 0x0u && funct3 == 0x6u) {
                uint32_t rs2 = 8u + ((firstHalf >> 2) & 0x7u);
                uint32_t rs1 = 8u + ((firstHalf >> 7) & 0x7u);
                uint32_t uimm = ((firstHalf << 1) & 0x40u) |
                                ((firstHalf >> 7) & 0x38u) |
                                ((firstHalf >> 4) & 0x04u);
                writeWord32(regs[rs1] + uimm, regs[rs2]);
            } else if (op == 0x1u && funct3 == 0x0u) {
                uint32_t rd = (firstHalf >> 7) & 0x1Fu;
                int32_t imm = signExtend(((firstHalf >> 7) & 0x20u) | ((firstHalf >> 2) & 0x1Fu), 6);
                writeReg(rd, static_cast<uint32_t>(static_cast<int32_t>(regs[rd]) + imm));
            } else if (op == 0x1u && funct3 == 0x1u) {
                uint32_t imm11 = ((firstHalf >> 2) & 0x800u) |
                                 ((firstHalf >> 7) & 0x010u) |
                                 ((firstHalf >> 1) & 0x300u) |
                                 ((firstHalf << 2) & 0x400u) |
                                 ((firstHalf >> 1) & 0x080u) |
                                 ((firstHalf << 1) & 0x040u) |
                                 ((firstHalf >> 3) & 0x00Eu) |
                                 ((firstHalf >> 7) & 0x020u);
                writeReg(1u, nextPc);
                nextPc = pc + static_cast<uint32_t>(signExtend(imm11, 12));
            } else if (op == 0x1u && funct3 == 0x2u) {
                uint32_t rd = (firstHalf >> 7) & 0x1Fu;
                int32_t imm = signExtend(((firstHalf >> 7) & 0x20u) | ((firstHalf >> 2) & 0x1Fu), 6);
                writeReg(rd, static_cast<uint32_t>(imm));
            } else if (op == 0x1u && funct3 == 0x3u) {
                uint32_t rd = (firstHalf >> 7) & 0x1Fu;
                if (rd == 2u) {
                    int32_t imm = signExtend((((firstHalf >> 3) & 0x100u) |
                                              ((firstHalf >> 1) & 0x040u) |
                                              ((firstHalf << 1) & 0x020u) |
                                              ((firstHalf << 4) & 0x010u) |
                                              ((firstHalf << 3) & 0x200u)), 10);
                    writeReg(2u, static_cast<uint32_t>(static_cast<int32_t>(regs[2u]) + imm));
                } else {
                    int32_t imm = signExtend(((firstHalf >> 7) & 0x20u) | ((firstHalf >> 2) & 0x1Fu), 6) << 12;
                    writeReg(rd, static_cast<uint32_t>(imm));
                }
            } else if (op == 0x1u && funct3 == 0x4u) {
                uint32_t subOp = (firstHalf >> 10) & 0x3u;
                uint32_t rd = 8u + ((firstHalf >> 7) & 0x7u);
                if (subOp == 0u || subOp == 1u) {
                    uint32_t shamt = ((firstHalf >> 7) & 0x20u) | ((firstHalf >> 2) & 0x1Fu);
                    if (subOp == 0u) writeReg(rd, regs[rd] >> shamt);
                    else writeReg(rd, static_cast<uint32_t>(static_cast<int32_t>(regs[rd]) >> shamt));
                } else if (subOp == 2u) {
                    int32_t imm = signExtend(((firstHalf >> 7) & 0x20u) | ((firstHalf >> 2) & 0x1Fu), 6);
                    writeReg(rd, regs[rd] & static_cast<uint32_t>(imm));
                } else {
                    uint32_t rs2 = 8u + ((firstHalf >> 2) & 0x7u);
                    uint32_t f2 = (firstHalf >> 5) & 0x3u;
                    if (f2 == 0u) writeReg(rd, regs[rd] - regs[rs2]);
                    else if (f2 == 1u) writeReg(rd, regs[rd] ^ regs[rs2]);
                    else if (f2 == 2u) writeReg(rd, regs[rd] | regs[rs2]);
                    else writeReg(rd, regs[rd] & regs[rs2]);
                }
            } else if (op == 0x1u && funct3 == 0x5u) {
                uint32_t imm11 = ((firstHalf >> 2) & 0x800u) |
                                 ((firstHalf >> 7) & 0x010u) |
                                 ((firstHalf >> 1) & 0x300u) |
                                 ((firstHalf << 2) & 0x400u) |
                                 ((firstHalf >> 1) & 0x080u) |
                                 ((firstHalf << 1) & 0x040u) |
                                 ((firstHalf >> 3) & 0x00Eu) |
                                 ((firstHalf >> 7) & 0x020u);
                nextPc = pc + static_cast<uint32_t>(signExtend(imm11, 12));
            } else if (op == 0x1u && (funct3 == 0x6u || funct3 == 0x7u)) {
                uint32_t rs1 = 8u + ((firstHalf >> 7) & 0x7u);
                uint32_t imm8 = ((firstHalf >> 4) & 0x100u) |
                                ((firstHalf >> 7) & 0x018u) |
                                ((firstHalf << 1) & 0x0C0u) |
                                ((firstHalf >> 2) & 0x026u) |
                                ((firstHalf << 3) & 0x020u);
                int32_t off = signExtend(imm8, 9);
                bool cond = (funct3 == 0x6u) ? (regs[rs1] == 0u) : (regs[rs1] != 0u);
                if (cond) nextPc = pc + static_cast<uint32_t>(off);
            } else if (op == 0x2u && funct3 == 0x0u) {
                uint32_t rd = (firstHalf >> 7) & 0x1Fu;
                uint32_t shamt = ((firstHalf >> 7) & 0x20u) | ((firstHalf >> 2) & 0x1Fu);
                writeReg(rd, regs[rd] << shamt);
            } else if (op == 0x2u && funct3 == 0x2u) {
                uint32_t rd = (firstHalf >> 7) & 0x1Fu;
                uint32_t uimm = ((firstHalf >> 2) & 0xC0u) | ((firstHalf >> 7) & 0x3Cu);
                writeReg(rd, readWord32(regs[2] + uimm));
            } else if (op == 0x2u && funct3 == 0x6u) {
                uint32_t rs2 = (firstHalf >> 2) & 0x1Fu;
                uint32_t uimm = ((firstHalf >> 1) & 0xC0u) | ((firstHalf >> 7) & 0x3Cu);
                writeWord32(regs[2] + uimm, regs[rs2]);
            } else if (op == 0x2u && funct3 == 0x4u) {
                bool bit12 = ((firstHalf >> 12) & 0x1u) != 0;
                uint32_t rd = (firstHalf >> 7) & 0x1Fu;
                uint32_t rs2 = (firstHalf >> 2) & 0x1Fu;
                if (!bit12 && rs2 == 0u && rd != 0u) {
                    uint32_t target = regs[rd] & ~1u;
                    if (target < 0x1000u) {
                        ++skippedOps;
                        nextPc = pc + 2u;
                    } else {
                        nextPc = target;
                    }
                } else if (bit12 && rs2 == 0u && rd != 0u) {
                    uint32_t target = regs[rd] & ~1u;
                    if (target < 0x1000u) {
                        ++skippedOps;
                        writeReg(10u, 0u);
                        nextPc = pc + 2u;
                    } else {
                        writeReg(1u, nextPc);
                        nextPc = target;
                    }
                } else if (!bit12 && rs2 != 0u) {
                    writeReg(rd, regs[rs2]);
                } else if (bit12 && rs2 != 0u) {
                    writeReg(rd, regs[rd] + regs[rs2]);
                }
            } else {
                ++skippedOps;
            }

            pc = nextPc;
            return;
        }

        // Instruccion estandar RV32I / RV32M / Zicsr (32 bits)
        uint32_t inst = readWord32(pc);
        if (inst == 0x00000000u || inst == 0xFFFFFFFFu) {
            if (recoverFromEmptyCode(pc)) return;
            runningSim = false;
            char b[128];
            std::snprintf(b, sizeof(b), "DETENIDO: 0x%08X EN PC=0x%08X", inst, pc);
            statusMsg = b;
            return;
        }

        uint32_t opcode = inst & 0x7Fu;
        uint32_t rd     = (inst >> 7) & 0x1Fu;
        uint32_t funct3 = (inst >> 12) & 0x7u;
        uint32_t rs1    = (inst >> 15) & 0x1Fu;
        uint32_t rs2    = (inst >> 20) & 0x1Fu;
        uint32_t funct7 = (inst >> 25) & 0x7Fu;
        uint32_t nextPc = pc + 4u;

        switch (opcode) {
            case 0x37u: writeReg(rd, inst & 0xFFFFF000u); break;
            case 0x17u: writeReg(rd, pc + (inst & 0xFFFFF000u)); break;
            case 0x6Fu: {
                uint32_t imm20 = ((inst >> 11) & 0x100000u) |
                                 ((inst >> 20) & 0x0007FEu) |
                                 ((inst >> 9)  & 0x000800u) |
                                 (inst         & 0x0FF000u);
                writeReg(rd, nextPc);
                nextPc = pc + static_cast<uint32_t>(signExtend(imm20, 21));
                break;
            }
            case 0x67u: {
                int32_t imm12 = signExtend(inst >> 20, 12);
                uint32_t target = (regs[rs1] + static_cast<uint32_t>(imm12)) & ~1u;
                if (target < 0x1000u) {
                    ++skippedOps;
                    if (rd != 0u) writeReg(10u, 0u);
                    nextPc = pc + 4u;
                } else {
                    writeReg(rd, nextPc);
                    nextPc = target;
                }
                break;
            }
            case 0x63u: {
                uint32_t imm12 = ((inst >> 19) & 0x1000u) |
                                 ((inst >> 20) & 0x07E0u) |
                                 ((inst >> 7)  & 0x001Eu) |
                                 ((inst << 4)  & 0x0800u);
                int32_t offset = signExtend(imm12, 13);
                bool take = false;
                if (funct3 == 0x0u) take = (regs[rs1] == regs[rs2]);
                else if (funct3 == 0x1u) take = (regs[rs1] != regs[rs2]);
                else if (funct3 == 0x4u) take = (static_cast<int32_t>(regs[rs1]) < static_cast<int32_t>(regs[rs2]));
                else if (funct3 == 0x5u) take = (static_cast<int32_t>(regs[rs1]) >= static_cast<int32_t>(regs[rs2]));
                else if (funct3 == 0x6u) take = (regs[rs1] < regs[rs2]);
                else if (funct3 == 0x7u) take = (regs[rs1] >= regs[rs2]);
                if (take) nextPc = pc + static_cast<uint32_t>(offset);
                break;
            }
            case 0x03u: {
                int32_t imm12 = signExtend(inst >> 20, 12);
                uint32_t addr = regs[rs1] + static_cast<uint32_t>(imm12);
                if (funct3 == 0x0u) writeReg(rd, static_cast<uint32_t>(signExtend(readByteAt(addr), 8)));
                else if (funct3 == 0x1u) writeReg(rd, static_cast<uint32_t>(signExtend(readHalf16(addr), 16)));
                else if (funct3 == 0x2u) writeReg(rd, readWord32(addr));
                else if (funct3 == 0x4u) writeReg(rd, readByteAt(addr));
                else if (funct3 == 0x5u) writeReg(rd, readHalf16(addr));
                break;
            }
            case 0x23u: {
                uint32_t imm12 = ((inst >> 20) & 0xFE0u) | ((inst >> 7) & 0x1Fu);
                int32_t offset = signExtend(imm12, 12);
                uint32_t addr = regs[rs1] + static_cast<uint32_t>(offset);
                if (funct3 == 0x0u) writeByteAt(addr, static_cast<uint8_t>(regs[rs2] & 0xFFu));
                else if (funct3 == 0x1u) {
                    writeByteAt(addr, static_cast<uint8_t>(regs[rs2] & 0xFFu));
                    writeByteAt(addr + 1, static_cast<uint8_t>((regs[rs2] >> 8) & 0xFFu));
                } else if (funct3 == 0x2u) writeWord32(addr, regs[rs2]);
                break;
            }
            case 0x13u: {
                int32_t imm12 = signExtend(inst >> 20, 12);
                if (funct3 == 0x0u) writeReg(rd, static_cast<uint32_t>(static_cast<int32_t>(regs[rs1]) + imm12));
                else if (funct3 == 0x2u) writeReg(rd, (static_cast<int32_t>(regs[rs1]) < imm12) ? 1u : 0u);
                else if (funct3 == 0x3u) writeReg(rd, (regs[rs1] < static_cast<uint32_t>(imm12)) ? 1u : 0u);
                else if (funct3 == 0x4u) writeReg(rd, regs[rs1] ^ static_cast<uint32_t>(imm12));
                else if (funct3 == 0x6u) writeReg(rd, regs[rs1] | static_cast<uint32_t>(imm12));
                else if (funct3 == 0x7u) writeReg(rd, regs[rs1] & static_cast<uint32_t>(imm12));
                else if (funct3 == 0x1u) writeReg(rd, regs[rs1] << (rs2 & 0x1Fu));
                else if (funct3 == 0x5u) {
                    if (funct7 & 0x20u) writeReg(rd, static_cast<uint32_t>(static_cast<int32_t>(regs[rs1]) >> (rs2 & 0x1Fu)));
                    else writeReg(rd, regs[rs1] >> (rs2 & 0x1Fu));
                }
                break;
            }
            case 0x33u: {
                if (funct7 == 0x01u) {
                    if (funct3 == 0x0u) writeReg(rd, regs[rs1] * regs[rs2]);
                    else if (funct3 == 0x4u) writeReg(rd, (regs[rs2] != 0u) ? static_cast<uint32_t>(static_cast<int32_t>(regs[rs1]) / static_cast<int32_t>(regs[rs2])) : 0xFFFFFFFFu);
                    else if (funct3 == 0x5u) writeReg(rd, (regs[rs2] != 0u) ? (regs[rs1] / regs[rs2]) : 0xFFFFFFFFu);
                    else if (funct3 == 0x6u) writeReg(rd, (regs[rs2] != 0u) ? static_cast<uint32_t>(static_cast<int32_t>(regs[rs1]) % static_cast<int32_t>(regs[rs2])) : regs[rs1]);
                    else if (funct3 == 0x7u) writeReg(rd, (regs[rs2] != 0u) ? (regs[rs1] % regs[rs2]) : regs[rs1]);
                } else if (funct3 == 0x0u) {
                    writeReg(rd, (funct7 & 0x20u) ? (regs[rs1] - regs[rs2]) : (regs[rs1] + regs[rs2]));
                } else if (funct3 == 0x1u) writeReg(rd, regs[rs1] << (regs[rs2] & 0x1Fu));
                else if (funct3 == 0x2u) writeReg(rd, (static_cast<int32_t>(regs[rs1]) < static_cast<int32_t>(regs[rs2])) ? 1u : 0u);
                else if (funct3 == 0x3u) writeReg(rd, (regs[rs1] < regs[rs2]) ? 1u : 0u);
                else if (funct3 == 0x4u) writeReg(rd, regs[rs1] ^ regs[rs2]);
                else if (funct3 == 0x5u) {
                    if (funct7 & 0x20u) writeReg(rd, static_cast<uint32_t>(static_cast<int32_t>(regs[rs1]) >> (rs2 & 0x1Fu)));
                    else writeReg(rd, regs[rs1] >> (rs2 & 0x1Fu));
                } else if (funct3 == 0x6u) writeReg(rd, regs[rs1] | regs[rs2]);
                else if (funct3 == 0x7u) writeReg(rd, regs[rs1] & regs[rs2]);
                break;
            }
            case 0x73u: {
                if (funct3 != 0u && rd != 0u) {
                    uint32_t csr = (inst >> 20) & 0xFFFu;
                    uint32_t csrVal = (csr == 0xC00u || csr == 0xB00u) ? static_cast<uint32_t>(cycles) : 0u;
                    writeReg(rd, csrVal);
                }
                break;
            }
            default:
                ++skippedOps;
                break;
        }

        pc = nextPc;
    }

    void toggleWifi() {
        uint32_t next = !wifiEnabled ? ((1u << 1) | 0x1u) : (wifiMode == 1 ? ((2u << 1) | 0x1u) : 0x0u);
        writeWord32(MMIO_WIFI_CTRL, next);
    }

    void toggleBle() {
        uint32_t next = !bleEnabled ? ((1u << 1) | 0x1u) : (bleMode == 1 ? ((2u << 1) | 0x1u) : 0x0u);
        writeWord32(MMIO_BLE_CTRL, next);
    }

    void togglePinLevel(int idx) {
        if (idx < 0 || idx >= 22) return;
        pins[idx].level = !pins[idx].level;
        if (pins[idx].hasAdc) pins[idx].adcRaw = pins[idx].level ? 4095 : 0;
        syncGpioInReg();
    }

    void togglePinDir(int idx) {
        if (idx < 0 || idx >= 22) return;
        pins[idx].dirOut = !pins[idx].dirOut;
    }

    const char* getWifiModeText() const {
        switch (wifiMode) {
            case 1: return "STA (Conectado/Scan)";
            case 2: return "AP (SoftAP Activo)";
            case 3: return "AP+STA Activo";
            default: return "INACTIVO (OFF)";
        }
    }

    const char* getBleModeText() const {
        switch (bleMode) {
            case 1: return "BLE 5 ADV (Anunciando)";
            case 2: return "BLE 5 CONN (Conectado)";
            default: return "INACTIVO (OFF)";
        }
    }
};

struct BinElfDialogCtx {
    ESP32C3Sim* sim;
};

static void SDLCALL onBinElfSelected(void* userdata, const char* const* filelist, int filter) {
    (void)filter;
    BinElfDialogCtx* ctx = static_cast<BinElfDialogCtx*>(userdata);
    if (!ctx || !ctx->sim) return;
    if (filelist && filelist[0] && filelist[0][0] != '\0') {
        if (ctx->sim->loadBinaryFile(filelist[0])) {
            ctx->sim->runningSim = true;
        }
    } else {
        ctx->sim->statusMsg = "SELECCION CANCELADA.";
    }
}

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

void drawText(SDL_Renderer* ren, const std::string& t, float x, float y, float s, Uint8 r, Uint8 g, Uint8 b) {
    SDL_SetRenderDrawColor(ren, r, g, b, 255);
    float cx = x;
    for (char ch : t) {
        if (ch >= 32 && ch <= 126) {
            const uint8_t* gph = FONT8X8[ch - 32];
            for (int row = 0; row < 8; ++row) {
                for (int col = 0; col < 8; ++col) {
                    if ((gph[row] >> (7 - col)) & 1) {
                        SDL_FRect px = {cx + col * s, y + row * s, s, s};
                        SDL_RenderFillRect(ren, &px);
                    }
                }
            }
        }
        cx += 8.0f * s;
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

int main() {
    if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
    SDL_Window* win = SDL_CreateWindow("ESP32-C3 Emulator (.BIN / .ELF + GPIO0..21 + Wi-Fi + BLE)", 1180, 640, 0);
    if (!win) { SDL_Quit(); return 1; }
    SDL_Renderer* ren = SDL_CreateRenderer(win, nullptr);
    if (!ren) { SDL_DestroyWindow(win); SDL_Quit(); return 1; }

    ESP32C3Sim esp;
    BinElfDialogCtx dialogCtx{&esp};

    const SDL_FRect btnLoad  = {36.0f,  58.0f, 166.0f, 28.0f};
    const SDL_FRect btnRun   = {210.0f, 58.0f, 82.0f,  28.0f};
    const SDL_FRect btnReset = {300.0f, 58.0f, 78.0f,  28.0f};
    const SDL_FRect btnWifi  = {386.0f, 58.0f, 154.0f, 28.0f};
    const SDL_FRect btnBle   = {548.0f, 58.0f, 146.0f, 28.0f};

    bool quit = false;
    SDL_Event e;
    while (!quit) {
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) quit = true;
            else if (e.type == SDL_EVENT_KEY_DOWN) {
                if (e.key.key == SDLK_SPACE && esp.programLoaded) esp.runningSim = !esp.runningSim;
                else if (e.key.key == SDLK_S && esp.programLoaded && !esp.runningSim) esp.stepInstruction();
                else if (e.key.key == SDLK_R) esp.reset();
                else if (e.key.key == SDLK_1) esp.toggleWifi();
                else if (e.key.key == SDLK_2) esp.toggleBle();
                else if (e.key.key == SDLK_LEFTBRACKET) esp.pc = (esp.pc >= 4u) ? (esp.pc - 4u) : 0u;
                else if (e.key.key == SDLK_RIGHTBRACKET) esp.pc += 4u;
            } else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT) {
                float mx = e.button.x, my = e.button.y;
                if (mx >= btnLoad.x && mx <= btnLoad.x + btnLoad.w && my >= btnLoad.y && my <= btnLoad.y + btnLoad.h) {
                    SDL_DialogFileFilter filters[2] = {
                        {"Firmware ESP32-C3", "bin;elf"},
                        {"Todos los archivos", "*"}
                    };
                    SDL_ShowOpenFileDialog(onBinElfSelected, &dialogCtx, win, filters, 2, nullptr, false);
                } else if (mx >= btnRun.x && mx <= btnRun.x + btnRun.w && my >= btnRun.y && my <= btnRun.y + btnRun.h) {
                    if (esp.programLoaded) esp.runningSim = !esp.runningSim;
                } else if (mx >= btnReset.x && mx <= btnReset.x + btnReset.w && my >= btnReset.y && my <= btnReset.y + btnReset.h) {
                    esp.reset();
                } else if (mx >= btnWifi.x && mx <= btnWifi.x + btnWifi.w && my >= btnWifi.y && my <= btnWifi.y + btnWifi.h) {
                    esp.toggleWifi();
                } else if (mx >= btnBle.x && mx <= btnBle.x + btnBle.w && my >= btnBle.y && my <= btnBle.y + btnBle.h) {
                    esp.toggleBle();
                }

                for (int i = 0; i < 22; ++i) {
                    int col = i / 11;
                    int row = i % 11;
                    float rx = 36.0f + col * 365.0f;
                    float ry = 122.0f + row * 42.0f;
                    if (mx >= rx + 220.0f && mx <= rx + 265.0f && my >= ry + 6.0f && my <= ry + 26.0f) {
                        esp.togglePinLevel(i);
                    } else if (mx >= rx + 272.0f && mx <= rx + 322.0f && my >= ry + 6.0f && my <= ry + 26.0f) {
                        esp.togglePinDir(i);
                    }
                }
            }
        }

        if (esp.runningSim && esp.programLoaded) {
            for (int i = 0; i < 4000 && esp.runningSim; ++i) {
                esp.stepInstruction();
            }
        }

        SDL_SetRenderDrawColor(ren, 16, 20, 26, 255);
        SDL_RenderClear(ren);

        drawBox(ren, 20, 20, 760, 600, 24, 29, 37);
        drawOutline(ren, 20, 20, 760, 600, 65, 80, 100);
        drawText(ren, "ESP32-C3 (RV32IMC) - 22 GPIOs + ARDUINO .BIN / .ELF", 36, 32, 1.3f, 120, 210, 255);

        drawBox(ren, btnLoad.x, btnLoad.y, btnLoad.w, btnLoad.h, 35, 125, 190);
        drawOutline(ren, btnLoad.x, btnLoad.y, btnLoad.w, btnLoad.h, 195, 225, 255);
        drawText(ren, "CARGAR .BIN/.ELF", btnLoad.x + 10, btnLoad.y + 9, 1.15f, 255, 255, 255);

        drawBox(ren, btnRun.x, btnRun.y, btnRun.w, btnRun.h, 45, 145, 90);
        drawOutline(ren, btnRun.x, btnRun.y, btnRun.w, btnRun.h, 220, 240, 225);
        drawText(ren, esp.runningSim ? "PAUSE" : "RUN", btnRun.x + 16, btnRun.y + 9, 1.15f, 255, 255, 255);

        drawBox(ren, btnReset.x, btnReset.y, btnReset.w, btnReset.h, 180, 60, 60);
        drawOutline(ren, btnReset.x, btnReset.y, btnReset.w, btnReset.h, 240, 220, 220);
        drawText(ren, "RESET", btnReset.x + 14, btnReset.y + 9, 1.15f, 255, 255, 255);

        drawBox(ren, btnWifi.x, btnWifi.y, btnWifi.w, btnWifi.h, esp.wifiEnabled ? 35 : 65, esp.wifiEnabled ? 130 : 75, esp.wifiEnabled ? 195 : 90);
        drawOutline(ren, btnWifi.x, btnWifi.y, btnWifi.w, btnWifi.h, 200, 225, 255);
        drawText(ren, esp.wifiEnabled ? "WI-FI: ON [1]" : "WI-FI: OFF [1]", btnWifi.x + 12, btnWifi.y + 9, 1.15f, 255, 255, 255);

        drawBox(ren, btnBle.x, btnBle.y, btnBle.w, btnBle.h, esp.bleEnabled ? 95 : 65, esp.bleEnabled ? 65 : 75, esp.bleEnabled ? 185 : 90);
        drawOutline(ren, btnBle.x, btnBle.y, btnBle.w, btnBle.h, 225, 215, 255);
        drawText(ren, esp.bleEnabled ? "BLE: ON [2]" : "BLE: OFF [2]", btnBle.x + 14, btnBle.y + 9, 1.15f, 255, 255, 255);

        char lineBuf[160];
        for (int i = 0; i < 22; ++i) {
            int col = i / 11;
            int row = i % 11;
            float rx = 36.0f + col * 365.0f;
            float ry = 122.0f + row * 42.0f;

            drawBox(ren, rx, ry, 345.0f, 34.0f, 32, 38, 48);
            drawOutline(ren, rx, ry, 345.0f, 34.0f, esp.pins[i].level ? 95 : 70, esp.pins[i].level ? 210 : 85, esp.pins[i].level ? 130 : 105);

            std::snprintf(lineBuf, sizeof(lineBuf), "IO%02d %-10s %s",
                          esp.pins[i].num, esp.pins[i].tag, esp.pins[i].dirOut ? "OUT" : "IN ");
            drawText(ren, lineBuf, rx + 8.0f, ry + 11.0f, 1.15f, 230, 238, 248);

            drawBox(ren, rx + 220.0f, ry + 6.0f, 45.0f, 22.0f,
                    esp.pins[i].level ? 45 : 55, esp.pins[i].level ? 165 : 60, esp.pins[i].level ? 85 : 70);
            drawOutline(ren, rx + 220.0f, ry + 6.0f, 45.0f, 22.0f, 220, 230, 240);
            drawText(ren, esp.pins[i].level ? "HIGH" : "LOW ", rx + 226.0f, ry + 12.0f, 1.05f, 255, 255, 255);

            drawBox(ren, rx + 272.0f, ry + 6.0f, 50.0f, 22.0f, 65, 85, 120);
            drawOutline(ren, rx + 272.0f, ry + 6.0f, 50.0f, 22.0f, 200, 215, 235);
            drawText(ren, esp.pins[i].dirOut ? "DIR:O" : "DIR:I", rx + 277.0f, ry + 12.0f, 1.05f, 255, 255, 255);
        }

        drawBox(ren, 796, 20, 364, 600, 24, 29, 37);
        drawOutline(ren, 796, 20, 364, 600, 65, 80, 100);
        drawText(ren, "RADIOS Y EJECUCION", 812, 34, 1.35f, 255, 215, 110);

        drawBox(ren, 812, 68, 332, 105, 28, 35, 46);
        drawOutline(ren, 812, 68, 332, 105, esp.wifiEnabled ? 70 : 90, esp.wifiEnabled ? 195 : 95, esp.wifiEnabled ? 255 : 110);
        drawText(ren, esp.wifiEnabled ? "WI-FI 2.4GHz: ACTIVO" : "WI-FI 2.4GHz: INACTIVO", 824, 80, 1.25f,
                 esp.wifiEnabled ? 110 : 220, esp.wifiEnabled ? 235 : 120, esp.wifiEnabled ? 255 : 120);
        drawText(ren, esp.getWifiModeText(), 824, 106, 1.1f, 215, 225, 240);
        drawText(ren, "MMIO: 0x60008000", 824, 132, 1.05f, 155, 170, 190);

        drawBox(ren, 812, 184, 332, 105, 28, 35, 46);
        drawOutline(ren, 812, 184, 332, 105, esp.bleEnabled ? 165 : 90, esp.bleEnabled ? 115 : 95, esp.bleEnabled ? 255 : 110);
        drawText(ren, esp.bleEnabled ? "BLUETOOTH LE: ACTIVO" : "BLUETOOTH LE: INACTIVO", 824, 196, 1.25f,
                 esp.bleEnabled ? 195 : 220, esp.bleEnabled ? 145 : 120, esp.bleEnabled ? 255 : 120);
        drawText(ren, esp.getBleModeText(), 824, 222, 1.1f, 215, 225, 240);
        drawText(ren, "MMIO: 0x60008004", 824, 248, 1.05f, 155, 170, 190);

        drawText(ren, "ARCHIVO: " + esp.loadedFileName, 812, 304, 1.1f, 150, 230, 175);
        drawText(ren, esp.statusMsg, 812, 326, 0.95f, 255, 215, 110);

        std::snprintf(lineBuf, sizeof(lineBuf), "PC: 0x%08X  OP32: 0x%08X", esp.pc, esp.readWord32(esp.pc));
        drawText(ren, lineBuf, 812, 362, 1.15f, 245, 220, 130);
        std::snprintf(lineBuf, sizeof(lineBuf), "CICLOS: %llu  IO8_WR: %llu",
                      static_cast<unsigned long long>(esp.cycles),
                      static_cast<unsigned long long>(esp.gpio8Writes));
        drawText(ren, lineBuf, 812, 388, 1.1f, 170, 230, 185);
        std::snprintf(lineBuf, sizeof(lineBuf), "SP(x2): 0x%08X  OMIT: %llu",
                      esp.regs[2], static_cast<unsigned long long>(esp.skippedOps));
        drawText(ren, lineBuf, 812, 414, 1.05f, 180, 215, 245);

        drawText(ren, esp.runningSim ? "ESTADO: EJECUTANDO" : "ESTADO: DETENIDO", 812, 448, 1.3f,
                 esp.runningSim ? 110 : 255, esp.runningSim ? 235 : 180, esp.runningSim ? 145 : 110);
        drawText(ren, "[SPC] Run/Pause  [S] Step", 812, 484, 1.05f, 165, 180, 200);
        drawText(ren, "[ / ] Mover PC   [R] Reset", 812, 506, 1.05f, 165, 180, 200);
        drawText(ren, "[1] Wi-Fi  [2] BLE", 812, 528, 1.05f, 165, 180, 200);

        SDL_RenderPresent(ren);
    }

    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}