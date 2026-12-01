// test_esp32w.cpp - pruebas headless del nucleo Xtensa LX6 / ESP-WROOM-32.
#include "esp32w_core.h"

#include <cmath>
#include <cstdio>
#include <iostream>
#include <string>

static int failures = 0;

#define CHECK(cond, msg)                                                        \
    do {                                                                        \
        if (cond) {                                                             \
            std::cout << "  OK   " << msg << "\n";                              \
        } else {                                                                \
            std::cout << "  FAIL " << msg << "\n";                              \
            ++failures;                                                         \
        }                                                                       \
    } while (0)

static bool near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

static bool testBlinkElf() {
    std::cout << "[1] Blink GPIO2 desde blink_gpio2.elf\n";
    Esp32wSim sim;
    sim.clockHz = 1'000'000.0;
    if (!sim.loadElf("blink_gpio2.elf")) {
        CHECK(false, ("carga ELF: " + sim.lastError).c_str());
        return false;
    }
    auto it = sim.symbols.find("start");
    CHECK(it != sim.symbols.end(), "ELF tiene simbolo start");
    CHECK(it != sim.symbols.end() && sim.core.pc == it->second, "PC initial = start");
    sim.run(5'000'000);
    CHECK(sim.gpio2Changes.size() >= 2, "al menos 2 cambios de GPIO2");
    if (sim.gpio2Changes.size() >= 2) {
        CHECK(sim.gpio2Changes[0].second, "primer cambio = HIGH");
        CHECK(!sim.gpio2Changes[1].second, "segundo cambio = LOW");
        double dt = sim.gpio2Changes[1].first - sim.gpio2Changes[0].first;
        CHECK(near(dt, 1.0, 0.15), "semi-periodo ~= 1.00 s (real " + std::to_string(dt) + ")");
    }
    CHECK(!sim.core.halted, "nucleo no detenido");
    CHECK(sim.serialOut.empty(), "sin salida serial inesperada");
    return failures == 0;
}

static bool testArduinoElf() {
    std::cout << "[2] Blink_copy.ino real para WROOM-32: setup()/loop() desde ELF Xtensa\n";
    Esp32wSim sim;
    sim.clockHz = 1'000'000.0;
    if (!sim.loadElf("Blink_copy.ino.elf")) {
        CHECK(false, ("carga sketch ELF: " + sim.lastError).c_str());
        return false;
    }
    CHECK(sim.arduinoTrampoline, "trampolin setup/loop instalado");
    CHECK(sim.core.pc == Esp32wSim::kRtcBase + 8u, "PC arranca en el trampolin RTC");
    CHECK(sim.symbols.count("_Z5setupv") != 0 && sim.symbols.count("_Z4loopv") != 0,
          "simbolos mangled setup/loop presentes");
    sim.run(2'500'000);
    CHECK(!sim.core.halted,
          ("nucleo no detenido: " + std::string(sim.core.stopmsg)).c_str());
    CHECK(sim.gpio2Changes.size() >= 2, "al menos 2 cambios de GPIO2 desde sketch real");
    if (sim.gpio2Changes.size() >= 2) {
        CHECK(sim.gpio2Changes[0].second, "primer cambio = HIGH");
        CHECK(!sim.gpio2Changes[1].second, "segundo cambio = LOW");
        double dt = sim.gpio2Changes[1].first - sim.gpio2Changes[0].first;
        CHECK(near(dt, 1.0, 0.15), "delay(1000) ~= 1.00 s (real " + std::to_string(dt) + ")");
    }
    CHECK((sim.gpioEnable & (1u << 2)) != 0, "pinMode(2, OUTPUT) aplicado por hook");
    CHECK(!sim.wifiActive && !sim.bleActive, "radios OFF: el sketch no las usa");

    // El .bin de arduino-cli tiene cabecera ESP-IDF y no simbolos: la GUI
    // debe redirigirlo al .elf hermano en lugar de ejecutar la cabecera.
    Esp32wSim bin;
    if (!bin.load("Blink_copy.ino.bin")) {
        CHECK(false, ("carga sketch BIN: " + bin.lastError).c_str());
        return false;
    }
    CHECK(bin.arduinoTrampoline, "BIN ESP-IDF redirigido al ELF con setup/loop");
    CHECK(bin.loadInfo.find("redirigido") != std::string::npos, "loadInfo indica la redireccion");
    bin.run(2'500'000);
    CHECK(bin.gpio2Changes.size() >= 2, "el BIN redirigido tambien hace blink");
    return failures == 0;
}

static bool testBlinkBin() {
    std::cout << "[3] Blink GPIO2 desde blink_gpio2.bin (deteccion de entry +8)\n";
    Esp32wSim sim;
    sim.clockHz = 1'000'000.0;
    // El .bin generado por objcopy trae dos literales: 5000 en +0 y GPIO_OUT en +4.
    if (!sim.load("blink_gpio2.bin")) {   // sin parametros, como en la GUI
        CHECK(false, ("carga BIN: " + sim.lastError).c_str());
        return false;
    }
    CHECK(sim.core.pc == 0x400D0008u, "entry +8 detectado automaticamente");
    CHECK(sim.loadInfo.find("0x400D0008") != std::string::npos, "loadInfo muestra el entry real");
    sim.run(5'000'000);
    CHECK(sim.gpio2Changes.size() >= 2, "al menos 2 cambios desde BIN");
    if (sim.gpio2Changes.size() >= 2)
        CHECK(near(sim.gpio2Changes[1].first - sim.gpio2Changes[0].first, 1.0, 0.15),
              "semi-periodo BIN ~= 1.00 s");
    return failures == 0;
}

static bool testResetReloads() {
    std::cout << "[4] reset() recarga y reinicia la ejecucion\n";
    Esp32wSim sim;
    sim.clockHz = 1'000'000.0;
    sim.loadElf("blink_gpio2.elf");
    uint32_t entry = sim.core.pc;
    sim.run(1000);
    CHECK(sim.core.cycles >= 1000, "ciclos avanzaron antes de reset");
    CHECK(!sim.gpio2Changes.empty(), "hubo un cambio GPIO2 antes de reset");
    sim.reset();
    CHECK(sim.core.cycles == 0, "contador de ciclos a cero tras reset");
    CHECK(sim.core.pc == entry, "PC restaurado al entry tras reset");
    CHECK(sim.gpio2Changes.empty(), "historico GPIO2 limpio tras reset");
    CHECK(sim.runningSim, "reset deja runningSim=true");
    sim.run(5'000'000);
    CHECK(sim.gpio2Changes.size() >= 2, "blink continua despues de reset");
    return failures == 0;
}

static bool testPeripherals() {
    std::cout << "[5] MMIO GPIO/UART y ADC/touch/PWM\n";
    Esp32wSim sim;
    sim.loadElf("blink_gpio2.elf");

    sim.write32(0x3FF44008u, 1u << 5);   // W1TS GPIO5
    CHECK((sim.gpioOut & (1u << 5)) != 0, "GPIO_OUT_W1TS enciende GPIO5");
    sim.write32(0x3FF4400Cu, 1u << 5);   // W1TC GPIO5
    CHECK((sim.gpioOut & (1u << 5)) == 0, "GPIO_OUT_W1TC apaga GPIO5");

    sim.write32(0x3FF40024u, 0x00434148u);  // "H","A","C" little endian
    CHECK(sim.serialOut == "HAC", "UART0 TX FIFO acumula bytes");

    sim.adcValue[0] = 0.5;
    sim.touchValue[3] = 321;
    sim.hooks[0x50000000u] = "analogRead";
    sim.hooks[0x50000004u] = "touchRead";
    sim.hooks[0x50000008u] = "ledcWrite";
    sim.core.pc = 0x50000000u;
    sim.setHookArg(2, 0);
    uint32_t ra = sim.A(0);
    sim.setA(0, 0x50000100u);
    sim.step();
    CHECK(sim.core.pc == 0x50000100u, "hook analogRead retorna por a0");
    CHECK(sim.hookArg(2) == 2047 || sim.hookArg(2) == 2048, "analogRead escala a 12 bits");
    (void)ra;

    sim.core.pc = 0x50000004u;
    sim.setA(0, 0x50000104u);
    sim.setHookArg(2, 3);
    sim.step();
    CHECK(sim.hookArg(2) == 321, "touchRead devuelve valor simulado");

    sim.core.pc = 0x50000008u;
    sim.setA(0, 0x50000108u);
    sim.setHookArg(2, 0);
    sim.setHookArg(3, 200);
    sim.step();
    CHECK(sim.pwmDuty[0] == 200, "ledcWrite guarda duty del canal 0");
    CHECK(sim.gpioLevel[2], "PWM con duty alto pone GPIO2 HIGH");
    return failures == 0;
}

static bool testRadioDetection() {
    std::cout << "[6] deteccion de Wi-Fi/BLE por firmware\n";
    Esp32wSim sim;
    std::vector<uint8_t> fake = {'x', 'W', 'I', 'F', 'I', 'B', 'L', 'E', 'D', 'E', 'V', 'I', 'C', 'E'};
    sim.loadBinBytes(fake, 0x400D0000u, 0x400D0000u);
    CHECK(sim.wifiDetected && sim.wifiActive, "WiFi detectado y activo");
    CHECK(sim.bleDetected && sim.bleActive, "BLE detectado y activo");
    return failures == 0;
}

static bool testGpio34InputOnly() {
    std::cout << "[7] GPIO34..39 son solo entrada (no copian GPIO2)\n";
    Esp32wSim sim;
    sim.clockHz = 1'000'000.0;
    sim.loadElf("blink_gpio2.elf");

    sim.write32(0x3FF44008u, 1u << 2);  // GPIO2 HIGH
    CHECK(sim.gpioLevel[2], "GPIO2 HIGH por W1TS");
    bool mirrored = false;
    for (int p = 34; p <= 39; ++p) mirrored = mirrored || sim.gpioLevel[p];
    CHECK(!mirrored, "GPIO34..39 siguen LOW con GPIO2 HIGH");

    for (int p = 34; p <= 39; ++p) sim.setPinOutput(p, true);
    mirrored = false;
    for (int p = 34; p <= 39; ++p) mirrored = mirrored || sim.gpioLevel[p];
    CHECK(!mirrored, "setPinOutput(34..39) no puede activar entradas");

    sim.write32(0x3FF44010u, 0x3Fu);    // GPIO_OUT1_REG: bits 0..5 = GPIO32..37
    CHECK(sim.gpioLevel[32] && sim.gpioLevel[33], "GPIO32/33 si reflejan GPIO_OUT1");
    mirrored = false;
    for (int p = 34; p <= 39; ++p) mirrored = mirrored || sim.gpioLevel[p];
    CHECK(!mirrored, "GPIO_OUT1 no activa GPIO34..39");
    sim.write32(0x3FF44010u, 0);

    for (int chunk = 0; chunk < 40; ++chunk) {
        sim.run(100'000);
        for (int p = 34; p <= 39; ++p) {
            if (sim.gpioLevel[p]) {
                CHECK(false, "GPIO de entrada se activo durante el blink real");
                return false;
            }
        }
    }
    CHECK(sim.gpio2Changes.size() >= 2, "GPIO2 si parpadea durante la prueba");
    return failures == 0;
}

int main() {
    bool ok = true;
    ok = testBlinkElf() && ok;
    ok = testArduinoElf() && ok;
    ok = testBlinkBin() && ok;
    ok = testResetReloads() && ok;
    ok = testPeripherals() && ok;
    ok = testRadioDetection() && ok;
    ok = testGpio34InputOnly() && ok;
    if (failures == 0 && ok) {
        std::cout << "PRUEBAS ESP32-WROOM-32: PASS\n";
        return 0;
    }
    std::cout << "PRUEBAS ESP32-WROOM-32: FALL (" << failures << ")\n";
    return 1;
}
