#pragma once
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

// UART0: escrituras al FIFO TX se muestran como consola del firmware
constexpr uint32_t UART0_TX_FIFO_REG = 0x60000004u;

// Registro propio para registrar la ISR del timer (periférico emulado)
constexpr uint32_t MMIO_TIMER_ISR_REG = 0x6001F0F8u;

// SPI1 (bootloader): el bit USR (18) del registro CMD se limpia solo al terminar
constexpr uint32_t SPI_CMD_REG      = 0x60002000u;
constexpr uint32_t SPI_CMD_BUSY     = 0x00040000u;

// Timers del ESP32-C3 para millis() / micros() / delay()
constexpr uint32_t TIMG0_T0CONFIG_REG = 0x6001F000u;
constexpr uint32_t TIMG0_T0LO_REG   = 0x6001F004u;
constexpr uint32_t TIMG0_T0HI_REG   = 0x6001F008u;
constexpr uint32_t TIMG0_T0ALARMLO_REG = 0x6001F010u;
constexpr uint32_t TIMG0_T0ALARMHI_REG = 0x6001F014u;
constexpr uint32_t TIMG0_INT_RAW_REG = 0x6001F080u;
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
    uint32_t cyclesPerMs;
    float simSpeed;
    bool breakpointEnabled;
    bool breakpointArmed;
    uint32_t breakpointAddr;
    char skipLog[4][96];
    int skipLogCount;
    char mmioLog[4][80];
    int mmioLogCount;
    bool wifiEnabled;
    uint8_t wifiMode;
    bool bleEnabled;
    uint8_t bleMode;
    bool wifiFirmwareManaged;
    bool bleFirmwareManaged;
    bool programLoaded;
    bool runningSim;
    std::string loadedFileName;
    std::string loadedFilePath; // ruta completa para poder recargar en RESET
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
    uint32_t symDelayUs;
    uint32_t symWifiStart;
    uint32_t symWifiStop;
    uint32_t symBleStart;
    uint32_t symBleStop;
    uint32_t arduinoLoopTrampoline;
    uint32_t delayTicksRemaining;
    uint64_t spiCmdDoneAt;
    uint32_t appTextStart;
    uint64_t timerAlarmTicks;
    bool timerEnabled;
    bool timerIrqEnabled;
    bool timerPending;
    uint32_t timerIsrAddr;
    uint32_t timerReturnPc;
    uint32_t timerIrqCount;
    std::string uartOutput;

    ESP32C3Sim() {
        romMem.assign(384u * 1024u, 0x00u);
        dromMem.assign(128u * 1024u, 0x00u);
        flashDbusMem.assign(8u * 1024u * 1024u, 0xFFu);
        flashIbusMem.assign(16u * 1024u * 1024u, 0xFFu);
        sramMem.assign(384u * 1024u, 0x00u);
        iramMem.assign(400u * 1024u, 0x00u);
        rtcMem.assign(8u * 1024u, 0x00u);
        mmioMem.assign(1024u * 1024u, 0x00u);
        clearState();
        loadedFileName = "NINGUNO (.BIN / .ELF)";
        statusMsg = "CARGA UN .BIN O .ELF DE ARDUINO ESP32-C3.";
    }

    void fillRomWithRetStubs() {
        for (size_t i = 0; i + 1 < romMem.size(); i += 2) {
            romMem[i]     = 0x82u;
            romMem[i + 1] = 0x80u;
        }
    }

    // Limpia estado sin recargar firmware (lo usa loadBinaryFile internamente).
    void clearState() {
        programLoaded = false;
        runningSim = false;
        loadedFileName.clear();
        loadedFilePath.clear();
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
        cyclesPerMs = 240u;
        simSpeed = 1.0f;
        breakpointEnabled = false;
        breakpointArmed = false;
        breakpointAddr = 0u;
        std::memset(skipLog, 0, sizeof(skipLog));
        skipLogCount = 0;
        std::memset(mmioLog, 0, sizeof(mmioLog));
        mmioLogCount = 0;

        symSetup = 0;
        symLoop = 0;
        symDelay = 0;
        symPinMode = 0;
        symDigitalWrite = 0;
        symDigitalRead = 0;
        symMillis = 0;
        symMicros = 0;
        symDelayUs = 0;
        symWifiStart = 0;
        symWifiStop = 0;
        symBleStart = 0;
        symBleStop = 0;
        arduinoLoopTrampoline = 0;
        delayTicksRemaining = 0;
        spiCmdDoneAt = 0;
        appTextStart = 0;
        timerAlarmTicks = 0;
        timerEnabled = false;
        timerIrqEnabled = false;
        timerPending = false;
        timerIsrAddr = 0;
        timerReturnPc = 0;
        timerIrqCount = 0;
        uartOutput.clear();

        for (int i = 0; i < 22; ++i) {
            pins[i].num = static_cast<uint8_t>(i);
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
        wifiFirmwareManaged = false;
        bleFirmwareManaged = false;
        pc = FLASH_XIP_BASE;
        cycles = 0;
    }

    // RESET real: recarga el archivo que estaba cargado y vuelve a ejecutarlo.
    // Antes solo borraba la memoria, por eso la simulacion se detenia.
    void reset() {
        std::string path = loadedFilePath;
        clearState();
        if (!path.empty() && loadBinaryFile(path)) {
            runningSim = true;
        } else {
            statusMsg = "RESET: NO HAY ARCHIVO CARGADO.";
        }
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
        if (addr == SPI_CMD_REG && cycles >= spiCmdDoneAt) {
            uint32_t cmd = static_cast<uint32_t>(readByteAt(addr)) |
                           (static_cast<uint32_t>(readByteAt(addr + 1)) << 8) |
                           (static_cast<uint32_t>(readByteAt(addr + 2)) << 16) |
                           (static_cast<uint32_t>(readByteAt(addr + 3)) << 24);
            return cmd & ~SPI_CMD_BUSY;
        }
        if (addr == TIMG0_INT_RAW_REG) {
            uint32_t raw = static_cast<uint32_t>(readByteAt(addr)) |
                           (static_cast<uint32_t>(readByteAt(addr + 1)) << 8) |
                           (static_cast<uint32_t>(readByteAt(addr + 2)) << 16) |
                           (static_cast<uint32_t>(readByteAt(addr + 3)) << 24);
            if (timerIsrAddr == 0u) {
                // El bootloader espera a que el watchdog/timer confirme la configuracion.
                return raw | 1u;
            }
            return raw | (timerPending ? 1u : 0u);
        }
        if (addr == TIMG0_T0ALARMLO_REG) return static_cast<uint32_t>(timerAlarmTicks & 0xFFFFFFFFu);
        if (addr == TIMG0_T0ALARMHI_REG) return static_cast<uint32_t>(timerAlarmTicks >> 32);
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
        if (addr == UART0_TX_FIFO_REG) {
            uint8_t ch = static_cast<uint8_t>(val & 0xFFu);
            if (ch != 0u) {
                uartOutput += static_cast<char>(ch);
                if (uartOutput.size() > 8192u) {
                    uartOutput.erase(0, uartOutput.size() - 8192u);
                }
            }
        }
        if (addr == MMIO_TIMER_ISR_REG) {
            timerIsrAddr = val & ~1u;
        }
        if (addr == TIMG0_T0CONFIG_REG) {
            timerEnabled = (val & 0x1u) != 0u;
            timerIrqEnabled = (val & 0x8u) != 0u;
            if (!timerEnabled || !timerIrqEnabled) timerPending = false;
        }
        if (addr == TIMG0_T0ALARMLO_REG) {
            timerAlarmTicks = (timerAlarmTicks & 0xFFFFFFFF00000000ull) | val;
        }
        if (addr == TIMG0_T0ALARMHI_REG) {
            timerAlarmTicks = (timerAlarmTicks & 0xFFFFFFFFull) | (static_cast<uint64_t>(val) << 32);
        }
        if (addr == TIMG0_INT_RAW_REG && (val & 0x1u) != 0u) {
            timerPending = false;
        }
        if (addr == SPI_CMD_REG && (val & SPI_CMD_BUSY) != 0u) {
            spiCmdDoneAt = cycles + 16u;
        }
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

        if (addr >= MMIO_BASE && addr < MMIO_BASE + mmioMem.size() &&
            addr != GPIO_OUT_REG && addr != GPIO_OUT_W1TS && addr != GPIO_OUT_W1TC &&
            addr != GPIO_ENABLE_REG && addr != GPIO_ENABLE_W1TS && addr != GPIO_ENABLE_W1TC &&
            addr != TIMG0_T0LO_REG && addr != TIMG0_T0HI_REG &&
            addr != SYSTIMER_LO_REG && addr != SYSTIMER_HI_REG) {
            if (mmioLogCount == 4) {
                for (int i = 0; i < 3; ++i) {
                    std::memcpy(mmioLog[i], mmioLog[i + 1], sizeof(mmioLog[0]));
                }
                --mmioLogCount;
            }
            std::snprintf(mmioLog[mmioLogCount++], sizeof(mmioLog[0]),
                          "0x%08X=0x%08X", addr, val);
        }

        writeByteAt(addr,     static_cast<uint8_t>(val & 0xFFu));
        writeByteAt(addr + 1, static_cast<uint8_t>((val >> 8) & 0xFFu));
        writeByteAt(addr + 2, static_cast<uint8_t>((val >> 16) & 0xFFu));
        writeByteAt(addr + 3, static_cast<uint8_t>((val >> 24) & 0xFFu));
    }

    void writeReg(uint32_t rd, uint32_t val) {
        if (rd != 0) regs[rd] = val;
    }

    // El firmware enciende/apaga las radios escribiendo sus registros emulados.
    void setWifiFromFirmware(bool on) {
        wifiFirmwareManaged = true;
        if (on && !wifiEnabled) writeWord32(MMIO_WIFI_CTRL, 0x03u);
        else if (!on && wifiEnabled) writeWord32(MMIO_WIFI_CTRL, 0x00u);
    }

    void setBleFromFirmware(bool on) {
        bleFirmwareManaged = true;
        if (on && !bleEnabled) writeWord32(MMIO_BLE_CTRL, 0x03u);
        else if (!on && bleEnabled) writeWord32(MMIO_BLE_CTRL, 0x00u);
    }

    static bool vectorContains(const std::vector<uint8_t>& v, const char* text) {
        size_t n = std::strlen(text);
        if (n == 0u || v.size() < n) return false;
        return std::search(v.begin(), v.end(), text, text + n) != v.end();
    }

    // Sin simbolos, busca cadenas propias de las librerias WiFi/BLE en la imagen.
    // Solo enciende el panel si el firmware contiene ese codigo; si no, queda OFF.
    void detectRadioUsageFromImage() {
        const std::vector<uint8_t>* regions[] = {
            &flashDbusMem, &flashIbusMem, &dromMem, &iramMem, &sramMem
        };
        const char* wifiTags[] = {"esp_wifi_", "WiFiClass", "wifi_init", "wifi_mode_t"};
        const char* bleTags[]  = {"esp_ble_", "BLEDevice", "BLEAdvertising", "nimble_port"};

        bool wifi = false;
        bool ble = false;
        for (const std::vector<uint8_t>* region : regions) {
            for (const char* tag : wifiTags) if (vectorContains(*region, tag)) wifi = true;
            for (const char* tag : bleTags)  if (vectorContains(*region, tag)) ble = true;
        }
        if (wifi) setWifiFromFirmware(true);
        if (ble) setBleFromFirmware(true);
    }

    void applyRadioFallback() {
        if (symWifiStart == 0u && symWifiStop == 0u &&
            symBleStart == 0u && symBleStop == 0u) {
            detectRadioUsageFromImage();
        }
    }

    // Registra la causa real de cada instruccion omitida (los primeros 4 eventos)
    void logSkip(uint32_t badPc, uint32_t instr, const char* reason) {
        ++skippedOps;
        if (skipLogCount < 4) {
            std::snprintf(skipLog[skipLogCount], sizeof(skipLog[0]),
                          "0x%08X %08X %s", badPc, instr, reason);
            ++skipLogCount;
        }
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
            logSkip(badAddr, readHalf16(badAddr), "codigo vacio / retorno");
            writeReg(10u, 0u);
            pc = retAddr;
            return true;
        }
        if (arduinoLoopTrampoline != 0u && symLoop != 0u) {
            logSkip(badAddr, readHalf16(badAddr), "recuperar trampolin");
            regs[2] = SRAM_BASE + static_cast<uint32_t>(sramMem.size()) - 64u;
            regs[1] = arduinoLoopTrampoline;
            pc = arduinoLoopTrampoline;
            return true;
        }
        return false;
    }

    void clearArduinoSymbols() {
        symSetup = 0;
        symLoop = 0;
        symDelay = 0;
        symDelayUs = 0;
        symPinMode = 0;
        symDigitalWrite = 0;
        symDigitalRead = 0;
        symMillis = 0;
        symMicros = 0;
        symWifiStart = 0;
        symWifiStop = 0;
        symBleStart = 0;
        symBleStop = 0;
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
                else if (std::strcmp(name, "delay") == 0 || std::strcmp(name, "_Z5delaym") == 0 ||
                         std::strcmp(name, "_Z5delayj") == 0 || std::strcmp(name, "__delay") == 0) symDelay = addr;
                else if (std::strcmp(name, "delayMicroseconds") == 0 ||
                         std::strcmp(name, "_Z17delayMicrosecondsm") == 0 ||
                         std::strcmp(name, "_Z17delayMicrosecondsj") == 0 ||
                         std::strcmp(name, "__delayMicroseconds") == 0) symDelayUs = addr;
                else if (std::strcmp(name, "pinMode") == 0 || std::strcmp(name, "__pinMode") == 0 ||
                         std::strcmp(name, "_Z7pinModehh") == 0 || std::strcmp(name, "_Z7pinModebh") == 0) symPinMode = addr;
                else if (std::strcmp(name, "digitalWrite") == 0 || std::strcmp(name, "__digitalWrite") == 0 ||
                         std::strcmp(name, "_Z12digitalWritehh") == 0 || std::strcmp(name, "_Z12digitalWritebh") == 0) symDigitalWrite = addr;
                else if (std::strcmp(name, "digitalRead") == 0 || std::strcmp(name, "__digitalRead") == 0 ||
                         std::strcmp(name, "_Z11digitalReadh") == 0 || std::strcmp(name, "_Z11digitalReadb") == 0) symDigitalRead = addr;
                else if (std::strcmp(name, "millis") == 0 || std::strcmp(name, "_Z6millisv") == 0) symMillis = addr;
                else if (std::strcmp(name, "micros") == 0 || std::strcmp(name, "_Z6microsv") == 0) symMicros = addr;

                // Radios: cualquier funcion WiFi/BLE del firmware enciende el
                // panel automaticamente. Las variantes "stop/off" lo apagan.
                else if (std::strstr(name, "esp_wifi_start") != nullptr ||
                         std::strstr(name, "esp_wifi_init") != nullptr ||
                         std::strstr(name, "esp_wifi_set_mode") != nullptr ||
                         std::strstr(name, "9WiFiClass5begin") != nullptr ||
                         std::strstr(name, "9WiFiClass4mode") != nullptr ||
                         std::strstr(name, "wifi_init") != nullptr) symWifiStart = addr;
                else if (std::strstr(name, "esp_wifi_stop") != nullptr ||
                         std::strstr(name, "esp_wifi_deinit") != nullptr ||
                         std::strstr(name, "9WiFiClass10disconnect") != nullptr) symWifiStop = addr;
                else if (std::strstr(name, "esp_ble_gap_start_advertising") != nullptr ||
                         std::strstr(name, "esp_ble_gatts_start") != nullptr ||
                         std::strstr(name, "9BLEDevice4init") != nullptr ||
                         (std::strstr(name, "BLEAdvertising") != nullptr &&
                          std::strstr(name, "start") != nullptr) ||
                         std::strstr(name, "nimble_port_init") != nullptr ||
                         std::strstr(name, "ble_gap_start") != nullptr) symBleStart = addr;
                else if (std::strstr(name, "esp_ble_gap_stop_advertising") != nullptr ||
                         (std::strstr(name, "BLEAdvertising") != nullptr &&
                          std::strstr(name, "stop") != nullptr) ||
                         std::strstr(name, "ble_gap_stop") != nullptr) symBleStop = addr;
            }
        }
    }

    bool loadSymbolsFromElfData(const std::vector<uint8_t>& edata) {
        if (edata.size() < sizeof(Elf32Ehdr) || edata[0] != 0x7Fu || edata[1] != 'E' ||
            edata[2] != 'L' || edata[3] != 'F') return false;
        Elf32Ehdr ehdr{};
        std::memcpy(&ehdr, edata.data(), sizeof(Elf32Ehdr));
        if (ehdr.e_ident[4] != 1u || ehdr.e_machine != 243u) return false;
        parseElfSymbols(edata, ehdr);
        return symSetup != 0u && symLoop != 0u;
    }

    bool loadSymbolsFromElfFile(const std::string& elfPath) {
        std::ifstream ef(elfPath, std::ios::binary | std::ios::ate);
        if (!ef.is_open()) return false;
        std::streamsize esz = ef.tellg();
        if (esz <= 0) return false;
        ef.seekg(0, std::ios::beg);
        std::vector<uint8_t> edata(static_cast<size_t>(esz));
        if (!ef.read(reinterpret_cast<char*>(edata.data()), esz)) return false;
        return loadSymbolsFromElfData(edata);
    }

    // Comprueba que un .elf corresponde al .bin ya cargado comparando bytes
    // de sus segmentos con la memoria del emulador (sirve aunque esté renombrado).
    bool elfMatchesLoadedImage(const std::vector<uint8_t>& edata) const {
        Elf32Ehdr ehdr{};
        std::memcpy(&ehdr, edata.data(), sizeof(Elf32Ehdr));
        size_t total = 0;
        size_t match = 0;
        for (uint16_t i = 0; i < ehdr.e_phnum; ++i) {
            size_t phOff = static_cast<size_t>(ehdr.e_phoff) +
                           static_cast<size_t>(i) * static_cast<size_t>(ehdr.e_phentsize);
            if (phOff + sizeof(Elf32Phdr) > edata.size()) break;
            Elf32Phdr phdr{};
            std::memcpy(&phdr, edata.data() + phOff, sizeof(Elf32Phdr));
            if (phdr.p_type != 1u || phdr.p_filesz == 0u) continue;
            if (static_cast<size_t>(phdr.p_offset) + phdr.p_filesz > edata.size()) continue;

            uint32_t dest = (phdr.p_paddr != 0u) ? phdr.p_paddr : phdr.p_vaddr;
            // El DROM del ELF usa una direccion logica (0x3C000020) mientras
            // que el .bin lo coloca en 0x3C030020; comparar ese segmento daria
            // falsos negativos. Los segmentos de codigo y RAM coinciden 1:1.
            bool codeOrRam = (phdr.p_flags & 1u) != 0u ||
                             dest >= FLASH_XIP_BASE ||
                             (dest >= IRAM_BASE && dest < IRAM_BASE + iramMem.size()) ||
                             (dest >= SRAM_BASE && dest < SRAM_BASE + sramMem.size()) ||
                             (dest >= RTC_RAM_BASE && dest < RTC_RAM_BASE + rtcMem.size());
            if (!codeOrRam) continue;
            if (mapAddressConst(dest) == nullptr) continue;
            size_t step = std::max<size_t>(1, phdr.p_filesz / 256u);
            for (size_t b = 0; b < phdr.p_filesz; b += step) {
                ++total;
                if (readByteAt(dest + static_cast<uint32_t>(b)) ==
                    edata[static_cast<size_t>(phdr.p_offset) + b]) ++match;
            }
        }
        return total >= 32u && match * 100u >= total * 90u;
    }

    // Busca el .elf hermano; si no existe o tiene otro nombre, prueba todos
    // los .elf de la carpeta y elige el que coincide con el codigo cargado.
    bool loadSymbolsFromMatchingElf(const std::string& binPath) {
        fs::path bin = binPath;
        std::string sibling = bin.replace_extension(".elf").string();
        if (loadSymbolsFromElfFile(sibling)) return true;
        clearArduinoSymbols();

        fs::path dir = bin.parent_path();
        if (dir.empty()) dir = fs::current_path();
        std::error_code ec;
        for (fs::directory_iterator it(dir, ec), end; it != end; it.increment(ec)) {
            if (ec) break;
            if (!it->is_regular_file(ec)) continue;
            if (it->path().extension() != ".elf") continue;

            std::ifstream ef(it->path(), std::ios::binary | std::ios::ate);
            if (!ef.is_open()) continue;
            std::streamsize sz = ef.tellg();
            if (sz <= 0) continue;
            ef.seekg(0, std::ios::beg);
            std::vector<uint8_t> edata(static_cast<size_t>(sz));
            if (!ef.read(reinterpret_cast<char*>(edata.data()), sz)) continue;

            clearArduinoSymbols();
            if (!elfMatchesLoadedImage(edata)) continue;
            if (loadSymbolsFromElfData(edata)) {
                statusMsg = "ELF LOCALIZADO: " + it->path().filename().string();
                return true;
            }
        }
        clearArduinoSymbols();
        return false;
    }

    // Decodifica el salto de una instruccion comprimida c.j / c.jal
    static int32_t decodeCJumpImm(uint16_t h) {
        uint32_t imm = ((h >> 1) & 0x800u) |
                       ((h >> 1) & 0x300u) |
                       ((h << 2) & 0x400u) |
                       ((h << 1) & 0x080u) |
                       ((h >> 1) & 0x040u) |
                       ((h << 3) & 0x020u) |
                       ((h >> 7) & 0x010u) |
                       ((h >> 2) & 0x00Eu);
        return signExtend(imm, 12);
    }

    // Busca constantes asignadas a a0/a1 antes de una llamada (para clasificarla)
    void scanConstArgs(uint32_t callPc, int32_t& a0, int32_t& a1) const {
        a0 = -1;
        a1 = -1;
        for (int back = 2; back <= 24; back += 2) {
            if (callPc < static_cast<uint32_t>(back)) break;
            uint32_t p = callPc - static_cast<uint32_t>(back);
            uint16_t h = readHalf16(p);
            if ((h & 0x3u) == 0x3u) {
                if ((p & 3u) != 0u) continue;
                uint32_t w = readWord32(p);
                if ((w & 0x7Fu) == 0x13u && ((w >> 12) & 0x7u) == 0u && ((w >> 15) & 0x1Fu) == 0u) {
                    int32_t imm = signExtend(w >> 20, 12);
                    uint32_t rd = (w >> 7) & 0x1Fu;
                    if (rd == 10u && a0 < 0) a0 = imm;
                    if (rd == 11u && a1 < 0) a1 = imm;
                }
                continue;
            }
            uint32_t funct3 = (h >> 13) & 0x7u;
            uint32_t rd = (h >> 7) & 0x1Fu;
            if (funct3 == 0x2u) {
                int32_t imm = signExtend(((h >> 7) & 0x20u) | ((h >> 2) & 0x1Fu), 6);
                if (rd == 10u && a0 < 0) a0 = imm;
                if (rd == 11u && a1 < 0) a1 = imm;
            }
        }
    }

    // Sin .elf: localiza setup/loop por el patron que genera Arduino ESP32-C3.
    // setup es la primera funcion del texto (text_start) y termina con un c.j
    // a la funcion siguiente (loop). En loop, las llamadas c.jal con a0=pin
    // y a1=0/1 son digitalWrite y la llamada con a0=ms es delay.
    bool detectArduinoFromBin() {
        clearArduinoSymbols();

        uint32_t textStart = 0;
        for (uint32_t a = FLASH_XIP_BASE; a < FLASH_XIP_BASE + 0x2000u; a += 2u) {
            uint16_t h = readHalf16(a);
            if (h != 0x0000u && h != 0xFFFFu) { textStart = a; break; }
        }
        if (textStart == 0u) return false;
        appTextStart = textStart;

        uint32_t setupTail = 0;
        uint32_t pinModeTarget = 0;
        for (uint32_t p = textStart; p < textStart + 32u; p += 2u) {
            uint16_t h = readHalf16(p);
            if ((h & 0x3u) == 0x1u && ((h >> 13) & 0x7u) == 0x5u) {
                int32_t off = decodeCJumpImm(h);
                // c.j final de setup: salta a pinMode; loop empieza justo despues.
                if (off > 0 && off < 4096 && hasExecutableCodeAt(p + 2u) &&
                    hasExecutableCodeAt(p + static_cast<uint32_t>(off))) {
                    setupTail = p;
                    pinModeTarget = p + static_cast<uint32_t>(off);
                    break;
                }
            }
        }
        if (setupTail == 0u) return false;

        uint32_t loopAddr = setupTail + 2u;
        symSetup = textStart;
        symLoop = loopAddr;

        uint32_t gpioTarget = 0;
        uint32_t delayTarget = 0;
        for (uint32_t p = loopAddr; p < loopAddr + 96u; p += 2u) {
            uint16_t h = readHalf16(p);
            // c.jr ra: fin de funcion
            if ((h & 0x3u) == 0x2u && ((h >> 13) & 0x7u) == 0x4u &&
                (((h >> 12) & 0x1u) == 0u) && ((h >> 7) & 0x1Fu) == 1u &&
                ((h >> 2) & 0x1Fu) == 0u) break;

            uint32_t target = 0;
            if ((h & 0x3u) == 0x1u && ((h >> 13) & 0x7u) == 0x1u) {
                target = p + static_cast<uint32_t>(decodeCJumpImm(h));
            } else if ((h & 0x3u) == 0x3u && (p & 3u) == 0u) {
                uint32_t w = readWord32(p);
                if ((w & 0x7Fu) == 0x6Fu) {
                    uint32_t imm = ((w >> 11) & 0x100000u) |
                                   ((w >> 20) & 0x0007FEu) |
                                   ((w >> 9)  & 0x000800u) |
                                   (w         & 0x0FF000u);
                    target = p + static_cast<uint32_t>(signExtend(imm, 21));
                }
            }
            if (target == 0u || !hasExecutableCodeAt(target)) continue;

            int32_t a0 = -1;
            int32_t a1 = -1;
            scanConstArgs(p, a0, a1);
            if (a0 >= 0 && a0 <= 22 && a1 >= 0 && a1 <= 3) {
                if (gpioTarget == 0u) gpioTarget = target;
            } else if (a0 > 22) {
                if (delayTarget == 0u) delayTarget = target;
            }
        }

        symDigitalWrite = gpioTarget;
        symPinMode = (pinModeTarget != loopAddr) ? pinModeTarget : 0u;
        symDelay = delayTarget;
        return symLoop != 0u && (gpioTarget != 0u || delayTarget != 0u);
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

        clearState();
        loadedFilePath = path; // se guarda aqui para que RESET pueda recargarlo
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
            applyRadioFallback();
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

            // No copiar el archivo crudo sobre FLASH_XIP_BASE: las segmentos
            // ya se mapearon en sus direcciones reales y esa copia sobrescribiria
            // el codigo de la app en 0x42000020 con la cabecera del .bin.

            pc = (entryAddr != 0) ? entryAddr : FLASH_XIP_BASE;
            programLoaded = true;
            loadedFileName = fs::path(path).filename().string();

            // El .bin no trae simbolos. Primero probar el .elf hermano; si no
            // existe, detectar setup/loop directamente desde el codigo cargado.
            bool fromElf = loadSymbolsFromMatchingElf(path);
            bool fromBin = false;
            if (!fromElf) fromBin = detectArduinoFromBin();
            if (fromElf || fromBin) {
                arduinoLoopTrampoline = RTC_RAM_BASE + 0x100u;
                pc = symSetup;
                regs[1] = arduinoLoopTrampoline;
                char info[128];
                std::snprintf(info, sizeof(info),
                              fromElf ? "BIN + ELF ARDUINO: setup=0x%08X loop=0x%08X"
                                      : "BIN ARDUINO AUTODETECTADO (SIN ELF): setup=0x%08X loop=0x%08X",
                              symSetup, symLoop);
                statusMsg = info;
                applyRadioFallback();
                return true;
            }

            char info[128];
            std::snprintf(info, sizeof(info),
                          "BIN ESP-IDF (%zu SEG) ENTRY=0x%08X - NO SE DETECTO ARDUINO",
                          loadedSegs, pc);
            statusMsg = info;
            applyRadioFallback();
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
        applyRadioFallback();
        return true;
    }

    void stepInstruction() {
        if (!programLoaded) {
            runningSim = false;
            return;
        }

        if (timerPending && pc == timerReturnPc) {
            timerPending = false; // la ISR termino con c.jr ra / jalr ra
        }
        if (!timerPending && timerEnabled && timerIrqEnabled &&
            timerIsrAddr != 0u && cycles >= timerAlarmTicks) {
            timerPending = true;
            ++timerIrqCount;
            // Comparacion de un disparo: el firmware puede reprogramar el alarm.
            if (timerAlarmTicks <= cycles) timerAlarmTicks = cycles + 100000u;
            timerReturnPc = pc;
            regs[1] = pc; // la ISR retorna con jr ra
            pc = timerIsrAddr;
            cycles += 1;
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

        // Wi-Fi/BLE: el firmware decide. Las llamadas se omiten porque no hay
        // pila real, pero el panel refleja exactamente lo que pidio el sketch.
        if (symWifiStop != 0u && pc == symWifiStop) {
            setWifiFromFirmware(false);
            writeReg(10u, 0u);
            cycles += 1;
            pc = regs[1] & ~1u;
            return;
        }
        if (symWifiStart != 0u && pc == symWifiStart) {
            setWifiFromFirmware(true);
            writeReg(10u, 3u); // WL_CONNECTED
            cycles += 1;
            pc = regs[1] & ~1u;
            return;
        }
        if (symBleStop != 0u && pc == symBleStop) {
            setBleFromFirmware(false);
            writeReg(10u, 1u);
            cycles += 1;
            pc = regs[1] & ~1u;
            return;
        }
        if (symBleStart != 0u && pc == symBleStart) {
            setBleFromFirmware(true);
            writeReg(10u, 1u);
            cycles += 1;
            pc = regs[1] & ~1u;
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
            uint64_t ticks = static_cast<uint64_t>(ms) * cyclesPerMs;
            uint64_t maxTicks = 5000ull * cyclesPerMs; // tope de 5 segundos
            delayTicksRemaining = static_cast<uint32_t>(std::min<uint64_t>(ticks, maxTicks));
            cycles += 1;
            pc = regs[1] & ~1u;
            return;
        }
        if (symDelayUs != 0u && pc == symDelayUs) {
            uint32_t us = regs[10];
            uint64_t ticks = (static_cast<uint64_t>(us) * cyclesPerMs + 999ull) / 1000ull;
            uint64_t maxTicks = 5000ull * cyclesPerMs;
            delayTicksRemaining = static_cast<uint32_t>(std::min<uint64_t>(ticks, maxTicks));
            if (delayTicksRemaining == 0u) delayTicksRemaining = 1u;
            cycles += 1;
            pc = regs[1] & ~1u;
            return;
        }
        if (symMillis != 0u && pc == symMillis) {
            writeReg(10u, static_cast<uint32_t>(cycles / cyclesPerMs));
            cycles += 1;
            pc = regs[1] & ~1u;
            return;
        }
        if (symMicros != 0u && pc == symMicros) {
            writeReg(10u, static_cast<uint32_t>((cycles * 1000ull) / cyclesPerMs));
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
                                ((firstHalf >> 4) & 0x04u) |
                                ((firstHalf >> 7) & 0x38u);
                writeReg(rd, readWord32(regs[rs1] + uimm));
            } else if (op == 0x0u && funct3 == 0x6u) {
                uint32_t rs2 = 8u + ((firstHalf >> 2) & 0x7u);
                uint32_t rs1 = 8u + ((firstHalf >> 7) & 0x7u);
                uint32_t uimm = ((firstHalf << 1) & 0x40u) |
                                ((firstHalf >> 4) & 0x04u) |
                                ((firstHalf >> 7) & 0x38u);
                writeWord32(regs[rs1] + uimm, regs[rs2]);
            } else if (op == 0x1u && funct3 == 0x0u) {
                uint32_t rd = (firstHalf >> 7) & 0x1Fu;
                int32_t imm = signExtend(((firstHalf >> 7) & 0x20u) | ((firstHalf >> 2) & 0x1Fu), 6);
                writeReg(rd, static_cast<uint32_t>(static_cast<int32_t>(regs[rd]) + imm));
            } else if (op == 0x1u && funct3 == 0x1u) {
                uint32_t imm11 = ((firstHalf >> 1) & 0x800u) |
                                 ((firstHalf >> 1) & 0x300u) |
                                 ((firstHalf << 2) & 0x400u) |
                                 ((firstHalf << 1) & 0x080u) |
                                 ((firstHalf >> 1) & 0x040u) |
                                 ((firstHalf << 3) & 0x020u) |
                                 ((firstHalf >> 7) & 0x010u) |
                                 ((firstHalf >> 2) & 0x00Eu);
                writeReg(1u, nextPc);
                nextPc = pc + static_cast<uint32_t>(signExtend(imm11, 12));
            } else if (op == 0x1u && funct3 == 0x2u) {
                uint32_t rd = (firstHalf >> 7) & 0x1Fu;
                int32_t imm = signExtend(((firstHalf >> 7) & 0x20u) | ((firstHalf >> 2) & 0x1Fu), 6);
                writeReg(rd, static_cast<uint32_t>(imm));
            } else if (op == 0x1u && funct3 == 0x3u) {
                uint32_t rd = (firstHalf >> 7) & 0x1Fu;
                if (rd == 2u) {
                    int32_t imm = signExtend((((firstHalf >> 3) & 0x200u) |
                                              ((firstHalf << 4) & 0x180u) |
                                              ((firstHalf << 1) & 0x040u) |
                                              ((firstHalf << 3) & 0x020u) |
                                              ((firstHalf >> 2) & 0x010u)), 10);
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
                uint32_t imm11 = ((firstHalf >> 1) & 0x800u) |
                                 ((firstHalf >> 1) & 0x300u) |
                                 ((firstHalf << 2) & 0x400u) |
                                 ((firstHalf << 1) & 0x080u) |
                                 ((firstHalf >> 1) & 0x040u) |
                                 ((firstHalf << 3) & 0x020u) |
                                 ((firstHalf >> 7) & 0x010u) |
                                 ((firstHalf >> 2) & 0x00Eu);
                nextPc = pc + static_cast<uint32_t>(signExtend(imm11, 12));
            } else if (op == 0x1u && (funct3 == 0x6u || funct3 == 0x7u)) {
                uint32_t rs1 = 8u + ((firstHalf >> 7) & 0x7u);
                uint32_t imm8 = ((firstHalf >> 4) & 0x100u) |
                                ((firstHalf >> 7) & 0x018u) |
                                ((firstHalf << 1) & 0x0C0u) |
                                ((firstHalf << 3) & 0x020u) |
                                ((firstHalf >> 2) & 0x006u);
                int32_t off = signExtend(imm8, 9);
                bool cond = (funct3 == 0x6u) ? (regs[rs1] == 0u) : (regs[rs1] != 0u);
                if (cond) nextPc = pc + static_cast<uint32_t>(off);
            } else if (op == 0x2u && funct3 == 0x0u) {
                uint32_t rd = (firstHalf >> 7) & 0x1Fu;
                uint32_t shamt = ((firstHalf >> 7) & 0x20u) | ((firstHalf >> 2) & 0x1Fu);
                writeReg(rd, regs[rd] << shamt);
            } else if (op == 0x2u && funct3 == 0x2u) {
                uint32_t rd = (firstHalf >> 7) & 0x1Fu;
                uint32_t uimm = ((firstHalf & 0x000Cu) << 4) |
                                ((firstHalf >> 2) & 0x1Cu) |
                                ((firstHalf >> 7) & 0x20u);
                writeReg(rd, readWord32(regs[2] + uimm));
            } else if (op == 0x2u && funct3 == 0x6u) {
                uint32_t rs2 = (firstHalf >> 2) & 0x1Fu;
                uint32_t uimm = ((firstHalf >> 1) & 0xC0u) | ((firstHalf >> 7) & 0x3Cu);
                writeWord32(regs[2] + uimm, regs[rs2]);
            } else if (op == 0x2u && funct3 == 0x4u) {
                bool bit12 = ((firstHalf >> 12) & 0x1u) != 0;
                uint32_t rd = (firstHalf >> 7) & 0x1Fu;
                uint32_t rs2 = (firstHalf >> 2) & 0x1Fu;
                if (bit12 && rs2 == 0u && rd == 0u) {
                    runningSim = false;
                    statusMsg = "DETENIDO: c.ebreak";
                    cycles += 1;
                    return;
                }
                if (!bit12 && rs2 == 0u && rd != 0u) {
                    uint32_t target = regs[rd] & ~1u;
                    if (target < 0x1000u) {
                        logSkip(pc, firstHalf, "c.jr destino nulo");
                        nextPc = pc + 2u;
                    } else {
                        nextPc = target;
                    }
                } else if (bit12 && rs2 == 0u && rd != 0u) {
                    uint32_t target = regs[rd] & ~1u;
                    if (target < 0x1000u) {
                        logSkip(pc, firstHalf, "c.jalr destino nulo");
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
                logSkip(pc, firstHalf, "RV32C no soportado");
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
            case 0x0Fu: break; // fence: la memoria ya es coherente en el emulador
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
                    logSkip(pc, inst, "jalr destino nulo");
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
                if (funct3 == 0u && ((inst >> 20) & 0xFFFu) == 0u) {
                    statusMsg = "AVISO: ecall no emulado";
                    break;
                }
                if (funct3 != 0u && rd != 0u) {
                    uint32_t csr = (inst >> 20) & 0xFFFu;
                    uint32_t csrVal = (csr == 0xC00u || csr == 0xB00u) ? static_cast<uint32_t>(cycles) : 0u;
                    writeReg(rd, csrVal);
                }
                break;
            }
            default:
                logSkip(pc, inst, "RV32IM no soportado");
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

