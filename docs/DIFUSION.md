# Difusion

Guia practica para dar a conocer **emumcu** y textos listos para copiar y pegar.

- Repositorio: <https://github.com/carlosenred/emumcu>
- Tarjeta para redes: [`docs/vista-previa.png`](vista-previa.png) (1280x640)
- Licencia: MIT · Windows x64 · sin instalar nada

---

## 1. Preparar el repositorio (una sola vez)

En la pagina del repo, con sesion iniciada:

1. **About** (engranaje arriba a la derecha):
   - Description:
     `Emuladores de ESP32-C3, ESP32-WROOM-32, PIC16F84A y Arduino UNO R3 en C++17+SDL3 para Windows.`
   - Website: dejala vacia o pon el README.
   - Topics (pega uno por uno):
     `esp32`, `esp32-c3`, `esp32-wroom`, `xtensa`, `riscv`, `pic16f84`, `avr`,
     `atmega328p`, `emulator`, `simulator`, `sdl3`, `cpp17`, `arduino`, `reverse-engineering`
2. **Settings → Social preview**: sube `docs/vista-previa.png`.
   Asi los enlaces en Reddit/X/Discord muestran una tarjeta linda.
3. **Releases → Draft a new release**:
   - Tag: `v1.0.0` (crear el tag al publicar)
   - Titulo: `emumcu v1.0.0 - Windows x64`
   - Adjunta el ZIP portable `emumcu-v1.0.0-win64.zip`
     (se genera con `preparar_otra_pc.bat` y se comprime la carpeta resultante).
   - Descripcion: pega la seccion "Release notes" de abajo.
   Asi las descargas quedan contadas en la release.

---

## 2. Release notes (copiar y pegar)

```markdown
Primera version publica de emumcu: cuatro emuladores de microcontroladores
para Windows x64, en C++17 + SDL3, con el firmware real.

Incluye:
- ESP32-C3 (RISC-V RV32IMC) - esp32.exe
- ESP32-WROOM-32 (Xtensa LX6, 38 pines) - esp32w.exe
- PIC16F84A (PIC16, 14 bits) - pic16.exe
- Arduino UNO R3 (AVR ATmega328P) - r3v1.exe

Cada emulador trae su firmware de ejemplo, su GUI y SDL3.dll: descomprime y
ejecuta, sin instalar nada.

Ideal para aprender como un microcontrolador ejecuta instrucciones, ver los
GPIO en vivo y depurar paso a paso. No es ciclo-exacto: el objetivo es
didactico.

Windows x64 - Licencia MIT - https://github.com/carlosenred/emumcu
```

---

## 3. Textos listos para publicar

### 3.1 Reddit (ingles) - r/esp32, r/arduino, r/embedded, r/cpp

Titulo:
```
I built 4 MCU emulators (ESP32-C3, ESP32-WROOM-32, PIC16F84A, Arduino UNO R3) that run real firmware
```

Cuerpo:
```
Hi! I've been working on emumcu, a small educational emulator suite written in
C++17 + SDL3 for Windows x64. It doesn't need real hardware: you load the actual
.elf / .bin / .hex and watch the pins, UART and step-by-step execution.

What's inside:
- ESP32-C3: RISC-V RV32IMC core, 22 GPIOs, Wi-Fi/BLE flags detected from firmware
- ESP32-WROOM-32: Xtensa LX6, 38 pins, in-app firmware picker
- PIC16F84A: PIC16 core with LEDs/ports examples
- Arduino UNO R3: AVR ATmega328P, runs Blink.ino.hex

Each folder is self-contained (exe + SDL3.dll + example firmware), so you can
just download and run. It's not cycle-accurate: the goal is to make it easy to
see what firmware actually does, instruction by instruction.

Repo (MIT): https://github.com/carlosenred/emumcu

Feedback and bug reports are very welcome, especially weird firmware that
doesn't run yet.
```

> Nota: en r/esp32 y r/arduino revisa las reglas de autopromocion y responde
> siempre los comentarios; si publicas en varios subs el mismo dia, cambia el
> texto para no parecer spam.

### 3.2 Reddit / foros (espanol)

Titulo:
```
Hice 4 emuladores de microcontroladores (ESP32-C3, ESP32-WROOM-32, PIC16F84A y Arduino UNO R3)
```

Cuerpo:
```
Hola, comparto emumcu: una suite de emuladores didacticos en C++17 + SDL3 para
Windows x64. No hace falta hardware: cargas el firmware real (.elf/.bin/.hex) y
ves los pines, la UART y la ejecucion instruccion a instruccion.

Incluye:
- ESP32-C3 (RISC-V RV32IMC, 22 GPIO)
- ESP32-WROOM-32 (Xtensa LX6, 38 pines, selector de firmware dentro de la app)
- PIC16F84A (PIC16 de 14 bits)
- Arduino UNO R3 (AVR ATmega328P, corre Blink.ino.hex)

Cada emulador viene en su carpeta con su .exe, SDL3.dll y firmware de ejemplo:
descargas, descomprimes y ejecutas.

No es ciclo-exacto; la idea es aprender viendo como se ejecuta el firmware.
Licencia MIT. Repo: https://github.com/carlosenred/emumcu

Se agradecen pruebas, reportes de fallos y firmware raro que no arranque.
```

### 3.3 Hacker News (Show HN)

Titulo:
```
Show HN: Educational MCU emulators (ESP32, PIC16, AVR) that run real firmware
```

Primer comentario (ponlo tu mismo despues de enviar):
```
Author here. I built this to understand how firmware really executes on each
architecture, and to have a tiny alternative to full hardware debugging.

- Rust? No: C++17 + SDL3, ~9k lines total for the four cores.
- Each core is a separate header; the GUIs are thin SDL layers.
- The WROOM-32 core had a fun bug: GPIO34 mirrored GPIO2 because of an
  undefined 32-bit shift (pin >= 32 wraps to pin & 31 on x86). Fixed with
  separate high registers and a regression test.

Not cycle-accurate by design. Repo: https://github.com/carlosenred/emumcu
Happy to answer questions about the decoders or the MMIO models.
```

### 3.4 X / Twitter / Mastodon

```
Emuladores de ESP32-C3, ESP32-WROOM-32, PIC16F84A y Arduino UNO R3 en C++/SDL3
para Windows: cargas el firmware real y ves los pines y la ejecucion
instruccion a instruccion.

Descarga y ejecuta, sin instalar nada. MIT.

https://github.com/carlosenred/emumcu
```

Hilo corto (opcional):
```
1/ Cuatro nucleos escritos a mano: RISC-V RV32IMC, Xtensa LX6, PIC16 y AVR.
   Cada uno con su GUI en SDL3 y tests headless.

2/ El de WROOM-32 simula los 38 pines del modulo. GPIO34-39 son solo entrada,
   como en el chip real.

3/ Bonus: un bug clasico de C++ (desplazamiento de 32 bits indefinido) hacia
   que GPIO34 copiara GPIO2. Ahora hay test de regresion.

4/ https://github.com/carlosenred/emumcu
```

### 3.5 LinkedIn

```
Comparto un proyecto personal: emumcu, una suite de emuladores de
microcontroladores para Windows (C++17 + SDL3).

Permite cargar el firmware real de un ESP32-C3, ESP32-WROOM-32, PIC16F84A o
Arduino UNO R3 y observar la ejecucion instruccion a instruccion, los GPIO, la
UART y los perifericos simulados.

El objetivo es didactico: entender que hace el firmware por dentro sin necesidad
de hardware. Cada emulador es autocontenido y se ejecuta sin instalar
dependencias.

Codigo abierto (MIT): https://github.com/carlosenred/emumcu
```

---

## 4. Donde publicar (orden sugerido)

1. **GitHub Release v1.0.0** (para tener descargas contadas).
2. **r/esp32** y **r/arduino** (publico tecnico y activo).
3. **r/embedded** (enfoque mas profesional) y **r/cpp** (el codigo).
4. **Hacker News** (`Show HN`, martes/miercoles por la manana, hora del Este).
5. **X/Twitter** y **LinkedIn**.
6. Foros en espanol: Arduino, electronica, comunidades de ESP32.
7. **Awesome lists** (PRs): busca `awesome-emulators`, `awesome-esp32`,
   `awesome-arduino` y propone el enlace.

## 5. Consejos para que funcione

- Publica el **mismo dia** que la release, asi el enlace ya esta listo.
- Incluye **una imagen** (`docs/vista-previa.png`) y, si puedes, una captura de
  la GUI con GPIO2 parpadeando.
- Responde **todos** los comentarios el primer dia: es lo que mas mueve el post.
- No pidas estrellas: pide **pruebas y reportes de fallos**.
- Si alguien reporta un firmware que no corre, abre un **issue** y arreglalo:
  cada issue resuelto es contenido nuevo para volver a publicar.
- Mide: **Insights → Traffic** (14 dias) y **Releases → Downloads**.
