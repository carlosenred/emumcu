// esp32w.cpp - GUI SDL3 para ESP-WROOM-32 (Xtensa LX6, modulo de 38 pines).
// Ejecuta el nucleo instruction a instruction desde esp32w_core.h.
#include <SDL3/SDL.h>

#include "esp32w_core.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

struct Esp32wDialogCtx {
    Esp32wSim* sim;
    std::string* status;
    bool* pickerOpen;
};

static bool loadFirmware(Esp32wSim& sim, std::string& status, const std::string& path) {
    if (sim.load(path)) {
        sim.runningSim = true;
        status = std::string("CARGADO: ") +
                 (sim.arduinoTrampoline ? "ARDUINO SETUP/LOOP (RTC)" : "ENTRADA DIRECTA");
        return true;
    }
    status = "ERROR: " + sim.lastError;
    return false;
}

static void SDLCALL onEsp32wFileSelected(void* userdata, const char* const* filelist, int filter) {
    (void)filter;
    auto* ctx = static_cast<Esp32wDialogCtx*>(userdata);
    if (!ctx || !ctx->sim || !ctx->status) return;
    if (filelist && filelist[0] && filelist[0][0] != '\0') {
        std::string path = filelist[0];
        if (loadFirmware(*ctx->sim, *ctx->status, path)) {
            if (ctx->pickerOpen) *ctx->pickerOpen = false;
        }
    } else {
        *ctx->status = "SELECCION CANCELADA.";
    }
}

static std::string lowerCopy(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

static std::string fileNameOf(const std::string& p) {
    size_t pos = p.find_last_of("\\/");
    return (pos == std::string::npos) ? p : p.substr(pos + 1);
}

static std::string formatSize(Uint64 bytes) {
    char b[32];
    if (bytes >= (1024ull * 1024ull))
        std::snprintf(b, sizeof(b), "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    else if (bytes >= 1024ull)
        std::snprintf(b, sizeof(b), "%.1f KB", static_cast<double>(bytes) / 1024.0);
    else
        std::snprintf(b, sizeof(b), "%llu B", static_cast<unsigned long long>(bytes));
    return b;
}

struct FirmwareEntry {
    std::string name;
    std::string path;
    Uint64 size = 0;
};

static std::vector<FirmwareEntry> scanFirmware(const std::string& base) {
    std::vector<FirmwareEntry> out;
    if (base.empty()) return out;
    int count = 0;
    char** names = SDL_GlobDirectory(base.c_str(), "*", SDL_GLOB_CASEINSENSITIVE, &count);
    if (!names) return out;
    for (int i = 0; i < count; ++i) {
        std::string n = names[i];
        size_t dot = n.find_last_of('.');
        std::string ext = (dot == std::string::npos) ? std::string() : lowerCopy(n.substr(dot));
        if (ext != ".elf" && ext != ".bin") continue;
        std::string p = base + n;
        SDL_PathInfo info;
        if (SDL_GetPathInfo(p.c_str(), &info) && info.type == SDL_PATHTYPE_FILE)
            out.push_back({n, p, info.size});
    }
    SDL_free(names);
    std::sort(out.begin(), out.end(), [](const FirmwareEntry& a, const FirmwareEntry& b) {
        bool ae = lowerCopy(a.name).size() >= 4 &&
                  lowerCopy(a.name).compare(lowerCopy(a.name).size() - 4, 4, ".elf") == 0;
        bool be = lowerCopy(b.name).size() >= 4 &&
                  lowerCopy(b.name).compare(lowerCopy(b.name).size() - 4, 4, ".elf") == 0;
        if (ae != be) return ae > be;  // primero los .elf (tienen simbolos)
        return lowerCopy(a.name) < lowerCopy(b.name);
    });
    return out;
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

static void drawText(SDL_Renderer* ren, const std::string& t, float x, float y, float s, Uint8 r, Uint8 g, Uint8 b) {
    SDL_SetRenderDrawColor(ren, r, g, b, 255);
    float cx = x;
    for (char ch : t) {
        if (ch >= 32 && ch <= 126) {
            const uint8_t* gph = FONT8X8[ch - 32];
            for (int row = 0; row < 8; ++row)
                for (int col = 0; col < 8; ++col)
                    if ((gph[row] >> (7 - col)) & 1) {
                        SDL_FRect px = {cx + col * s, y + row * s, s, s};
                        SDL_RenderFillRect(ren, &px);
                    }
        }
        cx += 8.0f * s;
    }
}

static void drawTextClipped(SDL_Renderer* ren, const std::string& t, float x, float y, float s,
                            Uint8 r, Uint8 g, Uint8 b, float maxWidth) {
    SDL_SetRenderDrawColor(ren, r, g, b, 255);
    float cx = x;
    float stop = x + maxWidth;
    for (char ch : t) {
        if (cx + 8.0f * s > stop) break;
        if (ch >= 32 && ch <= 126) {
            const uint8_t* gph = FONT8X8[ch - 32];
            for (int row = 0; row < 8; ++row)
                for (int col = 0; col < 8; ++col)
                    if ((gph[row] >> (7 - col)) & 1) {
                        SDL_FRect px = {cx + col * s, y + row * s, s, s};
                        SDL_RenderFillRect(ren, &px);
                    }
        }
        cx += 8.0f * s;
    }
}

static void drawTextRight(SDL_Renderer* ren, const std::string& t, float rightX, float y, float s,
                          Uint8 r, Uint8 g, Uint8 b) {
    float w = static_cast<float>(t.size()) * 8.0f * s;
    drawText(ren, t, rightX - w, y, s, r, g, b);
}

static void drawBox(SDL_Renderer* ren, float x, float y, float w, float h, Uint8 r, Uint8 g, Uint8 b) {
    SDL_FRect rect = {x, y, w, h};
    SDL_SetRenderDrawColor(ren, r, g, b, 255);
    SDL_RenderFillRect(ren, &rect);
}

static void drawOutline(SDL_Renderer* ren, float x, float y, float w, float h, Uint8 r, Uint8 g, Uint8 b) {
    SDL_FRect rect = {x, y, w, h};
    SDL_SetRenderDrawColor(ren, r, g, b, 255);
    SDL_RenderRect(ren, &rect);
}

static bool inside(const SDL_FRect& r, float x, float y) {
    return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
}

void printHelp() {
    std::printf("ESP32-WROOM-32 Emulator (Xtensa LX6)\n");
    std::printf("  esp32w.exe          abre el selector de firmware en pantalla\n");
    std::printf("  esp32w.exe --help   muestra esta ayuda\n");
    std::printf("  El firmware se elige SIEMPRE dentro de la app (lista o EXAMINAR).\n");
    std::printf("  .bin crudo: entry por defecto 0x400D0004 (blink_gpio2.bin usa 0x400D0008)\n");
    std::printf("  .bin ESP-IDF (Blink_copy.ino.bin): usa el .elf hermano para setup()/loop()\n");
    std::printf("  Teclas: SPC Run/Pause, S Step, R Reset, T Velocidad, B Breakpoint, [ ] mover PC\n");
}

int main(int argc, char** argv) {
    if (argc > 1 && (!std::strcmp(argv[1], "--help") || !std::strcmp(argv[1], "-h"))) {
        printHelp();
        return 0;
    }
    if (!SDL_Init(SDL_INIT_VIDEO)) return 1;

    int winW = 1280, winH = 760;
    SDL_Rect usable{};
    if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable)) {
        winW = std::min(winW, std::max(640, usable.w - 60));
        winH = std::min(winH, std::max(480, usable.h - 90));
    }
    SDL_Window* win = SDL_CreateWindow(
        "ESP32-WROOM-32 Emulator (Xtensa LX6, 38 pines, .BIN/.ELF)", winW, winH,
        SDL_WINDOW_RESIZABLE);
    if (!win) { SDL_Quit(); return 1; }
    SDL_SetWindowMinimumSize(win, 720, 430);
    if (usable.w > 0 && usable.h > 0)
        SDL_SetWindowPosition(win, usable.x + (usable.w - winW) / 2,
                              usable.y + (usable.h - winH) / 2);
    SDL_Renderer* ren = SDL_CreateRenderer(win, nullptr);
    if (!ren) { SDL_DestroyWindow(win); SDL_Quit(); return 1; }
    // Todo el dibujo usa 1280x760 logicos: SDL lo escala y centra solo, asi
    // no se sale de los margenes en pantallas pequenas o con escalado DPI.
    SDL_SetRenderLogicalPresentation(ren, 1280, 760, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    SDL_SetRenderVSync(ren, 1);

    Esp32wSim sim;
    sim.clockHz = 1'000'000.0;  // el blink de prueba esta calibrado a 1 MHz

    const char* rawBase = SDL_GetBasePath();
    std::string baseDir = rawBase ? rawBase : "";
    std::vector<FirmwareEntry> fwFiles = scanFirmware(baseDir);
    bool chooserOpen = true;
    int chooserScroll = 0;
    std::string status = fwFiles.empty()
                             ? "No hay .elf/.bin en la carpeta. Usa EXAMINAR OTRA CARPETA."
                             : "Elige un firmware de la lista para cargarlo.";
    Esp32wDialogCtx dialogCtx{&sim, &status, &chooserOpen};

    const SDL_FRect btnLoad  = {36.0f,  58.0f, 176.0f, 30.0f};
    const SDL_FRect btnRun   = {220.0f, 58.0f, 86.0f,  30.0f};
    const SDL_FRect btnStep  = {314.0f, 58.0f, 76.0f,  30.0f};
    const SDL_FRect btnReset = {398.0f, 58.0f, 86.0f,  30.0f};
    const SDL_FRect btnWifi  = {492.0f, 58.0f, 150.0f, 30.0f};
    const SDL_FRect btnBle   = {650.0f, 58.0f, 150.0f, 30.0f};

    const SDL_FRect chooserPanel  = {150.0f, 56.0f, 980.0f, 648.0f};
    const SDL_FRect chooserBrowse = {176.0f, 636.0f, 330.0f, 38.0f};
    const SDL_FRect chooserCancel = {524.0f, 636.0f, 190.0f, 38.0f};
    const float chooserRowsY = 150.0f;
    const float chooserRowH = 41.0f;
    const int chooserVisibleRows = 11;

    bool quit = false;
    float speed = 1.0f;
    bool bpEnabled = false, bpArmed = false;
    uint32_t bpAddr = 0;
    char line[200];
    SDL_Event e;

    while (!quit) {
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) { quit = true; continue; }
            if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_MOTION)
                SDL_ConvertEventToRenderCoordinates(ren, &e);

            if (e.type == SDL_EVENT_KEY_DOWN) {
                if (chooserOpen) {
                    int maxScroll = std::max(0, static_cast<int>(fwFiles.size()) - chooserVisibleRows);
                    if (e.key.key == SDLK_ESCAPE) chooserOpen = false;
                    else if (e.key.key == SDLK_DOWN) chooserScroll = std::min(maxScroll, chooserScroll + 1);
                    else if (e.key.key == SDLK_UP) chooserScroll = std::max(0, chooserScroll - 1);
                    continue;
                }
                if (e.key.key == SDLK_SPACE && !sim.loadedPath.empty())
                    sim.runningSim = !sim.runningSim;
                else if (e.key.key == SDLK_S && !sim.loadedPath.empty() && !sim.runningSim)
                    sim.step();
                else if (e.key.key == SDLK_R)
                    sim.reset();
                else if (e.key.key == SDLK_T)
                    speed = (speed >= 4.0f) ? 0.25f : speed * 2.0f;
                else if (e.key.key == SDLK_B && !sim.loadedPath.empty()) {
                    bpAddr = sim.core.pc;
                    bpEnabled = !bpEnabled;
                    bpArmed = false;
                } else if (e.key.key == SDLK_LEFTBRACKET) {
                    uint8_t b0 = sim.read8(sim.core.pc);
                    uint32_t len = (b0 & 0x8u) ? 2u : 3u;
                    sim.core.pc = (sim.core.pc >= len) ? (sim.core.pc - len) : 0u;
                } else if (e.key.key == SDLK_RIGHTBRACKET) {
                    uint8_t b0 = sim.read8(sim.core.pc);
                    sim.core.pc += (b0 & 0x8u) ? 2u : 3u;
                }
            } else if (e.type == SDL_EVENT_MOUSE_WHEEL) {
                if (chooserOpen) {
                    int maxScroll = std::max(0, static_cast<int>(fwFiles.size()) - chooserVisibleRows);
                    chooserScroll -= static_cast<int>(e.wheel.y);
                    chooserScroll = std::max(0, std::min(maxScroll, chooserScroll));
                }
            } else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT) {
                float mx = e.button.x, my = e.button.y;

                if (chooserOpen) {
                    bool selected = false;
                    for (int i = 0; i < chooserVisibleRows; ++i) {
                        float ry = chooserRowsY + i * chooserRowH;
                        if (mx < 176.0f || mx > 1104.0f || my < ry || my > ry + chooserRowH - 3.0f)
                            continue;
                        int idx = chooserScroll + i;
                        if (idx >= 0 && idx < static_cast<int>(fwFiles.size())) {
                            if (loadFirmware(sim, status, fwFiles[idx].path)) {
                                chooserOpen = false;
                                selected = true;
                            }
                        }
                        break;
                    }
                    if (selected) continue;
                    if (inside(chooserBrowse, mx, my)) {
                        SDL_DialogFileFilter filters[2] = {
                            {"Firmware ESP32-WROOM-32", "bin;elf"},
                            {"Todos los archivos", "*"}
                        };
                        SDL_ShowOpenFileDialog(onEsp32wFileSelected, &dialogCtx, win,
                                               filters, 2, baseDir.c_str(), false);
                    } else if (inside(chooserCancel, mx, my)) {
                        chooserOpen = false;
                        status = sim.loadedPath.empty()
                                     ? "Ningun firmware cargado. Pulsa CARGAR."
                                     : "Selector cerrado. Firmware actual conservado.";
                    }
                    continue;
                }

                if (inside(btnLoad, mx, my)) {
                    fwFiles = scanFirmware(baseDir);
                    chooserScroll = 0;
                    chooserOpen = true;
                } else if (inside(btnRun, mx, my)) {
                    if (!sim.loadedPath.empty()) sim.runningSim = !sim.runningSim;
                } else if (inside(btnStep, mx, my)) {
                    sim.runningSim = false;
                    sim.step();
                } else if (inside(btnReset, mx, my)) {
                    sim.reset();
                }

                for (int i = 0; i < 38; ++i) {
                    int col = i / 19, row = i % 19;
                    float rx = 36.0f + col * 392.0f;
                    float ry = 112.0f + row * 32.0f;
                    int pin = kEsp32wPins[i].number;
                    if (pin < 0 || !Esp32wSim::pinCanOutput(pin)) continue;
                    if (mx >= rx + 250.0f && mx <= rx + 294.0f && my >= ry + 4.0f && my <= ry + 24.0f) {
                        sim.setPinOutput(pin, !sim.pinOutputValue(pin));
                    } else if (mx >= rx + 310.0f && mx <= rx + 360.0f && my >= ry + 4.0f && my <= ry + 24.0f) {
                        sim.setPinDirection(pin, !sim.pinOutputEnabled(pin));
                    }
                }
            }
        }

        if (sim.runningSim && !sim.loadedPath.empty()) {
            int steps = static_cast<int>(20000.0f * speed);
            if (steps < 1) steps = 1;
            for (int i = 0; i < steps && sim.runningSim; ++i) {
                if (bpEnabled && sim.core.pc == bpAddr) {
                    if (bpArmed) {
                        sim.runningSim = false;
                        bpArmed = false;
                        char bpText[64];
                        std::snprintf(bpText, sizeof(bpText), "BREAKPOINT EN 0x%08X", bpAddr);
                        status = bpText;
                        break;
                    }
                    bpArmed = true;
                }
                sim.step();
            }
        }

        SDL_SetRenderDrawColor(ren, 16, 20, 26, 255);
        SDL_RenderClear(ren);

        drawBox(ren, 20, 20, 820, 720, 24, 29, 37);
        drawOutline(ren, 20, 20, 820, 720, 65, 80, 100);
        drawText(ren, "ESP32-WROOM-32 (XTENSA LX6) - 38 PINES", 36, 30, 1.15f, 120, 210, 255);

        drawBox(ren, btnLoad.x, btnLoad.y, btnLoad.w, btnLoad.h, 35, 125, 190);
        drawOutline(ren, btnLoad.x, btnLoad.y, btnLoad.w, btnLoad.h, 195, 225, 255);
        drawText(ren, "ELEGIR FIRMWARE", btnLoad.x + 8, btnLoad.y + 9, 1.15f, 255, 255, 255);
        drawBox(ren, btnRun.x, btnRun.y, btnRun.w, btnRun.h, 45, 145, 90);
        drawOutline(ren, btnRun.x, btnRun.y, btnRun.w, btnRun.h, 220, 240, 225);
        drawText(ren, sim.runningSim ? "PAUSE" : "RUN", btnRun.x + 20, btnRun.y + 9, 1.15f, 255, 255, 255);
        drawBox(ren, btnStep.x, btnStep.y, btnStep.w, btnStep.h, 60, 100, 160);
        drawOutline(ren, btnStep.x, btnStep.y, btnStep.w, btnStep.h, 220, 230, 255);
        drawText(ren, "STEP", btnStep.x + 18, btnStep.y + 9, 1.15f, 255, 255, 255);
        drawBox(ren, btnReset.x, btnReset.y, btnReset.w, btnReset.h, 180, 60, 60);
        drawOutline(ren, btnReset.x, btnReset.y, btnReset.w, btnReset.h, 240, 220, 220);
        drawText(ren, "RESET", btnReset.x + 18, btnReset.y + 9, 1.15f, 255, 255, 255);
        drawBox(ren, btnWifi.x, btnWifi.y, btnWifi.w, btnWifi.h,
                sim.wifiActive ? 35 : 65, sim.wifiActive ? 130 : 75, sim.wifiActive ? 195 : 90);
        drawOutline(ren, btnWifi.x, btnWifi.y, btnWifi.w, btnWifi.h, 200, 225, 255);
        drawText(ren, sim.wifiActive ? "WI-FI: ON (FW)" : "WI-FI: OFF (FW)", btnWifi.x + 12, btnWifi.y + 9, 1.1f, 255, 255, 255);
        drawBox(ren, btnBle.x, btnBle.y, btnBle.w, btnBle.h,
                sim.bleActive ? 95 : 65, sim.bleActive ? 65 : 75, sim.bleActive ? 185 : 90);
        drawOutline(ren, btnBle.x, btnBle.y, btnBle.w, btnBle.h, 225, 215, 255);
        drawText(ren, sim.bleActive ? "BLE: ON (FW)" : "BLE: OFF (FW)", btnBle.x + 12, btnBle.y + 9, 1.1f, 255, 255, 255);

        for (int i = 0; i < 38; ++i) {
            int col = i / 19, row = i % 19;
            float rx = 36.0f + col * 392.0f;
            float ry = 112.0f + row * 32.0f;
            int pin = kEsp32wPins[i].number;
            bool level = pin >= 0 && sim.gpioLevel[pin];
            drawBox(ren, rx, ry, 385.0f, 28.0f, 32, 38, 48);
            drawOutline(ren, rx, ry, 385.0f, 28.0f,
                        level ? 95 : 70, level ? 210 : 85, level ? 130 : 105);
            if (pin < 0) {
                std::snprintf(line, sizeof(line), "%2d  %-14s  (sin GPIO)", i + 1, kEsp32wPins[i].name);
                drawText(ren, line, rx + 8.0f, ry + 9.0f, 1.05f, 150, 165, 185);
                continue;
            }
            bool dirOut = sim.pinOutputEnabled(pin);
            std::snprintf(line, sizeof(line), "%2d  IO%02d %-11s %s", i + 1, pin,
                          kEsp32wPins[i].name, dirOut ? "OUT" : "IN ");
            drawText(ren, line, rx + 8.0f, ry + 9.0f, 1.05f, 230, 238, 248);
            drawBox(ren, rx + 250.0f, ry + 4.0f, 44.0f, 20.0f,
                    level ? 45 : 55, level ? 165 : 60, level ? 85 : 70);
            drawOutline(ren, rx + 250.0f, ry + 4.0f, 44.0f, 20.0f, 220, 230, 240);
            drawText(ren, level ? "HIGH" : "LOW", rx + 253.0f, ry + 9.0f, 0.95f, 255, 255, 255);
            drawBox(ren, rx + 310.0f, ry + 4.0f, 50.0f, 20.0f, 65, 85, 120);
            drawOutline(ren, rx + 310.0f, ry + 4.0f, 50.0f, 20.0f, 200, 215, 235);
            drawText(ren, dirOut ? "DIR:O" : "DIR:I", rx + 313.0f, ry + 9.0f, 0.95f, 255, 255, 255);
        }

        {
            size_t start = sim.serialOut.find_last_of('\n');
            start = (start == std::string::npos) ? 0u : start + 1u;
            if (sim.serialOut.size() - start > 45u) start = sim.serialOut.size() - 45u;
            std::snprintf(line, sizeof(line), "UART0: %s", sim.serialOut.substr(start).c_str());
            drawText(ren, line, 36, 720, 0.95f, 170, 215, 240);
        }

        drawBox(ren, 852, 20, 408, 720, 24, 29, 37);
        drawOutline(ren, 852, 20, 408, 720, 65, 80, 100);
        drawText(ren, "RADIOS Y EJECUCION", 868, 34, 1.35f, 255, 215, 110);

        drawBox(ren, 868, 68, 376, 100, 28, 35, 46);
        drawOutline(ren, 868, 68, 376, 100, sim.wifiActive ? 70 : 90, sim.wifiActive ? 195 : 95, sim.wifiActive ? 255 : 110);
        drawText(ren, sim.wifiActive ? "WI-FI 2.4GHz: ACTIVO (FW)" : "WI-FI 2.4GHz: INACTIVO (FW)", 880, 80, 1.2f,
                 sim.wifiActive ? 110 : 220, sim.wifiActive ? 235 : 120, sim.wifiActive ? 255 : 120);
        drawText(ren, sim.wifiDetected ? "Detectado por el firmware" : "No detectado en el firmware", 880, 108, 1.05f, 215, 225, 240);
        drawText(ren, "MMIO WiFi: 0x3FF4A000 (no modelado)", 880, 134, 0.95f, 155, 170, 190);

        drawBox(ren, 868, 180, 376, 100, 28, 35, 46);
        drawOutline(ren, 868, 180, 376, 100, sim.bleActive ? 165 : 90, sim.bleActive ? 115 : 95, sim.bleActive ? 255 : 110);
        drawText(ren, sim.bleActive ? "BLUETOOTH: ACTIVO (FW)" : "BLUETOOTH: INACTIVO (FW)", 880, 192, 1.2f,
                 sim.bleActive ? 195 : 220, sim.bleActive ? 145 : 120, sim.bleActive ? 255 : 120);
        drawText(ren, sim.bleDetected ? "Detectado por el firmware" : "No detectado en el firmware", 880, 220, 1.05f, 215, 225, 240);
        drawText(ren, "MMIO BLE: 0x3FF4B000 (no modelado)", 880, 246, 0.95f, 155, 170, 190);

        std::string file = sim.loadedPath.empty() ? "(ninguno)" : fileNameOf(sim.loadedPath);
        std::snprintf(line, sizeof(line), "ARCHIVO: %s", file.c_str());
        drawTextClipped(ren, line, 868, 298, 1.0f, 150, 230, 175, 376.0f);
        std::snprintf(line, sizeof(line), "ESTADO: %s", status.c_str());
        drawTextClipped(ren, line, 868, 320, 0.85f, 255, 215, 110, 376.0f);
        std::snprintf(line, sizeof(line), "CARGA: %s", sim.loadInfo.empty() ? "-" : sim.loadInfo.c_str());
        drawTextClipped(ren, line, 868, 342, 0.85f, 150, 230, 175, 376.0f);

        uint32_t op = sim.read8(sim.core.pc) |
                      (static_cast<uint32_t>(sim.read8(sim.core.pc + 1)) << 8) |
                      (static_cast<uint32_t>(sim.read8(sim.core.pc + 2)) << 16);
        std::snprintf(line, sizeof(line), "PC:0x%08X  INS:0x%06X", sim.core.pc, op);
        drawTextClipped(ren, line, 868, 356, 1.15f, 245, 220, 130, 376.0f);
        std::snprintf(line, sizeof(line), "CICLOS:%llu  TIEMPO:%.3f s",
                      static_cast<unsigned long long>(sim.core.cycles), sim.seconds());
        drawTextClipped(ren, line, 868, 380, 1.05f, 170, 230, 185, 376.0f);
        std::snprintf(line, sizeof(line), "a0:%08X a1:%08X a2:%08X a3:%08X",
                      sim.A(0), sim.A(1), sim.A(2), sim.A(3));
        drawTextClipped(ren, line, 868, 404, 1.0f, 180, 215, 245, 376.0f);
        std::snprintf(line, sizeof(line), "a4:%08X a5:%08X a6:%08X a7:%08X",
                      sim.A(4), sim.A(5), sim.A(6), sim.A(7));
        drawTextClipped(ren, line, 868, 426, 1.0f, 180, 215, 245, 376.0f);
        std::snprintf(line, sizeof(line), "WB:%u WS:%04X PS:%08X CALLINC:%u",
                      sim.core.windowbase & 15u, sim.core.windowstart & 0xFFFFu,
                      sim.core.ps, (sim.core.ps >> 16) & 3u);
        drawTextClipped(ren, line, 868, 448, 1.0f, 180, 215, 245, 376.0f);
        drawTextClipped(ren, sim.arduinoTrampoline
                                 ? "MODO: ARDUINO SETUP/LOOP (TRAMPOLIN RTC)"
                                 : "MODO: ENTRADA ELF/BIN DIRECTA",
                        868, 470, 0.95f, 150, 230, 175, 376.0f);

        drawTextClipped(ren, sim.runningSim ? "ESTADO: EJECUTANDO" : "ESTADO: DETENIDO", 868, 496, 1.3f,
                        sim.runningSim ? 110 : 255, sim.runningSim ? 235 : 180,
                        sim.runningSim ? 145 : 110, 376.0f);
        drawTextClipped(ren, "[SPC] Run/Pause  [S] Step  [R] Reset", 868, 532, 1.05f, 165, 180, 200, 376.0f);
        std::snprintf(line, sizeof(line), "[T] Velocidad x%.2f  [B] Breakpoint 0x%08X", speed, bpAddr);
        drawTextClipped(ren, line, 868, 554, 1.0f, 165, 180, 200, 376.0f);
        drawTextClipped(ren, "[ ] mueven PC segun ancho de instruccion", 868, 576, 1.0f, 165, 180, 200, 376.0f);
        std::snprintf(line, sizeof(line), "BP: %s   ERROR: %s", bpEnabled ? "ACTIVO" : "OFF",
                      sim.lastError.empty() ? "NINGUNO" : sim.lastError.c_str());
        drawTextClipped(ren, line, 868, 600, 0.9f, 255, 190, 130, 376.0f);
        if (sim.core.stopmsg[0]) {
            std::snprintf(line, sizeof(line), "CORE: %s", sim.core.stopmsg);
            drawTextClipped(ren, line, 868, 622, 0.85f, 255, 130, 130, 376.0f);
        }

        if (chooserOpen) {
            // Oscurece el fondo (semitransparente) para destacar el selector.
            SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
            SDL_FRect shade = {0, 0, 1280, 760};
            SDL_SetRenderDrawColor(ren, 0, 0, 0, 190);
            SDL_RenderFillRect(ren, &shade);
            SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE);
            drawBox(ren, chooserPanel.x, chooserPanel.y, chooserPanel.w, chooserPanel.h, 28, 34, 45);
            drawOutline(ren, chooserPanel.x, chooserPanel.y, chooserPanel.w, chooserPanel.h, 110, 170, 230);
            drawText(ren, "SELECCIONA EL FIRMWARE", chooserPanel.x + 26, chooserPanel.y + 18, 1.6f,
                     130, 215, 255);
            drawTextClipped(ren, "Carpeta: " + baseDir, chooserPanel.x + 26, chooserPanel.y + 52,
                            0.9f, 165, 185, 210, chooserPanel.w - 52);
            drawTextClipped(ren, "Solo .elf / .bin. Los .elf conservan simbolos; los .bin ESP-IDF",
                            chooserPanel.x + 26, chooserPanel.y + 72, 0.8f, 155, 170, 190,
                            chooserPanel.w - 52);
            drawTextClipped(ren, "usan su .elf hermano. Rueda del raton o flechas para desplazar.",
                            chooserPanel.x + 26, chooserPanel.y + 88, 0.8f, 155, 170, 190,
                            chooserPanel.w - 52);

            for (int i = 0; i < chooserVisibleRows; ++i) {
                int idx = chooserScroll + i;
                float ry = chooserRowsY + i * chooserRowH;
                if (idx < 0 || idx >= static_cast<int>(fwFiles.size())) continue;
                const FirmwareEntry& fw = fwFiles[idx];
                bool elf = lowerCopy(fw.name).size() >= 4 &&
                           lowerCopy(fw.name).compare(lowerCopy(fw.name).size() - 4, 4, ".elf") == 0;
                drawBox(ren, 176.0f, ry, 928.0f, chooserRowH - 3.0f,
                        elf ? 34 : 30, elf ? 44 : 38, elf ? 60 : 50);
                drawOutline(ren, 176.0f, ry, 928.0f, chooserRowH - 3.0f,
                            elf ? 95 : 80, elf ? 165 : 120, elf ? 225 : 165);
                drawTextClipped(ren, fw.name, 190.0f, ry + 12.0f, 1.05f,
                                elf ? 185 : 225, elf ? 235 : 228, elf ? 255 : 235, 700.0f);
                drawTextRight(ren, formatSize(fw.size), 1090.0f, ry + 12.0f, 0.95f, 150, 185, 215);
                drawText(ren, elf ? "ELF" : "BIN", 1040.0f, ry + 12.0f, 0.95f,
                         elf ? 120 : 235, elf ? 220 : 190, elf ? 255 : 120);
            }
            if (fwFiles.empty()) {
                drawTextClipped(ren, "No se encontraron .elf/.bin en esta carpeta.",
                                190.0f, chooserRowsY + 20.0f, 1.1f, 255, 190, 130, 900.0f);
            }

            drawBox(ren, chooserBrowse.x, chooserBrowse.y, chooserBrowse.w, chooserBrowse.h, 35, 125, 190);
            drawOutline(ren, chooserBrowse.x, chooserBrowse.y, chooserBrowse.w, chooserBrowse.h, 195, 225, 255);
            drawText(ren, "EXAMINAR OTRA CARPETA", chooserBrowse.x + 12, chooserBrowse.y + 11, 1.0f,
                     255, 255, 255);
            drawBox(ren, chooserCancel.x, chooserCancel.y, chooserCancel.w, chooserCancel.h, 110, 60, 60);
            drawOutline(ren, chooserCancel.x, chooserCancel.y, chooserCancel.w, chooserCancel.h, 240, 200, 200);
            drawText(ren, "CANCELAR", chooserCancel.x + 34, chooserCancel.y + 11, 1.05f, 255, 255, 255);
            drawTextClipped(ren, status, 740.0f, 646.0f, 0.85f, 255, 215, 110, 380.0f);
        }

        SDL_RenderPresent(ren);
    }

    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
