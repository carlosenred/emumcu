# emumcu

Emuladores de microcontroladores para **Windows x64**, escritos en C++17 con SDL3.
No requieren hardware: cargan el firmware real (`.elf` / `.bin` / `.hex`) y muestran
los pines, la UART, los perifericos y la ejecucion instruccion a instruccion.

## Emuladores incluidos

| Emulador | Ejecutable | Arquitectura | Firmware de ejemplo |
|---|---|---|---|
| ESP32-C3 | `esp32.exe` | RISC-V RV32IMC | `led.ino.elf` / `led.ino.bin` |
| ESP32-WROOM-32 | `esp32w.exe` | Xtensa LX6 (38 pines) | `Blink_copy.ino.elf` / `.bin` |
| PIC16F84A | `pic16.exe` | PIC16 (14 bits) | `led.hex`, `leds.hex`, `ports.hex` |
| Arduino UNO R3 | `r3v1.exe` | AVR ATmega328P | `Blink.ino.hex` |

> **No mezclar HEX:** los `.hex` de PIC no sirven para el Arduino R3 y viceversa.
> El emulador de PIC rechaza los HEX de AVR con un aviso.

## Uso rapido

1. Descarga o clona el repositorio.
2. Ejecuta el `.exe` del emulador que quieras (la carpeta ya incluye `SDL3.dll`).
3. Carga el firmware desde la propia interfaz.

### ESP32-WROOM-32 (`esp32w.exe`)

- Al abrir muestra un **selector de firmware** con los `.elf` / `.bin` de su carpeta.
- Elige `Blink_copy.ino.elf` para el sketch Arduino real incluido.
- `EXAMINAR OTRA CARPETA` abre el dialogo del sistema.
- No carga nada automaticamente ni usa argumentos.
- GPIO34..39 son solo entrada y no copian GPIO2.

### ESP32-C3 (`esp32.exe`)

- Pulsa `CARGAR .BIN/.ELF` y elige `led.ino.elf` o `led.ino.bin`.
- Si eliges un `.bin`, busca automaticamente el `.elf` hermano para recuperar simbolos.

### PIC16F84A (`pic16.exe`)

- Carga `led.hex`, `leds.hex` o `ports.hex`.
- Rechaza HEX de AVR (`Blink.ino.hex`).

### Arduino UNO R3 (`r3v1.exe`)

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

Scripts:

```bat
todo.bat          :: compila los 4 emuladores, ejecuta todos los tests y verifica ISA
build.bat         :: ESP32-C3
build_esp32w.bat  :: ESP32-WROOM-32
build_pic16.bat   :: PIC16F84A
build_r3.bat      :: Arduino UNO R3
```

Si SDL3 o MinGW estan en otra ruta, edita la variable correspondiente al inicio
de cada `.bat`, o usa CMake:

```bat
cmake -S . -B build -DSDL3_ROOT="C:/ruta/a/SDL3"
cmake --build build
ctest --test-dir build
```

## Pruebas

```bat
todo.bat noPause       :: compila todo y ejecuta la suite completa
test.bat noPause       :: ESP32-C3
test_esp32w.bat noPause:: ESP32-WROOM-32 (incluye GPIO34..39 solo entrada)
test_pic16.bat noPause :: PIC16F84A
test_r3.bat noPause    :: Arduino UNO R3
verify_isa.bat noPause :: inmediatos RV32C contra Capstone
```

Resultado esperado: `TODO CORRECTO` y `RESULTADO FINAL: PASS`.

## Carpeta portable para otra PC

```bat
preparar_otra_pc.bat noPause
```

Genera `EMULADOR_PARA_OTRA_PC/` con los cuatro `.exe`, `SDL3.dll`, los firmware de
ejemplo y `LEEME.txt`. Esa carpeta se puede copiar a otro Windows x64 sin instalar
MinGW, Python ni SDL3.

## Estructura

```
esp32.cpp / sim.h        ESP32-C3: nucleo RV32IMC + GUI
esp32w.cpp / esp32w_core.h ESP32-WROOM-32: nucleo Xtensa LX6 + GUI
pic16.cpp                PIC16F84A: nucleo + GUI
r3v1.cpp                 Arduino UNO R3: nucleo AVR + GUI
test_*.cpp               pruebas headless de cada nucleo
*.bat                    compilacion, pruebas y carpeta portable
LEEME.txt                manual detallado en espanol
Blink_copy.ino.*         firmware Arduino real para el WROOM-32
blink_gpio2.*            blink bare-metal del WROOM-32 (ELF/BIN y fuente .S)
blink_gpio2_py.*         blink generado por Python (sin toolchain)
blink_wroom_arduino.*    blink Arduino alternativo para el WROOM-32
led.ino.*                firmware Arduino de ejemplo para el C3
led/leds/ports.hex       firmware PIC16F84A
Blink.ino.hex            firmware AVR para el Arduino UNO R3
```

## Notas y limitaciones

- Wi-Fi y BLE se detectan y se muestran como estado, pero no se emula la radio.
- UART, ADC, touch y PWM son simulados con valores simples.
- El objetivo es didactico: ejecutar firmware real, inspeccionar GPIO y depurar
  instruccion a instruccion.
- Incluye `SDL3.dll` para que los ejecutables funcionen sin instalar dependencias.

## Licencia

Este repositorio no incluye todavia un archivo `LICENSE`. Si quieres publicarlo
como software libre, anade el que prefieras (por ejemplo MIT) y actualiza esta
seccion.
