// Splatfest Installer: puts the Splatfest mod, NoHash and SDCafiine on the SD card.
#include <SDL.h>
#include <SDL_ttf.h>
#include <cmath>
#include <map>
#include "core.h"
#ifdef __WIIU__
#include <coreinit/launch.h>
#include <coreinit/systeminfo.h>
#include <coreinit/mcp.h>
#include <coreinit/userconfig.h>
#include <nn/ac.h>
#include <sysapp/launch.h>
#include <vpad/input.h>
#include <whb/proc.h>
#endif

enum Screen { HOME, ENVS, REGION, CONFIRM, WORKING, DONE, FAILED };
static const int SCREEN_NONE = -1;
enum { UP = 1, DOWN = 2, A = 4, B = 8 };

static SDL_Renderer *R;
static string SD = "fs:/vol/external01", CONTENT = "/vol/content/";
static Screen screen = HOME;
static vector<string> envs;
static bool have[3];                 // game versions installed on the console
static int envSel, region, row, frame;
static int step, steps; static double done; static string stepName, error;
static vector<string> report;
static vector<SDL_Rect> buttons;     // touch targets of the current screen, in row order
static SDL_Rect backButton;

static const SDL_Color BG{24, 16, 40, 255}, PANEL{44, 32, 70, 255}, PINK{255, 62, 150, 255}, LIME{190, 255, 50, 255},
                       WHITE{255, 255, 255, 255}, GREY{170, 160, 195, 255}, DARK{20, 14, 32, 255}, ORANGE{255, 160, 40, 255};

static void color(SDL_Color c) { SDL_SetRenderDrawColor(R, c.r, c.g, c.b, c.a); }
static void disc(int cx, int cy, int r, SDL_Color c) {
    color(c);
    for (int y = -r; y <= r; y++) { int x = (int)std::sqrt((double)r * r - y * y); SDL_RenderDrawLine(R, cx - x, cy + y, cx + x, cy + y); }
}
static void box(SDL_Rect b, SDL_Color c, int r = 18) {
    color(c);
    for (int y = 0; y < b.h; y++) {
        int d = std::min(y, b.h - 1 - y), in = d < r ? r - (int)std::sqrt((double)r * r - (r - d) * (r - d)) : 0;
        SDL_RenderDrawLine(R, b.x + in, b.y + y, b.x + b.w - 1 - in, b.y + y);
    }
}
static void splat(int x, int y, int r, SDL_Color c) {   // a blob of ink: a disc, bumps around it and a few drops
    disc(x, y, r, c);
    for (int i = 0; i < 9; i++) {
        double a = i * 0.698 + x, k = 0.82 + 0.3 * std::fabs(std::sin(i * 2.7 + y));
        disc(x + std::cos(a) * r * k, y + std::sin(a) * r * k, r / 4 + (i % 3) * r / 16, c);
        if (i % 3 == 0) disc(x + std::cos(a) * r * 1.55, y + std::sin(a) * r * 1.55, r / 11, c);
    }
}

static TTF_Font *font(int size) {
    static std::map<int, TTF_Font *> cache;
    TTF_Font *&f = cache[size];
    if (!f) f = TTF_OpenFont((CONTENT + "font.otf").c_str(), size);
    return f;
}
// align: 0 left, 1 centre, 2 right
static void text(const string &s, int x, int y, int size, SDL_Color c, int align = 0) {
    if (s.empty() || !font(size)) return;
    SDL_Surface *f = TTF_RenderUTF8_Blended(font(size), s.c_str(), c);
    if (!f) return;
    SDL_Texture *t = SDL_CreateTextureFromSurface(R, f);
    SDL_Rect d{x - align * f->w / 2, y - size / 4, f->w, f->h};   // the Splatoon font sits low in its line
    SDL_RenderCopy(R, t, nullptr, &d);
    SDL_DestroyTexture(t); SDL_FreeSurface(f);
}

static void button(SDL_Rect b, const string &label, const string &sub, bool selected, const string &tag = "", SDL_Color tagColor = LIME) {
    if (selected) box({b.x - 5, b.y - 5, b.w + 10, b.h + 10}, LIME, 23);
    box(b, selected ? PINK : PANEL);
    if (sub.empty()) text(label, b.x + b.w / 2, b.y + b.h / 2 - 20, 34, WHITE, 1);
    else text(label, b.x + 30, b.y + 12, 34, WHITE);
    text(sub, b.x + 30, b.y + 58, 20, selected ? WHITE : GREY);
    if (!tag.empty()) text(tag, b.x + b.w - 30, b.y + b.h / 2 - 14, 22, selected ? WHITE : tagColor, 2);
    buttons.push_back(b);
}

static string envName() { return envs.empty() ? "" : envs[envSel]; }

static void header(const string &title, const string &sub) {
    text("SPLATFEST", 56, 26, 58, PINK);
    text("INSTALLER", 56 + 330, 26, 58, LIME);
    text(title, 56, 122, 36, WHITE);
    text(sub, 56, 172, 22, GREY);
}
static void footer(const string &a, const string &b) {
    box({0, 660, 1280, 60}, DARK, 0);
    if (!a.empty()) { disc(70, 690, 18, LIME); text("A", 70, 675, 24, DARK, 1); text(a, 100, 676, 24, WHITE); }
    if (!b.empty()) { disc(1000, 690, 18, PINK); text("B", 1000, 675, 24, WHITE, 1); text(b, 1030, 676, 24, WHITE); backButton = {970, 660, 310, 60}; }
}

static void draw() {
    buttons.clear(); backButton = {0, 0, 0, 0};
    color(BG); SDL_RenderClear(R);
    splat(1190, 70, 110, PINK); splat(1085, 30, 46, LIME); splat(30, 640, 60, {70, 45, 110, 255});

    if (screen == HOME) {
        header(L("Prépare ta console pour le Splatfest !", "Get your console ready for the Splatfest!"), L("L'appli installe le mod et les plugins qu'il lui faut sur ta carte SD.", "This app installs the mod and the plugins it needs on your SD card."));
        box({56, 230, 1168, 270}, PANEL);
        text(L("Ce qui va être installé", "What will be installed"), 90, 248, 28, LIME);
        const char *info[][2] = {{L("Le mod du Splatfest", "The Splatfest mod"), MOD_NAME}, {L("Le plugin NoHash", "The NoHash plugin"), L("nécessaire pour que le jeu accepte le mod", "needed for the game to accept the mod")},
                                 {L("Le plugin SDCafiine", "The SDCafiine plugin"), L("seulement s'il manque : il charge le mod", "only if missing: it loads the mod")}};
        for (int i = 0; i < 3; i++) { disc(102, 320 + i * 56, 9, PINK); text(info[i][0], 126, 303 + i * 56, 28, WHITE); text(info[i][1], 540, 308 + i * 56, 22, GREY); }
        if (envs.empty()) {
            text(L("Aucun environnement Aroma trouvé sur la carte SD.", "No Aroma environment found on the SD card."), 640, 545, 30, ORANGE, 1);
            text(L("Installe Aroma (aroma.foryour.cafe), puis relance l'appli.", "Install Aroma (aroma.foryour.cafe), then start the app again."), 640, 590, 22, GREY, 1);
            footer("", L("Quitter", "Quit"));
        } else {
            button({390, 540, 500, 84}, L("Commencer", "Start"), "", true);
            footer(L("Commencer", "Start"), L("Quitter", "Quit"));
        }
    } else if (screen == ENVS) {
        header(L("Quel environnement Aroma ?", "Which Aroma environment?"), L("Choisis celui avec lequel tu lances ta console. Dossier : sd:/wiiu/environments/", "Pick the one your console boots with. Folder: sd:/wiiu/environments/"));
        int first = std::max(0, std::min(row - 2, (int)envs.size() - 4));
        for (int i = 0; i < first; i++) buttons.push_back({0, 0, 0, 0});
        for (int i = first; i < (int)envs.size() && i < first + 4; i++) {
            bool s = present(SD, envs[i], SDCAFIINE), n = present(SD, envs[i], NOHASH);
            button({56, 216 + (i - first) * 106, 1168, 92}, envs[i], string(L("SDCafiine : ", "SDCafiine: ")) + (s ? L("présent", "found") : L("absent", "missing")) + L("     NoHash : ", "     NoHash: ") + (n ? L("présent", "found") : L("absent", "missing")), i == row);
        }
        footer(L("Choisir", "Choose"), L("Retour", "Back"));
    } else if (screen == REGION) {
        header(L("Quelle version de Splatoon ?", "Which version of Splatoon?"), L("En cas de doute, prends celle marquée « jeu détecté ».", "Not sure? Take the one marked “game detected”."));
        for (int i = 0; i < 3; i++) {
            string tag = modInstalled(SD, i) ? L("mod déjà installé", "mod already installed") : have[i] ? L("jeu détecté", "game detected") : "";
            button({56, 216 + i * 120, 1168, 100}, i == 2 ? L("Japon", "Japan") : REGIONS[i].name, string(L("Titre ", "Title ")) + REGIONS[i].title, i == row, tag);
        }
        footer(L("Choisir", "Choose"), L("Retour", "Back"));
    } else if (screen == CONFIRM) {
        header(L("On installe ?", "Ready to install?"), L("Environnement : ", "Environment: ") + envName() + L("     Version : ", "     Version: ") + (region == 2 ? L("Japon", "Japan") : REGIONS[region].name));
        for (int i = 0; i < PARTS; i++) {
            int y = 214 + i * 82;
            bool there = i != MOD && present(SD, envName(), i), again = i == MOD && modInstalled(SD, region);
            box({56, y, 1168, 70}, PANEL);
            text(PART[i].name, 86, y + 6, 28, WHITE);
            text(i == MOD ? "sd:/wiiu/sdcafiine/" + string(REGIONS[region].title) + "/" + MOD_FOLDER : "sd:/wiiu/environments/" + envName() + "/" + PART[i].dir, 86, y + 42, 18, GREY);
            text(there ? L("déjà présent", "already there") : again ? L("sera réinstallé", "will be reinstalled") : L("à télécharger", "to download"), 1194, y + 10, 24, there ? LIME : PINK, 2);
            text(PART[i].source, 1194, y + 42, 18, GREY, 2);
        }
        vector<string> other = otherMods(SD, region);
        if (!other.empty()) text(L("Attention : d'autres mods SDCafiine sont présents pour ce jeu (", "Warning: other SDCafiine mods exist for this game (") + other[0] + (other.size() > 1 ? "…" : "") + L("), ils peuvent gêner.", "), they may conflict."), 56, 544, 21, ORANGE);
        button({390, 576, 500, 70}, L("Installer", "Install"), "", true);
        footer(L("Installer", "Install"), L("Retour", "Back"));
    } else if (screen == WORKING) {
        header(L("Installation en cours…", "Installing…"), L("N'éteins pas la console et ne retire pas la carte SD.", "Do not turn off the console or remove the SD card."));
        splat(640, 330, 62 + (int)(5 * std::sin(frame * 0.08)), LIME);
        text(std::to_string(step) + " / " + std::to_string(steps), 640, 318, 34, DARK, 1);
        text(stepName, 640, 445, 30, WHITE, 1);
        box({140, 510, 1000, 44}, PANEL, 22);
        int w = 1000 * done; if (w >= 44) box({140, 510, w, 44}, PINK, 22);
        char amount[48] = "";
        if (received > 0 && step < steps) snprintf(amount, sizeof amount, L("   (%.1f Mo)", "   (%.1f MB)"), received / 1048576);
        text(std::to_string((int)(done * 100)) + L(" %", "%") + amount, 640, 572, 26, GREY, 1);
    } else if (screen == DONE) {
        header(L("C'est prêt !", "All set!"), L("Environnement : ", "Environment: ") + envName() + L("     Version : ", "     Version: ") + (region == 2 ? L("Japon", "Japan") : REGIONS[region].name));
        box({56, 220, 1168, 300}, PANEL);
        for (int i = 0; i < (int)report.size(); i++) { disc(96, 258 + i * 44, 9, LIME); text(report[i], 120, 241 + i * 44, 24, WHITE); }
        text(L("Redémarre la console, puis lance Splatoon : SDCafiine charge le mod tout seul.", "Restart the console, then start Splatoon: SDCafiine loads the mod by itself."), 90, 462, 24, LIME);
        button({390, 552, 500, 80}, L("Redémarrer la console", "Restart the console"), "", true);
        footer(L("Redémarrer", "Restart"), L("Quitter", "Quit"));
    } else {
        header(L("L'installation a échoué", "Installation failed"), L("Rien n'a été laissé à moitié écrit. Tu peux réessayer.", "Nothing was left half written. You can try again."));
        box({56, 230, 1168, 200}, PANEL);
        text(stepName, 90, 260, 30, ORANGE);
        text(error, 90, 320, 26, WHITE);
        text(L("Vérifie la connexion Internet, l'heure de la console et la place sur la carte SD.", "Check the Internet connection, the console clock and the free space on the SD card."), 90, 375, 22, GREY);
        button({390, 500, 500, 84}, L("Réessayer", "Try again"), "", true);
        footer(L("Réessayer", "Try again"), L("Retour", "Back"));
    }
}

static void present_() { draw(); SDL_RenderPresent(R); frame++; }

static bool keepRunning() {
    SDL_Event e; while (SDL_PollEvent(&e)) {}
#ifdef __WIIU__
    return WHBProcIsRunning();
#else
    return true;
#endif
}

static void install() {
    screen = WORKING; report.clear(); error.clear();
    vector<int> todo;
    for (int i = 0; i < PARTS; i++) if (i == MOD || !present(SD, envName(), i)) todo.push_back(i);
        else report.push_back(string(PART[i].name) + L(" : déjà présent, rien à faire", ": already there, nothing to do"));
    steps = todo.size() + 1;
#ifdef __WIIU__
    OSEnableHomeButtonMenu(FALSE);
#endif
    Uint32 last = 0;
    Progress show = [&](double p) {
        done = p;
        if (SDL_GetTicks() - last > 200) { last = SDL_GetTicks(); present_(); return keepRunning(); }
        return true;
    };
    // Everything is downloaded, unpacked and checked in a temporary folder first: a failure changes nothing.
    string tmp = SD + "/wiiu/apps/splatfest-installer/tmp", stage = tmp + "/stage";
    removeTree(tmp);
    mkdirs(stage + "/", SD.size() + 1);
    vector<Staged> files;
    for (step = 1; step < steps && error.empty(); step++) {
        int part = todo[step - 1];
        string zip = tmp + "/" + std::to_string(part) + ".zip";
        stepName = string(L("Téléchargement : ", "Downloading: ")) + PART[part].name; done = 0; received = 0; present_();
        error = download(PART[part].url, CONTENT + "cacert.pem", zip, show);
        if (error.empty()) {
            stepName = string(L("Extraction : ", "Extracting: ")) + PART[part].name; done = 0; received = 0; present_();
            error = unpack(part, zip, stage, SD, envName(), region, files, show);
            remove(zip.c_str());
        }
        if (!error.empty()) break;
    }
    if (error.empty()) {
        step = steps;
        stepName = L("Mise en place sur la carte SD", "Moving files into place"); done = 1; present_();
        error = commit(stage, SD, region, files);
    }
    removeTree(tmp);
#ifdef __WIIU__
    OSEnableHomeButtonMenu(TRUE);
#endif
    if (!error.empty()) { screen = FAILED; return; }
    for (int i : todo) report.push_back(string(PART[i].name) + L(" : installé", ": installed"));
    screen = DONE;
}

static void go(Screen s) {
    screen = s;
    row = s == ENVS ? envSel : s == REGION ? region : 0;
}

static bool press(int key) {   // false = leave the app
    int count = screen == ENVS ? envs.size() : screen == REGION ? 3 : 1;
    if (key & UP) row = (row + count - 1) % count;
    if (key & DOWN) row = (row + 1) % count;
    if (key & A) {
        if (screen == HOME && !envs.empty()) go(envs.size() > 1 ? ENVS : REGION);
        else if (screen == ENVS) { envSel = row; go(REGION); }
        else if (screen == REGION) { region = row; go(CONFIRM); }
        else if (screen == CONFIRM || screen == FAILED) install();
        else if (screen == DONE) {
#ifdef __WIIU__
            OSForceFullRelaunch(); SYSLaunchMenu();
#endif
        }
    }
    if (key & B) {
        if (screen == HOME || screen == DONE) return false;
        go(screen == ENVS ? HOME : screen == REGION ? (envs.size() > 1 ? ENVS : HOME) : screen == CONFIRM ? REGION : CONFIRM);
    }
    return true;
}

static bool tap(int x, int y) {
    SDL_Point p{x, y};
    if (SDL_PointInRect(&p, &backButton)) return press(B);
    for (int i = 0; i < (int)buttons.size(); i++)
        if (SDL_PointInRect(&p, &buttons[i])) { row = i; return press(A); }
    return true;
}

static void findLanguage() {
#ifdef __WIIU__
    UCHandle uc = UCOpen();
    if (uc < 0) return;
    static uint32_t lang;
    alignas(0x40) static UCSysConfig cfg;
    strcpy(cfg.name, "cafe.language"); cfg.access = 0x777; cfg.dataType = UC_DATATYPE_UNSIGNED_INT; cfg.dataSize = sizeof lang; cfg.data = &lang;
    french = UCReadSysConfig(uc, 1, &cfg) == 0 && lang == 2;   // 2 = French
    UCClose(uc);
#else
    french = !getenv("SPL_EN");
#endif
}

static void findGames() {
#ifdef __WIIU__
    int mcp = MCP_Open();
    if (mcp < 0) return;
    for (int i = 2; i >= 0; i--) {   // backwards: with several installed, Europe is preselected
        alignas(0x40) MCPTitleListType info;
        have[i] = MCP_GetTitleInfo(mcp, REGIONS[i].id, &info) == 0;
        if (have[i]) region = i;
    }
    MCP_Close(mcp);
#else
    have[0] = true;
#endif
}

int main(int argc, char **argv) {
#ifdef __WIIU__
    WHBProcInit(); nn::ac::Initialize(); nn::ac::Connect();
#else
    if (getenv("SPL_SD")) SD = getenv("SPL_SD");
    CONTENT = "content/";
#endif
    SDL_Init(SDL_INIT_VIDEO); TTF_Init(); curl_global_init(CURL_GLOBAL_DEFAULT);
    SDL_Window *w = SDL_CreateWindow("Splatfest Installer", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 720, argc > 1 ? SDL_WINDOW_HIDDEN : SDL_WINDOW_SHOWN);
    R = SDL_CreateRenderer(w, -1, argc > 1 ? SDL_RENDERER_SOFTWARE : SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    envs = environments(SD); findLanguage(); findGames();

#ifndef __WIIU__
    if (argc > 1) {   // test mode: "u d a b" presses keys, "x.bmp" saves the screen, "=N" jumps to screen N
        for (int i = 1; i < argc; i++) {
            string s = argv[i];
            if (s.size() > 4 && s.substr(s.size() - 4) == ".bmp") {
                draw();
                SDL_Surface *f = SDL_CreateRGBSurfaceWithFormat(0, 1280, 720, 32, SDL_PIXELFORMAT_ARGB8888);
                SDL_RenderReadPixels(R, nullptr, f->format->format, f->pixels, f->pitch);
                SDL_SaveBMP(f, s.c_str()); SDL_FreeSurface(f);
            } else if (s == "working") { screen = WORKING; step = 3; steps = 4; done = 0.62; stepName = L("Téléchargement : NoHash", "Downloading: NoHash"); }
            else press(s == "u" ? UP : s == "d" ? DOWN : s == "a" ? A : B);
        }
        printf("screen=%d step=%s error=%s\n", screen, stepName.c_str(), error.c_str());
        return screen == FAILED;
    }
#endif

    bool run = true; int held = 0; Uint32 next = 0;
#ifdef __WIIU__
    bool touching = false;
    while (run && WHBProcIsRunning()) {
#else
    while (run) {
#endif
        int now = held;
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
#ifndef __WIIU__
            if (e.type == SDL_QUIT) run = false;
            if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
                SDL_Keycode k = e.key.keysym.sym;
                int m = k == SDLK_UP ? UP : k == SDLK_DOWN ? DOWN : k == SDLK_a ? A : k == SDLK_b ? B : 0;
                now = e.type == SDL_KEYDOWN ? now | m : now & ~m;
            }
            if (e.type == SDL_MOUSEBUTTONDOWN) run = tap(e.button.x, e.button.y) && run;
#endif
        }
#ifdef __WIIU__
        VPADStatus v; VPADReadError err;
        if (VPADRead(VPAD_CHAN_0, &v, 1, &err) > 0 && err == VPAD_READ_SUCCESS) {
            now = (v.hold & (VPAD_BUTTON_UP | VPAD_STICK_L_EMULATION_UP) ? UP : 0) | (v.hold & (VPAD_BUTTON_DOWN | VPAD_STICK_L_EMULATION_DOWN) ? DOWN : 0)
                | (v.hold & VPAD_BUTTON_A ? A : 0) | (v.hold & VPAD_BUTTON_B ? B : 0);
            VPADTouchData t; VPADGetTPCalibratedPointEx(VPAD_CHAN_0, VPAD_TP_1280X720, &t, &v.tpNormal);
            bool touch = t.touched && !t.validity;
            if (touch && !touching) run = tap(t.x, t.y);
            touching = touch;
        }
#endif
        int trig = now & ~held; held = now;
#ifdef SELFTEST   // presses A every few seconds, to try the whole install in Cemu without a controller
        static int shown = SCREEN_NONE;
        if (frame % 180 == 179 && screen != DONE && screen != FAILED) trig = A;
        if (shown != screen) {
            shown = screen;
            if (FILE *f = fopen((SD + "/selftest.txt").c_str(), "a")) { fprintf(f, "screen=%d french=%d env=%s step=%s error=%s\n", screen, french, envName().c_str(), stepName.c_str(), error.c_str()); fclose(f); }
        }
#endif
        if (trig) { next = SDL_GetTicks() + 350; run = press(trig) && run; }
        else if (held & (UP | DOWN) && SDL_GetTicks() > next) { next = SDL_GetTicks() + 120; press(held & (UP | DOWN)); }
        present_();
    }
    curl_global_cleanup(); TTF_Quit(); SDL_Quit();
#ifdef __WIIU__
    nn::ac::Finalize();
    if (!run) { SYSLaunchMenu(); while (WHBProcIsRunning()) {} }   // B on the home screen: back to the Wii U Menu
    WHBProcShutdown();
#endif
    return 0;
}
