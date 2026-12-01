# emumcu

[![Licencia MIT](https://img.shields.io/badge/licencia-MIT-3da639.svg)](LICENSE)
[![Windows x64](https://img.shields.io/badge/Windows-x64-0078D4.svg)](#)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C.svg)](#)
[![SDL3](https://img.shields.io/badge/SDL3-3.4-1e88e5.svg)](#)

![Vista previa de emumcu](docs/vista-previa.png)

## Descargar

[![Ultima version](https://img.shields.io/github/v/release/carlosenred/emumcu?label=descargar)](https://github.com/carlosenred/emumcu/releases/latest)
[![Descargas](https://img.shields.io/github/downloads/carlosenred/emumcu/total)](https://github.com/carlosenred/emumcu/releases)

**[Ultima version para Windows x64](https://github.com/carlosenred/emumcu/releases/latest)**:
ZIP con los cuatro emuladores, `SDL3.dll` y el firmware de ejemplo. Se descomprime
y se ejecuta, sin instalar nada.

Emuladores de microcontroladores para **Windows x64**, escritos en C++17 con SDL3.
No requieren hardware: cargan el firmware real (`.elf` / `.bin` / `.hex`) y muestran
los pines, la UART, los perifericos y la ejecucion instruccion a instruccion.

Cada emulador vive en su propia carpeta y es autocontenido: el `.exe`, `SDL3.dll`,
las fuentes y el firmware de ejemplo estan juntos.

> Si te sirve o te resulta interesante, deja una estrella y cuentame que firmware
> probaste. Para compartirlo, en [`docs/DIFUSION.md`](docs/DIFUSION.md) hay
> textos listos para publicar.

## Emuladores incluidos

| Emulador | Carpeta | Ejecutable | Arquitectura | Firmware de ejemplo |
|---|---|---|---|---|
| ESP32-C3 | [`esp32-c3/`](esp32-c3) | `esp32.exe` | RISC-V RV32IMC | `led.ino.elf` / `led.ino.bin` |
| ESP32-WROOM-32 | [`esp32-wroom-32/`](esp32-wroom-32) | `esp32w.exe` | Xtensa LX6 (38 pines) | `Blink_copy.ino.elf` / `.bin` |
| PIC16F84A | [`pic16f84/`](pic16f84) | `pic16.exe` | PIC16 (14 bits) | `led.hex`, `leds.hex`, `ports.hex` |
| Arduino UNO R3 | [`arduino-uno-r3/`](arduino-uno-r3) | `r3v1.exe` | AVR ATmega328P | `Blink.ino.hex` |

> **No mezclar HEX:** los `.hex` de PIC no sirven para el Arduino R3 y viceversa.
> El emulador de PIC rechaza los HEX de AVR con un aviso.

## Uso rapido

1. Descarga o clona el repositorio.
2. Entra en la carpeta del emulador y ejecuta su `.exe` (ya incluye `SDL3.dll`).
3. Carga el firmware desde la propia interfaz.

### ESP32-WROOM-32 (`esp32-wroom-32/esp32w.exe`)

- Al abrir muestra un **selector de firmware** con los `.elf` / `.bin` de su carpeta.
- Elige `Blink_copy.ino.elf` para el sketch Arduino real incluido.
- `EXAMINAR OTRA CARPETA` abre el dialogo del sistema.
- No carga nada automaticamente ni usa argumentos.
- GPIO34..39 son solo entrada y no copian GPIO2.

### ESP32-C3 (`esp32-c3/esp32.exe`)

- Pulsa `CARGAR .BIN/.ELF` y elige `led.ino.elf` o `led.ino.bin`.
- Si eliges un `.bin`, busca automaticamente el `.elf` hermano para recuperar simbolos.

### PIC16F84A (`pic16f84/pic16.exe`)

- Carga `led.hex`, `leds.hex` o `ports.hex`.
- Rechaza HEX de AVR (`Blink.ino.hex`).

### Arduino UNO R3 (`arduino-uno-r3/r3v1.exe`)

- Carga `Blink.ino.hex` (AVR).
- Rechaza HEX de PIC.

## Controles

| Tecla | Accion |
|---|---|
| `ESPACIO` | Run / Pause |
| `S` | Step (una instruccion) |
| `R` | Reset (recarga el firmware) |
| `T` | Cambiar velocidad |
| `B` | Breakpoint en el PC actual |
| `[` `]` | Mover el PC (C3/WROOM segun ancho de instruccion) |

Los botones `HIGH/LOW` y `DIR:I/O` de cada pad permiten cambiar manualmente el
nivel y la direccion de los GPIO de salida.

## Compilar

Requisitos en Windows 11 x64:

- MinGW-w64 con `g++` (los scripts usan `C:\MinGW\bin\g++.exe`).
- SDL3 de desarrollo (los scripts usan
  `C:\SDL3-devel-3.4.20-mingw\SDL3-3.4.20\x86_64-w64-mingw32`).

Desde la raiz del repositorio:

```bat
todo.bat                        :: compila los 4 emuladores, tests e ISA
esp32-c3\build.bat              :: ESP32-C3
esp32-wroom-32\build_esp32w.bat :: ESP32-WROOM-32
pic16f84\build_pic16.bat        :: PIC16F84A
arduino-uno-r3\build_r3.bat     :: Arduino UNO R3
```

Cada script compila dentro de su carpeta y deja el `.exe` junto a sus fuentes.

Si SDL3 o MinGW estan en otra ruta, edita la variable correspondiente al inicio
de cada `.bat`, o usa CMake desde la raiz:

```bat
cmake -S . -B build -DSDL3_ROOT="C:/ruta/a/SDL3"
cmake --build build
ctest --test-dir build
```

## Pruebas

```bat
todo.bat noPause                    :: compila todo y ejecuta la suite completa
esp32-c3\test.bat noPause           :: ESP32-C3
esp32-wroom-32\test_esp32w.bat      :: ESP32-WROOM-32 (incluye GPIO34..39 solo entrada)
pic16f84\test_pic16.bat noPause     :: PIC16F84A
arduino-uno-r3\test_r3.bat noPause  :: Arduino UNO R3
verify_isa.bat noPause              :: inmediatos RV32C contra Capstone
```

Resultado esperado: `TODO CORRECTO` y `RESULTADO FINAL: PASS`.

## Carpeta portable para otra PC

```bat
preparar_otra_pc.bat noPause
```

Junta una copia plana en `EMULADOR_PARA_OTRA_PC/` con los cuatro `.exe`,
`SDL3.dll`, los firmware de ejemplo y `LEEME.txt`. Esa carpeta se puede copiar a
otro Windows x64 sin instalar MinGW, Python ni SDL3.

## Estructura

```
README.md                    este archivo
LEEME.txt                    manual detallado en espanol
LICENSE                      licencia MIT
CMakeLists.txt               build alternativo con CMake/ctest
todo.bat                     compila y prueba los 4 emuladores
preparar_otra_pc.bat         genera la carpeta portable
verify_isa.bat / .py         verificacion RV32C contra Capstone

esp32-c3/                    ESP32-C3 (RISC-V RV32IMC)
  esp32.cpp, sim.h           nucleo + GUI
  esp32.exe, SDL3.dll        ejecutable listo para usar
  led.ino.elf / .bin         firmware Arduino de ejemplo
  build.bat, test.bat        compilacion y pruebas
  test_sim.cpp               pruebas headless del nucleo

esp32-wroom-32/              ESP32-WROOM-32 (Xtensa LX6)
  esp32w.cpp, esp32w_core.h  nucleo + GUI
  esp32w.exe, SDL3.dll       ejecutable listo para usar
  Blink_copy.ino.*           sketch Arduino real
  blink_gpio2.*              blink bare-metal (ELF/BIN y fuente .S)
  blink_gpio2_py.*           blink generado por Python (sin toolchain)
  blink_wroom_arduino.*      blink Arduino alternativo + sketch .ino
  build_esp32w.bat           compila la GUI
  build_firmware_esp32w.bat  ensambla el blink bare-metal
  build_arduino_wroom.bat    compila el sketch con arduino-cli
  test_esp32w.bat + .cpp     pruebas headless

pic16f84/                    PIC16F84A (14 bits)
  pic16.cpp                  nucleo + GUI
  pic16.exe, SDL3.dll        ejecutable listo para usar
  led.hex, leds.hex,
  ports.hex                  firmware de ejemplo
  build_pic16.bat            compilacion
  test_pic16.bat + .cpp      pruebas headless

arduino-uno-r3/              Arduino UNO R3 (AVR ATmega328P)
  r3v1.cpp                   nucleo + GUI
  r3v1.exe, SDL3.dll         ejecutable listo para usar
  Blink.ino.hex              firmware AVR de ejemplo
  build_r3.bat               compilacion
  test_r3.bat + .cpp         pruebas headless

extras/                      material auxiliar (no se compila)

docs/                        material de difusion
  DIFUSION.md                guia y textos para publicar
  vista-previa.png           tarjeta 1280x640 para redes
  generar_vista_previa.py    regenera la tarjeta con Pillow
```

## Notas y limitaciones

- Wi-Fi y BLE se detectan y se muestran como estado, pero no se emula la radio.
- UART, ADC, touch y PWM son simulados con valores simples.
- El objetivo es didactico: ejecutar firmware real, inspeccionar GPIO y depurar
  instruccion a instruccion.
- Cada carpeta incluye `SDL3.dll` para que el ejecutable funcione sin instalar nada.

## Difusion

En [`docs/DIFUSION.md`](docs/DIFUSION.md) hay una guia con textos listos para
Reddit, Hacker News, X/Twitter, LinkedIn y foros, ademas de la lista de temas
(topics) recomendada y el checklist de la release.

## Licencia

Distribuido bajo licencia **MIT**. Consulta el archivo [`LICENSE`](LICENSE) para
el texto completo.

Copyright (c) 2026 carlosenred.
