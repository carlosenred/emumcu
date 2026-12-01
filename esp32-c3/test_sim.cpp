// Prueba headless del nucleo del emulador (sin SDL, sin ventana).
#include "sim.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

static bool simulate(const char* file, const char* expectedStatus) {
    ESP32C3Sim sim;
    std::printf("  ARCHIVO: %s\n", file);

    if (!sim.loadBinaryFile(file)) {
        std::printf("  FALLO: no se pudo cargar (%s)\n", sim.statusMsg.c_str());
        return false;
    }
    std::printf("  ESTADO: %s\n", sim.statusMsg.c_str());

    if (sim.statusMsg.find(expectedStatus) == std::string::npos) {
        std::printf("  FALLO: se esperaba '%s'\n", expectedStatus);
        return false;
    }
    if (sim.symSetup == 0u || sim.symLoop == 0u || sim.symPinMode == 0u ||
        sim.symDigitalWrite == 0u || sim.symDelay == 0u) {
        std::printf("  FALLO: faltan simbolos Arduino (hooks)\n");
        return false;
    }
    if (sim.cyclesPerMs != 240u || sim.simSpeed != 1.0f || sim.breakpointEnabled) {
        std::printf("  FALLO: valores iniciales de reloj/breakpoint incorrectos\n");
        return false;
    }

    sim.runningSim = true;
    bool sawHigh = false;
    bool sawLowAfterHigh = false;
    for (int i = 0; i < 700000 && sim.runningSim; ++i) {
        sim.stepInstruction();
        if (sim.pins[8].level) sawHigh = true;
        else if (sawHigh) sawLowAfterHigh = true;
    }

    bool radiosOff = !sim.wifiEnabled && !sim.bleEnabled; // el blink no pide radios
    bool ok = sim.gpio8Writes >= 4u &&
              sawHigh && sawLowAfterHigh &&
              sim.skippedOps == 0u &&
              sim.runningSim && radiosOff;

    std::printf("  PC=0x%08X IO8_WR=%llu HIGH=%d LOW_DESPUES=%d OMIT=%llu RUN=%d -> %s\n",
                sim.pc,
                static_cast<unsigned long long>(sim.gpio8Writes),
                sawHigh ? 1 : 0,
                sawLowAfterHigh ? 1 : 0,
                static_cast<unsigned long long>(sim.skippedOps),
                sim.runningSim ? 1 : 0,
                ok ? "OK" : "FALLO");
    if (!ok) {
        if (!sawHigh) std::printf("  FALLO: GPIO8 nunca paso a HIGH\n");
        if (!sawLowAfterHigh) std::printf("  FALLO: GPIO8 nunca volvio a LOW\n");
        if (sim.skippedOps != 0u) std::printf("  FALLO: %llu instrucciones omitidas\n",
                                              static_cast<unsigned long long>(sim.skippedOps));
        if (!sim.runningSim) std::printf("  FALLO: simulacion detenida (%s)\n", sim.statusMsg.c_str());
    }
    return ok;
}

static bool testDelayMicroseconds() {
    ESP32C3Sim sim;
    sim.programLoaded = true;
    sim.runningSim = true;
    sim.symDelayUs = 0x50000300u;
    sim.regs[1] = 0x50000310u;
    sim.regs[10] = 1000u;
    sim.pc = sim.symDelayUs;
    sim.stepInstruction();
    bool ok = sim.delayTicksRemaining == 240u && sim.pc == 0x50000310u;
    std::printf("  delayMicroseconds(1000) -> %u ticks (esperado 240) -> %s\n",
                sim.delayTicksRemaining, ok ? "OK" : "FALLO");
    return ok;
}

static bool testResetReloads() {
    ESP32C3Sim sim;
    if (!sim.loadBinaryFile("led.ino.bin")) {
        std::printf("  FALLO: no se pudo cargar para el test de RESET\n");
        return false;
    }
    sim.runningSim = true;
    for (int i = 0; i < 200000; ++i) sim.stepInstruction();

    sim.reset();
    bool okReload = sim.programLoaded && sim.runningSim &&
                    sim.symSetup != 0u && sim.symLoop != 0u &&
                    sim.symDigitalWrite != 0u && sim.symDelay != 0u &&
                    sim.gpio8Writes == 0u && sim.cycles == 0u;

    bool high = false;
    bool lowAfter = false;
    for (int i = 0; i < 700000 && sim.runningSim; ++i) {
        sim.stepInstruction();
        if (sim.pins[8].level) high = true;
        else if (high) lowAfter = true;
    }
    bool okBlink = sim.gpio8Writes >= 4u && high && lowAfter && sim.skippedOps == 0u;

    std::printf("  RESET: recarga=%d SIGUE_CORRIENDO=%d BLINK_DESPUES=%d -> %s\n",
                okReload ? 1 : 0, sim.runningSim ? 1 : 0, okBlink ? 1 : 0,
                (okReload && okBlink) ? "OK" : "FALLO");
    return okReload && okBlink;
}

static bool testRadios() {
    ESP32C3Sim sim;
    sim.programLoaded = true;
    sim.runningSim = true;
    sim.symWifiStart = 0x50000400u;
    sim.symWifiStop  = 0x50000404u;
    sim.symBleStart  = 0x50000408u;
    sim.symBleStop   = 0x5000040Cu;
    sim.regs[1] = 0x50000420u;

    sim.pc = sim.symWifiStart;
    sim.stepInstruction();
    bool wifiOn = sim.wifiEnabled && sim.wifiFirmwareManaged && sim.pc == 0x50000420u;

    sim.pc = sim.symBleStart;
    sim.stepInstruction();
    bool bleOn = sim.bleEnabled && sim.bleFirmwareManaged && sim.pc == 0x50000420u;

    sim.pc = sim.symWifiStop;
    sim.stepInstruction();
    sim.pc = sim.symBleStop;
    sim.stepInstruction();
    bool off = !sim.wifiEnabled && !sim.bleEnabled && sim.pc == 0x50000420u;

    std::printf("  RADIO FW: ON=%d/%d OFF=%d -> %s\n",
                wifiOn ? 1 : 0, bleOn ? 1 : 0, off ? 1 : 0,
                (wifiOn && bleOn && off) ? "OK" : "FALLO");
    return wifiOn && bleOn && off;
}

static bool testPeripherals() {
    ESP32C3Sim sim;
    sim.programLoaded = true;
    sim.runningSim = true;
    sim.pc = 0x42000020u;

    // ISR en RTC RAM: solo c.jr ra (0x8082)
    const uint32_t isrAddr = 0x50000200u;
    sim.writeByteAt(isrAddr,     0x82u);
    sim.writeByteAt(isrAddr + 1, 0x80u);
    sim.writeWord32(MMIO_TIMER_ISR_REG, isrAddr);
    sim.writeWord32(TIMG0_T0ALARMLO_REG, 10u);
    sim.writeWord32(TIMG0_T0ALARMHI_REG, 0u);
    sim.writeWord32(TIMG0_T0CONFIG_REG, 0x9u); // enable + irq enable

    for (int i = 0; i < 100; ++i) sim.stepInstruction();
    bool irqOk = sim.timerIrqCount == 1u && !sim.timerPending;

    for (char ch : std::string("HOLA")) {
        sim.writeWord32(UART0_TX_FIFO_REG, static_cast<uint8_t>(ch));
    }
    bool uartOk = sim.uartOutput == "HOLA";

    std::printf("  TIMER IRQ=%u PENDIENTE=%d  UART=\"%s\" -> %s\n",
                sim.timerIrqCount, sim.timerPending ? 1 : 0,
                sim.uartOutput.c_str(), (irqOk && uartOk) ? "OK" : "FALLO");
    return irqOk && uartOk;
}

static bool testPinsFueraDeRango() {
    // Los hooks reciben el numero de pin del firmware. En el C3 solo existen
    // GPIO0..21: un pin >= 22 debe ignorarse, nunca desplazar/alias otro GPIO.
    ESP32C3Sim sim;
    sim.programLoaded = true;
    sim.runningSim = true;
    sim.symDigitalWrite = 0x50000500u;
    sim.symDigitalRead  = 0x50000504u;
    sim.symPinMode      = 0x50000508u;
    for (int i = 0; i < 22; ++i) {
        sim.pins[i].level = false;
        sim.pins[i].dirOut = false;
    }
    sim.regs[1] = 0x50000520u;

    sim.regs[10] = 34u;  // digitalWrite(34, HIGH)
    sim.regs[11] = 1u;
    sim.pc = sim.symDigitalWrite;
    sim.stepInstruction();
    bool sinEspejo = true;
    for (int i = 0; i < 22; ++i)
        sinEspejo = sinEspejo && !sim.pins[i].level && !sim.pins[i].dirOut;

    sim.regs[10] = 34u;  // pinMode(34, OUTPUT)
    sim.regs[11] = 0x03u;
    sim.pc = sim.symPinMode;
    sim.stepInstruction();
    for (int i = 0; i < 22; ++i)
        sinEspejo = sinEspejo && !sim.pins[i].dirOut;

    sim.regs[10] = 34u;  // digitalRead(34)
    sim.pc = sim.symDigitalRead;
    sim.stepInstruction();
    bool readCero = sim.regs[10] == 0u;

    sim.regs[10] = 8u;   // digitalWrite(8, HIGH): el pin valido si funciona
    sim.regs[11] = 1u;
    sim.pc = sim.symDigitalWrite;
    sim.stepInstruction();
    bool pin8Ok = sim.pins[8].level;

    std::printf("  PINES >21: sin espejo=%d digitalRead(34)=0:%d pin8=%d -> %s\n",
                sinEspejo ? 1 : 0, readCero ? 1 : 0, pin8Ok ? 1 : 0,
                (sinEspejo && readCero && pin8Ok) ? "OK" : "FALLO");
    return sinEspejo && readCero && pin8Ok;
}

int main() {
    std::printf("============================================================\n");
    std::printf("  TEST DE REGRESION - ESP32-C3 (GPIO8 con delay 1000 ms)\n");
    std::printf("============================================================\n");

    bool okElf = simulate("led.ino.elf", "ELF ARDUINO");
    bool okBin = simulate("led.ino.bin", "BIN + ELF ARDUINO");

    // Copia del .bin a una carpeta sin .elf: prueba la deteccion automatica.
    namespace fs = std::filesystem;
    fs::path dir = fs::temp_directory_path() / "emucpp_test_sin_elf";
    fs::create_directories(dir);
    fs::path solo = dir / "sketch_sin_elf.bin";
    {
        std::ifstream in("led.ino.bin", std::ios::binary);
        std::ofstream out(solo, std::ios::binary);
        out << in.rdbuf();
    }
    bool okSolo = simulate(solo.string().c_str(), "BIN ARDUINO AUTODETECTADO");

    // ELF renombrado en la misma carpeta: debe encontrarse por comparacion de bytes.
    fs::path dirElf = fs::temp_directory_path() / "emucpp_test_elf_renombrado";
    fs::create_directories(dirElf);
    fs::path binRen = dirElf / "sketch_cualquiera.bin";
    fs::path elfRen = dirElf / "no_se_llama_igual.elf";
    {
        std::ifstream in("led.ino.bin", std::ios::binary);
        std::ofstream out(binRen, std::ios::binary);
        out << in.rdbuf();
    }
    {
        std::ifstream in("led.ino.elf", std::ios::binary);
        std::ofstream out(elfRen, std::ios::binary);
        out << in.rdbuf();
    }
    bool okRen = simulate(binRen.string().c_str(), "BIN + ELF ARDUINO");

    bool okPerif = testPeripherals();
    bool okDelayUs = testDelayMicroseconds();
    bool okRadios = testRadios();
    bool okReset = testResetReloads();
    bool okPinRango = testPinsFueraDeRango();

    std::printf("------------------------------------------------------------\n");
    std::printf("  ELF: %s   BIN+ELF: %s   BIN SIN ELF: %s\n",
                okElf ? "OK" : "FALLO", okBin ? "OK" : "FALLO",
                okSolo ? "OK" : "FALLO");
    std::printf("  ELF RENOMBRADO: %s   PERIFERICOS: %s   DELAY US: %s\n",
                okRen ? "OK" : "FALLO", okPerif ? "OK" : "FALLO",
                okDelayUs ? "OK" : "FALLO");
    std::printf("  RADIOS AUTOMATICAS: %s   RESET: %s\n",
                okRadios ? "OK" : "FALLO", okReset ? "OK" : "FALLO");
    std::printf("  PINES FUERA DE RANGO: %s\n", okPinRango ? "OK" : "FALLO");
    std::printf("============================================================\n");

    return (okElf && okBin && okSolo && okRen && okPerif && okDelayUs &&
            okRadios && okReset && okPinRango) ? 0 : 1;
}
