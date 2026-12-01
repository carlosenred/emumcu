#include <SDL3/SDL.h>
#include "sim.h"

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
                else if (e.key.key == SDLK_T) {
                    esp.simSpeed = (esp.simSpeed >= 4.0f) ? 0.25f : esp.simSpeed * 2.0f;
                }
                else if (e.key.key == SDLK_B && esp.programLoaded) {
                    esp.breakpointAddr = esp.pc;
                    esp.breakpointEnabled = !esp.breakpointEnabled;
                    esp.breakpointArmed = false;
                }
                else if (e.key.key == SDLK_LEFTBRACKET) esp.pc = (esp.pc >= 2u) ? (esp.pc - 2u) : 0u;
                else if (e.key.key == SDLK_RIGHTBRACKET) esp.pc += 2u;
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
            int steps = static_cast<int>(4000.0f * esp.simSpeed);
            if (steps < 1) steps = 1;
            for (int i = 0; i < steps && esp.runningSim; ++i) {
                if (esp.breakpointEnabled && esp.pc == esp.breakpointAddr) {
                    if (esp.breakpointArmed) {
                        esp.runningSim = false;
                        esp.breakpointArmed = false;
                        char bpMsg[96];
                        std::snprintf(bpMsg, sizeof(bpMsg), "BREAKPOINT EN 0x%08X", esp.pc);
                        esp.statusMsg = bpMsg;
                        break;
                    }
                    esp.breakpointArmed = true;
                }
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
        drawText(ren, esp.wifiEnabled ? "WI-FI: ON (FW)" : "WI-FI: OFF (FW)", btnWifi.x + 12, btnWifi.y + 9, 1.15f, 255, 255, 255);

        drawBox(ren, btnBle.x, btnBle.y, btnBle.w, btnBle.h, esp.bleEnabled ? 95 : 65, esp.bleEnabled ? 65 : 75, esp.bleEnabled ? 185 : 90);
        drawOutline(ren, btnBle.x, btnBle.y, btnBle.w, btnBle.h, 225, 215, 255);
        drawText(ren, esp.bleEnabled ? "BLE: ON (FW)" : "BLE: OFF (FW)", btnBle.x + 14, btnBle.y + 9, 1.15f, 255, 255, 255);

        char lineBuf[160];
        for (int i = 0; i < 22; ++i) {
            int col = i / 11;
            int row = i % 11;
            float rx = 36.0f + col * 365.0f;
            float ry = 122.0f + row * 42.0f;

            drawBox(ren, rx, ry, 345.0f, 34.0f, 32, 38, 48);
            drawOutline(ren, rx, ry, 345.0f, 34.0f, esp.pins[i].level ? 95 : 70, esp.pins[i].level ? 210 : 85, esp.pins[i].level ? 130 : 105);

            std::snprintf(lineBuf, sizeof(lineBuf), "IO%02d", esp.pins[i].num);
            drawText(ren, lineBuf, rx + 8.0f, ry + 11.0f, 1.15f, 230, 238, 248);

            drawBox(ren, rx + 220.0f, ry + 6.0f, 45.0f, 22.0f,
                    esp.pins[i].level ? 45 : 55, esp.pins[i].level ? 165 : 60, esp.pins[i].level ? 85 : 70);
            drawOutline(ren, rx + 220.0f, ry + 6.0f, 45.0f, 22.0f, 220, 230, 240);
            drawText(ren, esp.pins[i].level ? "HIGH" : "LOW ", rx + 226.0f, ry + 12.0f, 1.05f, 255, 255, 255);

            drawBox(ren, rx + 272.0f, ry + 6.0f, 50.0f, 22.0f, 65, 85, 120);
            drawOutline(ren, rx + 272.0f, ry + 6.0f, 50.0f, 22.0f, 200, 215, 235);
            drawText(ren, esp.pins[i].dirOut ? "DIR:O" : "DIR:I", rx + 277.0f, ry + 12.0f, 1.05f, 255, 255, 255);
        }

        {
            size_t start = esp.uartOutput.find_last_of('\n');
            start = (start == std::string::npos) ? 0u : start + 1u;
            if (esp.uartOutput.size() - start > 40u) start = esp.uartOutput.size() - 40u;
            std::snprintf(lineBuf, sizeof(lineBuf), "UART: %s",
                          esp.uartOutput.substr(start).c_str());
            drawText(ren, lineBuf, 36, 578, 0.9f, 170, 215, 240);
        }
        if (esp.mmioLogCount > 0) {
            std::snprintf(lineBuf, sizeof(lineBuf), "IRQ:%u  ULT.MMIO: %s",
                          esp.timerIrqCount, esp.mmioLog[esp.mmioLogCount - 1]);
        } else {
            std::snprintf(lineBuf, sizeof(lineBuf), "IRQ:%u  TIMER ALARM:%llu",
                          esp.timerIrqCount,
                          static_cast<unsigned long long>(esp.timerAlarmTicks));
        }
        drawText(ren, lineBuf, 36, 596, 0.9f, 150, 180, 210);

        drawBox(ren, 796, 20, 364, 600, 24, 29, 37);
        drawOutline(ren, 796, 20, 364, 600, 65, 80, 100);
        drawText(ren, "RADIOS Y EJECUCION", 812, 34, 1.35f, 255, 215, 110);

        drawBox(ren, 812, 68, 332, 105, 28, 35, 46);
        drawOutline(ren, 812, 68, 332, 105, esp.wifiEnabled ? 70 : 90, esp.wifiEnabled ? 195 : 95, esp.wifiEnabled ? 255 : 110);
        drawText(ren, esp.wifiEnabled ? "WI-FI 2.4GHz: ACTIVO (AUTO)" : "WI-FI 2.4GHz: INACTIVO (AUTO)", 824, 80, 1.25f,
                 esp.wifiEnabled ? 110 : 220, esp.wifiEnabled ? 235 : 120, esp.wifiEnabled ? 255 : 120);
        drawText(ren, esp.getWifiModeText(), 824, 106, 1.1f, 215, 225, 240);
        drawText(ren, "MMIO: 0x60008000", 824, 132, 1.05f, 155, 170, 190);

        drawBox(ren, 812, 184, 332, 105, 28, 35, 46);
        drawOutline(ren, 812, 184, 332, 105, esp.bleEnabled ? 165 : 90, esp.bleEnabled ? 115 : 95, esp.bleEnabled ? 255 : 110);
        drawText(ren, esp.bleEnabled ? "BLUETOOTH LE: ACTIVO (AUTO)" : "BLUETOOTH LE: INACTIVO (AUTO)", 824, 196, 1.25f,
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
        std::snprintf(lineBuf, sizeof(lineBuf), "SP:0x%08X RA:0x%08X A0:0x%08X",
                      esp.regs[2], esp.regs[1], esp.regs[10]);
        drawText(ren, lineBuf, 812, 414, 1.05f, 180, 215, 245);
        std::snprintf(lineBuf, sizeof(lineBuf), "A1:0x%08X OMIT:%llu",
                      esp.regs[11], static_cast<unsigned long long>(esp.skippedOps));
        drawText(ren, lineBuf, 812, 430, 1.05f, 180, 215, 245);

        drawText(ren, esp.runningSim ? "ESTADO: EJECUTANDO" : "ESTADO: DETENIDO", 812, 448, 1.3f,
                 esp.runningSim ? 110 : 255, esp.runningSim ? 235 : 180, esp.runningSim ? 145 : 110);
        drawText(ren, "[SPC] Run/Pause  [S] Step  [R] Reset", 812, 484, 1.05f, 165, 180, 200);
        std::snprintf(lineBuf, sizeof(lineBuf), "[T] Velocidad x%.2f  [B] Breakpoint", esp.simSpeed);
        drawText(ren, lineBuf, 812, 502, 1.05f, 165, 180, 200);
        std::snprintf(lineBuf, sizeof(lineBuf), "Wi-Fi/BLE: AUTOMATICOS (FW)  BP:0x%08X", esp.breakpointAddr);
        drawText(ren, lineBuf, 812, 520, 1.05f, 165, 180, 200);

        std::snprintf(lineBuf, sizeof(lineBuf), "VEL: x%.2f  BP: %s",
                      esp.simSpeed, esp.breakpointEnabled ? "ACTIVO" : "OFF");
        drawText(ren, lineBuf, 812, 550, 1.05f, 255, 215, 110);
        if (esp.skipLogCount > 0) {
            std::snprintf(lineBuf, sizeof(lineBuf), "ERR: %s", esp.skipLog[esp.skipLogCount - 1]);
            drawText(ren, lineBuf, 812, 566, 0.9f, 255, 130, 130);
        } else {
            drawText(ren, "SIN ERRORES DE DECODIFICACION", 812, 566, 0.9f, 120, 220, 150);
        }

        SDL_RenderPresent(ren);
    }

    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}