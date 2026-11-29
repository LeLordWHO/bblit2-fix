// BBLIT2 Fix — Pernalonga e Taz: O Furacão do Tempo (bblit2.exe PT-BR)
// Proxy dinput.dll: o jogo carrega este arquivo da pasta bin no lugar do dinput.dll do sistema.
// Nada no exe é alterado no disco; as correções são aplicadas em memória ao iniciar.
//  - Vídeo: tela cheia na resolução do monitor sem trocar o modo de vídeo (e sem exigir 16 bits), widescreen Hor+,
//    menus 2D ampliados em 4:3, MSAA + supersampling via FBO, mipmaps/anisotrópico, distância de visão maior.
//  - Controle: XInput (Xbox e compatíveis) somado ao teclado DirectInput do jogo, câmera no analógico direito.
//  - Idioma pelas falas do CD (PT-BR = 05), jogo em segundo plano sem se suspender.
// Licença MIT.
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <math.h>
#include <GL/gl.h>
#include "hud_math.h"
#include "pad_cursor.h"
#include "pad_icons.h"
#include "glyph_adv.h"
#include "menu_center.h"
#include "glrec.h"
#include "pacer.h"
#include "interp.h"
#include "coloradj.h"
#include "vastate.h"
#include "toon.h"
#include "menu16.h"
#include "load16.h"
#include "som16.h"
#include "vid16.h"
#include "ctl16.h"
#include "logkeep.h"
#include "gamelog.h"
#include "fx.h"
#include "glnames.h"
#include "cena.h"
#include "diag.h"
#include "nodepool.h"

#define FIX_VERSION "0.15.1"

// ---------------------------------------------------------------- config / log
static struct {
    int enabled, log_gl, aspect, msaa, vsync, xinput, unlock_joy, a_enter, deadzone, cam_stick, swap_ab, language, game_res, background, debug, inv_stick, inv_trig, draw_dist, ssaa, mipmaps, aniso, actor_dist, auto_quality, lod_dist, force_gl, dump_tex, hd_tex, pad_prompts, menu_fill, hires_menu, menu_pad, menu_hd, center_menus, hud_hd, hud_shadow, fps, fps_jump, toon_outline, toon_width, toon_strength, toon_volume, toon_rim, toon_contact, toon_contact_r, toon_bounce, video_scene, keep_logs, hd_scene, stable_brightness;
} cfg = { 1, 1, 2, 4, 1, 1, 0, 1, 30, 1, 0, -1, 1, 1, 0, 1, 1, 400, 2, 1, 16, 200, 1, 400, 1, 0, 1, 2, 1, 1, 1, 1, 1, 1, 45, 0, 500, 1, 2, 85, 60, 30, 60, 120, 40, 1, 30, 1, 1 };
// pós-processamento [postfx]: valores em %
static struct { int on, bloom, threshold, sharpen, saturation, contrast, vignette, brightness; } fx = { 1, 25, 70, 40, 110, 105, 20, 100 };

static char g_dir[MAX_PATH];
static FILE *g_log;
static CRITICAL_SECTION g_lock;

static void logf_(const char *fmt, ...) {
    if (!g_log) return;
    EnterCriticalSection(&g_lock);
    SYSTEMTIME t; GetLocalTime(&t);
    fprintf(g_log, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list ap; va_start(ap, fmt); vfprintf(g_log, fmt, ap); va_end(ap);
    fputc('\n', g_log); fflush(g_log);
    LeaveCriticalSection(&g_lock);
}

static int ini_int(const char *sec, const char *key, int def) {
    char path[MAX_PATH]; snprintf(path, sizeof path, "%s\\bblit2fix.ini", g_dir);
    return GetPrivateProfileIntA(sec, key, def, path);
}

static void load_config(void) {
    cfg.enabled   = ini_int("fix", "enabled", 1);
    cfg.log_gl    = ini_int("fix", "log_gl", 1);
    cfg.aspect    = ini_int("video", "aspect", 2);
    cfg.msaa      = ini_int("video", "msaa", 4);
    cfg.vsync     = ini_int("video", "vsync", 1);
    cfg.fps       = ini_int("video", "fps", 0);
    cfg.fps_jump  = ini_int("video", "fps_jump", 500);
    cfg.toon_outline  = ini_int("toon", "outline", 1) != 0;
    cfg.toon_width    = ini_int("toon", "outline_width", 2);
    if (cfg.toon_width < 1) cfg.toon_width = 1; else if (cfg.toon_width > 6) cfg.toon_width = 6;
    cfg.toon_strength = ini_int("toon", "outline_strength", 85);
    if (cfg.toon_strength < 0) cfg.toon_strength = 0; else if (cfg.toon_strength > 100) cfg.toon_strength = 100;
    if (!cfg.toon_strength) cfg.toon_outline = 0;
    cfg.toon_volume   = ini_int("toon", "volume", 60);
    if (cfg.toon_volume < 0) cfg.toon_volume = 0; else if (cfg.toon_volume > 100) cfg.toon_volume = 100;
    cfg.toon_rim      = ini_int("toon", "rim", 30);
    if (cfg.toon_rim < 0) cfg.toon_rim = 0; else if (cfg.toon_rim > 100) cfg.toon_rim = 100;
    cfg.toon_contact  = ini_int("toon", "contact_shadows", 0);   // 28/11: desligadas por padrão, em teste
    if (cfg.toon_contact < 0) cfg.toon_contact = 0; else if (cfg.toon_contact > 100) cfg.toon_contact = 100;
    cfg.toon_contact_r = ini_int("toon", "contact_radius", 120);
    if (cfg.toon_contact_r < 10) cfg.toon_contact_r = 10; else if (cfg.toon_contact_r > 400) cfg.toon_contact_r = 400;
    cfg.toon_bounce   = ini_int("toon", "bounce_light", 40);    // 0.15: luz rebatida (cor do que está perto)
    if (cfg.toon_bounce < 0) cfg.toon_bounce = 0; else if (cfg.toon_bounce > 100) cfg.toon_bounce = 100;
    cfg.xinput    = ini_int("pad", "xinput", 1);
    cfg.unlock_joy= ini_int("pad", "unlock_dinput_joystick", 0);
    cfg.a_enter   = ini_int("pad", "a_is_enter", 1);
    cfg.deadzone  = ini_int("pad", "deadzone", 30);
    cfg.cam_stick = ini_int("pad", "right_stick_camera", 1);
    cfg.swap_ab   = ini_int("pad", "swap_ab", 0);
    cfg.menu_pad  = ini_int("pad", "menu_navigation", 1);
    cfg.language  = ini_int("game", "language", -1);
    cfg.game_res  = ini_int("video", "native_res", 1);
    cfg.background = ini_int("video", "background", 1);
    cfg.debug     = ini_int("fix", "debug", 0);
    cfg.center_menus = ini_int("game", "center_menus", 1);
    cfg.inv_stick = ini_int("pad", "invert_camera_stick", 1);
    cfg.inv_trig  = ini_int("pad", "invert_camera_triggers", 1);
    cfg.draw_dist = ini_int("video", "draw_distance", 400);
    cfg.ssaa      = ini_int("video", "supersampling", 2);
    if (cfg.ssaa < 1) cfg.ssaa = 1;
    if (cfg.ssaa > 4) cfg.ssaa = 4;
    cfg.mipmaps   = ini_int("video", "mipmaps", 1);
    cfg.video_scene = ini_int("video", "color_adjust_scene", 1);   // 0.15: menu Vídeo no fim da cena (rosto da Vovó)
    cfg.aniso     = ini_int("video", "anisotropy", 16);
    cfg.actor_dist = ini_int("video", "object_distance", 200);
    if (cfg.actor_dist < 100) cfg.actor_dist = 100;
    if (cfg.actor_dist > 400) cfg.actor_dist = 400;
    cfg.auto_quality = ini_int("video", "auto_quality", 1);
    cfg.lod_dist  = ini_int("video", "lod_distance", 400);
    if (cfg.lod_dist < 100) cfg.lod_dist = 100;
    if (cfg.lod_dist > 1000) cfg.lod_dist = 1000;
    cfg.force_gl  = ini_int("video", "force_opengl", 1);
    cfg.dump_tex  = ini_int("fix", "dump_textures", 0);
    cfg.keep_logs = ini_int("fix", "keep_logs", 30);   // logs das sessões anteriores em bin\logs (0 = não guarda)
    cfg.hd_tex    = ini_int("video", "hd_textures", 1);
    cfg.hd_scene  = ini_int("video", "hd_scene", 1);   // B6: texturas do cenário de hd\cena
    cfg.stable_brightness = ini_int("video", "stable_brightness", 1);   // Brilho não sobe sozinho ao abrir o Vídeo
    cfg.menu_fill = ini_int("video", "menu_fill", 3);
    cfg.menu_hd = ini_int("video", "menu_hd", 1);
    cfg.hud_hd = ini_int("video", "hud_hd", 1);
    cfg.hud_shadow = ini_int("hud", "shadow", 45);
    if (cfg.hud_shadow < 0) cfg.hud_shadow = 0;
    if (cfg.hud_shadow > 100) cfg.hud_shadow = 100;
    cfg.hires_menu = ini_int("video", "hires_menu", 1);
    cfg.pad_prompts = ini_int("pad", "button_prompts", 2);
    fx.on         = ini_int("postfx", "enabled", 1);
    fx.bloom      = ini_int("postfx", "bloom", 25);
    fx.threshold  = ini_int("postfx", "bloom_threshold", 70);
    fx.sharpen    = ini_int("postfx", "sharpen", 40);
    fx.saturation = ini_int("postfx", "saturation", 110);
    fx.contrast   = ini_int("postfx", "contrast", 105);
    fx.vignette   = ini_int("postfx", "vignette", 20);
    fx.brightness = ini_int("postfx", "brightness", 100);
    #define CLAMP_(v, a, b) do { if ((v) < (a)) (v) = (a); if ((v) > (b)) (v) = (b); } while (0)
    CLAMP_(fx.bloom, 0, 100); CLAMP_(fx.threshold, 0, 100); CLAMP_(fx.sharpen, 0, 100);
    CLAMP_(fx.saturation, 0, 200); CLAMP_(fx.contrast, 50, 150); CLAMP_(fx.vignette, 0, 100);
    CLAMP_(fx.brightness, 50, 200);
    if (cfg.draw_dist < 50) cfg.draw_dist = 50;
    if (cfg.draw_dist > 400) cfg.draw_dist = 400;
}

// ---------------------------------------------------------------- host check / memory patch
static int host_ok;
static int patch_bytes(DWORD va, const char *expect, int n, const char *repl) {
    BYTE *p = (BYTE *)va;
    if (memcmp(p, expect, n) != 0) { logf_("patch %08lx: bytes inesperados, ignorado", va); return 0; }
    DWORD old; VirtualProtect(p, n, PAGE_EXECUTE_READWRITE, &old);
    memcpy(p, repl, n);
    VirtualProtect(p, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, n);
    logf_("patch %08lx aplicado", va);
    return 1;
}

// ---------------------------------------------------------------- mensagens de depuração do próprio jogo
// O printf de depuração do jogo (0x40ae00, 164 chamadas: "Last Texture id to high", "Nombre de textures loadees",
// "SoundFXBuffer too small"...) e o aviso de erro (0x40aca0) foram compilados vazios. Com debug=1 o mod os desvia para
// o log. O texto do formato só é lido se estiver nos dados do exe, e cada %s só até onde a memória pode ser lida
// (VirtualQuery: IsBadStringPtrA provocaria exceções que o tratador de quedas do mod registraria como se fossem do jogo).
static int mem_readable_len(const char *p, int want) {   // quantos dos `want` bytes a partir de p podem ser lidos
    int got = 0;
    while (got < want) {
        MEMORY_BASIC_INFORMATION mi;
        if (!VirtualQuery(p + got, &mi, sizeof mi) || mi.State != MEM_COMMIT || (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS))
            || !(mi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE
                               | PAGE_EXECUTE_WRITECOPY)))
            break;
        got += (int)((const char *)mi.BaseAddress + mi.RegionSize - (p + got));
    }
    return got < want ? got : want;
}
static const char *gl_text_ok(const char *s) {        // texto que pode ser lido até o zero ou até GL_STR_MAX letras
    if ((size_t)s < 0x10000) return NULL;
    int n = mem_readable_len(s, GL_STR_MAX);
    return n == GL_STR_MAX || (n > 0 && memchr(s, 0, n)) ? s : NULL;
}
static const char *gl_str_at(unsigned a) { return gl_text_ok((const char *)(size_t)a); }
#define GAME_LOG_MAX 3000        // linhas do jogo no log, no total
#define GAME_LOG_PER_FMT 100     // linhas de uma mesma mensagem (a mesma frase em todo quadro não tapa as outras)
static struct { DWORD fmt; int n; } g_gl_tab[256];
static int g_gl_n, g_gl_rep; static char g_gl_last[256];
static void game_log_flush(void) {                     // repetições pendentes da última mensagem
    if (g_gl_rep) { logf_("jogo: (a anterior mais %d vez(es))", g_gl_rep); g_gl_rep = 0; }
}
static volatile LONG g_level_loads;                   // "Level %d Loaded" do jogo: zera o pico de nós por fase
static void game_say(const char *tag, const char *fmt, const unsigned *args) {
    DWORD a = (DWORD)(size_t)fmt;
    if (a == 0x4cec74) InterlockedIncrement(&g_level_loads);              // "\nLevel %i Loaded, %s\n\n" (só 0x43696f)
    if (a < 0x481000 || a >= 0x640000 || g_gl_n >= GAME_LOG_MAX) return;   // o jogo também chama 0x40ae00 com números
    EnterCriticalSection(&g_lock);
    int i, h = (int)((a >> 2) & 255);
    for (i = 0; i < 256 && g_gl_tab[(h + i) & 255].fmt && g_gl_tab[(h + i) & 255].fmt != a; i++) ;
    int slot = (h + i) & 255;
    if (i < 256 && g_gl_tab[slot].n <= GAME_LOG_PER_FMT && gl_text_ok(fmt)) {
        char buf[256]; int len = gl_format(buf, sizeof buf, fmt, args, 8, gl_str_at);
        while (len > 0 && buf[len - 1] == ' ') buf[--len] = 0;    // o \n do fim vira espaço no formatador
        if (len && !strcmp(buf, g_gl_last)) g_gl_rep++;
        else if (len) {
            game_log_flush();
            snprintf(g_gl_last, sizeof g_gl_last, "%s", buf);
            g_gl_tab[slot].fmt = a;
            if (++g_gl_tab[slot].n > GAME_LOG_PER_FMT)
                logf_("jogo: (\"%.40s\" repetida demais; as próximas dela ficam fora do log)", buf);
            else logf_("jogo%s: %s", tag, buf);
            if (++g_gl_n == GAME_LOG_MAX) logf_("jogo: (limite de %d linhas do jogo no log atingido)", GAME_LOG_MAX);
        }
    }
    LeaveCriticalSection(&g_lock);
}
static void __cdecl game_dbg(const char *fmt, ...) { game_say("", fmt, (const unsigned *)(&fmt + 1)); }
static int __cdecl game_err(const char *msg, ...) { game_say(" (erro)", msg, (const unsigned *)(&msg + 1)); return 1; }
static void game_log_install(void) {
    char j[5]; DWORD rel;
    j[0] = (char)0xE9; rel = (DWORD)(ULONG_PTR)game_dbg - (0x40ae00 + 5); memcpy(j + 1, &rel, 4);
    patch_bytes(0x40ae00, "\xc3\x90\x90\x90\x90", 5, j);
    j[0] = (char)0xE9; rel = (DWORD)(ULONG_PTR)game_err - (0x40aca0 + 5); memcpy(j + 1, &rel, 4);
    patch_bytes(0x40aca0, "\xb8\x01\x00\x00\x00", 5, j);
}

static DWORD crc32_buf(DWORD crc, const BYTE *p, size_t n) {
    static DWORD tab[256]; static int init;
    if (!init) { for (DWORD i = 0; i < 256; i++) { DWORD c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; tab[i] = c; } init = 1; }
    crc = ~crc;
    while (n--) crc = tab[(crc ^ *p++) & 0xff] ^ (crc >> 8);
    return ~crc;
}
// Só a versão brasileira (bblit2.exe 1.0, CRC32 0x647dd079) foi mapeada. Outras versões (ex.: a americana 1.0.3.0)
// têm o mesmo tamanho e o mesmo código nos primeiros endereços, mas os dados ficam em outro lugar: com qualquer
// outro arquivo o mod fica desligado (o proxy do DirectInput continua funcionando).
#define HOST_CRC 0x647dd079u
static int check_host(void) {
    char exe[MAX_PATH]; GetModuleFileNameA(NULL, exe, MAX_PATH);
    HANDLE h = CreateFileA(exe, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    DWORD size = 0, crc = 0;
    if (h != INVALID_HANDLE_VALUE) {
        size = GetFileSize(h, NULL);
        if (size == 880640) {
            BYTE *buf = HeapAlloc(GetProcessHeap(), 0, size); DWORD got = 0;
            if (buf && ReadFile(h, buf, size, &got, NULL) && got == size) crc = crc32_buf(0, buf, size);
            if (buf) HeapFree(GetProcessHeap(), 0, buf);
        }
        CloseHandle(h);
    }
    int ok = size == 880640 && crc == HOST_CRC;
    logf_("exe: %s (%lu bytes, crc32 %08lx) -> %s", exe, size, crc, ok ? "bblit2.exe PT-BR reconhecido" : "versao NAO suportada: mod desligado (so o proxy dinput fica ativo)");
    return ok;
}

// ---------------------------------------------------------------- IAT hooks
static void *hook_iat(HMODULE mod, const char *dll, const char *fn, void *repl) {
    BYTE *base = (BYTE *)mod;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_DATA_DIRECTORY dd = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dd.VirtualAddress) return NULL;
    for (IMAGE_IMPORT_DESCRIPTOR *d = (void *)(base + dd.VirtualAddress); d->Name; d++) {
        if (_stricmp((char *)(base + d->Name), dll) != 0) continue;
        IMAGE_THUNK_DATA *oft = (void *)(base + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk));
        IMAGE_THUNK_DATA *ft = (void *)(base + d->FirstThunk);
        for (; oft->u1.AddressOfData; oft++, ft++) {
            if (IMAGE_SNAP_BY_ORDINAL(oft->u1.Ordinal)) continue;
            IMAGE_IMPORT_BY_NAME *ibn = (void *)(base + oft->u1.AddressOfData);
            if (strcmp((char *)ibn->Name, fn) != 0) continue;
            void *orig = (void *)ft->u1.Function;
            DWORD old; VirtualProtect(&ft->u1.Function, 4, PAGE_READWRITE, &old);
            ft->u1.Function = (DWORD)repl;
            VirtualProtect(&ft->u1.Function, 4, old, &old);
            return orig;
        }
    }
    return NULL;
}

// ---------------------------------------------------------------- window / aspect state
// O jogo acha que a tela tem g_gw x g_gh (640x480 nos menus, a resolução das opções nas fases).
// Na verdade a janela cobre o monitor inteiro na resolução nativa e tudo é ampliado para o retângulo
// g_vx,g_vy,g_vw,g_vh (4:3 centralizado, ou a tela toda com aspect=0). O modo de vídeo nunca é trocado.
static HWND g_hwnd;
static int g_gw = 640, g_gh = 480;  // tamanho que o jogo pensa ter
static int g_winw, g_winh;          // tamanho real da área de desenho
static int g_vx, g_vy, g_vw, g_vh;  // retângulo da imagem dentro dela
static RECT g_mon;                  // monitor da janela
static int g_nat_w, g_nat_h;        // resolução 4:3 nativa

static void monitor_rect(void) {
    HMONITOR m = MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi; mi.cbSize = sizeof mi;
    if (m && GetMonitorInfoA(m, &mi)) g_mon = mi.rcMonitor;
    else SetRect(&g_mon, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
}

static int g_gl_on;      // há contexto OpenGL ativo na janela: o GL é quem mostra a imagem
static void update_rect(void) {
    if (!g_hwnd) return;
    RECT r; if (!GetClientRect(g_hwnd, &r)) return;
    int w = r.right - r.left, h = r.bottom - r.top;
    if (w <= 0 || h <= 0 || g_gw <= 0 || g_gh <= 0) return;
    static int lw, lh, lgw, lgh;
    g_winw = w; g_winh = h;
    // mantém a proporção que o jogo está usando (4:3 nos menus, a da resolução nas fases); aspect=0 estica
    int keep = cfg.aspect != 0 && !(!g_gl_on && cfg.menu_fill == 2);   // menu_fill=2: telas 2D esticadas
    if (keep && (long long)w * g_gh > (long long)h * g_gw) { g_vh = h; g_vw = (int)((long long)h * g_gw / g_gh); g_vx = (w - g_vw) / 2; g_vy = 0; }
    else if (keep && (long long)w * g_gh < (long long)h * g_gw) { g_vw = w; g_vh = (int)((long long)w * g_gh / g_gw); g_vx = 0; g_vy = (h - g_vh) / 2; }
    else { g_vx = 0; g_vy = 0; g_vw = w; g_vh = h; }
    if (w != lw || h != lh || g_gw != lgw || g_gh != lgh) {
        lw = w; lh = h; lgw = g_gw; lgh = g_gh;
        logf_("jogo %dx%d -> janela %dx%d, imagem %dx%d em (%d,%d)", g_gw, g_gh, w, h, g_vw, g_vh, g_vx, g_vy);
    }
}
static HMODULE g_gl;                // opengl32 que o jogo carregou
static int g_S = 1;                 // fator do framebuffer interno (supersampling) enquanto o FBO está ativo
static int scaling_active(void) { return g_hwnd && g_winw && (g_S != 1 || g_vw != g_gw || g_vh != g_gh || g_vx || g_vy); }
// GL: retângulo em pixels do jogo (origem embaixo) -> pixels reais
static void map_rect(GLint *x, GLint *y, GLsizei *w, GLsizei *h) {
    if (!scaling_active()) return;
    double sx = (double)g_vw * g_S / g_gw, sy = (double)g_vh * g_S / g_gh;
    int x0 = g_vx * g_S + (int)floor(*x * sx + 0.5), x1 = g_vx * g_S + (int)floor((*x + *w) * sx + 0.5);
    int y0 = g_vy * g_S + (int)floor(*y * sy + 0.5), y1 = g_vy * g_S + (int)floor((*y + *h) * sy + 0.5);
    *x = x0; *y = y0; *w = x1 - x0; *h = y1 - y0;
}
static HDC g_vdc;
static void present_2d(int force);
static void bg_release(void);
static int is_game_dc(HDC dc) { return g_hwnd && dc && WindowFromDC(dc) == g_hwnd; }
static int is_game_wnd(HWND w) { return g_hwnd && w == g_hwnd; }

static void fit_window(void) {
    if (!g_hwnd) return;
    monitor_rect();
    SetWindowLongA(g_hwnd, GWL_STYLE, (GetWindowLongA(g_hwnd, GWL_STYLE) & ~(WS_CAPTION | WS_THICKFRAME | WS_BORDER | WS_DLGFRAME)) | WS_POPUP);
    SetWindowPos(g_hwnd, NULL, g_mon.left, g_mon.top, g_mon.right - g_mon.left, g_mon.bottom - g_mon.top,
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    update_rect();
}
static void paint_black(void) {
    if (!g_hwnd) return;
    HDC dc = GetDC(g_hwnd); RECT r; GetClientRect(g_hwnd, &r);
    FillRect(dc, &r, (HBRUSH)GetStockObject(BLACK_BRUSH));
    ReleaseDC(g_hwnd, dc);
}

// ---------------------------------------------------------------- GL hooks
typedef void (APIENTRY *PFN_Viewport)(GLint, GLint, GLsizei, GLsizei);
typedef void (APIENTRY *PFN_Ortho)(GLdouble, GLdouble, GLdouble, GLdouble, GLdouble, GLdouble);
typedef void (APIENTRY *PFN_LoadMatrixf)(const GLfloat *);
typedef void (APIENTRY *PFN_LoadMatrixd)(const GLdouble *);
typedef void (APIENTRY *PFN_MatrixMode)(GLenum);
typedef void (APIENTRY *PFN_Clear)(GLbitfield);
typedef void (APIENTRY *PFN_ReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *);
typedef void (APIENTRY *PFN_CopyTex2D)(GLenum, GLint, GLenum, GLint, GLint, GLsizei, GLsizei, GLint);
typedef void (APIENTRY *PFN_CopyTexSub2D)(GLenum, GLint, GLint, GLint, GLint, GLint, GLsizei, GLsizei);
typedef void (APIENTRY *PFN_Enable)(GLenum);
typedef void (APIENTRY *PFN_DrawPixels)(GLsizei, GLsizei, GLenum, GLenum, const void *);
typedef void (APIENTRY *PFN_RasterPos2)(GLint, GLint);
typedef BOOL (WINAPI *PFN_wglSwap)(HDC);
typedef BOOL (WINAPI *PFN_wglMakeCurrent)(HDC, HGLRC);
typedef HGLRC (WINAPI *PFN_wglCreateContext)(HDC);
typedef int  (WINAPI *PFN_ChoosePF)(HDC, const PIXELFORMATDESCRIPTOR *);
typedef BOOL (WINAPI *PFN_SetPF)(HDC, int, const PIXELFORMATDESCRIPTOR *);
typedef PROC (WINAPI *PFN_wglGetProc)(LPCSTR);

static PFN_Viewport r_Viewport, r_Scissor;
static PFN_Ortho r_Ortho, r_Frustum;
static PFN_LoadMatrixf r_LoadMatrixf;
static PFN_LoadMatrixd r_LoadMatrixd;
static PFN_MatrixMode r_MatrixMode;
static PFN_Clear r_Clear;
static PFN_ReadPixels r_ReadPixels;
static PFN_CopyTex2D r_CopyTexImage2D;
static PFN_CopyTexSub2D r_CopyTexSubImage2D;
static PFN_Enable r_Enable, r_Disable;
static PFN_DrawPixels r_DrawPixels;
static PFN_wglSwap r_wglSwapBuffers, r_SwapBuffersGdi;
static PFN_wglMakeCurrent r_wglMakeCurrent;
static PFN_wglCreateContext r_wglCreateContext;
static PFN_ChoosePF r_wglChoosePixelFormat, r_ChoosePixelFormatGdi;
static PFN_SetPF r_wglSetPixelFormat, r_SetPixelFormatGdi;
static PFN_wglGetProc r_wglGetProcAddress;

static int n_vp, n_sc, n_or, n_fr, n_lm, n_rp, n_ct, n_dp;
static GLenum g_mode = GL_MODELVIEW;
// estabilidade (0.16, G0): com debug=1, a saída de depuração do OpenGL (KHR_debug) registra cada erro com o texto do
// driver e o trecho em que o mod estava (g_where: "jogo" = desenho do próprio jogo)
static const char *g_where = "jogo";
static void APIENTRY gl_debug_cb(GLenum src, GLenum type, GLuint id, GLenum sev, GLsizei len, const char *msg, const void *u) {
    (void)src; (void)len; (void)u;
    if (type != 0x824C && sev != 0x9146) return;      // GL_DEBUG_TYPE_ERROR ou GL_DEBUG_SEVERITY_HIGH
    static struct { GLuint id; const char *where; int n; } seen[48]; static int ns, total;
    int k = 0;
    for (; k < ns; k++) if (seen[k].id == id && seen[k].where == g_where) break;
    if (k == ns) { if (ns >= 48) return; seen[ns].id = id; seen[ns].where = g_where; seen[ns].n = 0; ns++; }
    if (seen[k].n++ >= 3 || total >= 60) return;      // até 3 por (erro, trecho)
    total++;
    void *bt[6] = { 0 }; USHORT nb = RtlCaptureStackBackTrace(1, 6, bt, NULL);
    char st[160] = ""; int o = 0;
    for (USHORT i = 0; i < nb && o < 140; i++) o += snprintf(st + o, sizeof st - o, " %p", bt[i]);
    logf_("GL debug [%s] id %u: %s | pilha:%s", g_where, id, msg ? msg : "?", st);
}
static HGLRC g_dbg_rc;                               // contexto com a saída de depuração ligada
static void gl_debug_on(void) {                      // uma vez por contexto, com debug=1
    HGLRC rc = wglGetCurrentContext();
    if (!cfg.debug || !rc || rc == g_dbg_rc) return;
    g_dbg_rc = rc;
    PROC (WINAPI *gp)(LPCSTR) = r_wglGetProcAddress;
    if (!gp && g_gl) gp = (void *)GetProcAddress(g_gl, "wglGetProcAddress");
    void (APIENTRY *cb)(void *, const void *) = gp ? (void *)gp("glDebugMessageCallback") : NULL;
    if (!cb && gp) cb = (void *)gp("glDebugMessageCallbackARB");
    if (!cb) { logf_("estabilidade: sem KHR_debug neste driver (so a contagem de erros)"); return; }
    cb((void *)gl_debug_cb, NULL);
    glEnable(0x92E0); glEnable(0x8242);               // GL_DEBUG_OUTPUT, GL_DEBUG_OUTPUT_SYNCHRONOUS
    logf_("estabilidade: saida de depuracao do OpenGL ligada (erros no log, com o trecho do mod)");
}
// ---------------------------------------------------------------- 60 fps (etapa 1): instantâneo do desenho do tick
// Com [video] fps > 30, os ganchos gravam cada comando de desenho do jogo (argumentos crus, antes das camadas do mod).
// Na espera do jogo, o instantâneo é repetido pelos mesmos ganchos nos quadros extras (Task 4). fps=30: nada disso roda.
#define REC_CAP 100000   // comandos por tick (a medição deu até ~10 000)
static GR_SNAP g_rec, g_show, g_prev;   // g_rec = sendo gravado; g_show = tick B (último completo); g_prev = tick A
static int g_prev_ok, g_pair_ok;        // A completo; par A, B válido para interpolar (ticks seguidos)
static LONGLONG g_show_t, g_prev_t;     // QPC do fim de B e de A
static DWORD g_show_tick, g_prev_tick;  // contador de ticks do jogo ([0x4d0708]) em B e em A
static int g_rec_on, g_replaying, g_rec_ok, g_rec_bad, g_rec_draws;   // gravando; repetindo agora; instantâneo pronto; invalidado
static int g_extra_on;   // quadros extras (fps > 30); sem eles a gravação pode servir só ao contorno
static int toon_light_on(void) { return cfg.toon_contact || cfg.toon_bounce; }   // passe da luz: contato e rebatida
static void toon_light_off(void) { cfg.toon_contact = cfg.toon_bounce = 0; }
static int toon_on(void) { return cfg.toon_outline || cfg.toon_volume || cfg.toon_rim || toon_light_on(); }   // Projeto A: algum efeito que precisa da gravação
static int toon_pre_on(void) { return cfg.toon_outline || toon_light_on(); }   // contorno ou luz da cena: pré-passe e FBO
// distância focal nas unidades da tela: o motor projeta com K = [0x639eb4] (400, em pixels da base 512x240 do
// PlayStation) e a matriz da câmera já vem na escala da tela, sx = [0x639ef0] (largura 4:3 / 512; a linha de y traz a
// correção de aspecto). Com K sozinho, o lado sai sx vezes maior que a profundidade e as formas "achatam".
static float toon_keff(void) {
    float K = *(volatile float *)0x639eb4, sx = *(volatile float *)0x639ef0;
    float k = K * (sx > 0.1f && sx < 100 ? sx : 1.0f);
    static float last;
    if (k != last && cfg.debug) { last = k; logf_("volume e sombras: K %.0f x escala %.3f = %.0f", K, sx, k); }
    return k;
}
static void rec(unsigned op, unsigned u0, unsigned u1, unsigned u2, const double *d, int nd) {
    if (!g_rec_on || g_replaying) return;
    unsigned u[3] = { u0, u1, u2 };
    if (op == GR_BEGIN) g_rec_draws++;
    gr_put(&g_rec, op, u, 3, d, nd);
}
static void rec_tc(double s0, double t0, double r0, double q0) { double d[4] = { s0, t0, r0, q0 }; rec(GR_TEXCOORD, 0, 0, 0, d, 4); }
static void rec_col(double r, double g, double b, double a) { double d[4] = { r, g, b, a }; rec(GR_COLOR, 0, 0, 0, d, 4); }
// chaves do pool (etapa 2): posição do pool -> (k0, k1) escrita neste quadro; k0 = bloco do cenário ou vértices da
// malha, k1 = (ocorrência no quadro << 16) | número do ponto. Marcadas pelos ganchos bbfix_room/bbfix_mesh_*.
#define TAG_CAP 70000          // o pool do jogo tem 0x111700 bytes = 70 000 posições de 16 bytes
#define G_POOL (*(volatile DWORD *)0x4d0844)
#define G_POOL_OBJ (*(volatile DWORD *)0x4d0848)
#define G_POOL_USED (*(volatile DWORD *)0x4d084c)
static unsigned g_tag_k0[TAG_CAP], g_tag_k1[TAG_CAP], g_tag_fr[TAG_CAP], g_tag_frame = 1;
static int g_tag_on;
static DWORD g_tag_list[TAG_CAP]; static int g_tag_n;   // posições marcadas neste quadro
// medição A1 (debug F2, 3º estado): de onde veio cada posição do pool (cenário, peça de malha por local de chamada, sprite)
static unsigned char g_tag_cls[TAG_CAP], g_tag_cur_cls;
// barra do poder (0.15.1): posição do pool desenhada pela peça da barra do poder (1 = Pernalonga, 2 = Taz); vai em d[5]
// do vértice gravado e em g_vtx_pow, que o HUD lê ao guardar o vértice (vale também nos quadros extras)
static unsigned char g_tag_pow[TAG_CAP], g_tag_cur_pow, g_vtx_pow;
static long g_cls_pieces[TOON_CLS_N];   // peças de malha marcadas por local de chamada
static void tag_slot(DWORD slot, unsigned k0, unsigned k1) {
    if (slot >= TAG_CAP) return;
    if (g_tag_fr[slot] != g_tag_frame) { g_tag_fr[slot] = g_tag_frame; g_tag_list[g_tag_n++] = slot; }
    g_tag_k0[slot] = k0; g_tag_k1[slot] = k1; g_tag_cls[slot] = g_tag_cur_cls; g_tag_pow[slot] = g_tag_cur_pow;
}
// tabela do pool de cada instantâneo: todos os pontos com chave do quadro, desenhados ou não (o casamento de A usa
// esta tabela: um triângulo que só aparece em B ainda acha os pontos dele em A)
typedef struct { unsigned k0, k1; float p[3]; int inv; } PT_ENT;   // inv: o jogo marcou o ponto invisível
typedef struct { PT_ENT *e; int n; } PT_TAB;
static PT_TAB g_pt_rec, g_pt_show, g_pt_prev;
static void pt_capture(PT_TAB *t) {                    // no fim do quadro, o pool ainda tem os pontos deste quadro
    t->n = 0;
    DWORD start = G_POOL;
    if (!start || !t->e) return;
    for (int i = 0; i < g_tag_n; i++) {
        DWORD sl = g_tag_list[i];
        const DWORD *q = (const DWORD *)(ULONG_PTR)(start + sl * 16);
        PT_ENT *e = &t->e[t->n++];
        e->k0 = g_tag_k0[sl]; e->k1 = g_tag_k1[sl] + 1;
        e->inv = q[0] == 0x7f7fffff || q[0] == 0x8fffffff;     // marcado invisível pelo jogo: não serve de par
        memcpy(e->p, q, 12);
    }
}
static void rec_vtx(const void *p, double x, double y, double z, double w) {
    double d[6] = { x, y, z, w, TOON_CLS_NONE, 0 };       // d[4]: origem do ponto (toon.h), para o contorno; d[5]: poder
    unsigned k0 = 0, k1 = 0;
    if (!g_replaying) g_vtx_pow = 0;                     // nos quadros extras quem põe é a repetição (d[5])
    if (p && g_tag_on && !g_replaying) {
        DWORD a = (DWORD)(ULONG_PTR)p, start = G_POOL;
        if (start && a >= start && a < start + TAG_CAP * 16 && !((a - start) & 15)) {
            DWORD sl = (a - start) >> 4;
            if (g_tag_fr[sl] == g_tag_frame) {
                g_vtx_pow = g_tag_pow[sl]; d[5] = g_vtx_pow;
                if (g_rec_on) { k0 = g_tag_k0[sl]; k1 = g_tag_k1[sl] + 1; d[4] = g_tag_cls[sl]; }
            }
        }
    }
    rec(GR_VERTEX, (unsigned)(ULONG_PTR)p, k0, k1, d, 6);
}
static void rec_invalidate(void) { g_rec_bad = 1; g_rec_ok = 0; g_pair_ok = 0; }
static int pair_alloc(void);
static void pair_prepare(void);
static void rec_init(void) {
    int hz = 0;
    { DEVMODEA dm; memset(&dm, 0, sizeof dm); dm.dmSize = sizeof dm;
      if (EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &dm)) { hz = (int)dm.dmDisplayFrequency; logf_("monitor: %lux%lu a %lu Hz", dm.dmPelsWidth, dm.dmPelsHeight, dm.dmDisplayFrequency); } }
    int want = cfg.fps;
    cfg.fps = pacer_fps(want, hz);
    if (want == 0) logf_("fps=0: taxa do monitor, %d quadros por segundo", cfg.fps);
    else if (cfg.fps == 30 && want != 30) logf_("fps=%d nao suportado (0, 30 ou de 31 a 360): usando 30", want);
    g_extra_on = cfg.fps > 30;
    if (!g_extra_on && !toon_on()) return;
    GR_CMD *b = malloc(sizeof(GR_CMD) * REC_CAP * 3);
    if (!b || !pair_alloc()) { logf_("fps=%d: sem memoria para o instantaneo, usando 30", cfg.fps); cfg.fps = 30; return; }
    gr_init(&g_rec, b, REC_CAP); gr_init(&g_show, b + REC_CAP, REC_CAP); gr_init(&g_prev, b + 2 * REC_CAP, REC_CAP); g_rec_on = 1;
    if (g_extra_on) logf_("fps=%d: gravando o desenho de cada tick para os quadros extras", cfg.fps);
    else logf_("contorno: gravando o desenho de cada quadro (fps=30, sem quadros extras)");
}
// começo do instantâneo (fim do after_swap): estado inicial lido do OpenGL, para a repetição começar igual
static void tag_new_frame(void);
static void prims_refresh(void);
static void rec_start(void) {
    if (!g_rec_on) return;
    gr_reset(&g_rec); g_rec_draws = 0;
    tag_new_frame(); g_tag_n = 0;
    static const GLenum caps[] = { GL_BLEND, GL_DEPTH_TEST, GL_ALPHA_TEST, GL_TEXTURE_2D, GL_CULL_FACE, GL_SCISSOR_TEST };
    for (size_t i = 0; i < sizeof caps / sizeof *caps; i++) rec(glIsEnabled(caps[i]) ? GR_ENABLE : GR_DISABLE, caps[i], 0, 0, NULL, 0);
    GLint v[4] = { 0 }, w = 0; GLfloat f = 0; double d[4];
    glGetIntegerv(GL_BLEND_SRC, v); glGetIntegerv(GL_BLEND_DST, v + 1); rec(GR_BLENDFUNC, (unsigned)v[0], (unsigned)v[1], 0, NULL, 0);
    glGetIntegerv(GL_ALPHA_TEST_FUNC, &w); glGetFloatv(GL_ALPHA_TEST_REF, &f); d[0] = f; rec(GR_ALPHAFUNC, (unsigned)w, 0, 0, d, 1);
    glGetIntegerv(GL_DEPTH_FUNC, &w); rec(GR_DEPTHFUNC, (unsigned)w, 0, 0, NULL, 0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &w); rec(GR_BIND, GL_TEXTURE_2D, (unsigned)w, 0, NULL, 0);
    glGetIntegerv(GL_VIEWPORT, v); for (int i = 0; i < 4; i++) d[i] = v[i]; rec(GR_VIEWPORT | GR_RAW, 0, 0, 0, d, 4);
    glGetIntegerv(GL_SCISSOR_BOX, v); for (int i = 0; i < 4; i++) d[i] = v[i]; rec(GR_SCISSOR | GR_RAW, 0, 0, 0, d, 4);
    glGetIntegerv(GL_MATRIX_MODE, &w); rec(GR_MATRIXMODE, (unsigned)w, 0, 0, NULL, 0);
    prims_refresh();
}
// fim do instantâneo (troca do jogo): A <- B <- gravado e casamento do par; o próximo começa no fim do after_swap
static long g_rec_full;                                   // debug: ticks que não couberam no instantâneo
static void rec_close(void) {
    if (!g_rec_on) return;
    int ok = g_rec.n > 0 && g_rec_draws > 0 && !g_rec.overflow && !g_rec_bad;   // tick sem desenho (pulado) não vale
    if (g_rec.overflow) g_rec_full++;
    pt_capture(&g_pt_rec);
    GR_SNAP t = g_prev; g_prev = g_show; g_show = g_rec; g_rec = t;   // A <- B <- tick gravado; grava o próximo no antigo A
    PT_TAB pt = g_pt_prev; g_pt_prev = g_pt_show; g_pt_show = g_pt_rec; g_pt_rec = pt;
    g_prev_ok = g_rec_ok; g_prev_t = g_show_t; g_prev_tick = g_show_tick;
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    g_rec_ok = ok; g_show_t = now.QuadPart; g_show_tick = *(volatile DWORD *)0x4d0708;
    g_pair_ok = g_rec_ok && g_prev_ok && g_tag_on && g_show_tick == g_prev_tick + 1 && g_show_t > g_prev_t;
    if (g_pair_ok) pair_prepare();
    g_rec_bad = 0;
}
static int pr_proj;                                  // diagnóstico do HUD: última projeção (1 glOrtho, 2 glFrustum, 3 glLoadMatrix)
static float g_ortho_h = 1440, g_ortho_cx; static int g_ortho_up = 1;   // altura e sentido do último glOrtho (sombra do HUD)
static void sh_reset(void);
static void medal_reset(void);
static void power_reset(void);
static void hud_mark_tex(GLuint name, int kind);
static void sh_tick(void);
static int g_scissor_on;
static long g_frames;
// o fim da cena deste quadro (limpeza só da profundidade com cena nova) já fez o bloom da cena (fx_scene_bloom) e
// zerou o alfa do alvo, que guarda a cobertura do HUD desenhado depois (hud_mark); valem até o fim do quadro
static int g_fx_bloom_scene, g_hud_cov;
static void frame_flags_reset(void) { g_fx_bloom_scene = g_hud_cov = 0; }
#define LOGN(counter, lim, ...) do { if (cfg.log_gl && (counter)++ < (lim)) logf_(__VA_ARGS__); } while (0)

static VA_STATE g_vas;                               // 0.15: desenho 3D (|z| >= 50) e viewports desde o último ajuste (vastate.c)
static void APIENTRY h_Viewport(GLint x, GLint y, GLsizei w, GLsizei h) {
    { double d[4] = { x, y, w, h }; rec(GR_VIEWPORT, 0, 0, 0, d, 4); }
    update_rect();
    LOGN(n_vp, 40, "glViewport(%d,%d,%d,%d) jogo %dx%d janela %dx%d", x, y, w, h, g_gw, g_gh, g_winw, g_winh);
    map_rect(&x, &y, &w, &h); r_Viewport(x, y, w, h);
    vas_viewport(&g_vas, x, y, w, h);
}
static void APIENTRY h_Scissor(GLint x, GLint y, GLsizei w, GLsizei h) {
    { double d[4] = { x, y, w, h }; rec(GR_SCISSOR, 0, 0, 0, d, 4); }
    LOGN(n_sc, 20, "glScissor(%d,%d,%d,%d)", x, y, w, h);
    map_rect(&x, &y, &w, &h); r_Scissor(x, y, w, h);
}
static void APIENTRY h_Enable(GLenum c) { rec(GR_ENABLE, c, 0, 0, NULL, 0); if (c == GL_SCISSOR_TEST) g_scissor_on = 1; r_Enable(c); }
static void APIENTRY h_Disable(GLenum c) { rec(GR_DISABLE, c, 0, 0, NULL, 0); if (c == GL_SCISSOR_TEST) g_scissor_on = 0; r_Disable(c); }
static void APIENTRY h_Ortho(GLdouble l, GLdouble r, GLdouble b, GLdouble t, GLdouble n, GLdouble f) {
    pr_proj = 1;
    { double d[6] = { l, r, b, t, n, f }; rec(GR_ORTHO, 0, 0, 0, d, 6); }
    if (t != b) { g_ortho_h = (float)fabs(t - b); g_ortho_up = t > b; }
    g_ortho_cx = (float)((l + r) / 2);
    LOGN(n_or, 30, "glOrtho(%g,%g,%g,%g,%g,%g) modo %04x", l, r, b, t, n, f, g_mode);
    r_Ortho(l, r, b, t, n, f);
}
static void APIENTRY h_Frustum(GLdouble l, GLdouble r, GLdouble b, GLdouble t, GLdouble n, GLdouble f) {
    pr_proj = 2;
    LOGN(n_fr, 30, "glFrustum(%g,%g,%g,%g,%g,%g) aspecto %.3f", l, r, b, t, n, f, (r - l) / (t - b));
    r_Frustum(l, r, b, t, n, f);
}
static void APIENTRY h_MatrixMode(GLenum m) { rec(GR_MATRIXMODE, m, 0, 0, NULL, 0); g_mode = m; r_MatrixMode(m); }
static void rec_no_matrix(void) { static int n; if (g_rec_on && !g_replaying && !n++) logf_("fps: o jogo chamou glLoadMatrix (nao gravado nos quadros extras)"); }
static void APIENTRY h_LoadMatrixf(const GLfloat *m) {
    rec_no_matrix();
    if (g_mode == GL_PROJECTION) pr_proj = 3;
    if (g_mode == GL_PROJECTION)
        LOGN(n_lm, 30, "glLoadMatrixf(PROJ) %g %g %g %g | %g %g %g %g | %g %g %g %g | %g %g %g %g",
             m[0], m[4], m[8], m[12], m[1], m[5], m[9], m[13], m[2], m[6], m[10], m[14], m[3], m[7], m[11], m[15]);
    r_LoadMatrixf(m);
}
static void APIENTRY h_LoadMatrixd(const GLdouble *m) {
    rec_no_matrix();
    if (g_mode == GL_PROJECTION)
        LOGN(n_lm, 30, "glLoadMatrixd(PROJ) %g %g %g %g | %g %g %g %g", m[0], m[4], m[8], m[12], m[1], m[5], m[9], m[13]);
    r_LoadMatrixd(m);
}
static void toon_snap(void);
static void fx_scene_bloom(void);
static void hud_mark(void);
static void mn_new_pass(void);
static int va_scene_end(void);
static void va_frame_end(void);
static inline void va_mark(float z) { vas_vertex(&g_vas, z); }
static void APIENTRY h_Clear(GLbitfield mask) {
    rec(GR_CLEAR, mask, 0, 0, NULL, 0);
    if (mask == GL_DEPTH_BUFFER_BIT) {                    // fim da cena 3D, antes do HUD
        // na pausa há uma 2ª limpeza depois do HUD (medalhões, relógio) e da claquete: o bloom fica o da 1ª, só da cena
        const char *w = g_where; g_where = "menu Video"; int fresh = va_scene_end(); g_where = "copia da cena"; toon_snap();
        if (fresh) { fx_scene_bloom(); hud_mark(); }
        g_where = w;
    }
    else if (cfg.debug) { static int nl; if (nl < 6 && (mask & GL_DEPTH_BUFFER_BIT)) { nl++; logf_("menu Video: limpeza %04x (3D antes: %d)", mask, g_vas.dirty); } }
    if (mask & GL_COLOR_BUFFER_BIT) { mn_new_pass(); vas_color_clear(&g_vas); frame_flags_reset(); }
    r_Clear(mask);
}
static void APIENTRY h_ReadPixels(GLint x, GLint y, GLsizei w, GLsizei h, GLenum f, GLenum t, void *p) {
    LOGN(n_rp, 20, "glReadPixels(%d,%d,%d,%d)", x, y, w, h);
    r_ReadPixels(x, y, w, h, f, t, p);
}
static void hd_forget_bound(void);
static void APIENTRY h_CopyTexImage2D(GLenum tg, GLint lv, GLenum fmt, GLint x, GLint y, GLsizei w, GLsizei h, GLint b) {
    LOGN(n_ct, 20, "glCopyTexImage2D(%d,%d,%d,%d)", x, y, w, h);
    if (lv == 0 && tg == GL_TEXTURE_2D) hd_forget_bound();
    r_CopyTexImage2D(tg, lv, fmt, x, y, w, h, b);
}
static void APIENTRY h_CopyTexSubImage2D(GLenum tg, GLint lv, GLint xo, GLint yo, GLint x, GLint y, GLsizei w, GLsizei h) {
    LOGN(n_ct, 20, "glCopyTexSubImage2D(%d,%d,%d,%d)", x, y, w, h);
    r_CopyTexSubImage2D(tg, lv, xo, yo, x, y, w, h);
}
static void APIENTRY h_DrawPixels(GLsizei w, GLsizei h, GLenum f, GLenum t, const void *p) {
    LOGN(n_dp, 20, "glDrawPixels(%d,%d)", w, h);
    r_DrawPixels(w, h, f, t, p);
}

static HGLRC g_fbo_rc; static int g_fbo_ok;
static void fbo_setup(HGLRC rc);
static volatile LONG g_kr, g_klod;
static void debug_keys(void);
static void icons_sync(void);
static void cena_keys(void); static void cena_sync(void);   // B6: Ctrl+F12
static void hd_reset(void);
static HGLRC g_hd_rc;                               // contexto dono das texturas marcadas como HD
static void mc_frame_end(void);
static void mn_frame_end(void);
static void mn_reset(void);
// limpa as barras laterais para o próximo quadro (o jogo pode não limpar a cor)
static void clear_bars(void) {
    if (scaling_active() && r_Clear && r_Scissor && (g_vx > 0 || g_vy > 0)) {
        // limpa as barras para o próximo quadro (o jogo pode não limpar a cor)
        int S = g_S;
        GLboolean on = g_scissor_on;
        GLfloat cc[4]; glGetFloatv(GL_COLOR_CLEAR_VALUE, cc);
        glClearColor(0, 0, 0, 1);
        r_Enable(GL_SCISSOR_TEST);
        if (g_vx > 0) {
            r_Scissor(0, 0, g_vx * S, g_winh * S); r_Clear(GL_COLOR_BUFFER_BIT);
            r_Scissor((g_vx + g_vw) * S, 0, (g_winw - g_vx - g_vw) * S, g_winh * S); r_Clear(GL_COLOR_BUFFER_BIT);
        } else {
            r_Scissor(0, 0, g_winw * S, g_vy * S); r_Clear(GL_COLOR_BUFFER_BIT);
            r_Scissor(0, (g_vy + g_vh) * S, g_winw * S, (g_winh - g_vy - g_vh) * S); r_Clear(GL_COLOR_BUFFER_BIT);
        }
        glClearColor(cc[0], cc[1], cc[2], cc[3]);
        if (on) r_Enable(GL_SCISSOR_TEST); else r_Disable(GL_SCISSOR_TEST);
    }
}
static int g_swap_skipped;   // a troca do jogo não mostrou o quadro (60 fps: quem mostra é o mod)
// estabilidade (0.16, G0): tempo de cada quadro mostrado, para o "1% pior" do log de fps
#define FT_CAP 8192
static float g_ft[FT_CAP]; static int g_ftn; static LONGLONG g_ft_last;
static void frame_mark(void) {
    static LARGE_INTEGER f;
    LARGE_INTEGER t; QueryPerformanceCounter(&t);
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    if (g_ft_last && g_ftn < FT_CAP) g_ft[g_ftn++] = (float)((t.QuadPart - g_ft_last) * 1000.0 / f.QuadPart);
    g_ft_last = t.QuadPart;
}
static void gl_err_watch(void) {                     // debug=1: erros do OpenGL, uma olhada por segundo
    static DWORD last; static int nl;
    DWORD now = GetTickCount();
    if (!cfg.debug || now - last < 1000 || !wglGetCurrentContext()) return;
    last = now;
    GLenum e, first = 0; int n = 0;
    while ((e = glGetError()) != GL_NO_ERROR && n < 16) { if (!n) first = e; n++; }
    if (n && nl < 30) { nl++; logf_("estabilidade: %d erro(s) do OpenGL no ultimo segundo (primeiro %04x)", n, first); }
}
static void after_swap(void) {
    if (g_swap_skipped) g_swap_skipped = 0; else { g_frames++; frame_mark(); }
    gl_err_watch();
    sh_tick();
    mc_frame_end(); mn_frame_end();
    clear_bars();
    static DWORD t0, a0; static long f0, af0; static int slow; DWORD now = GetTickCount();
    if (!t0) { t0 = a0 = now; f0 = af0 = g_frames; }
    if (now - t0 >= 10000) {
        float avg, low; int stalls; fx_frame_stats(g_ft, g_ftn, &avg, &low, &stalls);
        char sb[48] = ""; if (stalls) snprintf(sb, sizeof sb, "; %d parada(s) acima de 1 s fora da conta", stalls);
        logf_("fps: %.1f (jogo %dx%d, janela %dx%d, interno x%d); 1%% pior %.1f em %d quadros%s", (g_frames - f0) * 1000.0 / (now - t0),
              g_gw, g_gh, g_winw, g_winh, g_S, low, g_ftn, sb);
        if (cfg.debug) { EnterCriticalSection(&g_lock); game_log_flush(); LeaveCriticalSection(&g_lock); }
        if (cfg.debug) {                                 // limites internos do jogo (texturas e efeitos sonoros da fase)
            static int last[5] = { -1, -1, -1, -1, -1 };
            int v[5] = { *(volatile int *)0x4d07a0, *(volatile int *)0x48838c, *(volatile int *)0x488390, *(volatile int *)0x4d079c,
                         *(volatile short *)0x63bb7a };
            if (memcmp(v, last, sizeof v)) {
                memcpy(last, v, sizeof v);
                logf_("jogo: ultimo id de textura %d, variantes (desce de 990) em %d, de arquivo (sobe de 991) em %d, texturas %d; efeitos sonoros %d de 162",
                      v[0], v[1], v[2], v[3], v[4]);
            }
        }
        t0 = now; f0 = g_frames; g_ftn = 0;
    }
    // qualidade automática: com foco no jogo, se não segurar ~30 fps por 5 janelas de 2 s (10 s), reduz o antisserrilhado
    if (now - a0 >= 2000) {
        double fps = (g_frames - af0) * 1000.0 / (now - a0);
        a0 = now; af0 = g_frames;
        int focused = 0; { HWND fg = GetForegroundWindow(); DWORD pid = 0; if (fg) GetWindowThreadProcessId(fg, &pid); focused = pid == GetCurrentProcessId(); }
        int ingame = *(volatile int *)0x4d0800 == 2;   // só durante o jogo (vídeos e menus rodam a outro ritmo)
        if (cfg.auto_quality && focused && ingame && g_fbo_ok && fps >= 8 && fps < 26.5) slow++; else slow = 0;
        if (slow >= 5) {
            slow = 0;
            if (cfg.ssaa > 1) cfg.ssaa = 1; else if (cfg.msaa > 2) cfg.msaa = 2; else if (cfg.msaa) cfg.msaa = 0; else fx.on = 0;
            logf_("qualidade automatica: %.1f fps -> supersampling %dx, MSAA %dx, efeitos %s", fps, cfg.ssaa, cfg.msaa, fx.on ? "sim" : "nao");
            fbo_setup(wglGetCurrentContext());   // libera o FBO atual e cria o novo
        }
    }
    cena_keys();
    icons_sync();
    cena_sync();
    if (cfg.debug) debug_keys();
    rec_start();
}

// ---- framebuffer interno: MSAA + supersampling sem mexer no formato de pixel da janela
#define GL_FRAMEBUFFER_EXT          0x8D40
#define GL_READ_FRAMEBUFFER_EXT     0x8CA8
#define GL_DRAW_FRAMEBUFFER_EXT     0x8CA9
#define GL_RENDERBUFFER_EXT         0x8D41
#define GL_COLOR_ATTACHMENT0_EXT    0x8CE0
#define GL_DEPTH_STENCIL_ATTACHMENT 0x821A
#define GL_DEPTH24_STENCIL8_EXT     0x88F0
#define GL_FRAMEBUFFER_COMPLETE_EXT 0x8CD5
#define GL_MAX_SAMPLES_EXT          0x8D57
#define GL_RGBA8_                   0x8058
typedef void (APIENTRY *PFN_GenX)(GLsizei, GLuint *);
typedef void (APIENTRY *PFN_BindX)(GLenum, GLuint);
typedef void (APIENTRY *PFN_FBRB)(GLenum, GLenum, GLenum, GLuint);
typedef void (APIENTRY *PFN_RBSM)(GLenum, GLsizei, GLenum, GLsizei, GLsizei);
typedef void (APIENTRY *PFN_Blit)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);
typedef GLenum (APIENTRY *PFN_Check)(GLenum);
typedef void (APIENTRY *PFN_GenMip)(GLenum);
typedef void (APIENTRY *PFN_DelX)(GLsizei, const GLuint *);
static PFN_GenX x_GenFramebuffers, x_GenRenderbuffers;
static PFN_BindX x_BindFramebuffer, x_BindRenderbuffer;
static PFN_FBRB x_FramebufferRenderbuffer;
static PFN_RBSM x_RenderbufferStorageMultisample;
static PFN_Blit x_BlitFramebuffer;
static PFN_Check x_CheckFramebufferStatus;
static PFN_GenMip x_GenerateMipmap;
static PFN_DelX x_DeleteFramebuffers, x_DeleteRenderbuffers;
static GLuint g_fbo, g_res, g_rb[3];   // renderbuffers: cor e profundidade do FBO, cor do resolve
static int g_fbo_w, g_fbo_h;
static GLfloat g_max_aniso;

static void load_gl_ext(void) {
    static int tried; if (tried) return;
    if (!wglGetCurrentContext()) return;           // sem contexto o wglGetProcAddress devolve NULL
    PROC (WINAPI *gp)(LPCSTR) = r_wglGetProcAddress;
    if (!gp && g_gl) gp = (void *)GetProcAddress(g_gl, "wglGetProcAddress");
    if (!gp) return;
    tried = 1;
    x_GenFramebuffers = (void *)gp("glGenFramebuffers");
    x_GenRenderbuffers = (void *)gp("glGenRenderbuffers");
    x_BindFramebuffer = (void *)gp("glBindFramebuffer");
    x_BindRenderbuffer = (void *)gp("glBindRenderbuffer");
    x_FramebufferRenderbuffer = (void *)gp("glFramebufferRenderbuffer");
    x_RenderbufferStorageMultisample = (void *)gp("glRenderbufferStorageMultisample");
    x_BlitFramebuffer = (void *)gp("glBlitFramebuffer");
    x_CheckFramebufferStatus = (void *)gp("glCheckFramebufferStatus");
    x_GenerateMipmap = (void *)gp("glGenerateMipmap");
    x_DeleteFramebuffers = (void *)gp("glDeleteFramebuffers");
    x_DeleteRenderbuffers = (void *)gp("glDeleteRenderbuffers");
    int fbo = x_GenFramebuffers && x_GenRenderbuffers && x_BindFramebuffer && x_BindRenderbuffer && x_FramebufferRenderbuffer
              && x_RenderbufferStorageMultisample && x_BlitFramebuffer;
    if (!fbo) x_BlitFramebuffer = NULL;            // sem o conjunto completo, nada de FBO
    const char *ext = (const char *)glGetString(GL_EXTENSIONS);
    if (ext && strstr(ext, "GL_EXT_texture_filter_anisotropic")) glGetFloatv(0x84FF /* MAX_TEXTURE_MAX_ANISOTROPY */, &g_max_aniso);
    logf_("GL extra: FBO %s, mipmap %s, anisotropia max %.0fx", fbo ? "ok" : "indisponivel", x_GenerateMipmap ? "ok" : "indisponivel", g_max_aniso);
}

static void del_fbo(GLuint *fb, GLuint *rb, int nrb) {
    if (*fb && x_DeleteFramebuffers) x_DeleteFramebuffers(1, fb);
    for (int i = 0; i < nrb; i++) if (rb[i] && x_DeleteRenderbuffers) x_DeleteRenderbuffers(1, &rb[i]);
    *fb = 0; for (int i = 0; i < nrb; i++) rb[i] = 0;
}
// FBO com renderbuffers próprios (rb[0] cor, rb[1] profundidade). Falta de memória ou formato recusado = 0.
static GLuint make_fbo(int w, int h, int samples, int depth, GLuint *rb) {
    GLuint fb = 0;
    while (glGetError() != GL_NO_ERROR) {}
    x_GenFramebuffers(1, &fb);
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, fb);
    x_GenRenderbuffers(depth ? 2 : 1, rb);
    x_BindRenderbuffer(GL_RENDERBUFFER_EXT, rb[0]);
    x_RenderbufferStorageMultisample(GL_RENDERBUFFER_EXT, samples, GL_RGBA8_, w, h);
    x_FramebufferRenderbuffer(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_RENDERBUFFER_EXT, rb[0]);
    if (depth) {
        x_BindRenderbuffer(GL_RENDERBUFFER_EXT, rb[1]);
        x_RenderbufferStorageMultisample(GL_RENDERBUFFER_EXT, samples, GL_DEPTH24_STENCIL8_EXT, w, h);
        x_FramebufferRenderbuffer(GL_FRAMEBUFFER_EXT, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER_EXT, rb[1]);
    }
    GLenum err = glGetError();
    GLenum st = x_CheckFramebufferStatus ? x_CheckFramebufferStatus(GL_FRAMEBUFFER_EXT) : GL_FRAMEBUFFER_COMPLETE_EXT;
    if (st != GL_FRAMEBUFFER_COMPLETE_EXT || err == 0x0505 /* GL_OUT_OF_MEMORY */) {
        logf_("FBO %dx%d x%d recusado (status %04x, erro %04x)", w, h, samples, st, err);
        x_BindFramebuffer(GL_FRAMEBUFFER_EXT, 0);
        del_fbo(&fb, rb, depth ? 2 : 1);
        return 0;
    }
    return fb;
}


// ---- pós-processamento: a imagem interna vira textura e passa por shaders antes de ir para a janela
//   1) resolve do MSAA para textura   2) redução do supersampling (média SxS)   3) bloom em 1/4 da tela
//   4) passe final: nitidez CAS + bloom + contraste/saturação + vinheta
#define GL_FRAGMENT_SHADER_ 0x8B30
#define GL_VERTEX_SHADER_   0x8B31
#define GL_COMPILE_STATUS_  0x8B81
#define GL_LINK_STATUS_     0x8B82
#define GL_TEXTURE0_        0x84C0
#define GL_CLAMP_TO_EDGE_   0x812F
typedef GLuint (APIENTRY *PFN_CrSh)(GLenum);
typedef void (APIENTRY *PFN_ShSrc)(GLuint, GLsizei, const char *const *, const GLint *);
typedef void (APIENTRY *PFN_Obj)(GLuint);
typedef void (APIENTRY *PFN_GetObjiv)(GLuint, GLenum, GLint *);
typedef void (APIENTRY *PFN_GetLog)(GLuint, GLsizei, GLsizei *, char *);
typedef GLuint (APIENTRY *PFN_CrProg)(void);
typedef void (APIENTRY *PFN_Attach)(GLuint, GLuint);
typedef GLint (APIENTRY *PFN_GetUni)(GLuint, const char *);
typedef void (APIENTRY *PFN_U1i)(GLint, GLint);
typedef void (APIENTRY *PFN_U1f)(GLint, GLfloat);
typedef void (APIENTRY *PFN_U2f)(GLint, GLfloat, GLfloat);
typedef void (APIENTRY *PFN_U3f)(GLint, GLfloat, GLfloat, GLfloat);
typedef void (APIENTRY *PFN_U4f)(GLint, GLfloat, GLfloat, GLfloat, GLfloat);
typedef void (APIENTRY *PFN_ActTex)(GLenum);
typedef void (APIENTRY *PFN_FBTex)(GLenum, GLenum, GLenum, GLuint, GLint);
static PFN_CrSh y_CreateShader; static PFN_ShSrc y_ShaderSource; static PFN_Obj y_CompileShader, y_LinkProgram, y_UseProgram;
static PFN_GetObjiv y_GetShaderiv, y_GetProgramiv; static PFN_GetLog y_GetShaderInfoLog, y_GetProgramInfoLog;
static PFN_CrProg y_CreateProgram; static PFN_Attach y_AttachShader; static PFN_GetUni y_GetUniformLocation;
static PFN_U1i y_Uniform1i; static PFN_U1f y_Uniform1f; static PFN_U2f y_Uniform2f; static PFN_U3f y_Uniform3f; static PFN_U4f y_Uniform4f;
static PFN_ActTex y_ActiveTexture; static PFN_FBTex y_FramebufferTexture2D;

enum { FX_FULL, FX_HALF, FX_B1, FX_B2, FX_N };    // texturas: interna, tela, bloom A, bloom B
static GLuint g_fx_fb[FX_N], g_fx_tex[FX_N];
static int g_fx_w[FX_N], g_fx_h[FX_N];
static GLuint g_fx_down, g_fx_bright, g_fx_blur, g_fx_final;
static HGLRC g_fx_prog_rc;
static int g_fx_ok, g_fx_bypass;   // bypass: debug F11 mostra a imagem sem os efeitos

static const char *fx_vs =
    "#version 110\n"
    "varying vec2 uv;\n"
    "void main() { uv = gl_Vertex.xy * 0.5 + 0.5; gl_Position = vec4(gl_Vertex.xy, 0.0, 1.0); }\n";
static const char *fx_fs_down =                    // média de SxS texels da imagem interna
    "#version 110\n"
    "uniform sampler2D tex; uniform vec2 px; uniform float S; varying vec2 uv;\n"
    "void main() {\n"
    "  vec2 base = uv - px * (S * 0.5 - 0.5); vec4 a = vec4(0.0);\n"
    "  for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++)\n"
    "    if (float(x) < S && float(y) < S) a += texture2D(tex, base + px * vec2(float(x), float(y)));\n"
    "  gl_FragColor = a / (S * S);\n"
    "}\n";
static const char *fx_fs_bright =                  // reduz 4x4 e guarda só o que é claro (joelho suave)
    "#version 110\n"
    "uniform sampler2D tex; uniform vec2 px; uniform float thr; varying vec2 uv;\n"
    "void main() {\n"
    "  vec3 c = (texture2D(tex, uv + px * vec2(-1.0, -1.0)).rgb + texture2D(tex, uv + px * vec2(1.0, -1.0)).rgb +\n"
    "            texture2D(tex, uv + px * vec2(-1.0, 1.0)).rgb + texture2D(tex, uv + px * vec2(1.0, 1.0)).rgb) * 0.25;\n"
    "  float l = max(c.r, max(c.g, c.b));\n"
    "  gl_FragColor = vec4(c * smoothstep(thr, thr + 0.25, l), 1.0);\n"
    "}\n";
static const char *fx_fs_blur =                    // gaussiana de 9 amostras em 5 leituras lineares
    "#version 110\n"
    "uniform sampler2D tex; uniform vec2 dir; varying vec2 uv;\n"
    "void main() {\n"
    "  vec3 c = texture2D(tex, uv).rgb * 0.2270270270;\n"
    "  c += (texture2D(tex, uv + dir * 1.3846153846).rgb + texture2D(tex, uv - dir * 1.3846153846).rgb) * 0.3162162162;\n"
    "  c += (texture2D(tex, uv + dir * 3.2307692308).rgb + texture2D(tex, uv - dir * 3.2307692308).rgb) * 0.0702702703;\n"
    "  gl_FragColor = vec4(c, 1.0);\n"
    "}\n";
static const char *fx_fs_final =
    "#version 110\n"
    "uniform sampler2D tex; uniform sampler2D btex; uniform vec2 px;\n"
    "uniform float sharp, bloom, con, sat, vig, gam, hud; varying vec2 uv;\n"
    "vec3 T(float x, float y) { return texture2D(tex, uv + px * vec2(x, y)).rgb; }\n"
    "void main() {\n"
    "  vec3 e = T(0.0, 0.0), c = e;\n"
    "  if (sharp > 0.0) {\n"                          // AMD FidelityFX CAS (contrast adaptive sharpening)
    "    vec3 a = T(-1.0, -1.0), b = T(0.0, -1.0), cc = T(1.0, -1.0), d = T(-1.0, 0.0), f = T(1.0, 0.0);\n"
    "    vec3 g = T(-1.0, 1.0), h = T(0.0, 1.0), i = T(1.0, 1.0);\n"
    "    vec3 mn = min(min(min(d, e), min(f, b)), h); mn += min(mn, min(min(a, cc), min(g, i)));\n"
    "    vec3 mx = max(max(max(d, e), max(f, b)), h); mx += max(mx, max(max(a, cc), max(g, i)));\n"
    "    vec3 amp = sqrt(clamp(min(mn, 2.0 - mx) / max(mx, vec3(0.0001)), 0.0, 1.0));\n"
    "    vec3 w = amp * (-1.0 / mix(8.0, 5.0, sharp));\n"
    "    c = clamp(((b + d + f + h) * w + e) / (1.0 + 4.0 * w), 0.0, 1.0);\n"
    "  }\n"
    "  float cov = hud > 0.5 ? sqrt(clamp(texture2D(tex, uv).a, 0.0, 1.0)) : 0.0;\n"   // o HUD fica fora do bloom da cena
    "  c += bloom * (1.0 - cov) * texture2D(btex, uv).rgb;\n"
    "  c = pow(clamp(c, 0.0, 1.0), vec3(gam));\n"            // brilho: gama, clareia os tons médios sem estourar o branco
    "  c = (c - 0.5) * con + 0.5;\n"
    "  float l = dot(c, vec3(0.2126, 0.7152, 0.0722));\n"
    "  c = mix(vec3(l), c, sat);\n"
    "  c *= 1.0 - vig * smoothstep(0.7, 1.45, length((uv - 0.5) * 2.0));\n"
    "  gl_FragColor = vec4(clamp(c, 0.0, 1.0), 1.0);\n"
    "}\n";

static int fx_load(void) {
    static int tried, ok; if (tried) return ok;
    PROC (WINAPI *gp)(LPCSTR) = r_wglGetProcAddress;
    if (!gp && g_gl) gp = (void *)GetProcAddress(g_gl, "wglGetProcAddress");
    if (!gp || !wglGetCurrentContext()) return 0;
    tried = 1;
    #define L(v, n) v = (void *)gp(n)
    L(y_CreateShader, "glCreateShader"); L(y_ShaderSource, "glShaderSource"); L(y_CompileShader, "glCompileShader");
    L(y_GetShaderiv, "glGetShaderiv"); L(y_GetShaderInfoLog, "glGetShaderInfoLog"); L(y_CreateProgram, "glCreateProgram");
    L(y_AttachShader, "glAttachShader"); L(y_LinkProgram, "glLinkProgram"); L(y_GetProgramiv, "glGetProgramiv");
    L(y_GetProgramInfoLog, "glGetProgramInfoLog"); L(y_UseProgram, "glUseProgram"); L(y_GetUniformLocation, "glGetUniformLocation");
    L(y_Uniform1i, "glUniform1i"); L(y_Uniform1f, "glUniform1f"); L(y_Uniform2f, "glUniform2f"); L(y_Uniform3f, "glUniform3f"); L(y_Uniform4f, "glUniform4f");
    L(y_ActiveTexture, "glActiveTexture"); L(y_FramebufferTexture2D, "glFramebufferTexture2D");
    #undef L
    ok = y_CreateShader && y_ShaderSource && y_CompileShader && y_GetShaderiv && y_GetShaderInfoLog && y_CreateProgram &&
         y_AttachShader && y_LinkProgram && y_GetProgramiv && y_GetProgramInfoLog && y_UseProgram && y_GetUniformLocation &&
         y_Uniform1i && y_Uniform1f && y_Uniform2f && y_ActiveTexture && y_FramebufferTexture2D;
    if (!ok) logf_("pos-processamento: placa sem shaders GLSL, desligado");
    return ok;
}
static GLuint fx_shader(GLenum type, const char *src, const char *name) {
    GLuint sh = y_CreateShader(type);
    y_ShaderSource(sh, 1, &src, NULL);
    y_CompileShader(sh);
    GLint ok = 0; y_GetShaderiv(sh, GL_COMPILE_STATUS_, &ok);
    if (!ok) { char log[1024] = ""; y_GetShaderInfoLog(sh, sizeof log, NULL, log); logf_("shader %s nao compilou: %s", name, log); return 0; }
    return sh;
}
static GLuint fx_program(const char *fs, const char *name) {
    GLuint v = fx_shader(GL_VERTEX_SHADER_, fx_vs, "vertices"), f = fx_shader(GL_FRAGMENT_SHADER_, fs, name);
    if (!v || !f) return 0;
    GLuint p = y_CreateProgram();
    y_AttachShader(p, v); y_AttachShader(p, f); y_LinkProgram(p);
    GLint ok = 0; y_GetProgramiv(p, GL_LINK_STATUS_, &ok);
    if (!ok) { char log[1024] = ""; y_GetProgramInfoLog(p, sizeof log, NULL, log); logf_("programa %s nao ligou: %s", name, log); return 0; }
    return p;
}
static void fx_free(void) {
    for (int i = 0; i < FX_N; i++) {
        if (g_fx_fb[i] && x_DeleteFramebuffers) x_DeleteFramebuffers(1, &g_fx_fb[i]);
        if (g_fx_tex[i]) glDeleteTextures(1, &g_fx_tex[i]);
        g_fx_fb[i] = g_fx_tex[i] = 0;
    }
    g_fx_ok = 0;
}
// textura + FBO; nomes de textura fixos e altos para não cruzar com os do jogo
static int fx_target(int i, int w, int h) {
    g_fx_tex[i] = GLN_FX_BASE + i; g_fx_w[i] = w; g_fx_h[i] = h;
    glBindTexture(GL_TEXTURE_2D, g_fx_tex[i]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8_, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE_);
    x_GenFramebuffers(1, &g_fx_fb[i]);
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, g_fx_fb[i]);
    y_FramebufferTexture2D(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, g_fx_tex[i], 0);
    GLenum st = x_CheckFramebufferStatus ? x_CheckFramebufferStatus(GL_FRAMEBUFFER_EXT) : GL_FRAMEBUFFER_COMPLETE_EXT;
    return st == GL_FRAMEBUFFER_COMPLETE_EXT;
}
static int fx_setup(HGLRC rc, int iw, int ih, int S) {
    fx_free();
    if (!fx.on || !fx_load()) return 0;
    if (g_fx_prog_rc != rc) {
        g_fx_down = fx_program(fx_fs_down, "reducao"); g_fx_bright = fx_program(fx_fs_bright, "brilho");
        g_fx_blur = fx_program(fx_fs_blur, "desfoque"); g_fx_final = fx_program(fx_fs_final, "final");
        g_fx_prog_rc = rc;
    }
    if (!g_fx_down || !g_fx_bright || !g_fx_blur || !g_fx_final) { fx.on = 0; return 0; }
    GLint oldtex = 0; glGetIntegerv(GL_TEXTURE_BINDING_2D, &oldtex);
    while (glGetError() != GL_NO_ERROR) {}
    int bw = g_winw / 4 > 1 ? g_winw / 4 : 1, bh = g_winh / 4 > 1 ? g_winh / 4 : 1;
    int ok = fx_target(FX_FULL, iw, ih) && (S == 1 || fx_target(FX_HALF, g_winw, g_winh)) &&
             fx_target(FX_B1, bw, bh) && fx_target(FX_B2, bw, bh);
    if (glGetError() == 0x0505) ok = 0;
    glBindTexture(GL_TEXTURE_2D, (GLuint)oldtex);
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, 0);
    if (!ok) { logf_("pos-processamento: texturas recusadas, desligado"); fx_free(); return 0; }
    g_fx_ok = 1;
    logf_("pos-processamento: bloom %d%% (limiar %d%%), nitidez %d%%, saturacao %d%%, contraste %d%%, vinheta %d%%",
          fx.bloom, fx.threshold, fx.sharpen, fx.saturation, fx.contrast, fx.vignette);
    return 1;
}
// prepara um passe: destino, programa e textura de entrada na unidade 0
static GLuint fx_pass(GLuint prog, GLuint fb, GLuint src, int dst_w, int dst_h) {
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, fb);
    glViewport(0, 0, dst_w, dst_h);
    y_UseProgram(prog);
    glBindTexture(GL_TEXTURE_2D, src);
    y_Uniform1i(y_GetUniformLocation(prog, "tex"), 0);
    return prog;
}
static void fx_quad(void) { glRectf(-1, -1, 1, 1); }
#define U1(p, n, v) y_Uniform1f(y_GetUniformLocation(p, n), (GLfloat)(v))
#define U2(p, n, a, b) y_Uniform2f(y_GetUniformLocation(p, n), (GLfloat)(a), (GLfloat)(b))
// roda com a imagem interna já resolvida em g_fx_tex[FX_FULL]; termina desenhando na janela (framebuffer 0)
static void fb_state_dump(void) {                  // debug: estado de cada framebuffer do pós-processamento, uma vez
    static int done; if (done || !cfg.debug || !x_CheckFramebufferStatus) return; done = 1;
    GLint keep = 0; glGetIntegerv(0x8CA6 /* GL_DRAW_FRAMEBUFFER_BINDING */, &keep);
    struct { const char *n; GLuint fb; } l[] = { { "jogo", g_fbo }, { "interna", g_fx_fb[FX_FULL] }, { "tela", g_fx_fb[FX_HALF] },
                                                 { "bloom A", g_fx_fb[FX_B1] }, { "bloom B", g_fx_fb[FX_B2] }, { "janela", 0 } };
    for (int i = 0; i < 6; i++) {
        x_BindFramebuffer(GL_DRAW_FRAMEBUFFER_EXT, l[i].fb);
        GLint db = 0; glGetIntegerv(0x0C01 /* GL_DRAW_BUFFER */, &db);
        logf_("estabilidade: framebuffer %s (%u): status %04x, draw buffer %04x", l[i].n, l[i].fb, x_CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER_EXT), db);
    }
    x_BindFramebuffer(GL_DRAW_FRAMEBUFFER_EXT, (GLuint)keep);
}
// bloom: claros em 1/4 da tela, desfoque 2x (H+V), em g_fx_tex[FX_B1]
static void fx_bloom(GLuint src, int sw, int sh) {
    int bw = g_fx_w[FX_B1], bh = g_fx_h[FX_B1];
    g_where = "pos: bloom";
    GLuint P = fx_pass(g_fx_bright, g_fx_fb[FX_B1], src, bw, bh);
    U2(P, "px", 1.0 / sw, 1.0 / sh); U1(P, "thr", fx.threshold / 100.0);
    fx_quad();
    for (int k = 0; k < 2; k++) {
        P = fx_pass(g_fx_blur, g_fx_fb[FX_B2], g_fx_tex[FX_B1], bw, bh); U2(P, "dir", 1.0 / bw, 0); fx_quad();
        P = fx_pass(g_fx_blur, g_fx_fb[FX_B1], g_fx_tex[FX_B2], bw, bh); U2(P, "dir", 0, 1.0 / bh); fx_quad();
    }
}
// fim da cena (limpeza da profundidade, antes do HUD): o bloom sai só da cena, sem o HUD em volta dos ícones
// (medalhões, relógio, moeda ficavam com uma auréola clara); no fim do quadro ele é só misturado
static void fx_scene_bloom(void) {
    if (!g_fx_ok || !fx.on || g_fx_bypass || fx.bloom <= 0 || !g_fbo_ok || wglGetCurrentContext() != g_fbo_rc) return;
    if (g_fx_w[FX_FULL] != g_fbo_w || g_fx_h[FX_FULL] != g_fbo_h) return;
    GLint fb = 0; glGetIntegerv(0x8CA6 /* GL_FRAMEBUFFER_BINDING */, &fb);
    if ((GLuint)fb != g_fbo) return;
    const char *w = g_where;
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    GLint tex0 = 0; y_ActiveTexture(GL_TEXTURE0_); glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
    glDisable(GL_SCISSOR_TEST); glDisable(GL_DEPTH_TEST); glDisable(GL_STENCIL_TEST); glDisable(GL_BLEND); glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE); glDisable(GL_COLOR_LOGIC_OP); glDisable(GL_DITHER); glDisable(GL_FOG);
    glColorMask(1, 1, 1, 1); glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    x_BindFramebuffer(GL_READ_FRAMEBUFFER_EXT, g_fbo); x_BindFramebuffer(GL_DRAW_FRAMEBUFFER_EXT, g_fx_fb[FX_FULL]);
    x_BlitFramebuffer(0, 0, g_fbo_w, g_fbo_h, 0, 0, g_fbo_w, g_fbo_h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    GLuint src = g_fx_tex[FX_FULL]; int sw = g_fx_w[FX_FULL], sh = g_fx_h[FX_FULL];
    if (g_S > 1) {
        g_where = "pos: reducao da cena";
        GLuint P = fx_pass(g_fx_down, g_fx_fb[FX_HALF], src, g_winw, g_winh);
        U2(P, "px", 1.0 / sw, 1.0 / sh); U1(P, "S", g_S);
        fx_quad();
        src = g_fx_tex[FX_HALF]; sw = g_winw; sh = g_winh;
    }
    fx_bloom(src, sw, sh);
    y_UseProgram(0);
    glBindTexture(GL_TEXTURE_2D, (GLuint)tex0);
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, g_fbo);
    glPopAttrib();
    g_where = w;
    g_fx_bloom_scene = 1;
    static int nl; if (!nl++) logf_("pos-processamento: bloom so da cena (sem o HUD)");
}
static void fx_run(void) {
    fb_state_dump();
    // o glPopAttrib do fim devolve o draw buffer do framebuffer em uso no push (COLOR_ATTACHMENT0 da imagem interna):
    // aplicado à janela, seria inválido (GL_INVALID_OPERATION a cada quadro até a 0.15). Volta ao de entrada antes.
    GLint entry_fb = 0; glGetIntegerv(0x8CA6 /* GL_DRAW_FRAMEBUFFER_BINDING */, &entry_fb);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glDisable(GL_SCISSOR_TEST); glDisable(GL_DEPTH_TEST); glDisable(GL_STENCIL_TEST); glDisable(GL_BLEND);
    glDisable(GL_ALPHA_TEST); glDisable(GL_CULL_FACE); glDisable(GL_COLOR_LOGIC_OP); glDisable(GL_DITHER);
    glColorMask(1, 1, 1, 1); glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    y_ActiveTexture(GL_TEXTURE0_ + 1); GLint tex1 = 0; glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex1);
    y_ActiveTexture(GL_TEXTURE0_);
    GLuint P, src = g_fx_tex[FX_FULL]; int sw = g_fx_w[FX_FULL], sh = g_fx_h[FX_FULL];
    if (g_S > 1) {                                   // supersampling: média SxS até o tamanho da janela
        g_where = "pos: reducao";
        P = fx_pass(g_fx_down, g_fx_fb[FX_HALF], src, g_winw, g_winh);
        U2(P, "px", 1.0 / sw, 1.0 / sh); U1(P, "S", g_S);
        fx_quad();
        src = g_fx_tex[FX_HALF]; sw = g_winw; sh = g_winh;
    }
    int on = !g_fx_bypass;
    if (fx.bloom > 0 && on && !g_fx_bloom_scene) fx_bloom(src, sw, sh);   // quadro sem a limpeza do HUD: tudo
    int hud = g_hud_cov && on;
    frame_flags_reset();
    y_ActiveTexture(GL_TEXTURE0_ + 1); glBindTexture(GL_TEXTURE_2D, g_fx_tex[FX_B1]);
    y_ActiveTexture(GL_TEXTURE0_);
    g_where = "pos: final na janela";
    P = fx_pass(g_fx_final, 0, src, g_winw, g_winh);
    y_Uniform1i(y_GetUniformLocation(P, "btex"), 1);
    U2(P, "px", 1.0 / sw, 1.0 / sh);
    U1(P, "sharp", on ? fx.sharpen / 100.0 : 0); U1(P, "bloom", on ? fx.bloom / 100.0 : 0);
    U1(P, "con", on ? fx.contrast / 100.0 : 1); U1(P, "sat", on ? fx.saturation / 100.0 : 1); U1(P, "vig", on ? fx.vignette / 100.0 : 0);
    U1(P, "gam", on ? 100.0 / fx.brightness : 1); U1(P, "hud", hud ? 1 : 0);
    fx_quad();
    y_UseProgram(0);
    y_ActiveTexture(GL_TEXTURE0_ + 1); glBindTexture(GL_TEXTURE_2D, (GLuint)tex1);
    y_ActiveTexture(GL_TEXTURE0_);
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, (GLuint)entry_fb);
    glPopAttrib();
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, 0);         // sai com a janela ligada, como até a 0.15 (troca, capturas, overlays)
}
#undef U1
#undef U2

// contorno (Projeto A): alvos próprios, criados junto com o FBO
static int toon_setup(HGLRC rc, int w, int h);
static void toon_free(void);
static void toon_forget(void);
static void toon_frame(int interp);
static HGLRC g_toon_prog_rc;   // contexto em que os programas do contorno foram compilados
static void va_setup(HGLRC rc, int w, int h);
static void va_free(void);
static void va_forget(void);
// libera os objetos do FBO (precisa do contexto dono atual)
static void fbo_free(void) {
    toon_free(); va_free();
    if (!g_fbo && !g_res && !g_fx_ok) return;
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, 0);
    del_fbo(&g_fbo, g_rb, 2);
    del_fbo(&g_res, g_rb + 2, 1);
    fx_free();
}

// Cria a imagem interna. Se a placa recusar (memória, limites), tenta algo mais leve: supersampling menor,
// depois MSAA menor, até desligar. Monitores 4K ficam sem supersampling (já são nítidos, e seria pesado demais).
static int va_keeps_fbo(void); static int g_va_nofbo;   // o passe do menu Video precisa do FBO (ver va_decide)
static void fbo_setup(HGLRC rc) {
    if (rc == g_fbo_rc) fbo_free();
    else { g_fbo = g_res = 0; memset(g_rb, 0, sizeof g_rb); memset(g_fx_fb, 0, sizeof g_fx_fb); memset(g_fx_tex, 0, sizeof g_fx_tex); g_fx_ok = 0; toon_forget(); va_forget(); }
    g_S = 1; g_fbo_ok = 0; g_fbo_rc = NULL;
    load_gl_ext();
    if ((cfg.msaa < 2 && cfg.ssaa < 2 && !fx.on && !toon_pre_on() && !va_keeps_fbo()) || !x_BlitFramebuffer) { g_fbo_rc = rc; return; }
    update_rect();
    if (!g_winw || !g_winh) return;                 // janela ainda sem tamanho: tenta de novo depois
    g_fbo_rc = rc;
    GLint maxs = 0; glGetIntegerv(GL_MAX_SAMPLES_EXT, &maxs);
    GLint maxrb = 0; glGetIntegerv(0x84E8 /* GL_MAX_RENDERBUFFER_SIZE */, &maxrb);
    int samples = cfg.msaa < 2 ? 0 : (cfg.msaa > maxs ? maxs : cfg.msaa);
    if (samples < 2) samples = 0;
    int S = cfg.ssaa < 1 ? 1 : cfg.ssaa > 4 ? 4 : cfg.ssaa;
    while (S > 1 && (long long)g_winw * S * g_winh * S > 5120LL * 2880) S--;   // teto: 2x de 2560x1440
    while (S > 1 && maxrb && (g_winw * S > maxrb || g_winh * S > maxrb)) S--;
    while (S > 1 || samples || fx.on || toon_pre_on() || va_keeps_fbo()) {
        int w = g_winw * S, h = g_winh * S;
        g_fbo = make_fbo(w, h, samples, 1, g_rb);
        int fxok = g_fbo && fx.on && fx_setup(rc, w, h, S);
        if (g_fbo && !fxok && !(S > 1 || samples || toon_pre_on() || va_keeps_fbo())) { fbo_free(); break; }   // sem efeitos, sem AA e sem contorno: o FBO não serve
        g_res = (g_fbo && !fxok && S > 1 && samples) ? make_fbo(w, h, 0, 0, g_rb + 2) : 0;   // resolve do MSAA antes de reduzir
        if (g_fbo && (fxok || !(S > 1 && samples && !g_res))) {
            g_fbo_w = w; g_fbo_h = h; g_fbo_ok = 1; g_S = S;
            toon_setup(rc, w, h);
            va_setup(rc, w, h);
            gl_debug_on();
            x_BindFramebuffer(GL_FRAMEBUFFER_EXT, g_fbo);
            cfg.ssaa = S; cfg.msaa = samples;       // a qualidade automática parte do que está em uso
            logf_("imagem interna %dx%d, MSAA %dx, supersampling %dx (janela %dx%d)%s", w, h, samples, S, g_winw, g_winh,
                  fxok ? ", com pos-processamento" : "");
            return;
        }
        fbo_free();
        if (S > 1) S--; else if (samples > 2) samples = 2; else if (samples) samples = 0; else if (fx.on) fx.on = 0; else { if (!toon_pre_on()) g_va_nofbo = 1; cfg.toon_outline = 0; toon_light_off(); }
        logf_("FBO: tentando supersampling %dx, MSAA %dx, efeitos %s", S, samples, fx.on ? "sim" : "nao");
    }
    cfg.ssaa = 1; cfg.msaa = 0;
    logf_("FBO desligado: imagem direto na janela");
}

static void fbo_present(void) {
    if (!g_fbo_ok || wglGetCurrentContext() != g_fbo_rc) return;
    va_frame_end();                                 // quadro com 3D e sem limpar a profundidade
    GLboolean sc = glIsEnabled(GL_SCISSOR_TEST);
    if (sc) glDisable(GL_SCISSOR_TEST);
    if (g_fx_ok) {
        x_BindFramebuffer(GL_READ_FRAMEBUFFER_EXT, g_fbo); x_BindFramebuffer(GL_DRAW_FRAMEBUFFER_EXT, g_fx_fb[FX_FULL]);
        x_BlitFramebuffer(0, 0, g_fbo_w, g_fbo_h, 0, 0, g_fbo_w, g_fbo_h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        fx_run();
        if (sc) glEnable(GL_SCISSOR_TEST);
        return;
    }
    if (g_S > 1 && g_res) {
        x_BindFramebuffer(GL_READ_FRAMEBUFFER_EXT, g_fbo); x_BindFramebuffer(GL_DRAW_FRAMEBUFFER_EXT, g_res);
        x_BlitFramebuffer(0, 0, g_fbo_w, g_fbo_h, 0, 0, g_fbo_w, g_fbo_h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        x_BindFramebuffer(GL_READ_FRAMEBUFFER_EXT, g_res);
    } else {
        x_BindFramebuffer(GL_READ_FRAMEBUFFER_EXT, g_fbo);
    }
    x_BindFramebuffer(GL_DRAW_FRAMEBUFFER_EXT, 0);
    x_BlitFramebuffer(0, 0, g_fbo_w, g_fbo_h, 0, 0, g_winw, g_winh, GL_COLOR_BUFFER_BIT, g_S > 1 ? GL_LINEAR : GL_NEAREST);
    if (sc) glEnable(GL_SCISSOR_TEST);
}
static void fbo_rebind(void) {
    if (g_fbo_ok && wglGetCurrentContext() == g_fbo_rc) x_BindFramebuffer(GL_FRAMEBUFFER_EXT, g_fbo);
}

// ---------------------------------------------------------------- 0.15: menu Vídeo no fim da cena
// O jogo aplica matiz, saturação e brilho do menu Vídeo nas paletas (0x407d30), antes da luz. Com o Brilho alto, a
// peça dos olhos da Vovó e do Piu-Piu (textura com a cor da pele, cheia) passa de 255 e vira creme, e a cabeça (cor
// por vértice, sem paleta) fica sem ajuste nenhum. Com color_adjust_scene=1 as paletas ficam com as cores originais e
// a mesma conta (modelo HSI do jogo, ca_adjust em coloradj.c) vai em cada pixel da cena 3D, já com a luz, quando o
// jogo limpa só a profundidade (fim da cena, antes do HUD): textura e cor por vértice recebem o mesmo ajuste. HUD e
// menus do mod ficam como estão. Com o menu Vídeo no padrão o passe não roda; sem FBO ou sem GLSL, fica como no jogo.
enum { VA_UNSET, VA_SCENE, VA_GAME };
static int g_va_mode;                 // decidido no primeiro ajuste de paleta e mantido na sessão (as texturas já feitas ficam)
static GLuint g_va_prog, g_va_fb; static HGLRC g_va_prog_rc; static int g_va_ok; static long g_va_runs, g_va_late;
static const char *va_fs =            // ca_rgb2hsi + ajuste + ca_hsi2rgb, linha a linha (coloradj.c); canais limitados a 0..1
    "#version 110\n"
    "uniform sampler2D tex; uniform float hue, sat, val; varying vec2 uv;\n"
    "float sx(float i, float s, float h) { return i * (1.0 + s * cos(radians(h)) / cos(radians(60.0 - h))); }\n"
    "void main() {\n"
    "  vec4 t = texture2D(tex, uv); float r = t.r, g = t.g, b = t.b;\n"
    "  float sum = r + g + b, mn = min(r, min(g, b)), i = sum / 3.0, h = 0.0, s = 0.0;\n"
    "  if (!(r == g && g == b)) {\n"
    "    s = 1.0 - 3.0 * mn / sum;\n"
    "    float num = 0.5 * ((r - g) + (r - b)), den = sqrt((r - g) * (r - g) + (r - b) * (g - b));\n"
    "    float c = den > 0.0 ? clamp(num / den, -1.0, 1.0) : 1.0;\n"
    "    h = degrees(acos(c)); if (b > g) h = 360.0 - h;\n"
    "  }\n"
    "  h += hue; if (h > 360.0) h -= 360.0;\n"
    "  s = min(s * sat, 1.0); i = min(i * val, 1.0); h = mod(h, 360.0);\n"
    "  float x = i * (1.0 - s); vec3 o;\n"
    "  if (h < 120.0) { o.b = x; o.r = sx(i, s, h); o.g = 3.0 * i - (o.r + o.b); }\n"
    "  else if (h < 240.0) { h -= 120.0; o.r = x; o.g = sx(i, s, h); o.b = 3.0 * i - (o.r + o.g); }\n"
    "  else { h -= 240.0; o.g = x; o.b = sx(i, s, h); o.r = 3.0 * i - (o.g + o.b); }\n"
    "  gl_FragColor = vec4(clamp(o, 0.0, 1.0), t.a);\n"
    "}\n";
static void va_forget(void) { g_va_fb = 0; g_va_ok = 0; }   // contexto novo ou apagado: os objetos foram junto
static void va_free(void) {
    if (g_va_fb && x_DeleteFramebuffers) x_DeleteFramebuffers(1, &g_va_fb);
    if (g_va_ok) { GLuint t = GLN_VA_BASE; glDeleteTextures(1, &t); }
    va_forget();
}
static void va_setup(HGLRC rc, int w, int h) {
    va_free();
    if (!cfg.video_scene || !fx_load() || !x_GenFramebuffers || !y_FramebufferTexture2D) return;
    if (g_va_prog_rc != rc) { g_va_prog = fx_program(va_fs, "ajuste do menu Video"); g_va_prog_rc = rc; }
    if (!g_va_prog) return;
    GLint old = 0; glGetIntegerv(GL_TEXTURE_BINDING_2D, &old);
    while (glGetError() != GL_NO_ERROR) {}
    glBindTexture(GL_TEXTURE_2D, GLN_VA_BASE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8_, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE_); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE_);
    x_GenFramebuffers(1, &g_va_fb);
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, g_va_fb);
    y_FramebufferTexture2D(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, GLN_VA_BASE, 0);
    int ok = (!x_CheckFramebufferStatus || x_CheckFramebufferStatus(GL_FRAMEBUFFER_EXT) == GL_FRAMEBUFFER_COMPLETE_EXT) && glGetError() == GL_NO_ERROR;
    glBindTexture(GL_TEXTURE_2D, (GLuint)old);
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, 0);
    g_va_ok = 1;                                    // a textura existe (va_free a apaga)
    if (!ok) { va_free(); logf_("menu Video: alvo da cena recusado"); return; }
}
// o FBO vai existir (mesma condição de fbo_setup): a paleta pode ficar com as cores originais antes de ele ser criado
static int va_fbo_expected(void) { return cfg.msaa >= 2 || cfg.ssaa >= 2 || fx.on || toon_pre_on(); }
static int va_decide(void) {
    if (g_va_mode == VA_UNSET) {
        int scene = cfg.video_scene && (g_va_ok || (!g_fbo_rc && va_fbo_expected()));
        g_va_mode = scene ? VA_SCENE : VA_GAME;
        logf_("menu Video: ajuste de cor %s", scene ? "no fim da cena 3D (paletas com as cores originais)" : "nas paletas, como no jogo");
    }
    return g_va_mode;
}
// com o ajuste já fora das paletas, o FBO não pode sumir (qualidade automática descendo até o fim): sem ele o menu
// Vídeo ficaria sem efeito
static int va_keeps_fbo(void) { return cfg.video_scene && g_va_mode == VA_SCENE && !g_va_nofbo; }
// fim da cena: copia a parte da imagem interna onde houve 3D (resolve do MSAA) e a redesenha com o ajuste do menu Vídeo
static void va_why(int k, const char *why) {        // debug: cada motivo de saída do passe, uma vez
    static unsigned seen; if (!cfg.debug || (seen & 1u << k)) return;
    seen |= 1u << k; logf_("menu Video: passe da cena nao rodou (%s)", why);
}
// ajusta o retângulo r da imagem interna (vastate.c decide quando e onde)
static void va_run(VA_RECT r) {
    if (g_va_mode != VA_SCENE) { va_why(1, "ajuste nas paletas"); return; }
    double hue = *(volatile double *)0x63a050, sat = *(volatile double *)0x63a058, val = *(volatile double *)0x63a060;
    if (ca_is_identity(hue, sat, val)) { va_why(2, "menu Video no padrao"); return; }
    if (!g_va_ok || !g_fbo_ok || wglGetCurrentContext() != g_fbo_rc) {
        static int nl; if (!nl++) logf_("menu Video: sem o alvo da cena, ajuste desligado nesta sessao (paletas ja sem ajuste)");
        return;
    }
    GLint fb = 0; glGetIntegerv(0x8CA6 /* GL_FRAMEBUFFER_BINDING */, &fb);
    if ((GLuint)fb != g_fbo) { va_why(3, "outro framebuffer"); return; }
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    GLint tex0 = 0; y_ActiveTexture(GL_TEXTURE0_); glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
    glDisable(GL_SCISSOR_TEST);
    x_BindFramebuffer(GL_READ_FRAMEBUFFER_EXT, g_fbo); x_BindFramebuffer(GL_DRAW_FRAMEBUFFER_EXT, g_va_fb);
    x_BlitFramebuffer(r.x0, r.y0, r.x1, r.y1, r.x0, r.y0, r.x1, r.y1, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, g_fbo);
    glViewport(0, 0, g_fbo_w, g_fbo_h);
    glEnable(GL_SCISSOR_TEST); glScissor(r.x0, r.y0, r.x1 - r.x0, r.y1 - r.y0);
    glDisable(GL_DEPTH_TEST); glDisable(GL_STENCIL_TEST); glDisable(GL_BLEND); glDisable(GL_ALPHA_TEST); glDisable(GL_CULL_FACE);
    glDisable(GL_COLOR_LOGIC_OP); glDisable(GL_DITHER); glDisable(GL_FOG);
    glColorMask(1, 1, 1, 0); glDepthMask(GL_FALSE); glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    y_UseProgram(g_va_prog);
    glBindTexture(GL_TEXTURE_2D, GLN_VA_BASE);
    y_Uniform1i(y_GetUniformLocation(g_va_prog, "tex"), 0);
    y_Uniform1f(y_GetUniformLocation(g_va_prog, "hue"), (GLfloat)hue); y_Uniform1f(y_GetUniformLocation(g_va_prog, "sat"), (GLfloat)sat);
    y_Uniform1f(y_GetUniformLocation(g_va_prog, "val"), (GLfloat)val);
    fx_quad();
    y_UseProgram(0);
    glBindTexture(GL_TEXTURE_2D, (GLuint)tex0);
    glPopAttrib();
    if (!g_va_runs++) logf_("menu Video: ajuste na cena ligado (matiz %.0f, saturacao %.2f, brilho %.2f)", hue, sat, val);
}
// limpeza só da profundidade: fim da cena, antes do HUD. 1 = havia cena nova (3D fora do HUD) desde a última
static int va_scene_end(void) {
    VA_RECT r;
    if (!vas_scene_end(&g_vas, g_fbo_w, g_fbo_h, &r)) { va_why(0, "sem 3D desde a limpeza"); return 0; }
    va_run(r);
    return 1;
}
static void va_frame_end(void) {                     // quadro com 3D e sem aquela limpeza (a cena não foi ajustada)
    VA_RECT r;
    if (!vas_frame_end(&g_vas, g_fbo_w, g_fbo_h, &r) || g_va_mode != VA_SCENE) return;
    g_va_late++;
    va_run(r);
    if (g_va_late == 1 || g_va_late == 100) logf_("menu Video: %ld quadro(s) com 3D sem limpar a profundidade (ajuste no fim do quadro)", g_va_late);
}

// F12: captura da tela do jogo na resolução da janela, sem perdas (bin\capturas\*.bmp). Lê a imagem final
// (depois do antisserrilhado e dos efeitos), antes da troca de buffers.
static void shot_save(const char *suffix);
static int g_shot_r;                 // debug com fps > 30: salvar também o próximo quadro extra (..._r.bmp)
static char g_shot_base[MAX_PATH];   // nome da última captura do quadro do jogo, sem ".bmp"
static void shot_check(void) {
    static int prev;
    int down = (GetAsyncKeyState(VK_F12) & 0x8000) != 0;
    int fire = down && !prev; prev = down;
    if (fire && (GetAsyncKeyState(VK_CONTROL) & 0x8000)) return;   // Ctrl+F12 é a troca do cenário (B6), não captura
    if (!fire || !g_gl_on || g_winw <= 0 || g_winh <= 0) return;
    DWORD pid = 0; HWND fg = GetForegroundWindow();             // só com o jogo em foco (F12 em outro programa não conta)
    if (fg) GetWindowThreadProcessId(fg, &pid);
    if (pid != GetCurrentProcessId()) return;
    shot_save("");
    if (cfg.debug && g_rec_on) g_shot_r = 1;
}
// salva a imagem final (depois do antisserrilhado e dos efeitos); suffix "" = quadro do jogo, "_r" = quadro extra
static void shot_save(const char *suffix) {
    if (!g_gl_on || g_winw <= 0 || g_winh <= 0) return;
    int w = g_winw, h = g_winh, stride = (w * 3 + 3) & ~3;
    BYTE *px = malloc((size_t)stride * h);
    if (!px) return;
    GLint rfb = 0, rb = 0, pa = 4;
    if (x_BindFramebuffer) { glGetIntegerv(0x8CAA /* GL_READ_FRAMEBUFFER_BINDING */, &rfb); x_BindFramebuffer(GL_READ_FRAMEBUFFER_EXT, 0); }
    glGetIntegerv(0x0C02 /* GL_READ_BUFFER */, &rb); glGetIntegerv(0x0D05 /* GL_PACK_ALIGNMENT */, &pa);
    glReadBuffer(GL_BACK); glPixelStorei(0x0D05, 4);
    glReadPixels(0, 0, w, h, 0x80E0 /* GL_BGR */, GL_UNSIGNED_BYTE, px);
    glPixelStorei(0x0D05, pa); glReadBuffer((GLenum)rb);
    if (x_BindFramebuffer) x_BindFramebuffer(GL_READ_FRAMEBUFFER_EXT, (GLuint)rfb);
    char dir[MAX_PATH], path[MAX_PATH];
    snprintf(dir, sizeof dir, "%s\\capturas", g_dir); CreateDirectoryA(dir, NULL);
    if (*suffix) snprintf(path, sizeof path, "%s%s.bmp", g_shot_base, suffix);
    else {
        SYSTEMTIME st; GetLocalTime(&st);
        snprintf(g_shot_base, sizeof g_shot_base, "%s\\bblit2_%04d%02d%02d_%02d%02d%02d_%03d", dir, st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
        snprintf(path, sizeof path, "%s.bmp", g_shot_base);
    }
    FILE *f = fopen(path, "wb");
    if (f) {
        BITMAPFILEHEADER fh = { 0x4d42, 0, 0, 0, sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) };
        BITMAPINFOHEADER ih = { sizeof ih, w, h, 1, 24, BI_RGB, (DWORD)stride * h, 2835, 2835, 0, 0 };
        fh.bfSize = fh.bfOffBits + ih.biSizeImage;
        fwrite(&fh, sizeof fh, 1, f); fwrite(&ih, sizeof ih, 1, f); fwrite(px, 1, (size_t)stride * h, f); fclose(f);
        logf_("captura: %s (%dx%d)", path, w, h);
    }
    if (cfg.debug && !*suffix && g_rec_ok && !g_show.overflow && g_show.n > 0) {   // debug: comandos do quadro (cena.bin)
        snprintf(path, sizeof path, "%s\\cena.bin", dir);
        if ((f = fopen(path, "wb")) != NULL) {
            float K = toon_keff(); int n = g_show.n, sz = (int)sizeof(GR_CMD);
            fwrite("CENA", 1, 4, f); fwrite(&n, 4, 1, f); fwrite(&sz, 4, 1, f); fwrite(&K, 4, 1, f);
            fwrite(g_show.cmd, sizeof(GR_CMD), (size_t)n, f); fclose(f);
            logf_("captura: cena.bin com %d comandos (K %.4f)", n, K);
        }
    }
    if (cfg.debug && !*suffix && w >= 640 && h >= 360) {   // debug: cópia pequena (640x360) com nome fixo, para conferir rápido
        int sw = 640, sh = 360, ss = sw * 3;
        BYTE *sp = malloc((size_t)ss * sh);
        if (sp) {
            for (int y = 0; y < sh; y++) for (int x = 0; x < sw; x++) {
                int x0 = x * w / sw, x1 = (x + 1) * w / sw, y0 = y * h / sh, y1 = (y + 1) * h / sh, n = 0, a[3] = { 0, 0, 0 };
                for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++, n++) { const BYTE *q = px + (size_t)yy * stride + xx * 3; a[0] += q[0]; a[1] += q[1]; a[2] += q[2]; }
                BYTE *d = sp + (size_t)y * ss + x * 3; for (int c = 0; c < 3; c++) d[c] = (BYTE)(n ? a[c] / n : 0);
            }
            snprintf(path, sizeof path, "%s\\ultima.bmp", dir);
            if ((f = fopen(path, "wb")) != NULL) {
                BITMAPFILEHEADER fh = { 0x4d42, 0, 0, 0, sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) };
                BITMAPINFOHEADER ih = { sizeof ih, sw, sh, 1, 24, BI_RGB, (DWORD)ss * sh, 2835, 2835, 0, 0 };
                fh.bfSize = fh.bfOffBits + ih.biSizeImage;
                fwrite(&fh, sizeof fh, 1, f); fwrite(&ih, sizeof ih, 1, f); fwrite(sp, 1, (size_t)ss * sh, f); fclose(f);
            }
            free(sp);
        }
    }
    free(px);
}
static HDC g_swap_dc; static int g_swap_gdi;   // última troca do jogo (os quadros extras trocam do mesmo jeito)
static int ip_active(void);
static int g_pacer_ran;      // a espera do jogo (0x415700) passou desde a última troca: estamos no laço da partida
// com a interpolação ativa, o quadro do jogo não é mostrado: os quadros saem todos do mod (bbfix_pacer), 1 tick atrás
static int swap_skip(void) {
    rec_close();
    int skip = g_pacer_ran && ip_active();
    g_pacer_ran = 0;
    if (skip) { g_swap_skipped = 1; vas_frame_reset(&g_vas); frame_flags_reset(); after_swap(); }
    return skip;
}
static void toon_live(void);
static BOOL WINAPI h_wglSwapBuffers(HDC dc) { g_swap_dc = dc; g_swap_gdi = 0; if (swap_skip()) return TRUE; g_where = "volume"; toon_live(); g_where = "contorno e luz"; toon_frame(0); g_where = "pos-processamento"; fbo_present(); g_where = "captura"; shot_check(); g_where = "troca"; BOOL r = r_wglSwapBuffers(dc); fbo_rebind(); after_swap(); g_where = "jogo"; return r; }
static BOOL WINAPI h_SwapBuffersGdi(HDC dc) { g_swap_dc = dc; g_swap_gdi = 1; if (swap_skip()) return TRUE; g_where = "volume"; toon_live(); g_where = "contorno e luz"; toon_frame(0); g_where = "pos-processamento"; fbo_present(); g_where = "captura"; shot_check(); g_where = "troca"; BOOL r = r_SwapBuffersGdi(dc); fbo_rebind(); after_swap(); g_where = "jogo"; return r; }

// ----- MSAA: escolhe um formato multisample via WGL_ARB_pixel_format com um contexto temporário
#define WGL_DRAW_TO_WINDOW_ARB 0x2001
#define WGL_ACCELERATION_ARB   0x2003
#define WGL_SUPPORT_OPENGL_ARB 0x2010
#define WGL_DOUBLE_BUFFER_ARB  0x2011
#define WGL_PIXEL_TYPE_ARB     0x2013
#define WGL_COLOR_BITS_ARB     0x2014
#define WGL_ALPHA_BITS_ARB     0x201B
#define WGL_DEPTH_BITS_ARB     0x2022
#define WGL_STENCIL_BITS_ARB   0x2023
#define WGL_FULL_ACCELERATION_ARB 0x2027
#define WGL_TYPE_RGBA_ARB      0x202B
#define WGL_SAMPLE_BUFFERS_ARB 0x2041
#define WGL_SAMPLES_ARB        0x2042
#define GL_MULTISAMPLE_ARB     0x809D
typedef BOOL (WINAPI *PFN_wglChoosePFARB)(HDC, const int *, const FLOAT *, UINT, int *, UINT *);
typedef BOOL (WINAPI *PFN_wglSwapInterval)(int);

static int g_msaa_pf;

static int __attribute__((unused)) find_msaa_format(HDC dc, const PIXELFORMATDESCRIPTOR *want) {
    if (cfg.msaa < 2 || !g_gl) return 0;
    PFN_wglCreateContext cc = (void *)GetProcAddress(g_gl, "wglCreateContext");
    PFN_wglMakeCurrent mc = (void *)GetProcAddress(g_gl, "wglMakeCurrent");
    BOOL (WINAPI *del)(HGLRC) = (void *)GetProcAddress(g_gl, "wglDeleteContext");
    PFN_wglGetProc gp = (void *)GetProcAddress(g_gl, "wglGetProcAddress");
    if (!cc || !mc || !del || !gp) return 0;
    // janela temporária: o pixel format de uma janela só pode ser definido uma vez
    HWND tw = CreateWindowA("STATIC", "", WS_POPUP, 0, 0, 16, 16, NULL, NULL, NULL, NULL);
    if (!tw) return 0;
    HDC tdc = GetDC(tw);
    PIXELFORMATDESCRIPTOR pfd; memset(&pfd, 0, sizeof pfd);
    pfd.nSize = sizeof pfd; pfd.nVersion = 1; pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA; pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    int pf = ChoosePixelFormat(tdc, &pfd), result = 0;
    if (pf && SetPixelFormat(tdc, pf, &pfd)) {
        HGLRC rc = cc(tdc);
        if (rc && mc(tdc, rc)) {
            PFN_wglChoosePFARB choose = (void *)gp("wglChoosePixelFormatARB");
            if (choose) {
                int depth = want && want->cDepthBits ? (want->cDepthBits < 24 ? 24 : want->cDepthBits) : 24;
                for (int s = cfg.msaa; s >= 2 && !result; s /= 2) {
                    int at[] = { WGL_DRAW_TO_WINDOW_ARB, 1, WGL_SUPPORT_OPENGL_ARB, 1, WGL_DOUBLE_BUFFER_ARB, 1,
                                 WGL_ACCELERATION_ARB, WGL_FULL_ACCELERATION_ARB, WGL_PIXEL_TYPE_ARB, WGL_TYPE_RGBA_ARB,
                                 WGL_COLOR_BITS_ARB, 32, WGL_DEPTH_BITS_ARB, depth, WGL_STENCIL_BITS_ARB, 8,
                                 WGL_SAMPLE_BUFFERS_ARB, 1, WGL_SAMPLES_ARB, s, 0 };
                    int out = 0; UINT n = 0;
                    if (choose(dc, at, NULL, 1, &out, &n) && n) { result = out; logf_("MSAA %dx: formato %d", s, out); }
                }
            } else logf_("MSAA: driver sem wglChoosePixelFormatARB");
            mc(NULL, NULL);
        }
        if (rc) del(rc);
    }
    ReleaseDC(tw, tdc); DestroyWindow(tw);
    return result;
}

static void note_window_from_dc(HDC dc) {
    HWND w = WindowFromDC(dc);
    if (w && !g_hwnd) { g_hwnd = w; update_rect(); }
}
static int WINAPI h_ChoosePF_common(PFN_ChoosePF real, HDC dc, const PIXELFORMATDESCRIPTOR *p, const char *who) {
    note_window_from_dc(dc);
    logf_("%s: cor %d prof %d stencil %d flags %08lx", who, p ? p->cColorBits : 0, p ? p->cDepthBits : 0, p ? p->cStencilBits : 0, p ? p->dwFlags : 0);
    if (g_msaa_pf) return g_msaa_pf;
    int r = real(dc, p);
    logf_("%s -> formato %d", who, r);
    return r;
}
static int WINAPI h_wglChoosePixelFormat(HDC dc, const PIXELFORMATDESCRIPTOR *p) { return h_ChoosePF_common(r_wglChoosePixelFormat, dc, p, "wglChoosePixelFormat"); }
static int WINAPI h_ChoosePixelFormatGdi(HDC dc, const PIXELFORMATDESCRIPTOR *p) { return h_ChoosePF_common(r_ChoosePixelFormatGdi, dc, p, "ChoosePixelFormat"); }
static BOOL WINAPI h_wglSetPixelFormat(HDC dc, int pf, const PIXELFORMATDESCRIPTOR *p) {
    BOOL r = r_wglSetPixelFormat(dc, pf, p); logf_("wglSetPixelFormat(%d) -> %d", pf, r); return r;
}
static BOOL WINAPI h_SetPixelFormatGdi(HDC dc, int pf, const PIXELFORMATDESCRIPTOR *p) {
    BOOL r = r_SetPixelFormatGdi(dc, pf, p); logf_("SetPixelFormat(%d) -> %d", pf, r); return r;
}
typedef int (WINAPI *PFN_DPF)(HDC, int, UINT, PIXELFORMATDESCRIPTOR *);
static PFN_DPF r_DescribePF_gdi, r_DescribePF_wgl;
static int dpf_common(PFN_DPF real, HDC dc, int pf, UINT n, PIXELFORMATDESCRIPTOR *p) {
    int r = real(dc, pf, n, p);
    static int k; if (p && k++ < 6) logf_("DescribePixelFormat(%d) cor %d prof %d stencil %d flags %08lx -> %d", pf, p->cColorBits, p->cDepthBits, p->cStencilBits, p->dwFlags, r);
    return r;
}
static int WINAPI h_DescribePF_gdi(HDC dc, int pf, UINT n, PIXELFORMATDESCRIPTOR *p) { return dpf_common(r_DescribePF_gdi, dc, pf, n, p); }
static int WINAPI h_DescribePF_wgl(HDC dc, int pf, UINT n, PIXELFORMATDESCRIPTOR *p) { return dpf_common(r_DescribePF_wgl, dc, pf, n, p); }
typedef BOOL (WINAPI *PFN_wglDel)(HGLRC);
static PFN_wglDel r_wglDeleteContext;
static BOOL WINAPI h_wglDeleteContext(HGLRC rc) {
    rec_invalidate();
    if (rc && rc == g_hd_rc) { hd_reset(); sh_reset(); medal_reset(); power_reset(); mn_reset(); g_hd_rc = NULL; }   // nomes de textura valem por contexto
    if (rc && rc == g_fx_prog_rc) g_fx_prog_rc = NULL;         // programas também: um contexto novo com o mesmo valor
    if (rc && rc == g_toon_prog_rc) g_toon_prog_rc = NULL;     // de HGLRC precisa compilar de novo
    if (rc && rc == g_va_prog_rc) g_va_prog_rc = NULL;
    if (rc && rc == g_dbg_rc) g_dbg_rc = NULL;
    if (rc && rc == g_fbo_rc) { toon_forget(); va_forget(); vas_init(&g_vas); }
    if (rc && rc == g_fbo_rc) {
        if (wglGetCurrentContext() == rc) fbo_free();
        g_fbo = g_res = 0; memset(g_rb, 0, sizeof g_rb);
        g_fbo_ok = 0; g_S = 1; g_fbo_rc = NULL;
    }
    return r_wglDeleteContext(rc);
}
static BOOL WINAPI h_wglMakeCurrent(HDC dc, HGLRC rc) {
    BOOL r = r_wglMakeCurrent(dc, rc);
    if (r) {
        int on = rc && dc && WindowFromDC(dc) == g_hwnd;
        if (on != g_gl_on) { g_gl_on = on; logf_("OpenGL %s na janela", on ? "ativo" : "inativo"); if (on) bg_release(); else present_2d(1); }
        if (!on) { g_S = 1; g_fbo_ok = 0; }
        else if (rc != g_fbo_rc) fbo_setup(rc);     // uma tentativa por contexto (com degraus se falhar)
        else fbo_rebind();
    }
    if (r && rc) {
        static int once;
        note_window_from_dc(dc);
        if (!once++) {
            logf_("GL: %s | %s | %s", (const char *)glGetString(GL_VENDOR), (const char *)glGetString(GL_RENDERER), (const char *)glGetString(GL_VERSION));
        }
        if (g_msaa_pf) glEnable(GL_MULTISAMPLE_ARB);
        if (cfg.vsync >= 0 && r_wglGetProcAddress) {
            PFN_wglSwapInterval si = (void *)r_wglGetProcAddress("wglSwapIntervalEXT");
            if (si) si(cfg.vsync);
        }
    }
    return r;
}


typedef void (APIENTRY *PFN_TexParf)(GLenum, GLenum, GLfloat);
typedef void (APIENTRY *PFN_TexPari)(GLenum, GLenum, GLint);
typedef void (APIENTRY *PFN_TexImg)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *);
typedef void (APIENTRY *PFN_TexSub)(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *);
typedef void (APIENTRY *PFN_Buf)(GLenum);
static PFN_TexParf r_TexParameterf; static PFN_TexPari r_TexParameteri;
static PFN_TexImg r_TexImage2D; static PFN_TexSub r_TexSubImage2D;
static PFN_Buf r_DrawBuffer, r_ReadBuffer;
#define GL_LINEAR_MIPMAP_LINEAR_ 0x2703
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
static int tex_min_param(GLenum pname, GLint *v) {
    if (cfg.mipmaps && pname == GL_TEXTURE_MIN_FILTER && *v == GL_LINEAR) {
        load_gl_ext();
        if (!x_GenerateMipmap) return 0;           // sem gerar os níveis a textura ficaria preta: mantém o filtro
        *v = GL_LINEAR_MIPMAP_LINEAR_; return 1;
    }
    return 0;
}
static void tex_aniso(GLenum target) {
    if (cfg.aniso < 2 || !r_TexParameterf || g_max_aniso < 2) return;
    r_TexParameterf(target, GL_TEXTURE_MAX_ANISOTROPY_EXT, cfg.aniso > g_max_aniso ? g_max_aniso : (GLfloat)cfg.aniso);
}
static void gen_mips(GLenum t);
// filtro trocado para mipmap numa textura que já tem imagem: gera os níveis agora (senão ela fica incompleta = preta)
static void mips_if_loaded(GLenum t) {
    if (t != GL_TEXTURE_2D) return;
    GLint w = 0; glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &w);
    if (w > 0) gen_mips(t);
}
static void APIENTRY h_TexParameterf(GLenum t, GLenum pn, GLfloat v) {
    GLint iv = (GLint)v;
    if (pn == GL_TEXTURE_MIN_FILTER && tex_min_param(pn, &iv)) { r_TexParameterf(t, pn, (GLfloat)iv); tex_aniso(t); mips_if_loaded(t); return; }
    r_TexParameterf(t, pn, v);
}
static void APIENTRY h_TexParameteri(GLenum t, GLenum pn, GLint v) {
    if (pn == GL_TEXTURE_MIN_FILTER && tex_min_param(pn, &v)) { r_TexParameteri(t, pn, v); tex_aniso(t); mips_if_loaded(t); return; }
    r_TexParameteri(t, pn, v);
}
static void gen_mips(GLenum t) {
    if (!cfg.mipmaps || t != GL_TEXTURE_2D) return;
    load_gl_ext();
    if (!x_GenerateMipmap) return;
    GLint mf = 0; glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, &mf);
    if (mf == GL_LINEAR_MIPMAP_LINEAR_) x_GenerateMipmap(GL_TEXTURE_2D);
}

// ---------------------------------------------------------------- texturas: despejo (debug) e versões HD (xBR 4x)
// Letras, HUD e desenhos 2D são pixel art pequena (64x64, 128x128...). As da lista (por hash do conteúdo, que é o
// mesmo em qualquer cópia do jogo) são redesenhadas em 4x com xBR (detecção de bordas com mistura) quando o jogo as
// carrega: contornos lisos em vez de "escadinha". Nenhuma imagem do jogo sai do PC: o mod refaz isso na hora.
#define GL_BGRA_     0x80E1
#define GL_BGR_      0x80E0
#define GL_US_4444   0x8033
#define GL_US_5551   0x8034
#define GL_US_565    0x8363
#define GL_US_4444R  0x8365
#define GL_US_1555R  0x8366
#define GL_UNPACK_ROW_LENGTH_  0x0CF2
#define GL_UNPACK_SKIP_ROWS_   0x0CF3
#define GL_UNPACK_SKIP_PIXELS_ 0x0CF4
#define GL_UNPACK_ALIGNMENT_   0x0CF5
static int tex_bpp(GLenum f, GLenum ty) {
    if (ty == GL_UNSIGNED_BYTE) {
        if (f == GL_RGBA || f == GL_BGRA_) return 4;
        if (f == GL_RGB || f == GL_BGR_) return 3;
        if (f == GL_LUMINANCE_ALPHA) return 2;
        if (f == GL_LUMINANCE || f == GL_ALPHA) return 1;
        return 0;
    }
    if (ty == GL_US_4444 || ty == GL_US_5551 || ty == GL_US_565 || ty == GL_US_4444R || ty == GL_US_1555R) return 2;
    return 0;
}
// converte para RGBA8 (bytes r,g,b,a); transparente vira 0 (comparações exatas e mistura sem franja escura)
static int tex_to_rgba(int w, int h, GLenum f, GLenum ty, const void *px, DWORD *o) {
    const BYTE *b = px; const WORD *u = px; size_t n = (size_t)w * h;
    #define X5(v) ((((v) & 31) << 3) | (((v) & 31) >> 2))
    #define X4(v) (((v) & 15) * 17)
    #define X6(v) ((((v) & 63) << 2) | (((v) & 63) >> 4))
    #define PK(r, g, bb, a) ((DWORD)(r) | (DWORD)(g) << 8 | (DWORD)(bb) << 16 | (DWORD)(a) << 24)
    if (ty == GL_UNSIGNED_BYTE && f == GL_RGBA) memcpy(o, b, n * 4);
    else if (ty == GL_UNSIGNED_BYTE && f == GL_BGRA_) for (size_t i = 0; i < n; i++) o[i] = PK(b[4*i+2], b[4*i+1], b[4*i], b[4*i+3]);
    else if (ty == GL_UNSIGNED_BYTE && f == GL_RGB) for (size_t i = 0; i < n; i++) o[i] = PK(b[3*i], b[3*i+1], b[3*i+2], 255);
    else if (ty == GL_UNSIGNED_BYTE && f == GL_BGR_) for (size_t i = 0; i < n; i++) o[i] = PK(b[3*i+2], b[3*i+1], b[3*i], 255);
    else if (ty == GL_UNSIGNED_BYTE && f == GL_LUMINANCE_ALPHA) for (size_t i = 0; i < n; i++) o[i] = PK(b[2*i], b[2*i], b[2*i], b[2*i+1]);
    else if (ty == GL_UNSIGNED_BYTE && f == GL_LUMINANCE) for (size_t i = 0; i < n; i++) o[i] = PK(b[i], b[i], b[i], 255);
    else if (ty == GL_UNSIGNED_BYTE && f == GL_ALPHA) for (size_t i = 0; i < n; i++) o[i] = PK(255, 255, 255, b[i]);
    else if (ty == GL_US_5551 && f == GL_RGBA) for (size_t i = 0; i < n; i++) { WORD v = u[i]; o[i] = PK(X5(v >> 11), X5(v >> 6), X5(v >> 1), (v & 1) * 255); }
    else if (ty == GL_US_1555R && f == GL_BGRA_) for (size_t i = 0; i < n; i++) { WORD v = u[i]; o[i] = PK(X5(v >> 10), X5(v >> 5), X5(v), (v >> 15) * 255); }
    else if (ty == GL_US_4444 && f == GL_RGBA) for (size_t i = 0; i < n; i++) { WORD v = u[i]; o[i] = PK(X4(v >> 12), X4(v >> 8), X4(v >> 4), X4(v)); }
    else if (ty == GL_US_4444R && f == GL_BGRA_) for (size_t i = 0; i < n; i++) { WORD v = u[i]; o[i] = PK(X4(v >> 8), X4(v >> 4), X4(v), X4(v >> 12)); }
    else if (ty == GL_US_565 && f == GL_RGB) for (size_t i = 0; i < n; i++) { WORD v = u[i]; o[i] = PK(X5(v >> 11), X6(v >> 5), X5(v), 255); }
    else return 0;
    for (size_t i = 0; i < n; i++) if (!(o[i] >> 24)) o[i] = 0;
    return 1;
}
// Assinatura da textura que não depende das cores finais: cada pixel entra como (alfa, número da cor na ordem em
// que ela aparece). O menu Vídeo do jogo muda matiz/saturação/brilho das paletas ao carregar, então as cores mudam
// de um jogador para outro, mas o desenho (quais pixels têm a mesma cor) e a transparência continuam iguais.
static unsigned long long tex_lhash(const DWORD *p, int w, int h) {
    size_t n = (size_t)w * h, cap = 64;
    while (cap < n * 2) cap <<= 1;
    DWORD *key = malloc(cap * 4), *val = malloc(cap * 4);
    unsigned long long x = 1469598103934665603ULL;
    x = (x ^ (unsigned)w) * 1099511628211ULL; x = (x ^ (unsigned)h) * 1099511628211ULL;
    x = (x ^ 0x4c42414cu) * 1099511628211ULL;
    if (!key || !val) { free(key); free(val); return 0; }
    memset(val, 0xff, cap * 4);
    DWORD nl = 0;
    for (size_t i = 0; i < n; i++) {
        DWORD c = p[i]; if (!(c >> 24)) c = 0;
        size_t k = (c * 2654435761u) & (cap - 1);
        while (val[k] != 0xffffffffu && key[k] != c) k = (k + 1) & (cap - 1);
        if (val[k] == 0xffffffffu) { key[k] = c; val[k] = nl++; }
        x = (x ^ ((c & 0xff000000u) | (val[k] & 0xffffffu))) * 1099511628211ULL;
    }
    free(key); free(val);
    return x;
}

// ---- xBR 4x (algoritmo de Hyllian: regras de borda com pesos em YUV; implementação própria)
static int xd(DWORD p, DWORD q) {
    int dr = (int)(p & 255) - (int)(q & 255), dg = (int)(p >> 8 & 255) - (int)(q >> 8 & 255), db = (int)(p >> 16 & 255) - (int)(q >> 16 & 255);
    int y = 299 * dr + 587 * dg + 114 * db, u = -169 * dr - 331 * dg + 500 * db, v = 500 * dr - 419 * dg - 81 * db;
    return (48 * abs(y) + 7 * abs(u) + 6 * abs(v)) / 1000 + 48 * abs((int)(p >> 24) - (int)(q >> 24));
}
#define XEQ(a, b) (xd(a, b) < 155)
// mistura w/256 de b sobre a, com alfa pré-multiplicado
static DWORD xmix(DWORD a, DWORD b, int w) {
    int aa = a >> 24, ba = b >> 24, oa = (aa * (256 - w) + ba * w) >> 8;
    if (oa <= 0) return 0;
    int r = ((int)(a & 255) * aa * (256 - w) + (int)(b & 255) * ba * w) / (oa * 256);
    int g = ((int)(a >> 8 & 255) * aa * (256 - w) + (int)(b >> 8 & 255) * ba * w) / (oa * 256);
    int c = ((int)(a >> 16 & 255) * aa * (256 - w) + (int)(b >> 16 & 255) * ba * w) / (oa * 256);
    if (r > 255) r = 255; if (g > 255) g = 255; if (c > 255) c = 255;
    return PK(r, g, c, oa);
}
static void xbr4x(const DWORD *src, int w, int h, DWORD *dst) {
    #define SP(x, y) src[((y) < 0 ? 0 : (y) >= h ? h - 1 : (y)) * w + ((x) < 0 ? 0 : (x) >= w ? w - 1 : (x))]
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        DWORD E = SP(x, y), o[16];
        for (int k = 0; k < 16; k++) o[k] = E;
        for (int c = 0; c < 4; c++) {                 // os 4 cantos por espelhamento do canto inferior direito
            int sx = (c & 1) ? -1 : 1, sy = (c & 2) ? -1 : 1;
            #define Q(dx, dy) SP(x + sx * (dx), y + sy * (dy))
            #define O(ox, oy) o[((sy > 0) ? (oy) : 3 - (oy)) * 4 + ((sx > 0) ? (ox) : 3 - (ox))]
            DWORD F = Q(1, 0), H = Q(0, 1);
            if (E == H || E == F) continue;
            DWORD I = Q(1, 1), C = Q(1, -1), G = Q(-1, 1), B = Q(0, -1), D = Q(-1, 0);
            DWORD F4 = Q(2, 0), I4 = Q(2, 1), H5 = Q(0, 2), I5 = Q(1, 2);
            int e = xd(E, C) + xd(E, G) + xd(I, H5) + xd(I, F4) + 4 * xd(H, F);
            int i = xd(H, D) + xd(H, I5) + xd(F, I4) + xd(F, B) + 4 * xd(E, I);
            DWORD px = xd(E, F) <= xd(E, H) ? F : H;
            if (e < i && ((!XEQ(F, B) && !XEQ(H, D)) || (XEQ(E, I) && !XEQ(F, I4) && !XEQ(H, I5)) || XEQ(E, G) || XEQ(E, C))) {
                int ke = xd(F, G), ki = xd(H, C);
                int ex2 = E != C && B != C, ex3 = E != G && D != G;
                if (2 * ke <= ki && ex3 && ke >= 2 * ki && ex2) {          // borda rasa e íngreme ao mesmo tempo
                    O(1, 3) = xmix(O(1, 3), px, 192); O(0, 3) = xmix(O(0, 3), px, 64);
                    O(3, 3) = O(2, 3) = O(3, 2) = px;
                    O(2, 2) = O(3, 0) = O(0, 3); O(3, 1) = O(1, 3);
                } else if (2 * ke <= ki && ex3) {                           // borda rasa
                    O(3, 3) = O(2, 3) = px;
                    O(3, 2) = xmix(O(3, 2), px, 192); O(1, 3) = xmix(O(1, 3), px, 192);
                    O(2, 2) = xmix(O(2, 2), px, 64); O(0, 3) = xmix(O(0, 3), px, 64);
                } else if (ke >= 2 * ki && ex2) {                           // borda íngreme
                    O(3, 3) = O(3, 2) = px;
                    O(2, 3) = xmix(O(2, 3), px, 192); O(3, 1) = xmix(O(3, 1), px, 192);
                    O(2, 2) = xmix(O(2, 2), px, 64); O(3, 0) = xmix(O(3, 0), px, 64);
                } else {                                                    // diagonal
                    O(3, 3) = px;
                    O(3, 2) = xmix(O(3, 2), px, 128); O(2, 3) = xmix(O(2, 3), px, 128);
                }
            } else if (e <= i) {
                O(3, 3) = xmix(O(3, 3), px, 128);
            }
            #undef Q
            #undef O
        }
        for (int k = 0; k < 16; k++) dst[(size_t)(y * 4 + k / 4) * (w * 4) + x * 4 + k % 4] = o[k];
    }
    #undef SP
}
// cor dos pixels transparentes = média dos vizinhos visíveis (o filtro linear não puxa preto para as bordas)
static void tex_dilate(DWORD *p, int w, int h) {
    for (int pass = 0; pass < 2; pass++)
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            DWORD *q = &p[(size_t)y * w + x];
            if (*q >> 24) continue;
            int r = 0, g = 0, b = 0, n = 0;
            for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
                int xx = x + dx, yy = y + dy;
                if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
                DWORD v = p[(size_t)yy * w + xx];
                if (!(v >> 24) && !(v & 0xffffff)) continue;
                r += v & 255; g += v >> 8 & 255; b += v >> 16 & 255; n++;
            }
            if (n) *q = PK(r / n, g / n, b / n, 0);
        }
}


// ---- ícones do Xbox desenhados pelo mod, no lugar dos ícones do PS1 que sobraram na fonte (disco cheio na cor do
// botão, com brilho). Os do PS1 (✕ ○ □ △ L1 R1 "START") nunca aparecem na versão de PC e viram A B X Y LB RB BACK;
// as teclas Enter e Esc viram A e Menu só enquanto o controle está conectado.
static const char *k_btn_name[BTN_N] = { "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "START", "BACK" };
static volatile int g_pad_on;   // há controle XInput conectado
static volatile DWORD g_f4_prompt_tick;   // última vez que uma dica pediu o nome do F4 ("menu anterior" na tela)
static const struct { unsigned long long hash; int btn; int cond; } k_icon_tex[] = {
    { 0x079f890026d2ae47ULL, BTN_A, 0 }, { 0x72807a011ac598afULL, BTN_B, 0 }, { 0x17d83bb848a1fdbdULL, BTN_X, 0 },
    { 0xa145955d605231e4ULL, BTN_Y, 0 }, { 0xb9e89ce9a01b0e7cULL, BTN_LB, 0 }, { 0x6098e087052818c0ULL, BTN_RB, 0 },
    { 0xc195fc291c0c4324ULL, BTN_BACK, 0 },
    { 0x0f3e3e1a4d624fcaULL, -1, 1 },          // tecla Enter -> botão que faz o Enter (A, ou B com swap_ab)
    { 0x1d1b9916169e0d2fULL, BTN_START, 1 },   // tecla Esc -> Menu
};
static HBITMAP icon_dib(HDC dc, int w, int h, DWORD **bits) {
    BITMAPINFO bi; memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    return CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)bits, NULL, 0);
}
// texto em máscara (só a tinta, recortada)
static float *text_ink(const char *str, int fh, int *ow, int *oh) {
    HDC dc = CreateCompatibleDC(NULL);
    HFONT f = CreateFontA(-fh, 0, 0, 0, FW_HEAVY, 0, 0, 0, ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, "Arial Black");
    HGDIOBJ of = SelectObject(dc, f);
    SIZE sz; GetTextExtentPoint32A(dc, str, (int)strlen(str), &sz);
    int W = sz.cx + fh, H = sz.cy + fh; DWORD *bits = NULL;
    HBITMAP bmp = icon_dib(dc, W, H, &bits);
    float *m = NULL;
    if (bmp && bits) {
        HGDIOBJ ob = SelectObject(dc, bmp);
        memset(bits, 0, (size_t)W * H * 4);
        SetTextColor(dc, RGB(255, 255, 255)); SetBkMode(dc, TRANSPARENT);
        TextOutA(dc, fh / 2, fh / 2, str, (int)strlen(str));
        GdiFlush();
        int x0 = W, y0 = H, x1 = -1, y1 = -1;
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if ((bits[(size_t)y * W + x] & 255) > 6) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
        if (x1 >= x0) {
            *ow = x1 - x0 + 1; *oh = y1 - y0 + 1;
            m = malloc((size_t)*ow * *oh * sizeof *m);
            if (m) for (int y = 0; y < *oh; y++) for (int x = 0; x < *ow; x++) m[(size_t)y * *ow + x] = (bits[(size_t)(y0 + y) * W + x0 + x] & 255) / 255.0f;
        }
        SelectObject(dc, ob); DeleteObject(bmp);
    }
    SelectObject(dc, of); DeleteObject(f); DeleteDC(dc);
    return m;
}
typedef struct { float r, g, b, a; } PX4;
static void px_over(PX4 *d, float r, float g, float b, float a) {   // "sobre", cor não pré-multiplicada na entrada
    d->r = r * a + d->r * (1 - a); d->g = g * a + d->g * (1 - a); d->b = b * a + d->b * (1 - a); d->a = a + d->a * (1 - a);
}
// texto na caixa (x0..x1, y0..y1) do canvas; escala para caber (pode estreitar até 60%); align 0 = centro, 1 = esquerda
static void canvas_text(PX4 *cv, int CW, int CH, const char *str, float x0, float y0, float x1, float y1, int align,
                        float r, float g, float b, float shx, float shy) {
    float bw = x1 - x0, bh = y1 - y0;
    int ow = 0, oh = 0; float *m = text_ink(str, (int)(bh * 1.4f), &ow, &oh);
    if (!m) return;
    float sy = bh / oh, sx = sy;
    if (ow * sx > bw) { sx = bw / ow; if (sx < sy * 0.6f) { sy = sx / 0.6f; } }
    float tw = ow * sx, th = oh * sy;
    float ox = align ? x0 : x0 + (bw - tw) / 2, oy = y0 + (bh - th) / 2;
    for (int pass = (shx > 0 || shy > 0) ? 0 : 1; pass < 2; pass++) {
        float dx = pass == 0 ? shx : 0, dy = pass == 0 ? shy : 0;
        int X0 = (int)(ox + dx), Y0 = (int)(oy + dy), X1 = (int)(ox + dx + tw) + 1, Y1 = (int)(oy + dy + th) + 1;
        for (int Y = Y0; Y < Y1; Y++) for (int X = X0; X < X1; X++) {
            if (X < 0 || Y < 0 || X >= CW || Y >= CH) continue;
            float u = (X + 0.5f - ox - dx) / sx, v = (Y + 0.5f - oy - dy) / sy;   // amostra bilinear da máscara
            if (u < 0 || v < 0 || u > ow - 1 || v > oh - 1) continue;
            int ui = (int)u, vi = (int)v; float fu = u - ui, fv = v - vi;
            int u1 = ui + 1 < ow ? ui + 1 : ui, v1 = vi + 1 < oh ? vi + 1 : vi;
            float a = (m[(size_t)vi * ow + ui] * (1 - fu) + m[(size_t)vi * ow + u1] * fu) * (1 - fv) +
                      (m[(size_t)v1 * ow + ui] * (1 - fu) + m[(size_t)v1 * ow + u1] * fu) * fv;
            if (a <= 0.003f) continue;
            if (pass == 0) px_over(&cv[(size_t)Y * CW + X], 0, 0, 0, a);
            else px_over(&cv[(size_t)Y * CW + X], r, g, b, a);
        }
    }
    free(m);
}
// botão redondo: aro preto fino, aro colorido, miolo escuro com degradê
static void canvas_button(PX4 *cv, int CW, int CH, float cx, float cy, float rad, float rr, float rg, float rb) {
    for (int y = (int)(cy - rad) - 1; y <= (int)(cy + rad) + 1; y++) for (int x = (int)(cx - rad) - 1; x <= (int)(cx + rad) + 1; x++) {
        if (x < 0 || y < 0 || x >= CW || y >= CH) continue;
        float dx = x + 0.5f - cx, dy = y + 0.5f - cy, d = sqrtf(dx * dx + dy * dy);
        if (d > rad) continue;
        const float col[3] = { rr, rg, rb }; float o[4];
        pad_button_shade(dx / rad, dy / rad, col, o);   // disco cheio com brilho
        if (o[3] > 0) px_over(&cv[(size_t)y * CW + x], o[0], o[1], o[2], o[3]);
    }
}
static void btn_color(int b, float *r, float *g, float *bb) {
    switch (b) {
    case BTN_A: *r = 0.45f; *g = 0.82f; *bb = 0.22f; break;
    case BTN_B: *r = 0.95f; *g = 0.27f; *bb = 0.22f; break;
    case BTN_X: *r = 0.25f; *g = 0.58f; *bb = 1.00f; break;
    case BTN_Y: *r = 1.00f; *g = 0.80f; *bb = 0.15f; break;
    default:    *r = 0.30f; *g = 0.32f; *bb = 0.36f;   // View e Menu: disco escuro, símbolo branco
                break;
    }
}
// Desenha o ícone na textura HD (W x H = 4x a original). A fonte é desenhada no espaço 512x240 do PS1, em que cada
// linha da textura aparece 1,6x mais alta que uma coluna é larga: o desenho é feito num canvas com essa proporção e
// depois comprimido na vertical. Posições em texels da textura original (de cima para baixo), como as letras: corpo
// das maiúsculas nas linhas 7..14.
// retângulo (contorno de espessura t, e miolo opcional) no canvas
static void canvas_rect(PX4 *cv, int CW, int CH, float x0, float y0, float x1, float y1, float t, float fill) {
    for (int y = (int)y0; y <= (int)y1; y++) for (int x = (int)x0; x <= (int)x1; x++) {
        if (x < 0 || y < 0 || x >= CW || y >= CH) continue;
        float px = x + 0.5f, py = y + 0.5f;
        if (px < x0 || px > x1 || py < y0 || py > y1) continue;
        int edge = px < x0 + t || px > x1 - t || py < y0 + t || py > y1 - t;
        if (edge) px_over(&cv[(size_t)y * CW + x], 0.95f, 0.95f, 0.95f, 1);
        else if (fill >= 0) px_over(&cv[(size_t)y * CW + x], fill, fill, fill + 0.02f, 1);
    }
}
static void icon_render(int btn, int w, int h, DWORD *out) {
    const int SS = 4, W = w * 4, H = h * 4;
    ICON_GEOM geo; int round = pad_icon_geom(btn, w, h, &geo);
    const float AY = round ? geo.ay : 1.6f;              // ícones redondos: proporção do quadro em que o jogo os desenha
    int CW = W * SS, CH = (int)(H * SS * AY + 0.5f);
    PX4 *cv = calloc((size_t)CW * CH, sizeof *cv);
    if (!cv) { memset(out, 0, (size_t)W * H * 4); return; }
    #define TX(t) ((t) * 4.0f * SS)
    #define TY(t) ((t) * 4.0f * SS * AY)
    float r, g, b; btn_color(btn, &r, &g, &b);
    if (round) {                                                       // Ⓐ Ⓑ Ⓧ Ⓨ e o View (BACK)
        float cx = TX(geo.cx), cy = TY(geo.cy), rad = TX(geo.rad);
        canvas_button(cv, CW, CH, cx, cy, rad, r, g, b);
        if (btn == BTN_BACK) {                                         // ⧉: dois retângulos sobrepostos
            float t = rad * 0.085f;
            canvas_rect(cv, CW, CH, cx - rad * 0.42f, cy - rad * 0.38f, cx + rad * 0.16f, cy + rad * 0.10f, t, -1);
            canvas_rect(cv, CW, CH, cx - rad * 0.16f, cy - rad * 0.10f, cx + rad * 0.42f, cy + rad * 0.38f, t, 0.16f);
        } else if (btn == BTN_START) {                                 // ≡
            for (int k = -1; k <= 1; k++) {
                float yy = cy + k * rad * 0.27f, hh = rad * 0.075f, ww = rad * 0.42f;
                for (int y = (int)(yy - hh); y <= (int)(yy + hh); y++) for (int x = (int)(cx - ww); x <= (int)(cx + ww); x++)
                    if (x >= 0 && y >= 0 && x < CW && y < CH) px_over(&cv[(size_t)y * CW + x], 0.95f, 0.95f, 0.95f, 1);
            }
        } else {
            const char *t = btn == BTN_A ? "A" : btn == BTN_B ? "B" : btn == BTN_X ? "X" : "Y";
            float lh = rad * 0.95f;
            canvas_text(cv, CW, CH, t, cx - lh, cy - lh * 0.55f, cx + lh, cy + lh * 0.55f, 0, 1, 1, 1, rad * 0.06f, rad * 0.06f);
        }
    } else if (btn == BTN_LB || btn == BTN_RB || btn == BTN_BACK) {        // texto branco com sombra, como "L1" e "START"
        const char *t = btn == BTN_LB ? "LB" : btn == BTN_RB ? "RB" : "BACK";
        float x1 = btn == BTN_BACK ? TX(50) : TX(13.5f);
        canvas_text(cv, CW, CH, t, TX(0), TY(7), x1, TY(14.2f), btn == BTN_BACK, 1, 1, 1, TX(0.9f), TY(0.9f));
    } else {
        float cx, cy, rad;
        if (h >= 32) { cx = TX(8.5f); cy = TY(10.8f); rad = TX(8.2f); }          // dentro da linha, como uma letra
        else { cx = TX(w / 2.0f); cy = TY(7.5f); rad = TY(7.4f); if (rad > TX(w / 2.0f)) rad = TX(w / 2.0f); }   // Enter/Esc
        canvas_button(cv, CW, CH, cx, cy, rad, r, g, b);
        if (btn == BTN_START) {                                        // ≡
            for (int k = -1; k <= 1; k++) {
                float yy = cy + k * rad * 0.27f, hh = rad * 0.075f, ww = rad * 0.42f;
                for (int y = (int)(yy - hh); y <= (int)(yy + hh); y++) for (int x = (int)(cx - ww); x <= (int)(cx + ww); x++)
                    if (x >= 0 && y >= 0 && x < CW && y < CH) px_over(&cv[(size_t)y * CW + x], 0.95f, 0.95f, 0.95f, 1);
            }
        } else {
            const char *t = btn == BTN_A ? "A" : btn == BTN_B ? "B" : btn == BTN_X ? "X" : "Y";
            float lh = rad * 0.95f;
            canvas_text(cv, CW, CH, t, cx - lh, cy - lh * 0.55f, cx + lh, cy + lh * 0.55f, 0, 1, 1, 1, rad * 0.06f, rad * 0.06f);
        }
    }
    #undef TX
    #undef TY
    for (int y = 0; y < H; y++) {                                       // reduz e volta para o espaço da textura
        int ya = (int)(y * SS * AY), yb = (int)((y + 1) * SS * AY); if (yb > CH) yb = CH; if (yb <= ya) yb = ya + 1;
        for (int x = 0; x < W; x++) {
            float pr = 0, pg = 0, pb = 0, pa = 0; int n = 0;
            for (int j = ya; j < yb; j++) for (int i = 0; i < SS; i++) { PX4 *q = &cv[(size_t)j * CW + x * SS + i]; pr += q->r; pg += q->g; pb += q->b; pa += q->a; n++; }
            pa /= n;
            DWORD o = 0;
            if (pa > 0.002f) {
                int R = (int)(pr / n / pa * 255 + 0.5f), G = (int)(pg / n / pa * 255 + 0.5f), B = (int)(pb / n / pa * 255 + 0.5f), A = (int)(pa * 255 + 0.5f);
                if (R > 255) R = 255; if (G > 255) G = 255; if (B > 255) B = 255; if (A > 255) A = 255;
                o = PK(R, G, B, A);
            }
            out[(size_t)(H - 1 - y) * W + x] = o;                     // a textura do GL fica de baixo para cima
        }
    }
    free(cv);
    tex_dilate(out, W, H);
}
static int icon_index(unsigned long long h) { for (size_t i = 0; i < sizeof k_icon_tex / sizeof *k_icon_tex; i++) if (k_icon_tex[i].hash == h) return (int)i; return -1; }
// texturas que trocam com o controle (Enter / Esc): nome do GL e as duas versões
static struct { GLuint name; int w, h; GLint ifmt; DWORD *orig, *icon; } g_swap[8]; static int g_swap_n, g_swap_state = -1;
static int enter_btn(void) { return cfg.swap_ab ? BTN_B : BTN_A; }
#define HD_NAMES_MAX 8192   // marcas HD (letras, HUD e o cenário do B6)
static GLuint g_hd_names[HD_NAMES_MAX]; static int g_hd_names_n;
// B6: assinaturas com BMP em hd\cena, as já avisadas no log, a tabela por nome e o estado (1 = texturas novas)
static CENA_IDX g_cena_idx, g_cena_avisos; static CENA_TAB g_cena_tab; static int g_cena_on = 1, g_cena_n;
static CENA_CORES g_cena_cores;                // cores exatas das originais curadas (hd\cena\cores.txt)
static void swap_forget(GLuint name) {
    for (int i = 0; i < g_swap_n; i++) if (g_swap[i].name == name) { free(g_swap[i].orig); free(g_swap[i].icon); g_swap[i] = g_swap[--g_swap_n]; return; }
}

// controle conectou/desconectou: as texturas Enter/Esc trocam de imagem (no thread do GL, depois do quadro)
static void upload_rgba(GLenum t, GLint ifmt, int W, int H, const DWORD *p);
static void icons_sync(void) {
    if (!g_swap_n || g_swap_state == g_pad_on) return;
    {
        GLint cur = 0; glGetIntegerv(GL_TEXTURE_BINDING_2D, &cur);
        for (int i = 0; i < g_swap_n; i++) {
            glBindTexture(GL_TEXTURE_2D, g_swap[i].name);
            upload_rgba(GL_TEXTURE_2D, g_swap[i].ifmt, g_swap[i].w, g_swap[i].h, g_pad_on ? g_swap[i].icon : g_swap[i].orig);
            gen_mips(GL_TEXTURE_2D);
        }
        glBindTexture(GL_TEXTURE_2D, (GLuint)cur);
        g_swap_state = g_pad_on;
        logf_("controle %s: icones Enter/Esc %s", g_pad_on ? "conectado" : "desconectado", g_pad_on ? "do Xbox" : "do teclado");
    }
}

// lista de texturas redesenhadas (hash do conteúdo RGBA): embutida + bin\bblit2fix_hd.txt (uma por linha, hex)
// fonte do jogo (todos os caracteres e símbolos) e HUD/pausa (números, silhuetas, barras, espelho, medalhas, claquete,
// cenoura): 143 texturas identificadas pelo despejo da versão PT-BR (assinatura de desenho, ver tex_lhash)
static const unsigned long long k_hd_builtin[] = {
    0x0301d9c626521068ULL, 0x053433e4b2ec2089ULL, 0x08757f739ab6f819ULL, 0x0a533baf0b80483eULL,
    0x0a9945d47d1e74dcULL, 0x0c2d3c4a4be7c8c8ULL, 0x0cd96f880397140eULL, 0x1133637f906822d7ULL,
    0x115f6b07e5b398cfULL, 0x11e7d4253dc0f27dULL, 0x1244c0c5ad1cf26eULL, 0x12564ad76d9f35ecULL,
    0x139d09e0a1221af1ULL, 0x16463c6abc682e5cULL, 0x1773bbcebaff6d1fULL, 0x1831bfeeaf582b53ULL,
    0x1cdb8f624aa4c960ULL, 0x1f549588991b3e03ULL, 0x20d674438ca46896ULL, 0x2263ff8efc8e2c56ULL,
    0x22fc0536c8641f08ULL, 0x2394d92b3345ca55ULL, 0x252b1b44d340ce34ULL, 0x277a86b012af02b5ULL,
    0x283fc4277130b429ULL, 0x287c486ff2ba69e6ULL, 0x28b75e2c6863a939ULL, 0x2af594735f0939b3ULL,
    0x324e7c9d068e0a71ULL, 0x3390e8fa8e7291ceULL, 0x34b05d1a3cbbb422ULL, 0x35c2c5150b74b0eaULL,
    0x37549199b3ed3353ULL, 0x37ba6833ec45134aULL, 0x3976d58b79b04030ULL, 0x3abd3f8592615d20ULL,
    0x3e3984257d7f505aULL, 0x3ff28889dc2f9625ULL, 0x455b345b63177fb0ULL, 0x48b3a3ee49d533c1ULL,
    0x4c1b97f6b6f77249ULL, 0x4c6bdfe92ed18a2dULL, 0x4d131c8ecf566382ULL, 0x4e782ae4a5e5aa16ULL,
    0x4f1dd2973af8b13eULL, 0x4f9ad6b9e366c682ULL, 0x52404156074102eeULL, 0x550cd72b17915a6fULL,
    0x55c077bd77cc11eeULL, 0x55d13c075fbc8ad2ULL, 0x564c98084158291fULL, 0x56793acc501f39b4ULL,
    0x56b65736a62fa453ULL, 0x593232224dc3f8c3ULL, 0x59f8e33e8c711edeULL, 0x5e0ceaf077778bb8ULL,
    0x5e5ef1e7c52a58a8ULL, 0x5ef749858b0c5889ULL, 0x6153c0570df99ae9ULL, 0x64da2ddc2dc0c20fULL,
    0x66085af0d71d90d2ULL, 0x6da516a4789678d7ULL, 0x7052f27c1a3671b8ULL, 0x71aa86f8f34baaa3ULL,
    0x7273c113187a5441ULL, 0x75483015d52c4802ULL, 0x75cc4f48bee38bacULL, 0x76e79fa1ab5f0475ULL,
    0x7759b001f2a635e1ULL, 0x78d8db723ff9d23fULL, 0x7a3aab6ff9988113ULL, 0x7b922a218f546b7fULL,
    0x7bfb007a033fcfcbULL, 0x7d8d41fe7a61e850ULL, 0x81186b738d5b2629ULL, 0x814438235e46e7fcULL,
    0x839627140482a809ULL, 0x83ccf82caee5e12aULL, 0x86120f68a540b8c0ULL, 0x8812b8ce92add9b7ULL,
    0x88d23ca06bc73a6cULL, 0x8a24a8a3dc058391ULL, 0x8a6f24338165a487ULL, 0x8bba8b66fc8286dbULL,
    0x8e5c0efda9ae0b24ULL, 0x8fd84f5e07fadca0ULL, 0x90f156bd20a70ee7ULL, 0x92580ff79274a8f4ULL,
    0x9353e13cd13d3d26ULL, 0x9ab410dd2ec32d95ULL, 0x9ad00533accb12b2ULL, 0x9e67d847c1b96678ULL,
    0x9f99c3526e3e26aeULL, 0x9fceb0741c842792ULL, 0xa0239ce51e365752ULL, 0xa1099bbeaffa0693ULL,
    0xa1daa4b73abbffd1ULL, 0xa4c0af7ed2b2c95bULL, 0xa938f8c51a176782ULL, 0xab7e49f8e5c9978aULL,
    0xac249a5eceea0e7eULL, 0xb4f2a4ef7ad79896ULL, 0xb9e5017491cd6bd5ULL, 0xba8bc21808321dd7ULL,
    0xbef4c66e2a96838bULL, 0xc0a22ec388f2bd23ULL, 0xc0bd46e6152bc4baULL, 0xc410d9cf05561cb7ULL,
    0xc50ebc7bed24c0f8ULL, 0xc5363aa3dd02343aULL, 0xc6622c013d5cb515ULL, 0xc71b14dfca3365ceULL,
    0xcc5dc467b1f36752ULL, 0xcdfbd6edf13ed09eULL, 0xce70b68de0f583d4ULL, 0xcef62c3b523bca08ULL,
    0xd1cd3b1eed4c0abeULL, 0xd33b8759d616831cULL, 0xd36d78d6e72fd9c2ULL, 0xd3727e38ef56f24eULL,
    0xd60f246eed512e05ULL, 0xd61e820769ad6ef9ULL, 0xd834c77f430011b4ULL, 0xd98e2397ab08ae38ULL,
    0xdb0a957bf8a45c7eULL, 0xdb2316d9be39d826ULL, 0xdb893ad4aed1e0ddULL, 0xdbae5673e5fc5661ULL,
    0xdcd166d99a4b576dULL, 0xde79efc1187854cbULL, 0xdf776ca73b3f49baULL, 0xe15c4b1849d82390ULL,
    0xe3c0d45605988aeaULL, 0xe72f6db3dc68fc82ULL, 0xe77f01975c84d402ULL, 0xe89d91b7a472ef99ULL,
    0xe9a22e515cd4c17eULL, 0xec486b43c48aa0b3ULL, 0xf07de88f84ea054aULL, 0xf4070c09d2c559dcULL,
    0xf7844ad6589cfc2bULL, 0xf7eeee695f2cadd8ULL, 0xf9116385d1b888e3ULL,
};
static unsigned long long *g_hd; static int g_hd_n, g_hd_cap;
static void hd_add(unsigned long long h) {
    if (!h) return;
    for (int i = 0; i < g_hd_n; i++) if (g_hd[i] == h) return;
    if (g_hd_n == g_hd_cap) { int nc = g_hd_cap ? g_hd_cap * 2 : 256; unsigned long long *n = realloc(g_hd, nc * sizeof *n); if (!n) return; g_hd = n; g_hd_cap = nc; }
    g_hd[g_hd_n++] = h;
}
static int hd_has(unsigned long long h) { for (int i = 0; i < g_hd_n; i++) if (g_hd[i] == h) return 1; return 0; }
static void hd_load_list(void) {
    if (!cfg.hd_tex) return;
    for (size_t i = 0; i < sizeof k_hd_builtin / sizeof *k_hd_builtin; i++) hd_add(k_hd_builtin[i]);
    char path[MAX_PATH]; snprintf(path, sizeof path, "%s\\bblit2fix_hd.txt", g_dir);
    FILE *f = fopen(path, "r");
    if (f) { char line[128]; while (fgets(line, sizeof line, f)) { if (line[0] == '#' || line[0] == ';') continue; unsigned long long h = strtoull(line, NULL, 16); hd_add(h); } fclose(f); }
    logf_("texturas HD: %d na lista", g_hd_n);
}
// texturas do GL que estão em HD (para os glTexSubImage2D seguintes): g_hd_names, declarado acima
static void hd_mark(GLuint t, int on) {
    for (int i = 0; i < g_hd_names_n; i++) if (g_hd_names[i] == t) { if (!on) g_hd_names[i] = g_hd_names[--g_hd_names_n]; return; }
    if (on && g_hd_names_n < HD_NAMES_MAX) { g_hd_names[g_hd_names_n++] = t; g_hd_rc = wglGetCurrentContext(); }
}
static int hd_is(GLuint t) { for (int i = 0; i < g_hd_names_n; i++) if (g_hd_names[i] == t) return 1; return 0; }
static void hd_reset(void) {
    g_hd_names_n = 0;
    cena_tab_free(&g_cena_tab);                   // nomes do contexto que acabou
    for (int i = 0; i < g_swap_n; i++) { free(g_swap[i].orig); free(g_swap[i].icon); }
    g_swap_n = 0; g_swap_state = -1;
}

// despejo: bin\texdump.bin = registros {"TEX1", w, h, formato, tipo, interno, hash(8)} + RGBA8, uma vez por hash
static FILE *g_dump; static unsigned long long *g_dumped; static int g_dumped_n, g_dumped_cap; static int g_dump_seq;
static void tex_dump(unsigned long long h, int w, int hh, GLenum f, GLenum ty, GLint ifmt, const DWORD *rgba) {
    for (int i = 0; i < g_dumped_n; i++) if (g_dumped[i] == h) return;
    if (g_dumped_n == g_dumped_cap) { int nc = g_dumped_cap ? g_dumped_cap * 2 : 512; unsigned long long *n = realloc(g_dumped, nc * sizeof *n); if (!n) return; g_dumped = n; g_dumped_cap = nc; }
    g_dumped[g_dumped_n++] = h;
    if (!g_dump) { char path[MAX_PATH]; snprintf(path, sizeof path, "%s\\texdump.bin", g_dir); g_dump = fopen(path, "ab"); if (!g_dump) return; }
    GLint name = 0; glGetIntegerv(GL_TEXTURE_BINDING_2D, &name);
    DWORD hdr[8] = { 0x31584554 /* TEX1 */, (DWORD)w, (DWORD)hh, f, ty, (DWORD)ifmt, (DWORD)h, (DWORD)(h >> 32) };
    fwrite(hdr, 4, 8, g_dump); fwrite(rgba, 4, (size_t)w * hh, g_dump); fflush(g_dump);
    logf_("textura %d: %016llx %dx%d formato %04x tipo %04x interno %d nome %d", ++g_dump_seq, h, w, hh, f, ty, ifmt, name);
}
// devolve 1 se já enviou a versão HD
// pixels de origem em linhas contíguas, respeitando GL_UNPACK_ROW_LENGTH / SKIP_* / ALIGNMENT do jogo
static const void *tex_gather(int w, int h, GLenum f, GLenum ty, const void *px, void **tmp) {
    *tmp = NULL;
    int bpp = tex_bpp(f, ty);
    GLint rl = 0, sr = 0, sp = 0, al = 4;
    glGetIntegerv(GL_UNPACK_ROW_LENGTH_, &rl); glGetIntegerv(GL_UNPACK_SKIP_ROWS_, &sr);
    glGetIntegerv(GL_UNPACK_SKIP_PIXELS_, &sp); glGetIntegerv(GL_UNPACK_ALIGNMENT_, &al);
    if (al < 1) al = 1;
    size_t row = (size_t)(rl > 0 ? rl : w) * bpp, stride = (row + al - 1) / al * al, tight = (size_t)w * bpp;
    if (!sr && !sp && stride == tight) return px;
    BYTE *o = malloc(tight * h);
    if (!o) return NULL;
    for (int y = 0; y < h; y++) memcpy(o + (size_t)y * tight, (const BYTE *)px + (size_t)(sr + y) * stride + (size_t)sp * bpp, tight);
    *tmp = o;
    return o;
}
static void upload_rgba(GLenum t, GLint ifmt, int W, int H, const DWORD *p) {
    GLint al = 4, rl = 0, sr = 0, sp = 0;
    glGetIntegerv(GL_UNPACK_ALIGNMENT_, &al); glGetIntegerv(GL_UNPACK_ROW_LENGTH_, &rl);
    glGetIntegerv(GL_UNPACK_SKIP_ROWS_, &sr); glGetIntegerv(GL_UNPACK_SKIP_PIXELS_, &sp);
    glPixelStorei(GL_UNPACK_ALIGNMENT_, 4); glPixelStorei(GL_UNPACK_ROW_LENGTH_, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS_, 0); glPixelStorei(GL_UNPACK_SKIP_PIXELS_, 0);
    r_TexImage2D(t, 0, ifmt, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, p);
    glPixelStorei(GL_UNPACK_ALIGNMENT_, al); glPixelStorei(GL_UNPACK_ROW_LENGTH_, rl);
    glPixelStorei(GL_UNPACK_SKIP_ROWS_, sr); glPixelStorei(GL_UNPACK_SKIP_PIXELS_, sp);
}
// sombra do HUD ([hud] shadow): alfa de cada sprite do HUD guardado no envio (2x o original, tirado da versão
// HD); a textura da sombra é feita no primeiro desenho, quando se sabe quantas unidades da tela cada texel ocupa
typedef struct { GLuint name, tex; int w, h, padx, pady, bad; unsigned char *alpha; } SHADOW;
static SHADOW g_sh[48]; static int g_sh_n; static unsigned g_sh_seq;
static SHADOW *sh_find(GLuint name) { for (int i = 0; i < g_sh_n; i++) if (g_sh[i].name == name) return &g_sh[i]; return NULL; }
static void sh_forget(GLuint name) {
    SHADOW *e = sh_find(name);
    if (!e) return;
    if (e->tex) glDeleteTextures(1, &e->tex);
    free(e->alpha);
    *e = g_sh[--g_sh_n];
}
static void sh_reset(void) { for (int i = 0; i < g_sh_n; i++) free(g_sh[i].alpha); g_sh_n = 0; }   // contexto apagado: as texturas já foram junto
// hd: versão 4x (W x H) que acabou de ir para a textura `name`
static void sh_store(GLuint name, const DWORD *hd, int W, int H) {
    if (!cfg.hud_shadow || W < 8 || H < 8) return;
    sh_forget(name);
    if (g_sh_n == (int)(sizeof g_sh / sizeof *g_sh)) return;
    int w = W / 2, h = H / 2;
    unsigned char *a = malloc((size_t)w * h);
    if (!a) return;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        const DWORD *p = hd + (size_t)(2 * y) * W + 2 * x;
        a[(size_t)y * w + x] = (unsigned char)(((p[0] >> 24) + (p[1] >> 24) + (p[W] >> 24) + (p[W + 1] >> 24) + 2) / 4);
    }
    SHADOW *e = &g_sh[g_sh_n++];
    memset(e, 0, sizeof *e); e->name = name; e->w = w; e->h = h; e->alpha = a;
}
// HUD novo (A6): medalhão de cada personagem (hd\hud\medalhao\m_<hash da silhueta>.bmp + .txt "cx cy d"), uma
// textura do mod desenhada logo depois da silhueta, presa ao quad dela (anda, some e escurece junto)
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#ifndef GL_LINEAR_MIPMAP_LINEAR
#define GL_LINEAR_MIPMAP_LINEAR 0x2703
#endif
typedef struct { GLuint sil, tex; float m[4]; int logged; } MEDAL;   // m: cx cy d e (hud_medal_parse)
static MEDAL g_medal[GLN_MEDAL_N];
static MEDAL *medal_find(GLuint sil) { for (unsigned i = 0; i < GLN_MEDAL_N; i++) if (sil && g_medal[i].sil == sil) return &g_medal[i]; return NULL; }
static void medal_forget(GLuint name) { for (unsigned i = 0; i < GLN_MEDAL_N; i++) if (g_medal[i].sil == name) g_medal[i].sil = 0; }
static void medal_reset(void) { for (unsigned i = 0; i < GLN_MEDAL_N; i++) g_medal[i].sil = 0; }   // contexto apagado
static unsigned char *file_read(const char *path, size_t *n);
static int medal_slot(unsigned long long hs) { return hs == 0x6153c0570df99ae9ULL ? 0 : hs == 0x3ff28889dc2f9625ULL ? 1 : -1; }
// 1 = medalhão pronto para a silhueta `sil` (textura criada, posição lida)
// sobe uma imagem RGBA (potência de 2) como textura `tex` com mipmaps, sem mexer no estado do jogo
static void tex_upload_mip(GLuint tex, const uint32_t *px, int W, int H) {
    GLint prev = 0, al = 4, rl = 0, sr = 0, sp = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev);
    glGetIntegerv(GL_UNPACK_ALIGNMENT_, &al); glGetIntegerv(GL_UNPACK_ROW_LENGTH_, &rl);
    glGetIntegerv(GL_UNPACK_SKIP_ROWS_, &sr); glGetIntegerv(GL_UNPACK_SKIP_PIXELS_, &sp);
    glPixelStorei(GL_UNPACK_ALIGNMENT_, 4); glPixelStorei(GL_UNPACK_ROW_LENGTH_, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS_, 0); glPixelStorei(GL_UNPACK_SKIP_PIXELS_, 0);
    glBindTexture(GL_TEXTURE_2D, tex);
    uint32_t *lv = (uint32_t *)px; int lw = W, lh = H;
    for (int level = 0; ; level++) {                // mipmaps: a imagem aparece menor que ela
        glTexImage2D(GL_TEXTURE_2D, level, GL_RGBA, lw, lh, 0, GL_RGBA, GL_UNSIGNED_BYTE, lv);
        if (lw == 1 && lh == 1) break;
        int nw = lw > 1 ? lw / 2 : 1, nh = lh > 1 ? lh / 2 : 1;
        uint32_t *t = malloc((size_t)nw * nh * 4);
        if (!t) break;
        rgba_half(lv, lw, lh, t);
        if (lv != px) free(lv);
        lv = t; lw = nw; lh = nh;
    }
    if (lv != px) free(lv);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, lw == 1 && lh == 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, (GLuint)prev);
    glPixelStorei(GL_UNPACK_ALIGNMENT_, al); glPixelStorei(GL_UNPACK_ROW_LENGTH_, rl);
    glPixelStorei(GL_UNPACK_SKIP_ROWS_, sr); glPixelStorei(GL_UNPACK_SKIP_PIXELS_, sp);
}
static int medal_load(unsigned long long hs, GLuint sil) {
    int slot = medal_slot(hs);
    if (slot < 0) return 0;
    static unsigned char bad[GLN_MEDAL_N];
    MEDAL *e = &g_medal[slot]; e->sil = 0;
    char p[MAX_PATH], txt[96] = ""; size_t n = 0; float m[4];
    snprintf(p, sizeof p, "%s\\hd\\hud\\medalhao\\m_%016llx.txt", g_dir, hs);
    unsigned char *b = file_read(p, &n);
    if (b) { memcpy(txt, b, n < sizeof txt - 1 ? n : sizeof txt - 1); free(b); }
    if (!hud_medal_parse(txt, m)) { if (!bad[slot]++) logf_("HUD novo: %s faltando ou invalido (sem medalhao; fica a silhueta de antes)", p); return 0; }
    snprintf(p, sizeof p, "%s\\hd\\hud\\medalhao\\m_%016llx.bmp", g_dir, hs);
    b = file_read(p, &n);
    int W = 0, H = 0; uint32_t *px = NULL;
    if (b && bmp32_parse(b, n, &W, &H, NULL) && W == H && W >= 16 && !(W & (W - 1)) && (px = malloc((size_t)W * H * 4)))
        bmp32_parse(b, n, &W, &H, px);
    free(b);
    if (!px) { if (!bad[slot]++) logf_("HUD novo: %s faltando ou invalido (quadrado, potencia de 2, 32 bits): sem medalhao; fica a silhueta de antes", p); return 0; }
    GLuint tex = GLN_MEDAL_BASE + (GLuint)slot;
    tex_upload_mip(tex, px, W, H);
    sh_store(tex, (const DWORD *)px, W, H);         // sombra do medalhão pelo mesmo caminho das silhuetas
    free(px);
    e->sil = sil; e->tex = tex; e->logged = 0; memcpy(e->m, m, sizeof m);
    static int nl; if (nl++ < 8) logf_("HUD novo: medalhao %016llx (%dx%d) centro %.3f %.3f diametro %.3f, silhueta alargada %.2fx", hs, W, H, m[0], m[1], m[2], m[3]);
    return 1;
}
// barra do poder (0.15.1): moldura hd\hud\medalhao\p_<silhueta>.bmp (do tamanho da moldura nova, desenhada no mesmo
// quad alargado da silhueta, antes do medalhão) + p_<silhueta>.txt (linha do poder abaixo da vida) e preenchimento azul
// q_<preenchimento>.bmp. A moldura aparece enquanto a largura mostrada do poder no jogo for > 0 (word +2 dos registros
// 0x4cf1d8 / 0x4cf1e8); o preenchimento do poder (a mesma textura da vida) é reconhecido pela peça do jogo (os nós
// da tabela 0x4d6140, posições 4 e 5: g_vtx_pow, marcado com as chaves dos sprites; sem as chaves, com fps=30 e sem
// contorno, fica como antes). Sem as peças do pacote, a barra do poder fica como antes.
typedef struct { int ok, fill_ok, logged; GLuint fill_game; float dy, r; double t_last; } POWER;   // r: largura desenhada
static POWER g_power[2];
static void power_reset(void) { memset(g_power, 0, sizeof g_power); }   // contexto apagado
static void power_forget(GLuint name) { for (int i = 0; i < 2; i++) if (g_power[i].fill_ok && g_power[i].fill_game == name) g_power[i].fill_ok = 0; }
static uint32_t *power_read_bmp(const char *path, int *W, int *H) {
    size_t n = 0; unsigned char *b = file_read(path, &n); uint32_t *px = NULL;
    if (b && bmp32_parse(b, n, W, H, NULL) && *W >= 16 && *H >= 4 && !(*W & (*W - 1)) && !(*H & (*H - 1)) && (px = malloc((size_t)*W * *H * 4)))
        bmp32_parse(b, n, W, H, px);
    free(b);
    return px;
}
static int power_load(unsigned long long hs) {
    int slot = medal_slot(hs);
    if (slot < 0) return 0;
    static unsigned char bad[2];
    POWER *p = &g_power[slot]; p->ok = 0;
    char path[MAX_PATH], txt[64] = ""; size_t n = 0; int W = 0, H = 0;
    snprintf(path, sizeof path, "%s\\hd\\hud\\medalhao\\p_%016llx.txt", g_dir, hs);
    unsigned char *b = file_read(path, &n);
    if (b) { memcpy(txt, b, n < sizeof txt - 1 ? n : sizeof txt - 1); free(b); }
    float dy;
    if (!hud_power_parse(txt, &dy)) { if (!bad[slot]++) logf_("HUD novo: %s faltando (sem moldura do poder; a barra do poder fica como antes)", path); return 0; }
    snprintf(path, sizeof path, "%s\\hd\\hud\\medalhao\\p_%016llx.bmp", g_dir, hs);
    uint32_t *px = power_read_bmp(path, &W, &H);
    if (!px) { if (!bad[slot]++) logf_("HUD novo: %s faltando (sem moldura do poder; a barra do poder fica como antes)", path); return 0; }
    GLuint tex = GLN_POWER_BASE + (GLuint)slot;
    tex_upload_mip(tex, px, W, H);
    sh_store(tex, (const DWORD *)px, W, H);         // sombra da moldura pelo mesmo caminho das silhuetas
    free(px);
    p->dy = dy; p->ok = 1; p->logged = 0;
    static int nl; if (nl++ < 4) logf_("HUD novo: moldura do poder %016llx (%dx%d), linha %.4f abaixo da vida", hs, W, H, dy);
    return 1;
}
static int power_fill_slot(unsigned long long hs) { return hs == 0x16463c6abc682e5cULL ? 0 : hs == 0x6da516a4789678d7ULL ? 1 : -1; }
static void power_fill_seen(unsigned long long hs, GLuint name) {
    int slot = power_fill_slot(hs);
    if (slot < 0) return;
    static unsigned char bad[2];
    POWER *p = &g_power[slot]; p->fill_ok = 0;
    char path[MAX_PATH]; int W = 0, H = 0;
    snprintf(path, sizeof path, "%s\\hd\\hud\\medalhao\\q_%016llx.bmp", g_dir, hs);
    uint32_t *px = power_read_bmp(path, &W, &H);
    if (!px) { if (!bad[slot]++) logf_("HUD novo: %s faltando (sem moldura do poder; a barra do poder fica como antes)", path); return; }
    tex_upload_mip(GLN_POWER_BASE + 2 + (GLuint)slot, px, W, H);
    free(px);
    p->fill_game = name; p->fill_ok = 1;
}
// pacote HD do HUD (tools\hd_menu\make_pack.py): o mod exporta as texturas do HUD para bin\hd\hud\fonte e
// carrega bin\hd\hud\<hash>.bmp (4x) no lugar do xBR. Só quando a pasta bin\hd existe.
static int g_hud_dir;                           // bin\hd existe (visto ao ligar)
enum { HP_EXPORTED = 1, HP_LOADED = 2, HP_BADLOG = 4 };
static struct { unsigned long long h; unsigned char f; } g_hudp[320]; static int g_hudp_n, g_hudp_loaded;
static unsigned char *hudp_flags(unsigned long long h) {
    static unsigned char spare;
    for (int i = 0; i < g_hudp_n; i++) if (g_hudp[i].h == h) return &g_hudp[i].f;
    if (g_hudp_n == (int)(sizeof g_hudp / sizeof *g_hudp)) { spare = HP_EXPORTED | HP_BADLOG; return &spare; }
    g_hudp[g_hudp_n].h = h; g_hudp[g_hudp_n].f = 0;
    return &g_hudp[g_hudp_n++].f;
}
static unsigned char *file_read(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb"); if (!f) return NULL;
    unsigned char *b = NULL; long sz = -1;
    if (fseek(f, 0, SEEK_END) == 0) sz = ftell(f);
    if (sz > 0 && sz <= 64 << 20 && fseek(f, 0, SEEK_SET) == 0 && (b = malloc((size_t)sz)) && fread(b, 1, (size_t)sz, f) != (size_t)sz) { free(b); b = NULL; }
    fclose(f);
    if (b) *n = (size_t)sz;
    return b;
}
// sub: "hud" (texturas do HUD) ou "letras" (letras e símbolos dos menus): a original vai para hd\<sub>\fonte
static void hud_export(const char *sub, unsigned long long hs, int w, int h, const DWORD *rgba, unsigned char *fl) {
    if (*fl & HP_EXPORTED) return;
    *fl |= HP_EXPORTED;
    char d[MAX_PATH], p[MAX_PATH];
    snprintf(d, sizeof d, "%s\\hd\\%s", g_dir, sub); CreateDirectoryA(d, NULL);
    snprintf(d, sizeof d, "%s\\hd\\%s\\fonte", g_dir, sub); CreateDirectoryA(d, NULL);
    snprintf(p, sizeof p, "%s\\%016llx.txt", d, hs);
    unsigned long long cur = rgba_hash((const uint32_t *)rgba, (size_t)w * h), had = 0;
    FILE *f = fopen(p, "r"); int txt_ok = 0;
    if (f) { txt_ok = fscanf(f, "%llx", &had) == 1; fclose(f); }
    snprintf(p, sizeof p, "%s\\%016llx.bmp", d, hs);
    int act = hud_fonte_action(GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES, txt_ok, had, cur);
    if (act == FONTE_KEEP) return;
    size_t n = bmp32_build((const uint32_t *)rgba, w, h, NULL);
    unsigned char *b = malloc(n); if (!b) return;
    bmp32_build((const uint32_t *)rgba, w, h, b);
    f = fopen(p, "wb"); int ok = f && fwrite(b, 1, n, f) == n; if (f) fclose(f);
    free(b);
    if (!ok) { DeleteFileA(p); logf_("HUD: nao consegui gravar %s", p); return; }
    snprintf(p, sizeof p, "%s\\%016llx.txt", d, hs);
    if ((f = fopen(p, "w"))) { fprintf(f, "%016llx\n", cur); fclose(f); }
    if (act == FONTE_REWRITE)
        logf_("HUD: textura %016llx com outras cores (Brilho mudou): fonte exportada de novo; rode o make_pack.py para o pacote acompanhar", hs);
    else { static int nl; if (nl++ < 40) logf_("HUD: textura %016llx %dx%d exportada para hd\\%s\\fonte", hs, w, h, sub); }
}
// devolve a versão 4x do pacote (malloc) ou NULL (sem arquivo, inválido ou tamanho errado: fica o xBR)
static int g_hudp_med;                          // a última textura do pacote veio de hd\hud\medalhao
static DWORD *hud_pack_read(const char *p, int w, int h, unsigned char *fl) {
    size_t n = 0; unsigned char *b = file_read(p, &n);
    if (!b) return NULL;
    int W = 0, H = 0; DWORD *px = NULL;
    if (bmp32_parse(b, n, &W, &H, NULL) && W == w * 4 && H == h * 4 && (px = malloc((size_t)W * H * 4)))
        bmp32_parse(b, n, &W, &H, (uint32_t *)px);
    else if (!(*fl & HP_BADLOG)) {
        *fl |= HP_BADLOG;
        logf_("HUD: %s invalido ou fora do tamanho (%dx%d, esperado %dx%d, BMP 32 bits)", p, W, H, w * 4, h * 4);
    }
    free(b);
    return px;
}
// med: pode vir de hd\hud\medalhao; se de lá não servir, tenta hd\hud
static DWORD *hud_pack_load(unsigned long long hs, int w, int h, unsigned char *fl, int med) {
    char p[MAX_PATH]; DWORD *px = NULL;
    g_hudp_med = 0;
    if (med) {                                      // HUD novo: a moldura e a barra em 6 partes ficam numa pasta própria
        snprintf(p, sizeof p, "%s\\hd\\hud\\medalhao\\%016llx.bmp", g_dir, hs);
        px = hud_pack_read(p, w, h, fl); g_hudp_med = px != NULL;
    }
    if (!px) { snprintf(p, sizeof p, "%s\\hd\\hud\\%016llx.bmp", g_dir, hs); px = hud_pack_read(p, w, h, fl); }
    if (!px) return NULL;
    if (!(*fl & HP_LOADED)) { *fl |= HP_LOADED; logf_("HUD HD: %016llx do pacote%s (%d texturas)", hs, g_hudp_med ? " dos medalhoes" : "", ++g_hudp_loaded); }
    return px;
}
// B6: lista os nomes de hd\cena (sem ler os arquivos) ao abrir
static void cena_load_index(void) {
    g_cena_on = cfg.hd_scene != 0;
    if (!cfg.hd_scene) return;
    char pat[MAX_PATH]; snprintf(pat, sizeof pat, "%s\\hd\\cena\\*.bmp", g_dir);
    WIN32_FIND_DATAA fd; HANDLE fh = FindFirstFileA(pat, &fd);
    if (fh == INVALID_HANDLE_VALUE) { logf_("cenario: sem texturas em hd\\cena"); return; }
    do {
        unsigned long long sg;
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && cena_sig_from_name(fd.cFileName, &sg)) cena_idx_add(&g_cena_idx, sg);
    } while (FindNextFileA(fh, &fd));
    FindClose(fh);
    cena_idx_sort(&g_cena_idx);
    char p[MAX_PATH]; snprintf(p, sizeof p, "%s\\hd\\cena\\cores.txt", g_dir);
    size_t n = 0; unsigned char *b = file_read(p, &n), *t = b ? realloc(b, n + 1) : NULL;
    if (t) { t[n] = 0; cena_cores_parse(&g_cena_cores, (const char *)t); free(t); } else free(b);
    logf_("cenario: %d texturas em hd\\cena, %d com as cores conferidas (cores.txt)", g_cena_idx.n, g_cena_cores.n);
}
// B6: o BMP 4x pronto para enviar (borda espalhada), ou NULL (ausente, inválido ou fora do tamanho: fica a original;
// o log avisa uma vez por assinatura)
static DWORD *cena_read(unsigned long long sig, int w, int h) {
    char p[MAX_PATH]; snprintf(p, sizeof p, "%s\\hd\\cena\\%016llx.bmp", g_dir, sig);
    size_t n = 0; unsigned char *b = file_read(p, &n);
    int W = 0, H = 0; DWORD *px = NULL;
    if (b && bmp32_parse(b, n, &W, &H, NULL) && cena_size_ok(w, h, W, H) && (px = malloc((size_t)W * H * 4)))
        bmp32_parse(b, n, &W, &H, (uint32_t *)px);
    free(b);
    if (px) { tex_dilate(px, W, H); return px; }
    if (!cena_idx_has(&g_cena_avisos, sig) && cena_idx_add(&g_cena_avisos, sig)) {
        cena_idx_sort(&g_cena_avisos);
        logf_("cenario: %s invalido ou fora do tamanho (%dx%d, esperado %dx%d, BMP 32 bits)", p, W, H, w * 4, h * 4);
    }
    return NULL;
}
// B6: Ctrl+F12 com o jogo em foco pede a troca; cena_sync faz no thread do GL, depois do quadro (como icons_sync)
static int g_cena_want = -1;                    // -1: nenhum pedido
static void cena_keys(void) {
    static int prev;
    int down = (GetAsyncKeyState(VK_F12) & 0x8000) && (GetAsyncKeyState(VK_CONTROL) & 0x8000);
    int fire = down && !prev; prev = down;
    if (!fire || !cfg.hd_scene) return;
    DWORD pid = 0; HWND fg = GetForegroundWindow();
    if (fg) GetWindowThreadProcessId(fg, &pid);
    if (pid != GetCurrentProcessId()) return;
    g_cena_want = !(g_cena_want < 0 ? g_cena_on : g_cena_want);
}
static void cena_sync(void) {
    if (g_cena_want < 0 || g_cena_want == g_cena_on) return;
    if (g_cena_tab.n && wglGetCurrentContext() != g_hd_rc) return;   // nomes de outro contexto: espera o do jogo
    LARGE_INTEGER fq, t0, t1; QueryPerformanceFrequency(&fq); QueryPerformanceCounter(&t0);
    GLint cur = 0; glGetIntegerv(GL_TEXTURE_BINDING_2D, &cur);
    int done = 0, miss = 0;
    for (int i = 0; i < g_cena_tab.n; i++) {
        const CENA_TEX *e = &g_cena_tab.e[i];
        if (hd_is(e->name) == g_cena_want) continue;   // já está no estado pedido
        glBindTexture(GL_TEXTURE_2D, e->name);
        if (g_cena_want) {
            DWORD *nv = cena_read(e->sig, e->w, e->h);
            if (!nv) { miss++; continue; }       // sem BMP que sirva: fica a original
            upload_rgba(GL_TEXTURE_2D, e->ifmt, e->w * 4, e->h * 4, nv);
            free(nv);
            hd_mark(e->name, 1);
        } else {
            upload_rgba(GL_TEXTURE_2D, e->ifmt, e->w, e->h, (const DWORD *)e->orig);
            hd_mark(e->name, 0);
        }
        gen_mips(GL_TEXTURE_2D);
        done++;
    }
    glBindTexture(GL_TEXTURE_2D, (GLuint)cur);
    g_cena_on = g_cena_want; g_cena_want = -1;
    QueryPerformanceCounter(&t1);
    logf_("Ctrl+F12: cenario com as texturas %s (%d trocadas, %d sem BMP, %.0f ms)", g_cena_on ? "novas" : "originais",
          done, miss, (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)fq.QuadPart);
}
// envia a versão HD (xBR) ou o ícone do controle no lugar da textura, se ela estiver na lista; 1 = enviou
static int hd_replace(GLenum t, GLint ifmt, int w, int h, const DWORD *rgba, unsigned long long hs, GLuint name) {
    int ic = (cfg.xinput && cfg.pad_prompts == 2) ? icon_index(hs) : -1;
    int W = w * 4, H = h * 4;
    if (ic >= 0) {
        DWORD *icon = malloc((size_t)W * H * 4), *orig = NULL;
        if (!icon) return 0;
        int btn = k_icon_tex[ic].btn < 0 ? enter_btn() : k_icon_tex[ic].btn;
        icon_render(btn, w, h, icon);
        const DWORD *up = icon;
        int kept = 0;
        if (k_icon_tex[ic].cond) {                  // Enter/Esc: guarda também a original em HD para trocar depois
            orig = malloc((size_t)W * H * 4);
            if (orig) { xbr4x(rgba, w, h, orig); tex_dilate(orig, W, H); if (!g_pad_on) up = orig; }
            if (g_swap_n < 8 && orig) { g_swap[g_swap_n].name = name; g_swap[g_swap_n].w = W; g_swap[g_swap_n].h = H; g_swap[g_swap_n].ifmt = ifmt; g_swap[g_swap_n].orig = orig; g_swap[g_swap_n].icon = icon; g_swap_n++; g_swap_state = g_pad_on; kept = 1; }
        }
        upload_rgba(t, ifmt, W, H, up);
        if (!kept) { free(orig); free(icon); }
        hd_mark(name, 1);
        static int nlog; if (nlog++ < 12) logf_("icone do controle: %s na textura %u", k_icon_tex[ic].btn < 0 ? "Enter" : k_btn_name[k_icon_tex[ic].btn], name);
        return 1;
    }
    if (cfg.hud_hd && g_hud_dir && hud_kind(hs) != HUD_NONE) {
        unsigned char *fl = hudp_flags(hs);
        hud_export("hud", hs, w, h, rgba, fl);
        DWORD *hd = hud_pack_load(hs, w, h, fl, 1);
        int sil = hud_kind(hs) == HUD_SPRITE && medal_slot(hs) >= 0;
        if (hd && g_hudp_med && sil && !hud_frame_from_medal(1, 1, medal_load(hs, name))) {
            free(hd); hd = hud_pack_load(hs, w, h, fl, 0);   // moldura alargada sem medalhão ficaria torta: a de antes
        } else if (hd && g_hudp_med && sil) power_load(hs);
        if (hd && g_hudp_med && hud_kind(hs) == HUD_BAR_FILL) power_fill_seen(hs, name);
        if (hd) {                                   // mesmo caminho do xBR: borda espalhada, envio 4x, marca HD
            tex_dilate(hd, W, H);
            upload_rgba(t, ifmt, W, H, hd);
            if (hud_kind(hs) == HUD_SPRITE) sh_store(name, hd, W, H);
            free(hd);
            hd_mark(name, 1);
            return 1;
        }
    }
    // B6: textura do cenário com BMP em hd\cena (letras, HUD e ícones vêm antes e não entram aqui). Entra na tabela
    // mesmo com as originais ligadas (Ctrl+F12), para trocar depois.
    if (cfg.hd_scene && g_cena_idx.n && hud_kind(hs) == HUD_NONE && !hd_has(hs) && cena_idx_has(&g_cena_idx, hs)
        && !cena_cores_ok(&g_cena_cores, hs, rgba_hash((const uint32_t *)rgba, (size_t)w * h))) {
        if (!cena_idx_has(&g_cena_avisos, hs) && cena_idx_add(&g_cena_avisos, hs)) {   // a mesma textura com outras cores
            cena_idx_sort(&g_cena_avisos);
            logf_("cenario: %016llx com outras cores (%dx%d): fica a original", hs, w, h);
        }
    } else if (cfg.hd_scene && g_cena_idx.n && hud_kind(hs) == HUD_NONE && !hd_has(hs) && cena_idx_has(&g_cena_idx, hs)) {
        if (!cena_tab_put(&g_cena_tab, name, hs, w, h, ifmt, (const uint32_t *)rgba)) return 0;
        g_hd_rc = wglGetCurrentContext();           // os nomes da tabela valem neste contexto (hd_reset quando ele acaba)
        if (!g_cena_on) return 0;
        DWORD *nv = cena_read(hs, w, h);
        if (!nv) return 0;
        upload_rgba(t, ifmt, W, H, nv);
        free(nv);
        hd_mark(name, 1);
        g_cena_n++;
        if (g_cena_n <= 4 || g_cena_n % 100 == 0) logf_("cenario: %016llx do pacote (%d texturas)", hs, g_cena_n);
        return 1;
    }
    if (!hd_has(hs)) return 0;
    if (cfg.hud_hd && g_hud_dir && hud_kind(hs) == HUD_NONE) {   // letras e símbolos dos menus (Opção 1)
        unsigned char *fl = hudp_flags(hs);
        hud_export("letras", hs, w, h, rgba, fl);
        {
            char p[MAX_PATH]; snprintf(p, sizeof p, "%s\\hd\\letras\\%016llx.bmp", g_dir, hs);
            DWORD *nv = hud_pack_read(p, w, h, fl);
            if (nv) {
                tex_dilate(nv, W, H);
                upload_rgba(t, ifmt, W, H, nv);
                free(nv);
                hd_mark(name, 1);
                hud_mark_tex(name, HUD_GLYPH);    // a cor do vértice passa por menu_color
                if (!(*fl & HP_LOADED)) { *fl |= HP_LOADED; static int nl; if (nl++ < 4) logf_("letras: %016llx do pacote novo", hs); }
                return 1;
            }
        }
    }
    DWORD *big = malloc((size_t)W * H * 4);
    if (!big) return 0;
    xbr4x(rgba, w, h, big);
    tex_dilate(big, W, H);
    upload_rgba(t, ifmt, W, H, big);
    if (hud_kind(hs) == HUD_SPRITE) sh_store(name, big, W, H);
    free(big);
    hd_mark(name, 1);
    return 1;
}
// glTexImage2D nível 0: decide se vai a versão HD. O nome da textura sempre perde a marca HD antes (nomes são
// reaproveitados pelo jogo e entre contextos: uma marca velha estragaria texturas atualizadas por pedaços).
static unsigned long long g_dbg_hash; static int g_dbg_name;
static int tex_hooks_on(void) { return g_hd_n || cfg.dump_tex || (cfg.hud_hd && g_hud_dir) || (cfg.xinput && cfg.pad_prompts == 2) || (cfg.hd_scene && g_cena_idx.n); }
// tipo de HUD de cada textura do jogo (HUD_NONE/SPRITE/BAR_FILL/3D), por nome, marcado no envio
static unsigned char g_hud_kind_by_name[8192];
static void hud_mark_tex(GLuint name, int kind) { if (name < sizeof g_hud_kind_by_name) g_hud_kind_by_name[name] = (unsigned char)kind; }
static int hud_tex_kind(GLuint name) { return name < sizeof g_hud_kind_by_name ? g_hud_kind_by_name[name] : HUD_NONE; }
static int tex_upload_hd(GLenum t, GLint ifmt, GLsizei w, GLsizei h, GLenum f, GLenum ty, const void *px) {
    if (t != GL_TEXTURE_2D) return 0;
    GLint name = 0;
    g_dbg_hash = 0;
    if (g_hd_names_n || g_swap_n || g_cena_tab.n || tex_hooks_on()) {
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &name);
        g_dbg_name = name;
        hd_mark((GLuint)name, 0); swap_forget((GLuint)name); cena_tab_drop(&g_cena_tab, (GLuint)name); hud_mark_tex((GLuint)name, HUD_NONE); sh_forget((GLuint)name); medal_forget((GLuint)name); power_forget((GLuint)name);
    }
    if (!px || w <= 0 || h <= 0 || w > 1024 || h > 1024) return 0;
    if (!tex_hooks_on()) return 0;
    if (!tex_bpp(f, ty)) { static int n; if (n++ < 8) logf_("textura %dx%d formato %04x tipo %04x: nao suportado", w, h, f, ty); return 0; }
    void *tmp; const void *src = tex_gather(w, h, f, ty, px, &tmp);
    DWORD *rgba = src ? malloc((size_t)w * h * 4) : NULL;
    int done = 0;
    if (rgba && tex_to_rgba(w, h, f, ty, src, rgba)) {
        unsigned long long hs = tex_lhash(rgba, w, h);
        g_dbg_hash = hs;
        hud_mark_tex((GLuint)name, hud_kind(hs));
        if (cfg.dump_tex) tex_dump(hs, w, h, f, ty, ifmt, rgba);
        done = hd_replace(t, ifmt, w, h, rgba, hs, (GLuint)name);
    }
    free(rgba); free(tmp);
    return done;
}
// glTexSubImage2D nível 0. O jogo acha que a textura tem o tamanho que ele enviou; se ela está em HD, o tamanho
// real é 4x. Pedaço de textura HD: redesenha o pedaço na posição x4. Textura inteira (o jogo reaproveita texturas
// do mesmo tamanho assim): vale como um glTexImage2D novo — vai em HD se estiver na lista, senão volta ao 1x.
static int tex_sub_hd(GLenum t, GLint x, GLint y, GLsizei w, GLsizei h, GLenum f, GLenum ty, const void *px) {
    if (t != GL_TEXTURE_2D || !px || w <= 0 || h <= 0 || w > 1024 || h > 1024) return 0;
    if (!g_hd_names_n && !g_cena_tab.n && !tex_hooks_on()) return 0;
    if (!tex_bpp(f, ty)) return 0;
    GLint name = 0; glGetIntegerv(GL_TEXTURE_BINDING_2D, &name);
    int is_hd = hd_is((GLuint)name);
    CENA_TEX *ce = g_cena_tab.n ? cena_tab_get(&g_cena_tab, (GLuint)name) : NULL;   // B6: a original guardada recebe o pedaço
    if (!is_hd && (x || y) && !ce) return 0;        // pedaço de uma textura comum
    GLint TW = 0, TH = 0;
    glGetTexLevelParameteriv(t, 0, GL_TEXTURE_WIDTH, &TW); glGetTexLevelParameteriv(t, 0, GL_TEXTURE_HEIGHT, &TH);
    int LW = is_hd ? TW / 4 : TW, LH = is_hd ? TH / 4 : TH;            // tamanho do ponto de vista do jogo
    if (is_hd && (x + w > LW || y + h > LH)) {      // não cabe: a textura não é mais a nossa
        static int nl; if (nl++ < 20) logf_("textura %d: marca HD velha descartada (pedaco %d,%d %dx%d, textura %dx%d)", name, x, y, w, h, TW, TH);
        hd_mark((GLuint)name, 0); swap_forget((GLuint)name); cena_tab_drop(&g_cena_tab, (GLuint)name);
        return 0;
    }
    int full = x == 0 && y == 0 && w == LW && h == LH;
    if (!is_hd && !full && !ce) return 0;
    void *tmp; const void *src = tex_gather(w, h, f, ty, px, &tmp);
    DWORD *rgba = src ? malloc((size_t)w * h * 4) : NULL;
    int ok = 0;
    if (rgba && tex_to_rgba(w, h, f, ty, src, rgba)) {
        if (!full && ce) {                          // B6: o Ctrl+F12 para as originais leva o pedaço junto
            cena_tab_patch(ce, x, y, w, h, (const uint32_t *)rgba);
            static int nl; if (nl++ < 4) logf_("cenario: pedaco %d,%d %dx%d na textura %d", x, y, w, h, name);
        }
        if (!full && !is_hd) {                      // pedaço numa textura do cenário com a original: vai em 1x
        } else if (!full) {                         // pedaço de textura HD
            DWORD *big = malloc((size_t)w * h * 64);
            if (big) {
                xbr4x(rgba, w, h, big); tex_dilate(big, w * 4, h * 4);
                GLint al = 4, rl = 0, sr = 0, sp = 0;
                glGetIntegerv(GL_UNPACK_ALIGNMENT_, &al); glGetIntegerv(GL_UNPACK_ROW_LENGTH_, &rl);
                glGetIntegerv(GL_UNPACK_SKIP_ROWS_, &sr); glGetIntegerv(GL_UNPACK_SKIP_PIXELS_, &sp);
                glPixelStorei(GL_UNPACK_ALIGNMENT_, 4); glPixelStorei(GL_UNPACK_ROW_LENGTH_, 0);
                glPixelStorei(GL_UNPACK_SKIP_ROWS_, 0); glPixelStorei(GL_UNPACK_SKIP_PIXELS_, 0);
                r_TexSubImage2D(t, 0, x * 4, y * 4, w * 4, h * 4, GL_RGBA, GL_UNSIGNED_BYTE, big);
                glPixelStorei(GL_UNPACK_ALIGNMENT_, al); glPixelStorei(GL_UNPACK_ROW_LENGTH_, rl);
                glPixelStorei(GL_UNPACK_SKIP_ROWS_, sr); glPixelStorei(GL_UNPACK_SKIP_PIXELS_, sp);
                free(big); ok = 1;
            }
        } else {                                    // textura inteira
            unsigned long long hs = tex_lhash(rgba, w, h);
            if (cfg.dump_tex) tex_dump(hs, w, h, f, ty, 0, rgba);
            GLint ifmt = 0; glGetTexLevelParameteriv(t, 0, GL_TEXTURE_INTERNAL_FORMAT, &ifmt);
            if (ifmt < 5) ifmt = GL_RGBA;           // 1-4 = componentes; usa o formato genérico
            hd_mark((GLuint)name, 0); swap_forget((GLuint)name); cena_tab_drop(&g_cena_tab, (GLuint)name); hud_mark_tex((GLuint)name, hud_kind(hs)); sh_forget((GLuint)name); medal_forget((GLuint)name); power_forget((GLuint)name);
            ok = hd_replace(t, ifmt, w, h, rgba, hs, (GLuint)name);
            if (!ok && is_hd) {                     // conteúdo comum numa textura que estava em HD: volta ao 1x
                r_TexImage2D(t, 0, ifmt, w, h, 0, f, ty, px);
                ok = 1;
            }
            static int nl; if (cfg.debug && (ok || is_hd) && nl++ < 30) logf_("textura %d: reenviada inteira (%dx%d) por glTexSubImage2D: %s", name, w, h, is_hd && !hd_is((GLuint)name) ? "voltou ao 1x" : "HD");
        }
    }
    free(rgba); free(tmp);
    return ok;
}
static void hd_forget_bound(void) {
    if (!g_hd_names_n && !g_swap_n && !g_cena_tab.n) return;
    GLint name = 0; glGetIntegerv(GL_TEXTURE_BINDING_2D, &name);
    hd_mark((GLuint)name, 0); swap_forget((GLuint)name); cena_tab_drop(&g_cena_tab, (GLuint)name);
}
typedef void (APIENTRY *PFN_DelTex)(GLsizei, const GLuint *);
static PFN_DelTex r_DeleteTextures;
static void APIENTRY h_DeleteTextures(GLsizei n, const GLuint *t) {
    rec_invalidate();
    if (t && (g_hd_names_n || g_swap_n || g_sh_n || g_cena_tab.n)) {
        int was = 0;
        for (GLsizei i = 0; i < n; i++) { was += hd_is(t[i]); hd_mark(t[i], 0); swap_forget(t[i]); cena_tab_drop(&g_cena_tab, t[i]); sh_forget(t[i]); medal_forget(t[i]); power_forget(t[i]); }
        static int nl; if (cfg.debug && was && nl++ < 20) logf_("glDeleteTextures: %d texturas (%d estavam em HD)", (int)n, was);
    }
    r_DeleteTextures(n, t);
}
static void APIENTRY h_TexImage2D(GLenum t, GLint lv, GLint ifmt, GLsizei w, GLsizei h, GLint b, GLenum f, GLenum ty, const void *px) {
    if (lv == 0 && b == 0 && tex_upload_hd(t, ifmt, w, h, f, ty, px)) {
        static int nd; if (cfg.debug >= 2 && nd++ < 600) logf_("TI %d %dx%d f%04x t%04x i%d px%d HD %016llx", g_dbg_name, w, h, f, ty, ifmt, px != NULL, g_dbg_hash);
        gen_mips(t); return;
    }
    { static int nd; if (cfg.debug >= 2 && nd++ < 600) logf_("TI %d lv%d %dx%d f%04x t%04x i%d px%d -- %016llx", g_dbg_name, lv, w, h, f, ty, ifmt, px != NULL, g_dbg_hash); }
    r_TexImage2D(t, lv, ifmt, w, h, b, f, ty, px);
    static int n; if (cfg.debug && n++ < 20) logf_("glTexImage2D %dx%d fmt %d", w, h, ifmt);
    if (lv == 0) gen_mips(t);
}
static void APIENTRY h_TexSubImage2D(GLenum t, GLint lv, GLint x, GLint y, GLsizei w, GLsizei h, GLenum f, GLenum ty, const void *px) {
    if (cfg.debug >= 2) { static int nd; GLint nm = 0; glGetIntegerv(GL_TEXTURE_BINDING_2D, &nm); if (nd++ < 300) logf_("TS %d lv%d %d,%d %dx%d f%04x t%04x hd%d", nm, lv, x, y, w, h, f, ty, hd_is((GLuint)nm)); }
    if (lv == 0 && tex_sub_hd(t, x, y, w, h, f, ty, px)) { gen_mips(t); return; }
    r_TexSubImage2D(t, lv, x, y, w, h, f, ty, px);
    if (lv == 0) gen_mips(t);
}
static GLenum map_buf(GLenum m) { return (g_fbo_ok && (m == GL_BACK || m == GL_FRONT || m == GL_FRONT_AND_BACK || m == GL_BACK_LEFT || m == GL_FRONT_LEFT)) ? GL_COLOR_ATTACHMENT0_EXT : m; }
static void APIENTRY h_DrawBuffer(GLenum m) { r_DrawBuffer(map_buf(m)); }
static void APIENTRY h_ReadBuffer(GLenum m) { r_ReadBuffer(map_buf(m)); }

// ---------------------------------------------------------------- GetProcAddress / LoadLibrary hooks
typedef FARPROC (WINAPI *PFN_GPA)(HMODULE, LPCSTR);
typedef HMODULE (WINAPI *PFN_LLA)(LPCSTR);
static PFN_GPA r_GetProcAddress;
static PFN_LLA r_LoadLibraryA;

// ---------------------------------------------------------------- textura e cor correntes do desenho do jogo
// pr_tex/pr_kind: textura ligada e o tipo dela no HUD (sombra, medalhões, letras); pr_col: a última cor pedida
static GLuint pr_tex; static int pr_kind;
static float pr_col[4] = { 1, 1, 1, 1 };
static void (APIENTRY *r_BindTexture)(GLenum, GLuint);
static void (APIENTRY *r_Begin)(GLenum);
static void (APIENTRY *r_End)(void);
static void (APIENTRY *r_Vertex2f)(GLfloat, GLfloat);
static void (APIENTRY *r_Vertex2fv)(const GLfloat *);
static void (APIENTRY *r_Vertex2i)(GLint, GLint);
static void (APIENTRY *r_Vertex2s)(GLshort, GLshort);
static void (APIENTRY *r_Vertex3f)(GLfloat, GLfloat, GLfloat);
static void (APIENTRY *r_Vertex3fv)(const GLfloat *);
static void (APIENTRY *r_Vertex3i)(GLint, GLint, GLint);
static void (APIENTRY *r_Vertex4f)(GLfloat, GLfloat, GLfloat, GLfloat);
static void (APIENTRY *r_Vertex4fv)(const GLfloat *);
static void (APIENTRY *r_TexCoord2f)(GLfloat, GLfloat);
static void (APIENTRY *r_TexCoord2fv)(const GLfloat *);
// sombra do HUD: o glBegin..glEnd de um sprite do HUD em glOrtho fica guardado em vez de ir ao OpenGL; no glEnd a
// sombra é desenhada e o desenho do jogo vai igual (mesmos vértices, coordenadas, cores e normais, na mesma ordem).
// Sem o glBegin real, as chamadas de cor/coordenada/normal do jogo (qualquer variante, com gancho ou não) só mudam o
// valor corrente do OpenGL, que é lido em cada vértice guardado (fora do glBegin o glGet vale).
typedef struct { float x, y, s, t; } hud_vert;
typedef struct { float x, y, z, tc[4], c[4], n[3]; unsigned char pow; } SH_VERT;   // pow: barra do poder (g_vtx_pow)
typedef struct { float tc[4], c[4], n[3]; } SH_CUR;
static SH_VERT sh_v[48]; static int sh_n, sh_cap, sh_do; static GLenum sh_mode;
enum { SH_DO_SHADOW = 1, SH_DO_FILL = 2, SH_DO_MEDAL = 4, SH_DO_GLYPH = 8 };
static GLuint sh_tex;
static void sh_cur_get(SH_CUR *c) { glGetFloatv(GL_CURRENT_TEXTURE_COORDS, c->tc); glGetFloatv(GL_CURRENT_COLOR, c->c); glGetFloatv(GL_CURRENT_NORMAL, c->n); }
static void sh_cur_set(const SH_CUR *c) { glTexCoord4fv(c->tc); glColor4fv(c->c); glNormal3fv(c->n); }
static unsigned sh_dbg[8];                     // diagnóstico: sprite, proj, modo, sem entrada, ruim, guardado, retângulo, não-retângulo
static int sh_wants(GLenum m) {
    if (!cfg.hud_shadow || pr_kind != HUD_SPRITE) return 0;
    sh_dbg[0]++;
    if (pr_proj != 1) { sh_dbg[1]++; return 0; }
    if (m != GL_TRIANGLES && m != GL_QUADS) { sh_dbg[2]++; return 0; }
    SHADOW *e = sh_find(pr_tex);
    if (!e) { sh_dbg[3]++; return 0; }
    if (e->bad) { sh_dbg[4]++; return 0; }
    sh_dbg[5]++;
    return 1;
}
static void sh_tick(void) {                     // debug=1: resumo a cada 10 s no primeiro minuto da fase
    static DWORD t0; static int nl;
    if (!cfg.hud_shadow || !cfg.debug || nl >= 6 || !sh_dbg[0]) return;
    DWORD now = GetTickCount(); if (!t0) t0 = now;
    if (now - t0 < 10000) return;
    t0 = now; nl++;
    logf_("sombra do HUD (10 s): sprites %u proj %u modo %u sem-entrada %u ruim %u guardados %u retangulos %u outros %u | %d texturas com alfa guardado (proj atual %d)",
          sh_dbg[0], sh_dbg[1], sh_dbg[2], sh_dbg[3], sh_dbg[4], sh_dbg[5], sh_dbg[6], sh_dbg[7], g_sh_n, pr_proj);
    memset(sh_dbg, 0, sizeof sh_dbg);
}
// glBegin real + os vértices guardados; depois o valor corrente volta a `cur` (o que o jogo deixou)
static void sh_replay(const SH_CUR *cur) {
    glBegin(sh_mode);
    for (int i = 0; i < sh_n; i++) { glColor4fv(sh_v[i].c); glTexCoord4fv(sh_v[i].tc); glNormal3fv(sh_v[i].n); glVertex3f(sh_v[i].x, sh_v[i].y, sh_v[i].z); }
    sh_cur_set(cur);
}
// 1 = vértice guardado; cheio: o que já veio vai ao OpenGL e o resto passa direto (sem sombra neste desenho)
static int sh_vtx(float x, float y, float z) {
    if (!sh_cap) return 0;
    SH_CUR cur; sh_cur_get(&cur);
    if (sh_n == (int)(sizeof sh_v / sizeof *sh_v)) { sh_replay(&cur); sh_cap = 0; return 0; }
    SH_VERT *v = &sh_v[sh_n++];
    v->x = x; v->y = y; v->z = z; v->pow = g_vtx_pow;
    memcpy(v->tc, cur.tc, sizeof v->tc); memcpy(v->c, cur.c, sizeof v->c); memcpy(v->n, cur.n, sizeof v->n);
    return 1;
}
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
// textura da sombra de um sprite, feita no primeiro desenho: desfoque de 0,4% da altura da tela, em texels por eixo
static int sh_make(SHADOW *e, const hud_vert v[4]) {
    float ux = fabsf(v[1].x - v[0].x) / (fabsf(v[1].s - v[0].s) * e->w), uy = fabsf(v[3].y - v[0].y) / (fabsf(v[3].t - v[0].t) * e->h);
    if (!(ux > 0.01f) || !(uy > 0.01f)) { e->bad = 1; logf_("sombra do HUD: textura %u com escala estranha (%.3f x %.3f)", e->name, ux, uy); return 0; }
    float sig = 0.004f * g_ortho_h, sx = sig / ux, sy = sig / uy;
    if (sx > 20) sx = 20; if (sy > 20) sy = 20;
    e->padx = (int)ceilf(3 * sx) + 1; e->pady = (int)ceilf(3 * sy) + 1;
    int W = e->w + 2 * e->padx, H = e->h + 2 * e->pady;
    unsigned char *m = malloc((size_t)W * H);
    if (!m) { e->bad = 1; return 0; }
    hud_shadow_mask(e->alpha, e->w, e->h, e->padx, e->pady, sx, sy, m);
    e->tex = GLN_SHADOW_BASE + (g_sh_seq++ & (GLN_SHADOW_N - 1));
    GLint prev = 0, al = 4, rl = 0, sr = 0, sp = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev);
    glGetIntegerv(GL_UNPACK_ALIGNMENT_, &al); glGetIntegerv(GL_UNPACK_ROW_LENGTH_, &rl);
    glGetIntegerv(GL_UNPACK_SKIP_ROWS_, &sr); glGetIntegerv(GL_UNPACK_SKIP_PIXELS_, &sp);
    glPixelStorei(GL_UNPACK_ALIGNMENT_, 1); glPixelStorei(GL_UNPACK_ROW_LENGTH_, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS_, 0); glPixelStorei(GL_UNPACK_SKIP_PIXELS_, 0);
    glBindTexture(GL_TEXTURE_2D, e->tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, W, H, 0, GL_ALPHA, GL_UNSIGNED_BYTE, m);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, (GLuint)prev);
    glPixelStorei(GL_UNPACK_ALIGNMENT_, al); glPixelStorei(GL_UNPACK_ROW_LENGTH_, rl);
    glPixelStorei(GL_UNPACK_SKIP_ROWS_, sr); glPixelStorei(GL_UNPACK_SKIP_PIXELS_, sp);
    free(m); free(e->alpha); e->alpha = NULL;
    static int nl; if (nl++ < 40) logf_("sombra do HUD: textura %u (%dx%d) desfoque %.1f x %.1f texels", e->name, e->w / 2, e->h / 2, sx / 2, sy / 2);
    return 1;
}
// v: cantos do sprite (0 = s0,t0; 1 = s1,t0; 2 = s1,t1; 3 = s0,t1), alinhados aos eixos. Desenha a sombra antes dele.
static void hud_on_quad(GLuint tex, const hud_vert v[4], float z, float alpha) {
    SHADOW *e = sh_find(tex);
    if (!e || e->bad || (!e->tex && !sh_make(e, v))) return;
    float ax = (v[1].x - v[0].x) / (v[1].s - v[0].s), ay = (v[3].y - v[0].y) / (v[3].t - v[0].t);
    float ps = (float)e->padx / e->w, pt = (float)e->pady / e->h;
    float off = 0.0015f * g_ortho_h, dx = off, dy = g_ortho_up ? -off : off;      // para baixo e para a direita
    float xa = v[0].x + ax * (-ps - v[0].s) + dx, xb = v[0].x + ax * (1 + ps - v[0].s) + dx;
    float ya = v[0].y + ay * (-pt - v[0].t) + dy, yb = v[0].y + ay * (1 + pt - v[0].t) + dy;
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_TEXTURE_BIT | GL_CURRENT_BIT);
    glDisable(GL_ALPHA_TEST); glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING); glDisable(GL_FOG);
    glDisable(GL_CULL_FACE); glDisable(GL_STENCIL_TEST);
    glDepthMask(GL_FALSE);
    if (toon_pre_on()) {   // contorno e sombras de contato: a sombra grava profundidade (z do sprite, 0) onde aparece, como o ícone, e o traço não passa por cima
        glEnable(GL_DEPTH_TEST); glDepthFunc(GL_ALWAYS); glDepthMask(GL_TRUE);
        glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.01f);
    }
    glEnable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBindTexture(GL_TEXTURE_2D, e->tex); glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glColor4f(0, 0, 0, cfg.hud_shadow / 100.f * alpha);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex3f(xa, ya, z);
    glTexCoord2f(1, 0); glVertex3f(xb, ya, z);
    glTexCoord2f(1, 1); glVertex3f(xb, yb, z);
    glTexCoord2f(0, 1); glVertex3f(xa, yb, z);
    glEnd();
    glPopAttrib();
}
// quadrilátero g do desenho guardado (k = 4 em quads, 6 em triângulos) como retângulo alinhado: posição em s = 0 / t = 0,
// unidades por s / t, faixa de s e t, z e alfa. 0 = não é retângulo alinhado (conta no diagnóstico).
typedef struct { float x0, ax, y0, ay, s0, s1, t0, t1, z, a; const float *c; } SH_RECT;
static int sh_rect(int g, int k, SH_RECT *r) {
    struct { float x, y, z, s, t, a; } q[6];
    for (int i = 0; i < k; i++) {
        const SH_VERT *o = &sh_v[g + i]; float w = o->tc[3] != 0 ? o->tc[3] : 1;
        q[i].x = o->x; q[i].y = o->y; q[i].z = o->z; q[i].s = o->tc[0] / w; q[i].t = o->tc[1] / w; q[i].a = o->c[3];
    }
    int i0 = 0, i1 = 0, j0 = 0, j1 = 0;
    for (int i = 1; i < k; i++) {
        if (q[i].s < q[i0].s) i0 = i; if (q[i].s > q[i1].s) i1 = i;
        if (q[i].t < q[j0].t) j0 = i; if (q[i].t > q[j1].t) j1 = i;
    }
    float s0 = q[i0].s, s1 = q[i1].s, t0 = q[j0].t, t1 = q[j1].t;
    if (s1 - s0 < 1e-4f || t1 - t0 < 1e-4f) return 0;
    float ax = (q[i1].x - q[i0].x) / (s1 - s0), ay = (q[j1].y - q[j0].y) / (t1 - t0);
    int ok = 1;
    for (int i = 0; i < k && ok; i++)
        ok = fabsf(q[i].x - (q[i0].x + ax * (q[i].s - s0))) < 1 && fabsf(q[i].y - (q[j0].y + ay * (q[i].t - t0))) < 1;
    if (!ok) {
        sh_dbg[7]++;
        static int nl; if (cfg.debug && nl++ < 4) logf_("sombra do HUD: textura %u nao e retangulo alinhado (%d vertices): %.1f,%.1f %.3f,%.3f | %.1f,%.1f %.3f,%.3f | %.1f,%.1f %.3f,%.3f",
            sh_tex, k, q[0].x, q[0].y, q[0].s, q[0].t, q[1].x, q[1].y, q[1].s, q[1].t, q[2].x, q[2].y, q[2].s, q[2].t);
        return 0;
    }
    r->x0 = q[i0].x - ax * s0; r->y0 = q[j0].y - ay * t0; r->ax = ax; r->ay = ay;
    r->s0 = s0; r->s1 = s1; r->t0 = t0; r->t1 = t1; r->z = q[0].z; r->a = q[0].a; r->c = sh_v[g].c;
    return 1;
}
// cada quadrilátero do desenho guardado (6 vértices em triângulos ou 4 em quads): só os retângulos alinhados
static void sh_batch(void) {
    int k = sh_mode == GL_QUADS ? 4 : 6;
    for (int g = 0; g + k <= sh_n; g += k) {
        SH_RECT r;
        if (!sh_rect(g, k, &r)) continue;
        sh_dbg[6]++;
        hud_vert v[4] = { { r.x0 + r.ax * r.s0, r.y0 + r.ay * r.t0, r.s0, r.t0 }, { r.x0 + r.ax * r.s1, r.y0 + r.ay * r.t0, r.s1, r.t0 },
                          { r.x0 + r.ax * r.s1, r.y0 + r.ay * r.t1, r.s1, r.t1 }, { r.x0 + r.ax * r.s0, r.y0 + r.ay * r.t1, r.s0, r.t1 } };
        hud_on_quad(sh_tex, v, r.z, r.a);
    }
}
// HUD novo (A6): o preenchimento da barra chega com o degradê inteiro esticado na largura mostrada (o PC ignora o u do
// nó); aqui o s de cada vértice passa a cortar o degradê como no PlayStation. Barra cheia = 79 unidades base (o jogo
// desenha largura - 1) x sx; a ponta ancorada é a de fora do meio da tela (Taz à direita).
static int fill_wants(GLenum m) { return pr_kind == HUD_BAR_FILL && pr_proj == 1 && (m == GL_QUADS || m == GL_TRIANGLES); }
static void fill_crop(void) {
    if (sh_n < 3) return;
    int a = 0, b = 0;
    for (int i = 1; i < sh_n; i++) { if (sh_v[i].x < sh_v[a].x) a = i; if (sh_v[i].x > sh_v[b].x) b = i; }
    float wa = sh_v[a].tc[3] != 0 ? sh_v[a].tc[3] : 1, wb = sh_v[b].tc[3] != 0 ? sh_v[b].tc[3] : 1;
    float x0 = sh_v[a].x, x1 = sh_v[b].x, s0 = sh_v[a].tc[0] / wa, s1 = sh_v[b].tc[0] / wb;
    float sx = *(volatile float *)0x639ef0, full = sx > 0.1f && sx < 100 ? 79 * sx : 0;
    int right = (x0 + x1) / 2 > g_ortho_cx;
    for (int i = 0; i < sh_n; i++) {
        float w = sh_v[i].tc[3] != 0 ? sh_v[i].tc[3] : 1;
        sh_v[i].tc[0] = hud_fill_s(sh_v[i].x, x0, x1, s0, s1, full, right) * w;
    }
    static int nl, wide;
    if (cfg.debug && nl < 6) { nl++; logf_("barra: textura %u largura %.1f de %.1f (sx %.3f) ancorada a %s, s %.3f..%.3f -> %.3f..%.3f",
        sh_tex, x1 - x0, full, sx, right ? "direita" : "esquerda", s0, s1, sh_v[a].tc[0] / wa, sh_v[b].tc[0] / wb); }
    if (full > 0 && x1 - x0 > full * 1.02f && !wide++) logf_("barra: largura %.1f maior que a cheia (%.1f): sem corte", x1 - x0, full);
}
// silhueta com medalhão: o quad é alargado na horizontal (a moldura nova passa da textura original nas pontas)
static void medal_widen(void) {
    MEDAL *e = medal_find(sh_tex);
    if (!e || e->m[3] == 1) return;
    float x[48];
    for (int i = 0; i < sh_n; i++) x[i] = sh_v[i].x;
    hud_widen(x, sh_n, sh_mode == GL_QUADS ? 4 : 6, e->m[3]);
    for (int i = 0; i < sh_n; i++) sh_v[i].x = x[i];
}
// menus da Opção 1: letras do pacote novo com a cor do vértice trocada (menu_color)
static int glyph_wants(GLenum m) { return pr_kind == HUD_GLYPH && pr_proj == 1 && (m == GL_QUADS || m == GL_TRIANGLES); }
static void glyph_recolor(void) {
    static float seen[12][4]; static int ns;
    for (int i = 0; i < sh_n; i++) {
        float *c = sh_v[i].c;
        if (cfg.debug && ns < 12) {
            int k = 0; while (k < ns && (fabsf(seen[k][0] - c[0]) > 0.01f || fabsf(seen[k][1] - c[1]) > 0.01f || fabsf(seen[k][2] - c[2]) > 0.01f)) k++;
            if (k == ns) { memcpy(seen[ns++], c, sizeof seen[0]); float d[4]; memcpy(d, c, sizeof d); menu_color(d);
                logf_("letras: cor %.3f %.3f %.3f %.3f -> %.3f %.3f %.3f", c[0], c[1], c[2], c[3], d[0], d[1], d[2]); }
        }
        menu_color(c);
    }
}
// medalhão de cada retângulo da silhueta guardada: sombra e imagem, por cima da moldura
static int medal_wants(GLenum m) { return pr_kind == HUD_SPRITE && pr_proj == 1 && (m == GL_QUADS || m == GL_TRIANGLES) && medal_find(pr_tex); }
static void medal_draw(void) {
    MEDAL *e = medal_find(sh_tex);
    if (!e) return;
    int k = sh_mode == GL_QUADS ? 4 : 6;
    for (int g = 0; g + k <= sh_n; g += k) {
        SH_RECT r;
        if (!sh_rect(g, k, &r)) continue;
        float qx[2], qy[2];
        hud_medal_quad(r.x0, r.ax, r.y0, r.ay, e->m, qx, qy);
        hud_vert v[4] = { { qx[0], qy[0], 0, 0 }, { qx[1], qy[0], 1, 0 }, { qx[1], qy[1], 1, 1 }, { qx[0], qy[1], 0, 1 } };
        if (cfg.hud_shadow) hud_on_quad(e->tex, v, r.z, r.a);
        glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_TEXTURE_BIT | GL_CURRENT_BIT);
        glDisable(GL_ALPHA_TEST); glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING); glDisable(GL_FOG);
        glDisable(GL_CULL_FACE); glDisable(GL_STENCIL_TEST);
        glDepthMask(GL_FALSE);
        if (toon_pre_on()) {   // como a sombra do HUD: grava profundidade onde aparece, e o contorno não passa por cima
            glEnable(GL_DEPTH_TEST); glDepthFunc(GL_ALWAYS); glDepthMask(GL_TRUE);
            glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.01f);
        }
        glEnable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glBindTexture(GL_TEXTURE_2D, e->tex); glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        glColor4fv(r.c);
        glBegin(GL_QUADS);
        for (int i = 0; i < 4; i++) { glTexCoord2f(v[i].s, v[i].t); glVertex3f(v[i].x, v[i].y, r.z); }
        glEnd();
        glPopAttrib();
        if (cfg.debug && e->logged < 2) { e->logged++; logf_("medalhao: textura %u em %.0f,%.0f lado %.0f (silhueta x %.0f + %.0f/s, y %.0f + %.0f/t) cor %.2f %.2f %.2f %.2f",
            e->tex, (qx[0] + qx[1]) / 2, (qy[0] + qy[1]) / 2, fabsf(qx[1] - qx[0]), r.x0, r.ax, r.y0, r.ay, r.c[0], r.c[1], r.c[2], r.c[3]); }
    }
}
// barra do poder: no fim da silhueta, antes do medalhão, a moldura p_ com os mesmos vértices e texcoords da silhueta
// (a imagem tem o tamanho dela)
static void power_draw(void) {
    MEDAL *e = medal_find(sh_tex);
    if (!e) return;
    int slot = (int)(e - g_medal); POWER *p = &g_power[slot];
    int k = sh_mode == GL_QUADS ? 4 : 6;
    short w = *(volatile short *)(slot ? 0x4cf1ea : 0x4cf1da);
    if (!g_tag_on || !p->ok || !p->fill_ok || !hud_power_visible(w)) return;   // pacote pela metade ou sem chaves: como antes
    GLuint tex = GLN_POWER_BASE + (GLuint)slot;
    for (int g = 0; g + k <= sh_n; g += k) {
        SH_RECT r;
        if (cfg.hud_shadow && sh_rect(g, k, &r)) {
            hud_vert v[4] = { { r.x0 + r.ax * r.s0, r.y0 + r.ay * r.t0, r.s0, r.t0 }, { r.x0 + r.ax * r.s1, r.y0 + r.ay * r.t0, r.s1, r.t0 },
                              { r.x0 + r.ax * r.s1, r.y0 + r.ay * r.t1, r.s1, r.t1 }, { r.x0 + r.ax * r.s0, r.y0 + r.ay * r.t1, r.s0, r.t1 } };
            hud_on_quad(tex, v, r.z, r.a);
        }
    }
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_TEXTURE_BIT | GL_CURRENT_BIT);
    glDisable(GL_ALPHA_TEST); glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING); glDisable(GL_FOG);
    glDisable(GL_CULL_FACE); glDisable(GL_STENCIL_TEST);
    glDepthMask(GL_FALSE);
    if (toon_pre_on()) {   // como o medalhão: grava profundidade onde aparece, e o contorno não passa por cima
        glEnable(GL_DEPTH_TEST); glDepthFunc(GL_ALWAYS); glDepthMask(GL_TRUE);
        glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.01f);
    }
    glEnable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBindTexture(GL_TEXTURE_2D, tex); glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glBegin(sh_mode);
    for (int i = 0; i < sh_n; i++) { glColor4fv(sh_v[i].c); glTexCoord4fv(sh_v[i].tc); glVertex3f(sh_v[i].x, sh_v[i].y, sh_v[i].z); }
    glEnd();
    glPopAttrib();
    if (cfg.debug && p->logged < 2) { p->logged++; logf_("barra do poder: moldura do personagem %d desenhada (largura %d)", slot, w); }
}
// barra do poder contínua: o jogo mostra a largura em unidades inteiras (ao gastar o poder, um degrau de 3,75 px em 1440
// a cada ~0,2 s); o mod desenha a largura do valor do poder (3 por unidade, hud_power_target) e a aproxima no tempo
// (80 ms), mudando só a ponta de fora do preenchimento. O jogo não muda: é só o desenho
static void power_smooth(int slot) {
    POWER *p = &g_power[slot];
    float sx = *(volatile float *)0x639ef0;
    if (sh_n < 3 || !(sx > 0.1f && sx < 100)) return;
    short w = *(volatile short *)(slot ? 0x4cf1ea : 0x4cf1da);
    int value = *(volatile BYTE *)(slot ? 0x4d294e : 0x4d294d);
    LARGE_INTEGER f, t; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t);
    double now = (double)t.QuadPart / (double)f.QuadPart, dt = now - p->t_last;
    float target = hud_power_target(w, value);
    p->r = p->t_last == 0 || dt > 0.5 ? target : hud_smooth(p->r, target, (float)dt, 0.08f);   // reapareceu: sem animar
    p->t_last = now;
    int right = slot == 1, a = 0, b = 0;                       // Pernalonga ancorado à esquerda, Taz à direita
    for (int i = 1; i < sh_n; i++) { if (sh_v[i].x < sh_v[a].x) a = i; if (sh_v[i].x > sh_v[b].x) b = i; }
    float anchor = right ? sh_v[b].x : sh_v[a].x, mid = (sh_v[a].x + sh_v[b].x) / 2;
    if (sh_v[b].x - sh_v[a].x < 0.5f) return;                  // largura 0: nada para esticar
    float ox = hud_power_outer_x(anchor, sx, p->r, right);
    for (int i = 0; i < sh_n; i++) if (right ? sh_v[i].x < mid : sh_v[i].x > mid) sh_v[i].x = ox;
}
// preenchimento do poder: a textura do jogo é a da vida; é poder se os vértices vieram da peça da barra do poder
// (g_vtx_pow guardado em cada vértice, também nos quadros extras). Devolve a textura azul, ou 0 (fica a do jogo)
static GLuint power_fill_tex(void) {
    for (int slot = 0; slot < 2; slot++) {
        POWER *p = &g_power[slot];
        if (!p->fill_ok || p->fill_game != sh_tex || !p->ok) continue;
        int pw = 0, other = 0;
        for (int i = 0; i < sh_n; i++) { if (sh_v[i].pow == slot + 1) pw++; else other++; }
        if (!pw) continue;
        static int nl; if (cfg.debug && nl < 4) { nl++; logf_("barra do poder: preenchimento do personagem %d (%d vertices do poder, %d de outra peca no desenho)", slot, pw, other); }
        return other ? 0 : GLN_POWER_BASE + 2 + (GLuint)slot;   // vida e poder no mesmo desenho: não troca (fica o do jogo)
    }
    return 0;
}
// ---- menus da Opção 1 (M2): fita atrás do título e cenoura no item escolhido. As letras de cada quadro são juntadas
// em linhas no fim dele (menu_find); no quadro seguinte a fita entra antes da primeira letra (fica atrás de todas) e a
// cenoura logo depois dela. Os quadros extras (144 Hz) repetem o desenho pelos mesmos ganchos: não juntam letras.
static MN_BOX g_mn_box[256]; static int g_mn_n, g_mn_pre, g_mn_tex;   // g_mn_tex: 0 não tentou, 1 ok, -1 faltando
static MN_RECT g_mn_title, g_mn_cursor;
static void mn_reset(void) { g_mn_tex = 0; }
static void mn_new_pass(void) { g_mn_pre = 0; }
static int mn_load(void) {
    if (g_mn_tex) return g_mn_tex > 0;
    g_mn_tex = -1;
    static const char *nm[2] = { "fita", "cenoura" };
    for (int i = 0; i < 2; i++) {
        char p[MAX_PATH]; size_t n = 0; int W = 0, H = 0; uint32_t *px = NULL;
        snprintf(p, sizeof p, "%s\\hd\\menu\\%s.bmp", g_dir, nm[i]);
        unsigned char *b = file_read(p, &n);
        if (b && bmp32_parse(b, n, &W, &H, NULL) && W >= 16 && H >= 16 && !(W & (W - 1)) && !(H & (H - 1)) && (px = malloc((size_t)W * H * 4)))
            bmp32_parse(b, n, &W, &H, px);
        free(b);
        if (!px) { static int nl; if (!nl++) logf_("menus: %s faltando ou invalido (sem fita e cenoura)", p); return 0; }
        tex_upload_mip(GLN_MENU_BASE + (GLuint)i, px, W, H);
        free(px);
    }
    g_mn_tex = 1;
    static int nl; if (!nl++) logf_("menus: fita e cenoura carregadas de hd\\menu");
    return 1;
}
static int g_mn_dump;                              // debug: quantos desenhos de letras ainda registrar (quadro seguinte a uma mudança)
static void mn_collect(void) {                     // célula inteira de cada letra (s e t de 0 a 1) com a cor original
    if (g_mn_dump > 0 && !g_replaying) {
        g_mn_dump--; GLfloat mv[16]; glGetFloatv(GL_MODELVIEW_MATRIX, mv);
        float a = 1e9f, b = -1e9f; for (int i = 0; i < sh_n; i++) { a = fminf(a, sh_v[i].x); b = fmaxf(b, sh_v[i].x); }
        logf_("letras: desenho textura %u cor %.2f %.2f %.2f, %d vertices, x %.0f..%.0f y %.0f, matriz %.1f %.1f", sh_tex,
            sh_v[0].c[0], sh_v[0].c[1], sh_v[0].c[2], sh_n, a, b, sh_v[0].y, mv[12], mv[13]);
    }
    if (g_replaying) return;                       // os quadros extras repetem o mesmo desenho
    int k = sh_mode == GL_QUADS ? 4 : 6;
    for (int g = 0; g + k <= sh_n && g_mn_n < 256; g += k) {
        SH_RECT r;
        if (!sh_rect(g, k, &r)) continue;
        float xa = r.x0, xb = r.x0 + r.ax, ya = r.y0, yb = r.y0 + r.ay;
        MN_BOX b = { fminf(xa, xb), fminf(ya, yb), fmaxf(xa, xb), fmaxf(ya, yb), menu_class(sh_v[g].c) };
        g_mn_box[g_mn_n++] = b;
    }
}
static void mn_quad(GLuint tex, float x0, float x1, float ylo, float yhi, float s0, float s1, float z) {
    float tb = g_ortho_up ? 0.f : 1.f, tt = 1 - tb;                // t = 0 é a linha de baixo da imagem
    glBindTexture(GL_TEXTURE_2D, tex);
    glBegin(GL_QUADS);
    glTexCoord2f(s0, tb); glVertex3f(x0, ylo, z); glTexCoord2f(s1, tb); glVertex3f(x1, ylo, z);
    glTexCoord2f(s1, tt); glVertex3f(x1, yhi, z); glTexCoord2f(s0, tt); glVertex3f(x0, yhi, z);
    glEnd();
}
// fita e cenoura: antes do primeiro desenho de letras do quadro, atrás de todo o texto, no lugar das linhas guardadas no
// quadro anterior (o jogo desenha as letras agrupadas por textura, com a mesma matriz; uma linha que anda fica 1 quadro
// atrás, sem sumir)
static void mn_draw(void) {
    if (g_mn_pre) return;
    g_mn_pre = 1;
    if ((!g_mn_title.ok && !g_mn_cursor.ok) || !sh_n || !mn_load()) return;
    for (int post = 0; post < 2; post++) {
        const MN_RECT *r = post ? &g_mn_cursor : &g_mn_title;
        if (!r->ok) continue;
        float z = sh_v[0].z, a = sh_v[0].c[3];
        glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_TEXTURE_BIT | GL_CURRENT_BIT);
        glDisable(GL_ALPHA_TEST); glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING); glDisable(GL_FOG);
        glDisable(GL_CULL_FACE); glDisable(GL_STENCIL_TEST);
        glDepthMask(GL_FALSE);
        if (toon_pre_on()) {   // como o medalhão: grava profundidade onde aparece, e o contorno do cenário não passa por cima
            glEnable(GL_DEPTH_TEST); glDepthFunc(GL_ALWAYS); glDepthMask(GL_TRUE);
            glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.01f);
        }
        glEnable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        glColor4f(1, 1, 1, a);
        if (!post) {
            float q[6]; menu_ribbon_quad(r, g_ortho_up, q);
            mn_quad(GLN_MENU_BASE, q[0], q[4], q[2], q[3], 0, 0.25f, z);
            mn_quad(GLN_MENU_BASE, q[4], q[5], q[2], q[3], 0.25f, 0.75f, z);
            mn_quad(GLN_MENU_BASE, q[5], q[1], q[2], q[3], 0.75f, 1, z);
        } else {
            float q[4]; menu_carrot_quad(r, g_ortho_up, (float)(GetTickCount() % 900) / 900.f, q);
            mn_quad(GLN_MENU_BASE + 1, q[0], q[1], q[2], q[3], 0, 1, z);
        }
        glPopAttrib();
    }
}
static void mn_frame_end(void) {
    {
        MN_RECT t = g_mn_title, c = g_mn_cursor;
        menu_find(g_mn_box, g_mn_n, g_ortho_up, &g_mn_title, &g_mn_cursor);
        if (g_mn_cursor.ok && !menu_carrot_clear(g_mn_box, g_mn_n, &g_mn_cursor, g_ortho_up)) {
            g_mn_cursor.ok = 0;                        // a cenoura encostaria em letra de outra linha: fica sem ela
            static int nc; if (cfg.debug && nc++ < 4) logf_("menus: cenoura tirada (encostaria em outra linha)");
        }
        static int nl;
        static int nd;
        if (cfg.debug && nd < 1 && g_mn_cursor.ok && (!c.ok || fabsf(c.y0 - g_mn_cursor.y0) > 1)) { nd++; g_mn_dump = 60; }
        if (cfg.debug && nl < 12 && (g_mn_title.ok != t.ok || g_mn_cursor.ok != c.ok)) { nl++;
            logf_("menus: %d letras | titulo %d %.0f,%.0f - %.0f,%.0f | item %d %.0f,%.0f - %.0f,%.0f (eixo y %s)", g_mn_n,
                g_mn_title.ok, g_mn_title.x0, g_mn_title.y0, g_mn_title.x1, g_mn_title.y1,
                g_mn_cursor.ok, g_mn_cursor.x0, g_mn_cursor.y0, g_mn_cursor.x1, g_mn_cursor.y1, g_ortho_up ? "para cima" : "para baixo"); }
    }
    g_mn_n = 0; mn_new_pass();
}
static void APIENTRY h_BindTexture(GLenum t, GLuint n) { rec(GR_BIND, t, n, 0, NULL, 0); if (t == GL_TEXTURE_2D) { pr_tex = n; pr_kind = hud_tex_kind(n); } r_BindTexture(t, n); }
static void APIENTRY h_Begin(GLenum m) {
    rec(GR_BEGIN, m, 0, 0, NULL, 0);
    int sw = sh_wants(m), fw = fill_wants(m), mw = medal_wants(m), gw = glyph_wants(m);
    if (sw || fw || mw || gw) {                     // guarda em vez de começar: a sombra vai antes, o corte e o medalhão no fim
        sh_cap = 1; sh_mode = m; sh_n = 0; sh_tex = pr_tex;
        sh_do = (sw ? SH_DO_SHADOW : 0) | (fw ? SH_DO_FILL : 0) | (mw ? SH_DO_MEDAL : 0) | (gw ? SH_DO_GLYPH : 0);
        return;
    }
    r_Begin(m);
}
static void APIENTRY h_End(void) {
    rec(GR_END, 0, 0, 0, NULL, 0);
    if (sh_cap) {                                   // sombra, depois o desenho do jogo (barra cortada), depois o medalhão
        sh_cap = 0;
        SH_CUR cur; sh_cur_get(&cur);               // valor corrente que o jogo deixou no fim do desenho
        if (sh_do & SH_DO_MEDAL) medal_widen();
        GLuint pw = (sh_do & SH_DO_FILL) ? power_fill_tex() : 0;   // barra do poder: preenchimento azul, largura contínua
        if (pw) power_smooth((int)(pw - (GLN_POWER_BASE + 2)));
        if (sh_do & SH_DO_SHADOW) sh_batch();
        if (sh_do & SH_DO_FILL) fill_crop();
        if (sh_do & SH_DO_GLYPH) { mn_collect(); mn_draw(); glyph_recolor(); }
        if (pw) r_BindTexture(GL_TEXTURE_2D, pw);
        sh_replay(&cur); glEnd();
        if (pw) r_BindTexture(GL_TEXTURE_2D, sh_tex);
        if (sh_do & SH_DO_MEDAL) { power_draw(); medal_draw(); }
        return;
    }
    r_End();
}
static void (APIENTRY *r_TexCoord2d)(GLdouble, GLdouble);
static void (APIENTRY *r_TexCoord2dv)(const GLdouble *);
static void (APIENTRY *r_TexCoord2i)(GLint, GLint);
static void (APIENTRY *r_TexCoord2s)(GLshort, GLshort);
static void (APIENTRY *r_TexCoord3f)(GLfloat, GLfloat, GLfloat);
static void (APIENTRY *r_TexCoord3fv)(const GLfloat *);
static void (APIENTRY *r_TexCoord4f)(GLfloat, GLfloat, GLfloat, GLfloat);
static void (APIENTRY *r_TexCoord4fv)(const GLfloat *);
static void (APIENTRY *r_Color4ub)(GLubyte, GLubyte, GLubyte, GLubyte);
static void (APIENTRY *r_Color4ubv)(const GLubyte *);
static void (APIENTRY *r_Color4f)(GLfloat, GLfloat, GLfloat, GLfloat);
static void (APIENTRY *r_Color4fv)(const GLfloat *);
static void (APIENTRY *r_Color3f)(GLfloat, GLfloat, GLfloat);
static void (APIENTRY *r_Color3ub)(GLubyte, GLubyte, GLubyte);
static void pr_color(float r, float g, float b, float a) { pr_col[0] = r; pr_col[1] = g; pr_col[2] = b; pr_col[3] = a; }
static void APIENTRY h_TexCoord2d(GLdouble a, GLdouble b) { rec_tc(a, b, 0, 1); r_TexCoord2d(a, b); }
static void APIENTRY h_TexCoord2dv(const GLdouble *p) { rec_tc(p[0], p[1], 0, 1); r_TexCoord2dv(p); }
static void APIENTRY h_TexCoord2i(GLint a, GLint b) { rec_tc(a, b, 0, 1); r_TexCoord2i(a, b); }
static void APIENTRY h_TexCoord2s(GLshort a, GLshort b) { rec_tc(a, b, 0, 1); r_TexCoord2s(a, b); }
static void APIENTRY h_TexCoord3f(GLfloat a, GLfloat b, GLfloat c) { rec_tc(a, b, c, 1); r_TexCoord3f(a, b, c); }
static void APIENTRY h_TexCoord3fv(const GLfloat *p) { rec_tc(p[0], p[1], p[2], 1); r_TexCoord3fv(p); }
static void APIENTRY h_TexCoord4f(GLfloat a, GLfloat b, GLfloat c, GLfloat d) { rec_tc(a, b, c, d); r_TexCoord4f(a, b, c, d); }
static void APIENTRY h_TexCoord4fv(const GLfloat *p) { rec_tc(p[0], p[1], p[2], p[3]); r_TexCoord4fv(p); }
static void APIENTRY h_Color4ub(GLubyte r, GLubyte g, GLubyte b, GLubyte a) { rec_col(r / 255.f, g / 255.f, b / 255.f, a / 255.f); pr_color(r / 255.f, g / 255.f, b / 255.f, a / 255.f); r_Color4ub(r, g, b, a); }
static void APIENTRY h_Color4ubv(const GLubyte *p) { rec_col(p[0] / 255.f, p[1] / 255.f, p[2] / 255.f, p[3] / 255.f); pr_color(p[0] / 255.f, p[1] / 255.f, p[2] / 255.f, p[3] / 255.f); r_Color4ubv(p); }
static void APIENTRY h_Color4f(GLfloat r, GLfloat g, GLfloat b, GLfloat a) { rec_col(r, g, b, a); pr_color(r, g, b, a); r_Color4f(r, g, b, a); }
static void APIENTRY h_Color4fv(const GLfloat *p) { rec_col(p[0], p[1], p[2], p[3]); pr_color(p[0], p[1], p[2], p[3]); r_Color4fv(p); }
static void APIENTRY h_Color3f(GLfloat r, GLfloat g, GLfloat b) { rec_col(r, g, b, 1); pr_color(r, g, b, 1); r_Color3f(r, g, b); }
static void (APIENTRY *r_Color3fv)(const GLfloat *);
static void APIENTRY h_Color3fv(const GLfloat *p) { rec_col(p[0], p[1], p[2], 1); pr_color(p[0], p[1], p[2], 1); r_Color3fv(p); }
static void APIENTRY h_Color3ub(GLubyte r, GLubyte g, GLubyte b) { rec_col(r / 255.f, g / 255.f, b / 255.f, 1); pr_color(r / 255.f, g / 255.f, b / 255.f, 1); r_Color3ub(r, g, b); }
static void APIENTRY h_Vertex2f(GLfloat x, GLfloat y) { rec_vtx(NULL, x, y, 0, 1); if (!sh_vtx(x, y, 0)) r_Vertex2f(x, y); }
static void APIENTRY h_Vertex2fv(const GLfloat *p) { rec_vtx(p, p[0], p[1], 0, 1); if (!sh_vtx(p[0], p[1], 0)) r_Vertex2fv(p); }
static void APIENTRY h_Vertex2i(GLint x, GLint y) { rec_vtx(NULL, x, y, 0, 1); if (!sh_vtx((float)x, (float)y, 0)) r_Vertex2i(x, y); }
static void APIENTRY h_Vertex2s(GLshort x, GLshort y) { rec_vtx(NULL, x, y, 0, 1); if (!sh_vtx(x, y, 0)) r_Vertex2s(x, y); }
static void APIENTRY h_Vertex3f(GLfloat x, GLfloat y, GLfloat z) { rec_vtx(NULL, x, y, z, 1); va_mark(z); if (!sh_vtx(x, y, z)) r_Vertex3f(x, y, z); }
// medição A1 (personagens e luz; debug=1, F2 até "medicao A1"): no desenho ao vivo (quadros extras desligados), cada
// vértice ganha a cor de quem o escreveu no pool: cenário com a cor do jogo, peças de malha por local de chamada
// (vermelho 0x464721, verde 0x469b16, azul 0x463f62, amarelo 0x469ad5), sprites em ciano, sem marca em magenta.
// O log soma, a cada 150 quadros, vértices desenhados e peças marcadas por classe.
static int g_cls_tint, g_cls_prev_extra;
static long g_cls_v[TOON_CLS_N], g_cls_frames, g_cls_zmin[TOON_CLS_N], g_cls_zmax[TOON_CLS_N];
static void cls_reset(void) {
    memset(g_cls_v, 0, sizeof g_cls_v); memset(g_cls_pieces, 0, sizeof g_cls_pieces); g_cls_frames = 0;
    for (int i = 0; i < TOON_CLS_N; i++) { g_cls_zmin[i] = 1L << 30; g_cls_zmax[i] = -(1L << 30); }
}
static void cls_vertex(const GLfloat *p) {
    int c = TOON_CLS_NONE;
    DWORD a = (DWORD)(ULONG_PTR)p, start = G_POOL;
    if (start && a >= start && a < start + TAG_CAP * 16 && !((a - start) & 15)) {
        DWORD sl = (a - start) >> 4;
        if (g_tag_fr[sl] == g_tag_frame) c = g_tag_cls[sl];
    }
    if (c >= TOON_CLS_N) c = TOON_CLS_NONE;
    g_cls_v[c]++;
    long z = (long)p[2];
    if (z < g_cls_zmin[c]) g_cls_zmin[c] = z;
    if (z > g_cls_zmax[c]) g_cls_zmax[c] = z;
    static const GLfloat tint[TOON_CLS_N][3] = { { 1, .2f, 1 }, { 1, 1, 1 }, { 1, .15f, .15f }, { .15f, 1, .15f }, { .3f, .45f, 1 }, { 1, 1, .15f }, { .2f, 1, 1 } };
    if (c == TOON_CLS_BLOCK) r_Color4f(pr_col[0], pr_col[1], pr_col[2], pr_col[3]);
    else r_Color4f(tint[c][0], tint[c][1], tint[c][2], pr_col[3]);
}
static void cls_frame_end(void) {
    if (!g_cls_tint || ++g_cls_frames < 150) return;
    static const char *nm[TOON_CLS_N] = { "sem marca", "cenario", "malha 464721", "malha 469b16", "malha 463f62", "malha 469ad5", "sprites" };
    for (int i = 0; i < TOON_CLS_N; i++)
        if (g_cls_v[i] || g_cls_pieces[i])
            logf_("A1: %-13s %7.0f vertices/quadro, %6.1f pecas/quadro, z %ld..%ld", nm[i], (double)g_cls_v[i] / g_cls_frames,
                  (double)g_cls_pieces[i] / g_cls_frames, g_cls_v[i] ? g_cls_zmin[i] : 0, g_cls_v[i] ? g_cls_zmax[i] : 0);
    cls_reset();
}
static void APIENTRY h_Vertex3fv(const GLfloat *p) { rec_vtx(p, p[0], p[1], p[2], 1); if (g_cls_tint && !g_replaying) cls_vertex(p); va_mark(p[2]); if (!sh_vtx(p[0], p[1], p[2])) r_Vertex3fv(p); }
static void APIENTRY h_Vertex3i(GLint x, GLint y, GLint z) { rec_vtx(NULL, x, y, z, 1); va_mark((float)z); if (!sh_vtx((float)x, (float)y, (float)z)) r_Vertex3i(x, y, z); }
static void APIENTRY h_Vertex4f(GLfloat x, GLfloat y, GLfloat z, GLfloat w) { rec_vtx(NULL, x, y, z, w); va_mark(z); if (!sh_vtx(x, y, z)) r_Vertex4f(x, y, z, w); }
static void APIENTRY h_Vertex4fv(const GLfloat *p) { rec_vtx(p, p[0], p[1], p[2], p[3]); va_mark(p[2]); if (!sh_vtx(p[0], p[1], p[2])) r_Vertex4fv(p); }
static void APIENTRY h_TexCoord2f(GLfloat s0, GLfloat t0) { rec_tc(s0, t0, 0, 1); r_TexCoord2f(s0, t0); }
static void APIENTRY h_TexCoord2fv(const GLfloat *p) { rec_tc(p[0], p[1], 0, 1); r_TexCoord2fv(p); }

// 60 fps: comandos de estado que só precisam de gancho para entrar no instantâneo (instalados com fps > 30)
static void (APIENTRY *r_BlendFunc)(GLenum, GLenum);
static void (APIENTRY *r_AlphaFunc)(GLenum, GLclampf);
static void (APIENTRY *r_DepthFunc)(GLenum);
static void (APIENTRY *r_DepthRange)(GLclampd, GLclampd);
static void (APIENTRY *r_ShadeModel)(GLenum);
static void (APIENTRY *r_PolygonMode)(GLenum, GLenum);
static void (APIENTRY *r_Hint)(GLenum, GLenum);
static void (APIENTRY *r_ClearColor)(GLclampf, GLclampf, GLclampf, GLclampf);
static void (APIENTRY *r_LoadIdentity)(void);
static void APIENTRY h_BlendFunc(GLenum a, GLenum b) { rec(GR_BLENDFUNC, a, b, 0, NULL, 0); r_BlendFunc(a, b); }
static void APIENTRY h_AlphaFunc(GLenum f, GLclampf v) { double d = v; rec(GR_ALPHAFUNC, f, 0, 0, &d, 1); r_AlphaFunc(f, v); }
static void APIENTRY h_DepthFunc(GLenum f) { rec(GR_DEPTHFUNC, f, 0, 0, NULL, 0); r_DepthFunc(f); }
static void APIENTRY h_DepthRange(GLclampd n, GLclampd f) { double d[2] = { n, f }; rec(GR_DEPTHRANGE, 0, 0, 0, d, 2); r_DepthRange(n, f); }
static void APIENTRY h_ShadeModel(GLenum m) { rec(GR_SHADEMODEL, m, 0, 0, NULL, 0); r_ShadeModel(m); }
static void APIENTRY h_PolygonMode(GLenum f, GLenum m) { rec(GR_POLYGONMODE, f, m, 0, NULL, 0); r_PolygonMode(f, m); }
static void APIENTRY h_Hint(GLenum t, GLenum m) { rec(GR_HINT, t, m, 0, NULL, 0); r_Hint(t, m); }
static void APIENTRY h_ClearColor(GLclampf r, GLclampf g, GLclampf b, GLclampf a) { double d[4] = { r, g, b, a }; rec(GR_CLEARCOLOR, 0, 0, 0, d, 4); r_ClearColor(r, g, b, a); }
static void APIENTRY h_LoadIdentity(void) { rec(GR_LOADIDENTITY, 0, 0, 0, NULL, 0); r_LoadIdentity(); }

// volume (Projeto A, etapa A4): cor sombreada por vértice de g_show (toon_shade_prepare, logo antes de cada repetição)
static float (*g_toon_col)[3];         // por comando GR_VERTEX de g_show: cor sombreada
static unsigned char *g_toon_colok;    // 1 = o vértice sai com g_toon_col
static int g_toon_shaded;              // vértices sombreados na repetição atual (0 = nada muda)
static double g_tv_col[4] = { 1, 1, 1, 1 };   // cor do jogo em vigor na repetição
static int g_tv_dirty;                 // o último vértice saiu com a cor sombreada: o próximo sem cor volta à do jogo
static void toon_vertex_color(const GR_CMD *c) {
    if (!g_toon_shaded || c < g_show.cmd || c >= g_show.cmd + g_show.n) return;
    int i = (int)(c - g_show.cmd);
    if (g_toon_colok[i]) { h_Color4f(g_toon_col[i][0], g_toon_col[i][1], g_toon_col[i][2], (GLfloat)g_tv_col[3]); g_tv_dirty = 1; }
    else if (g_tv_dirty) { h_Color4f((GLfloat)g_tv_col[0], (GLfloat)g_tv_col[1], (GLfloat)g_tv_col[2], (GLfloat)g_tv_col[3]); g_tv_dirty = 0; }
}
// repete um comando do instantâneo pelos ganchos (as camadas do mod valem de novo); GR_RAW = valores já do OpenGL
static void replay_cmd(const GR_CMD *c, void *ctx) {
    (void)ctx;
    const unsigned *u = c->u; const double *d = c->d;
    switch (c->op) {
    case GR_BEGIN: h_Begin(u[0]); break;
    case GR_END: h_End(); break;
    case GR_VERTEX: {
        GLfloat v[3] = { (GLfloat)d[0], (GLfloat)d[1], (GLfloat)d[2] };
        g_vtx_pow = (unsigned char)d[5];
        toon_vertex_color(c);
        if (d[3] == 1) h_Vertex3fv(v); else h_Vertex4f(v[0], v[1], v[2], (GLfloat)d[3]);
        break; }
    case GR_COLOR:
        for (int k = 0; k < 4; k++) g_tv_col[k] = d[k];
        g_tv_dirty = 0;
        h_Color4f((GLfloat)d[0], (GLfloat)d[1], (GLfloat)d[2], (GLfloat)d[3]); break;
    case GR_TEXCOORD: h_TexCoord4f((GLfloat)d[0], (GLfloat)d[1], (GLfloat)d[2], (GLfloat)d[3]); break;
    case GR_BIND: h_BindTexture(u[0], u[1]); break;
    case GR_ENABLE: h_Enable(u[0]); break;
    case GR_DISABLE: h_Disable(u[0]); break;
    case GR_BLENDFUNC: (r_BlendFunc ? r_BlendFunc : glBlendFunc)(u[0], u[1]); break;
    case GR_ALPHAFUNC: (r_AlphaFunc ? r_AlphaFunc : glAlphaFunc)(u[0], (GLclampf)d[0]); break;
    case GR_DEPTHFUNC: (r_DepthFunc ? r_DepthFunc : glDepthFunc)(u[0]); break;
    case GR_DEPTHRANGE: (r_DepthRange ? r_DepthRange : glDepthRange)(d[0], d[1]); break;
    case GR_SHADEMODEL: (r_ShadeModel ? r_ShadeModel : glShadeModel)(u[0]); break;
    case GR_POLYGONMODE: (r_PolygonMode ? r_PolygonMode : glPolygonMode)(u[0], u[1]); break;
    case GR_HINT: (r_Hint ? r_Hint : glHint)(u[0], u[1]); break;
    case GR_CLEARCOLOR: (r_ClearColor ? r_ClearColor : glClearColor)((GLclampf)d[0], (GLclampf)d[1], (GLclampf)d[2], (GLclampf)d[3]); break;
    case GR_CLEAR: h_Clear(u[0]); break;
    case GR_VIEWPORT: h_Viewport((GLint)d[0], (GLint)d[1], (GLsizei)d[2], (GLsizei)d[3]); break;
    case GR_SCISSOR: h_Scissor((GLint)d[0], (GLint)d[1], (GLsizei)d[2], (GLsizei)d[3]); break;
    case GR_VIEWPORT | GR_RAW: r_Viewport((GLint)d[0], (GLint)d[1], (GLsizei)d[2], (GLsizei)d[3]); vas_viewport(&g_vas, (int)d[0], (int)d[1], (int)d[2], (int)d[3]); break;
    case GR_SCISSOR | GR_RAW: r_Scissor((GLint)d[0], (GLint)d[1], (GLsizei)d[2], (GLsizei)d[3]); break;
    case GR_MATRIXMODE: h_MatrixMode(u[0]); break;
    case GR_LOADIDENTITY: (r_LoadIdentity ? r_LoadIdentity : glLoadIdentity)(); break;
    case GR_ORTHO: h_Ortho(d[0], d[1], d[2], d[3], d[4], d[5]); break;
    default: break;
    }
}

// ---------------------------------------------------------------- 60 fps (etapa 2): par de ticks e repetição interpolada
// A cada tick novo (rec_finish), os vértices de B com chave são casados com os de A. Objeto (bloco/malha e ocorrência)
// com algum ponto sem par ou com salto grande (corte de câmera, teletransporte) sai inteiro como em B, para não esticar
// triângulos. Salto: distância no espaço de vista > 0,5·|z| + fps_jump (unidades do mundo; K = [0x639eb4]).
#define IP_MAPCAP 262144       // potência de 2 > 2·REC_CAP
static int *g_ip_a, *g_ip_tc;  // por comando de B: vértice casado em A (−1 = como em B); TEXCOORD -> vértice seguinte
static IP_MAP g_map_a, g_map_bad;
static double g_ip_alpha;
static int g_toon_interp;      // contorno: o último quadro extra saiu interpolado (replay_ip)
static int g_ip_tint;          // debug F2: pinta o que não é interpolado (cor pelo motivo, ver replay_cmd_ip)
static int *g_ip_col;          // por comando de B: GR_COLOR -> vértice seguinte (para a pintura do F2)
static unsigned char *g_ip_why;   // debug F2: por que o vértice de B não foi interpolado (IP_W_*), para a cor da pintura
enum { IP_W_OK, IP_W_NOPAIR, IP_W_INV, IP_W_BEHIND, IP_W_JUMP, IP_W_OBJ, IP_W_JUMP_CEN };
static struct { long ticks, vtx, keyed, nopair, inv, behind, jump, interp, bad_objs, cmd_max, spr, spr_interp; } g_ip_st;   // debug: contagens a cada ~5 s
static int pair_alloc(void) {
    g_ip_a = malloc(sizeof(int) * REC_CAP); g_ip_tc = malloc(sizeof(int) * REC_CAP); g_ip_col = malloc(sizeof(int) * REC_CAP);
    g_ip_why = malloc(REC_CAP); if (!g_ip_why) return 0;
    unsigned *k = malloc(sizeof(unsigned) * 2 * (IP_MAPCAP + 8192)); int *v = malloc(sizeof(int) * (IP_MAPCAP + 8192));
    for (int i = 0; i < 3; i++) { PT_TAB *t = i == 0 ? &g_pt_rec : i == 1 ? &g_pt_show : &g_pt_prev; t->e = malloc(sizeof(PT_ENT) * TAG_CAP); t->n = 0; if (!t->e) return 0; }
    if (!g_ip_a || !g_ip_tc || !g_ip_col || !k || !v) return 0;
    ip_map_init(&g_map_a, k, k + IP_MAPCAP, v, IP_MAPCAP);
    ip_map_init(&g_map_bad, k + 2 * IP_MAPCAP, k + 2 * IP_MAPCAP + 8192, v + IP_MAPCAP, 8192);
    return 1;
}
// Câmera do tick, copiada na árvore de salas (bbfix_walk): no fim do quadro 0x639e60 já é a dos ícones 3D do HUD.
static struct { short r[9]; int o[3]; DWORD n; } g_ip_cam;
static int pair_cam_cut(void) {   // -1: sem câmera nova neste tick
    static short pr[9]; static int po[3], have; static DWORD pn;
    if (g_ip_cam.n == pn) return -1;
    pn = g_ip_cam.n;
    int cut = have ? ip_cam_cut(pr, g_ip_cam.r, po, g_ip_cam.o, 0.906, 3000) : 0;   // 25°, 3000 unidades
    memcpy(pr, g_ip_cam.r, sizeof pr); memcpy(po, g_ip_cam.o, sizeof po); have = 1;
    return cut;
}
static void pair_prepare(void) {
    const GR_CMD *B = g_show.cmd;
    const PT_ENT *A = g_pt_prev.e;
    int na = g_pt_prev.n, nb = g_show.n, ok = 1, cen_ok = 0, cen_jump = 0;
    ip_map_clear(&g_map_a); ip_map_clear(&g_map_bad);
    for (int i = 0; i < na; i++) ok &= ip_map_put(&g_map_a, A[i].k0, A[i].k1, i);
    if (!ok) { g_pair_ok = 0; return; }                  // mais pontos que o mapa: sem interpolação neste tick
    double K = *(volatile float *)0x639eb4;
    if (!(K > 0)) K = 1;
    float sent = -*(volatile float *)0x639ebc;           // z que o cenário grava para ponto atrás da câmera
    for (int i = 0; i < nb; i++) {
        g_ip_a[i] = g_ip_tc[i] = g_ip_col[i] = -1; g_ip_why[i] = IP_W_OK;
        if (B[i].op == GR_VERTEX) g_ip_st.vtx++;
        if (B[i].op != GR_VERTEX || !B[i].u[2]) continue;
        g_ip_st.keyed++;
        unsigned bg0, bg1; ip_bad_group(B[i].u[1], B[i].u[2] - 1, &bg0, &bg1);   // objeto (ou local de sprite) do ponto
        int j = ip_map_get(&g_map_a, B[i].u[1], B[i].u[2]);
        if (j < 0 || A[j].inv) {
            if (j < 0) g_ip_st.nopair++; else g_ip_st.inv++;
            g_ip_why[i] = j < 0 ? IP_W_NOPAIR : IP_W_INV; ip_map_put(&g_map_bad, bg0, bg1, 1); continue;
        }
        const float *a = A[j].p; float b[3] = { (float)B[i].d[0], (float)B[i].d[1], (float)B[i].d[2] };
        int spr = (B[i].u[1] & IP_K0_SPRITE) != 0;        // sprite: z de tela (0), interpola reto, sem "atrás da câmera"
        if (!spr && (ip_behind(a[2], sent) || ip_behind(b[2], sent))) { g_ip_st.behind++; g_ip_why[i] = IP_W_BEHIND; continue; }   // atrás da câmera: sai como em B
        int cen = !spr && (int)B[i].d[4] == TOON_CLS_BLOCK;   // ponto do cenário (parado no mundo)
        if (ip_jump(a, b, K, cfg.fps_jump, spr)) {
            if (cen) { g_ip_a[i] = j; g_ip_why[i] = IP_W_JUMP_CEN; cen_jump++; continue; }   // decide depois do laço
            g_ip_st.jump++; g_ip_why[i] = IP_W_JUMP; ip_map_put(&g_map_bad, bg0, bg1, 1); continue;
        }
        cen_ok += cen;
        g_ip_a[i] = j;
    }
    // O cenário não se move: um "salto" num ponto dele vem do giro da câmera (pontos perto dela e de lado andam muito
    // no espaço de vista). Tirar o bloco inteiro por isso deixava a laje em B e as vizinhas interpoladas: emenda de um
    // quadro no chão e nas paredes ao girar a câmera rápido. Só é corte de câmera se a própria câmera saltar
    // (pair_cam_cut: giro > 25° ou salto > 3000 num tick); sem a câmera do tick, se mais de 1/4 do cenário saltar.
    int cam_cut = pair_cam_cut();
    if (cen_jump) {
        int corte = cam_cut >= 0 ? cam_cut : cen_jump * 4 > cen_ok + cen_jump;
        for (int i = 0; i < nb; i++) {
            if (g_ip_why[i] != IP_W_JUMP_CEN) continue;
            if (corte) {
                unsigned bg0, bg1; ip_bad_group(B[i].u[1], B[i].u[2] - 1, &bg0, &bg1);
                g_ip_a[i] = -1; g_ip_why[i] = IP_W_JUMP; g_ip_st.jump++; ip_map_put(&g_map_bad, bg0, bg1, 1);
            } else g_ip_why[i] = IP_W_OK;
        }
    }
    if (g_map_bad.n)
        for (int i = 0; i < nb; i++)
            if (g_ip_a[i] >= 0) {
                unsigned bg0, bg1; ip_bad_group(B[i].u[1], B[i].u[2] - 1, &bg0, &bg1);
                if (ip_map_get(&g_map_bad, bg0, bg1) >= 0) { g_ip_a[i] = -1; g_ip_why[i] = IP_W_OBJ; }
            }
    for (int i = nb - 1, next = -1; i >= 0; i--) {        // TEXCOORD/COLOR -> vértice seguinte do mesmo glBegin
        unsigned op = B[i].op;
        if (op == GR_VERTEX) next = i;
        else if (op == GR_BEGIN || op == GR_END) next = -1;
        else if (op == GR_TEXCOORD) g_ip_tc[i] = next;
        else if (op == GR_COLOR) g_ip_col[i] = next;
    }
    g_ip_st.bad_objs += g_map_bad.n; g_ip_st.ticks++;
    if (nb > g_ip_st.cmd_max) g_ip_st.cmd_max = nb;
    for (int i = 0; i < nb; i++) {
        int spr = B[i].op == GR_VERTEX && B[i].u[2] && (B[i].u[1] & IP_K0_SPRITE);
        g_ip_st.spr += spr;
        if (g_ip_a[i] >= 0) { g_ip_st.interp++; g_ip_st.spr_interp += spr; }
    }
    if (cfg.debug && g_ip_st.ticks >= 150) {
        logf_("fps: em %ld ticks: %ld vertices, %ld com chave, %ld sem par, %ld invisiveis em A, %ld atras da camera, %ld com salto, %ld interpolados (%.1f%%), %ld objetos fora; sprites: %ld com chave, %ld interpolados; comandos por tick: max %ld de %d, %ld ticks cheios",
              g_ip_st.ticks, g_ip_st.vtx, g_ip_st.keyed, g_ip_st.nopair, g_ip_st.inv, g_ip_st.behind, g_ip_st.jump, g_ip_st.interp,
              g_ip_st.vtx ? 100.0 * g_ip_st.interp / g_ip_st.vtx : 0.0, g_ip_st.bad_objs, g_ip_st.spr, g_ip_st.spr_interp, g_ip_st.cmd_max, REC_CAP, g_rec_full);
        memset(&g_ip_st, 0, sizeof g_ip_st); g_rec_full = 0;
    }
}
static void ip_point(int vb, float o[3]) {               // vértice vb de B, interpolado com o par em A
    const GR_CMD *b = &g_show.cmd[vb];
    float fb[3] = { (float)b->d[0], (float)b->d[1], (float)b->d[2] };
    ip_vertex(g_pt_prev.e[g_ip_a[vb]].p, fb, g_ip_alpha, o);
}
static void replay_cmd_ip(const GR_CMD *c, void *ctx) {
    int i = (int)(c - g_show.cmd);
    if (g_ip_tint && c->op == GR_COLOR && g_ip_col[i] >= 0 && g_ip_a[g_ip_col[i]] < 0) {
        // azul = sem chave; vermelho = sem par; ciano = invisível em A; magenta = atrás da câmera; amarelo = salto;
        // laranja = objeto fora por causa de outro ponto
        static const GLfloat tint[6][3] = { { 1, .2f, .2f }, { 1, .2f, .2f }, { .2f, 1, 1 }, { 1, .2f, 1 }, { 1, 1, .2f }, { 1, .55f, .1f } };
        int v = g_ip_col[i], w = g_ip_why[v] < 6 ? g_ip_why[v] : 0;
        if (!g_show.cmd[v].u[2]) h_Color4f(.2f, .2f, 1, (GLfloat)c->d[3]);
        else h_Color4f(tint[w][0], tint[w][1], tint[w][2], (GLfloat)c->d[3]);
        return;
    }
    if (c->op == GR_VERTEX && g_ip_a[i] >= 0) { float o[3]; ip_point(i, o); g_vtx_pow = (unsigned char)c->d[5]; toon_vertex_color(c); h_Vertex3fv(o); return; }
    if (c->op == GR_TEXCOORD && g_ip_tc[i] >= 0 && g_ip_a[g_ip_tc[i]] >= 0) {
        float o[3]; double t[4]; ip_point(g_ip_tc[i], o); ip_texcoord(c->d, o[2], t);
        h_TexCoord4f((GLfloat)t[0], (GLfloat)t[1], (GLfloat)t[2], (GLfloat)t[3]);
        return;
    }
    replay_cmd(c, ctx);
}
static int toon_shade_prepare(int interp);
static void replay_ip(double alpha) {
    g_ip_alpha = alpha < 0 ? 0 : alpha > 1 ? 1 : alpha;
    toon_shade_prepare(1);
    mn_new_pass();                                   // a fita e a cenoura entram de novo neste quadro
    g_replaying = 1; gr_replay(&g_show, replay_cmd_ip, NULL); g_replaying = 0;
    g_toon_interp = 1;
}
// ---------------------------------------------------------------- contorno (Projeto A, etapa A3)
// No fim de cada quadro mostrado, os triângulos 3D da lista do quadro (g_show; interpolados quando o quadro extra
// saiu de replay_ip) são redesenhados num alvo próprio, do tamanho da imagem interna: vermelho = objeto, mais a
// profundidade. Um passe de borda (mesma regra de toon_edge_ref) desenha o traço no FBO do jogo com teste de
// profundidade, então o que o jogo desenhou mais perto (HUD, menus, sprites, z = 0) cobre o traço.
#define TOON_MAX_TRI 40000
#define TOON_TEX_COL (GLN_TOON_BASE + 0)
#define TOON_TEX_DEP (GLN_TOON_BASE + 1)
#define TOON_TEX_SCN (GLN_TOON_BASE + 2)   // profundidade da cena no fim da lista principal (antes do glClear do HUD)
#define TOON_TEX_AO0 (GLN_TOON_BASE + 3)   // sombras de contato: oclusão em meia resolução da janela (e o desfoque)
#define TOON_TEX_AO1 (GLN_TOON_BASE + 4)
#define TOON_TEX_BNC (GLN_TOON_BASE + 5)   // luz rebatida: cor da cena deste quadro (antes do HUD), em meia resolução
#define GL_DEPTH_ATTACHMENT_EXT_ 0x8D00
#define GL_DEPTH_COMPONENT24_    0x81A6
#define GL_FRAMEBUFFER_BINDING_EXT_ 0x8CA6
static TOON_TRI *g_toon_tri;
static GLuint g_toon_fb, g_toon_sfb, g_toon_pre, g_toon_edge;
static int g_toon_ok, g_toon_w, g_toon_h, g_toon_view;
static int g_toon_scn_ok, g_toon_snap_ok;   // alvo da profundidade da cena existe; foi copiada neste quadro
static GLuint g_toon_aofb[2], g_toon_aop, g_toon_blur, g_toon_comp;   // sombras de contato: alvos e programas
static GLuint g_toon_bfb; static int g_toon_bnc_ok;  // luz rebatida: alvo da cor e se ela já tem uma imagem da cena
static int g_toon_ao_ok, g_toon_aw, g_toon_ah;
#define GL_DEPTH_STENCIL_EXT_ 0x84F9
#define GL_UNSIGNED_INT_24_8_EXT_ 0x84FA
static const char *toon_vs_pre =                   // iD = 1/D do canto (regra de toon_pre_dist, toon.c): na tela, 1/D varia em linha reta
    "#version 110\n"
    "varying vec3 tc; varying float iD;\n"
    "void main() { float z = gl_Vertex.z; tc = gl_MultiTexCoord0.xyw; iD = 1.0 / (z >= 0.0 ? z + 1.0 : -z); gl_Position = ftransform(); }\n";
static const char *toon_fs_pre =                   // máscara: 1 = objeto; recorte descarta o transparente da textura
    // profundidade: D/zfar com D = 1/iD, a mesma regra de toon_pre_depth01 (toon.c). O jogo grava D em linha reta na
    // tela, e nos triângulos grandes do chão isso dobrava a superfície que as sombras de contato enxergam (linhas pretas
    // nas arestas, 28/11). zfar = 0: sem glOrtho, a profundidade do próprio GL.
    "#version 110\n"
    "uniform sampler2D tex; uniform float cut, obj, usetex, zfar; varying vec3 tc; varying float iD;\n"
    "void main() {\n"
    "  if (cut > 0.5 && usetex > 0.5 && texture2DProj(tex, tc).a < 0.9) discard;\n"
    "  gl_FragColor = vec4(obj, 0.0, 0.0, 1.0);\n"
    "  gl_FragDepth = zfar > 0.0 ? (iD > 0.0 ? clamp(1.0 / (iD * zfar), 0.0, 1.0) : 1.0) : gl_FragCoord.z;\n"
    "}\n";
static const char *toon_fs_edge =                  // mesma regra de toon_edge_ref (toon.c): 8 direções em 2 anéis
    "#version 110\n"
    "uniform sampler2D mtex; uniform sampler2D dtex; uniform sampler2D stex; uniform vec2 px; uniform float r, strength, view, usescene, nvr;\n"
    "uniform vec3 ink; uniform vec4 vr[4];\n"
    "varying vec2 uv;\n"
    "void main() {\n"
    "  float m = texture2D(mtex, uv).r, dz = texture2D(dtex, uv).r;\n"
    "  if (view > 1.5) { gl_FragColor = vec4(vec3(1.0 - clamp(dz * 3.0, 0.0, 1.0)), 1.0); gl_FragDepth = 0.0; return; }\n"
    "  if (view > 0.5) { if (m < 0.5) discard; gl_FragColor = vec4(1.0, 0.0, 0.0, 0.5); gl_FragDepth = 0.0; return; }\n"
    "  if (m < 0.5) discard;\n"
    "  vec4 box = vec4(0.0, 0.0, 1.0, 1.0); bool got = false;\n"           // viewport do pixel: amostras fora dela não contam
    "  for (int i = 0; i < 4; i++)\n"
    "    if (!got && float(i) < nvr && uv.x >= vr[i].x && uv.y >= vr[i].y && uv.x < vr[i].z && uv.y < vr[i].w) { box = vr[i]; got = true; }\n"
    "  float dc = dz * 65536.0, rr = max(1.0, floor(r * 0.5 + 0.5));\n"
    "  bool hit = false;\n"
    "  for (int ring = 0; ring < 2; ring++) {\n"
    "    float rad = ring == 0 ? r : rr;\n"
    "    for (int k = 0; k < 8; k++) {\n"
    "      float a = float(k) * 0.785398163;\n"
    "      vec2 p = uv + vec2(floor(cos(a) * rad + 0.5), floor(sin(a) * rad + 0.5)) * px;\n"
    "      if (p.x < box.x || p.y < box.y || p.x >= box.z || p.y >= box.w) continue;\n"
    "      float mo = texture2D(mtex, p).r, d = texture2D(dtex, p).r * 65536.0;\n"
    "      float jump = mo > 0.5 ? max(0.06 * dc, 30.0) : 30.0;\n"
    "      if (d > dc + jump) hit = true;\n"
    "    }\n"
    "  }\n"
    "  if (!hit) discard;\n"
    "  if (usescene > 0.5 && texture2D(stex, uv).r < dz - 30.0 / 65536.0) discard;\n"   // efeito ou sprite da lista principal na frente
    "  gl_FragColor = vec4(ink, strength);\n"
    "  gl_FragDepth = max(dz - 30.0 / 65536.0, 0.0);\n"   // um pouco à frente da superfície: passa no GL_LEQUAL
    "}\n";
// sombras de contato (etapa A5): mesma regra de toon_ao_ref (toon.c), na grade da meia resolução (asz pixels)
#define TOON_STR_(x) #x
#define TOON_STR(x) TOON_STR_(x)
#define TOON_AO_FAR0_S TOON_STR(TOON_AO_FAR0)   // TOON_AO_FAR0 e TOON_AO_FAR1 (toon.h) como texto para o shader
#define TOON_AO_FAR1_S TOON_STR(TOON_AO_FAR1)
static const char *toon_fs_ao =
    "#version 110\n"
    "uniform sampler2D dtex; uniform sampler2D ctex; uniform sampler2D stex; uniform vec2 asz, dsz;\n"
    "uniform float K, zfar, R, nvr, usecol, usescene;\n"
    "uniform vec4 vr[4]; uniform vec4 vo[4];\n"          // viewport (uv) e glOrtho (esquerda, direita, baixo, cima) de cada uma
    "varying vec2 uv;\n"
    "vec4 box, orr;\n"
    "vec2 uvd(vec2 q) { return (floor(q / asz * dsz) + 0.5) / dsz; }\n"   // centro do texel da profundidade que cobre q
    "vec3 viewp(vec2 q, float d) {\n"
    "  vec2 u = uvd(q); float D = d * zfar;\n"
    "  float sx = orr.x + (u.x - box.x) / (box.z - box.x) * (orr.y - orr.x), sy = orr.z + (u.y - box.y) / (box.w - box.y) * (orr.w - orr.z);\n"
    "  return vec3(sx * D / K, sy * D / K, -D);\n"
    "}\n"
    "bool inside(vec2 q) { vec2 u = q / asz; return q.x >= 0.0 && q.y >= 0.0 && q.x < asz.x && q.y < asz.y && u.x >= box.x && u.y >= box.y && u.x < box.z && u.y < box.w; }\n"
    "float dep(vec2 q) { return texture2D(dtex, uvd(q)).r; }\n"
    "bool tang(vec2 p, vec2 dir, float dc, vec3 P, out vec3 t) {\n"   // vizinho mais parecido no eixo, sempre no sentido +eixo
    "  bool got = false; float best = 2.0; t = vec3(0.0);\n"
    "  for (int s = 0; s < 2; s++) {\n"
    "    float sg = s == 0 ? 1.0 : -1.0; vec2 q = p + dir * sg;\n"
    "    if (!inside(q)) continue;\n"
    "    float dq = dep(q);\n"
    "    if (dq >= 0.9999 || abs(dq - dc) >= best) continue;\n"
    "    t = (viewp(q, dq) - P) * sg; best = abs(dq - dc); got = true;\n"
    "  }\n"
    "  return got;\n"
    "}\n"
    // saída: r = oclusão, g sem uso, b e a = proporção r e g da luz rebatida (1/3 = neutro); mesmas regras de
    // toon_ao_ref e toon_bounce_chroma (toon.c)
    "void main() {\n"
    "  vec2 p = floor(uv * asz) + 0.5; bool got = false; box = vec4(0.0); orr = vec4(0.0);\n"
    "  for (int i = 0; i < 4; i++) {\n"
    "    vec2 u = p / asz;\n"
    "    if (!got && float(i) < nvr && u.x >= vr[i].x && u.y >= vr[i].y && u.x < vr[i].z && u.y < vr[i].w) { box = vr[i]; orr = vo[i]; got = true; }\n"
    "  }\n"
    "  gl_FragColor = vec4(0.0, 0.75, 0.333333, 0.333333);\n"
    "  if (!got || orr.x == orr.y) return;\n"
    "  float dc = dep(p);\n"
    "  if (dc >= 0.9999) return;\n"
    "  vec3 P = viewp(p, dc), tx, ty;\n"
    "  if (!tang(p, vec2(1.0, 0.0), dc, P, tx) || !tang(p, vec2(0.0, 1.0), dc, P, ty)) return;\n"
    "  vec3 n = cross(tx, ty); float ln = length(n);\n"
    "  if (!(ln > 0.0)) return;\n"
    "  n = (dot(n, P) > 0.0 ? -n : n) / ln;\n"
    "  float pxu = K / (-P.z) * ((box.z - box.x) * asz.x / (orr.y - orr.x));\n"   // texels por unidade a essa distância
    "  float rpx = clamp(R * pxu, 1.5, 48.0);\n"
    "  vec2 m = mod(floor(p), 4.0); float rot = m.x + 4.0 * m.y, sum = 0.0, wc = 0.0; vec3 acc = vec3(0.0);\n"
    "  for (int i = 0; i < 12; i++) {\n"
    "    float a = (float(i) + 0.5) / 12.0, ang = a * 3.0 * 6.2831853 + rot * 0.39269908;\n"
    "    vec2 q = floor(p + vec2(cos(ang), sin(ang)) * a * rpx) + 0.5;\n"
    "    if (!inside(q)) continue;\n"
    "    float dq = dep(q);\n"
    "    if (dq >= 0.9999) continue;\n"
    "    vec3 v = viewp(q, dq) - P; float L = length(v);\n"
    "    if (L > R || L < 1e-6) continue;\n"
    "    float cs = (dot(v, n) / L - 0.766) / 0.234 * 2.2;\n"   // dobras de até ~45° do terreno não escurecem (toon.c)
    "    if (cs > 0.0) {\n"
    "      float w = cs * (1.0 - (L / R) * (L / R)); sum += w;\n"
    "      if (usecol > 0.5 && (usescene < 0.5 || texture2D(stex, uvd(q)).r >= dq - 30.0 / 65536.0)) { acc += w * texture2D(ctex, q / asz).rgb; wc += w; }\n"
    "    }\n"
    "  }\n"
    "  float s3 = acc.r + acc.g + acc.b, amt = min(1.0, wc); vec3 ch = vec3(0.333333);\n"
    // quem recebe já tem essa cor (grama na dobra da grama): menos tinta, na proporção da diferença (toon.c)
    "  if (wc > 0.0 && s3 > 1e-4) {\n"
    "    vec3 e = acc / s3 - ch, me = texture2D(ctex, p / asz).rgb; float sm = me.r + me.g + me.b;\n"
    "    vec3 f = sm > 1e-4 ? acc / s3 - me / sm : e; float dn = dot(e, e);\n"
    "    ch += e * amt * (dn > 1e-12 ? min(1.0, sqrt(dot(f, f) / dn)) : 0.0);\n"
    "  }\n"
    "  float fade = clamp((" TOON_AO_FAR1_S " + P.z) / (" TOON_AO_FAR1_S " - " TOON_AO_FAR0_S "), 0.0, 1.0);\n"   // só perto (toon_ao_fade)
    "  gl_FragColor = vec4(min(1.0, 1.5 * 2.0 * sum / 12.0 * fade), 0.75, ch.r, ch.g);\n"
    "}\n";
static const char *toon_fs_blur =                  // desfoque que respeita a profundidade: 9 amostras na direção dir
    "#version 110\n"                               // (oclusão e rebatida)
    "uniform sampler2D atex; uniform sampler2D dtex; uniform vec2 apx, dir, dsz; uniform float zfar;\n"
    "varying vec2 uv;\n"
    "float dd(vec2 q) { return texture2D(dtex, (floor(q * dsz) + 0.5) / dsz).r; }\n"
    "void main() {\n"
    "  float dp = dd(uv);\n"
    "  vec4 o = vec4(0.0, 0.75, 0.333333, 0.333333);\n"
    "  if (dp >= 0.9999) { gl_FragColor = o; return; }\n"
    "  float Dp = dp * zfar, ws = 0.0; vec3 s = vec3(0.0);\n"
    "  for (int i = -4; i <= 4; i++) {\n"
    "    float gw = exp(-float(i * i) / 12.5);\n"
    "    vec2 q = uv + dir * apx * float(i);\n"
    "    float dq = dd(q);\n"
    "    if (dq < 0.9999) { float w = gw * max(0.0, 1.0 - abs(dq * zfar - Dp) / (0.05 * Dp)); s += w * texture2D(atex, q).rba; ws += w; }\n"
    "  }\n"
    "  if (ws > 0.0) { o.r = s.x / ws; o.b = s.y / ws; o.a = s.z / ws; }\n"
    "  gl_FragColor = o;\n"
    "}\n";
// composição única (toon_light_factor, toon.c): cor do jogo × fator de 0 a 2 pela mistura "modulação 2×"
// (GL_DST_COLOR, GL_SRC_COLOR: o shader escreve fator/2); o que o jogo desenhou mais perto fica por cima
static const char *toon_fs_aocomp =
    "#version 110\n"
    "uniform sampler2D atex; uniform sampler2D dtex; uniform sampler2D stex;\n"
    "uniform sampler2D htex; uniform float strength, bounce, usescene, view, hud;\n"
    "varying vec2 uv;\n"
    "void main() {\n"
    "  float dz = texture2D(dtex, uv).r; vec4 a = texture2D(atex, uv);\n"
    "  float occ = a.r; vec3 ch = vec3(a.b, a.a, 1.0 - a.b - a.a);\n"
    "  vec3 fb = 1.0 + (3.0 * ch - 1.0) * bounce;\n"
    "  if (view > 2.5) {\n"
    "    vec3 c = dz >= 0.9999 ? vec3(1.0) : view > 3.5 ? 0.5 * fb : vec3(1.0 - occ);\n"
    "    gl_FragColor = vec4(c, 1.0); gl_FragDepth = 0.0; return;\n"
    "  }\n"
    "  if (dz >= 0.9999 || dz * 65536.0 <= 30.0) discard;\n"   // colado na câmera: a profundidade do HUD (0) não o separaria
    "  if (usescene > 0.5 && texture2D(stex, uv).r < dz - 30.0 / 65536.0) discard;\n"
    "  vec3 f = clamp((1.0 - strength * occ) * fb, 0.0, 2.0);\n"
    // HUD por cima: a luz só no que a cena ainda mostra (o alfa guarda a cobertura; a mistura comum deixa a²)
    "  if (hud > 0.5) f = mix(f, vec3(1.0), sqrt(clamp(texture2D(htex, uv).a, 0.0, 1.0)));\n"
    "  if (max(max(abs(f.r - 1.0), abs(f.g - 1.0)), abs(f.b - 1.0)) < 0.002) discard;\n"   // neutro: 128/255 não é 1
    "  gl_FragColor = vec4(0.5 * f, 1.0);\n"
    "  gl_FragDepth = max(dz - 30.0 / 65536.0, 0.0);\n"
    "}\n";
static GLuint toon_program(const char *vs, const char *fs, const char *name) {
    GLuint v = fx_shader(GL_VERTEX_SHADER_, vs, "vertices do contorno"), f = fx_shader(GL_FRAGMENT_SHADER_, fs, name);
    if (!v || !f) return 0;
    GLuint p = y_CreateProgram();
    y_AttachShader(p, v); y_AttachShader(p, f); y_LinkProgram(p);
    GLint ok = 0; y_GetProgramiv(p, GL_LINK_STATUS_, &ok);
    if (!ok) { char log[1024] = ""; y_GetProgramInfoLog(p, sizeof log, NULL, log); logf_("programa %s nao ligou: %s", name, log); return 0; }
    return p;
}
static void toon_forget(void) { g_toon_fb = g_toon_sfb = g_toon_aofb[0] = g_toon_aofb[1] = g_toon_bfb = 0; g_toon_ok = g_toon_scn_ok = g_toon_snap_ok = g_toon_ao_ok = g_toon_bnc_ok = 0; }   // contexto novo: os objetos foram junto com o antigo
static void toon_free(void) {
    if (g_toon_fb && x_DeleteFramebuffers) x_DeleteFramebuffers(1, &g_toon_fb);
    if (g_toon_sfb && x_DeleteFramebuffers) x_DeleteFramebuffers(1, &g_toon_sfb);
    if (g_toon_ok) { GLuint t[3] = { TOON_TEX_COL, TOON_TEX_DEP, TOON_TEX_SCN }; glDeleteTextures(3, t); }
    if (g_toon_aofb[0] && x_DeleteFramebuffers) x_DeleteFramebuffers(2, g_toon_aofb);
    if (g_toon_bfb && x_DeleteFramebuffers) x_DeleteFramebuffers(1, &g_toon_bfb);
    if (g_toon_ao_ok) { GLuint t[3] = { TOON_TEX_AO0, TOON_TEX_AO1, TOON_TEX_BNC }; glDeleteTextures(3, t); }
    toon_forget();
}
// profundidade da cena no fim da lista principal: o jogo limpa a profundidade antes da lista do HUD, então a cópia é
// feita nesse glClear (h_Clear). No traço, um efeito ou sprite da lista principal que ficou na frente do objeto o cobre.
static void toon_snap(void) {
    if (!toon_pre_on() || !g_toon_ok || !g_toon_scn_ok || !g_fbo_ok || wglGetCurrentContext() != g_fbo_rc) return;
    GLint fb = 0; glGetIntegerv(GL_FRAMEBUFFER_BINDING_EXT_, &fb);
    if ((GLuint)fb != g_fbo) return;
    GLboolean sc = glIsEnabled(GL_SCISSOR_TEST);
    if (sc) glDisable(GL_SCISSOR_TEST);
    static int checked;
    if (!checked) while (glGetError() != GL_NO_ERROR) {}
    x_BindFramebuffer(GL_READ_FRAMEBUFFER_EXT, g_fbo); x_BindFramebuffer(GL_DRAW_FRAMEBUFFER_EXT, g_toon_sfb);
    x_BlitFramebuffer(0, 0, g_fbo_w, g_fbo_h, 0, 0, g_fbo_w, g_fbo_h, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    if (cfg.toon_bounce && g_toon_bfb && g_fx_ok && g_fx_fb[FX_FULL] && g_fx_w[FX_FULL] == g_fbo_w && g_fx_h[FX_FULL] == g_fbo_h) {
        // luz rebatida: a cor da cena deste quadro, sem HUD nem a luz do mod (a imagem interna do pós-processamento
        // serve de passagem para resolver o MSAA; ela é reescrita inteira no fim do quadro), reduzida à meia resolução
        x_BindFramebuffer(GL_DRAW_FRAMEBUFFER_EXT, g_fx_fb[FX_FULL]);
        x_BlitFramebuffer(0, 0, g_fbo_w, g_fbo_h, 0, 0, g_fbo_w, g_fbo_h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        x_BindFramebuffer(GL_READ_FRAMEBUFFER_EXT, g_fx_fb[FX_FULL]); x_BindFramebuffer(GL_DRAW_FRAMEBUFFER_EXT, g_toon_bfb);
        x_BlitFramebuffer(0, 0, g_fbo_w, g_fbo_h, 0, 0, g_toon_aw, g_toon_ah, GL_COLOR_BUFFER_BIT, GL_LINEAR);
        g_toon_bnc_ok = 1;
    }
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, g_fbo);
    if (sc) glEnable(GL_SCISSOR_TEST);
    if (!checked) {
        checked = 1;
        GLenum e = glGetError();
        if (e != GL_NO_ERROR) { g_toon_scn_ok = 0; logf_("contorno: copia da profundidade da cena recusada (%04x): efeitos na frente nao cobrem o traco", e); return; }
    }
    g_toon_snap_ok = 1;
}
// fim da cena (limpeza da profundidade com cena nova): zera o alfa do alvo; o HUD que vem depois deixa nele a
// cobertura (a² na mistura comum, 1 no opaco), que a luz do cenário e o bloom usam no fim do quadro para não passar
// por cima dele. Sem o pós-processamento não há onde ler o alfa: a luz fica com o teste de profundidade de antes
static void hud_mark(void) {
    g_hud_cov = 0;
    if (!g_fx_ok || !fx.on || g_fx_bypass || !g_fbo_ok || wglGetCurrentContext() != g_fbo_rc) return;
    if (!(toon_light_on() && g_toon_ao_ok) && fx.bloom <= 0) return;
    GLint fb = 0; glGetIntegerv(GL_FRAMEBUFFER_BINDING_EXT_, &fb);
    if ((GLuint)fb != g_fbo) return;
    glPushAttrib(GL_COLOR_BUFFER_BIT | GL_SCISSOR_BIT);
    glDisable(GL_SCISSOR_TEST); glColorMask(0, 0, 0, 1);
    (r_ClearColor ? r_ClearColor : glClearColor)(0, 0, 0, 0);
    r_Clear(GL_COLOR_BUFFER_BIT);
    glPopAttrib();
    g_hud_cov = 1;
}
// sombras de contato: dois alvos RGBA8 em meia resolução da janela (oclusão, e o desfoque em ping-pong)
static void toon_ao_off(const char *why) {
    if (g_toon_aofb[0] && x_DeleteFramebuffers) x_DeleteFramebuffers(2, g_toon_aofb);
    if (g_toon_bfb && x_DeleteFramebuffers) x_DeleteFramebuffers(1, &g_toon_bfb);
    if (g_toon_ao_ok) { GLuint t[3] = { TOON_TEX_AO0, TOON_TEX_AO1, TOON_TEX_BNC }; glDeleteTextures(3, t); }
    g_toon_aofb[0] = g_toon_aofb[1] = g_toon_bfb = 0; g_toon_ao_ok = g_toon_bnc_ok = 0; toon_light_off();
    logf_("sombras de contato: desligadas (%s)", why);
}
static void toon_ao_setup(int w, int h) {
    if (!g_toon_aop || !g_toon_blur || !g_toon_comp || !y_Uniform4f || !y_Uniform2f) { toon_ao_off("shaders recusados"); return; }
    int S = g_S > 0 ? g_S : 1;
    g_toon_aw = (w / S + 1) / 2; g_toon_ah = (h / S + 1) / 2;
    if (g_toon_aw < 1) g_toon_aw = 1;
    if (g_toon_ah < 1) g_toon_ah = 1;
    GLint oldtex = 0; glGetIntegerv(GL_TEXTURE_BINDING_2D, &oldtex);
    while (glGetError() != GL_NO_ERROR) {}
    static const GLuint t[3] = { TOON_TEX_AO0, TOON_TEX_AO1, TOON_TEX_BNC };
    for (int k = 0; k < 3; k++) {
        glBindTexture(GL_TEXTURE_2D, t[k]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8_, g_toon_aw, g_toon_ah, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE_); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE_);
    }
    g_toon_ao_ok = 1;                                // as texturas existem (toon_free/toon_ao_off as apagam)
    x_GenFramebuffers(2, g_toon_aofb);
    int bad = 0;
    for (int k = 0; k < 2; k++) {
        x_BindFramebuffer(GL_FRAMEBUFFER_EXT, g_toon_aofb[k]);
        y_FramebufferTexture2D(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, t[k], 0);
        if (x_CheckFramebufferStatus && x_CheckFramebufferStatus(GL_FRAMEBUFFER_EXT) != GL_FRAMEBUFFER_COMPLETE_EXT) bad = 1;
    }
    x_GenFramebuffers(1, &g_toon_bfb);              // cor da cena para a luz rebatida (cópia reduzida da imagem)
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, g_toon_bfb);
    y_FramebufferTexture2D(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, TOON_TEX_BNC, 0);
    if (x_CheckFramebufferStatus && x_CheckFramebufferStatus(GL_FRAMEBUFFER_EXT) != GL_FRAMEBUFFER_COMPLETE_EXT) bad = 1;
    g_toon_bnc_ok = 0;
    if (glGetError() != GL_NO_ERROR) bad = 1;
    glBindTexture(GL_TEXTURE_2D, (GLuint)oldtex);
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, 0);
    if (bad) { toon_ao_off("alvo recusado"); return; }
    logf_("sombras de contato: alvo %dx%d, forca %d%%, raio %d; luz rebatida %d%%", g_toon_aw, g_toon_ah, cfg.toon_contact,
          cfg.toon_contact_r, cfg.toon_bounce);
    if (cfg.toon_bounce && !fx.on) logf_("luz rebatida: precisa do pos-processamento ([postfx] enabled=1); sem ele fica desligada");
}
static int toon_setup(HGLRC rc, int w, int h) {
    toon_free();
    if (!toon_pre_on()) return 0;
    if (!fx_load() || !x_GenFramebuffers || !y_FramebufferTexture2D) { logf_("contorno e sombras de contato: desligados (placa sem shaders GLSL ou sem FBO)"); cfg.toon_outline = 0; toon_light_off(); return 0; }
    if (!g_toon_tri && !(g_toon_tri = malloc(sizeof(TOON_TRI) * TOON_MAX_TRI))) { logf_("contorno e sombras de contato: desligados (sem memoria)"); cfg.toon_outline = 0; toon_light_off(); return 0; }
    if (g_toon_prog_rc != rc) {
        g_toon_pre = toon_program(toon_vs_pre, toon_fs_pre, "contorno (pre-passe)");
        g_toon_edge = cfg.toon_outline ? toon_program(fx_vs, toon_fs_edge, "contorno (borda)") : 0;
        g_toon_aop = toon_light_on() ? toon_program(fx_vs, toon_fs_ao, "sombras de contato") : 0;
        g_toon_blur = toon_light_on() ? toon_program(fx_vs, toon_fs_blur, "sombras de contato (desfoque)") : 0;
        g_toon_comp = toon_light_on() ? toon_program(fx_vs, toon_fs_aocomp, "sombras de contato (composicao)") : 0;
        g_toon_prog_rc = rc;
    }
    if (!g_toon_pre) { logf_("contorno e sombras de contato: desligados (shaders recusados)"); cfg.toon_outline = 0; toon_light_off(); return 0; }
    if (cfg.toon_outline && !g_toon_edge) { logf_("contorno: desligado (shader recusado)"); cfg.toon_outline = 0; }
    if (!toon_pre_on()) return 0;
    GLint oldtex = 0; glGetIntegerv(GL_TEXTURE_BINDING_2D, &oldtex);
    while (glGetError() != GL_NO_ERROR) {}
    glBindTexture(GL_TEXTURE_2D, TOON_TEX_COL);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8_, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE_); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE_);
    glBindTexture(GL_TEXTURE_2D, TOON_TEX_DEP);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24_, w, h, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE_); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE_);
    g_toon_ok = 1;                                   // as texturas existem (toon_free as apaga)
    x_GenFramebuffers(1, &g_toon_fb);
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, g_toon_fb);
    y_FramebufferTexture2D(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, TOON_TEX_COL, 0);
    y_FramebufferTexture2D(GL_FRAMEBUFFER_EXT, GL_DEPTH_ATTACHMENT_EXT_, GL_TEXTURE_2D, TOON_TEX_DEP, 0);
    GLenum st = x_CheckFramebufferStatus ? x_CheckFramebufferStatus(GL_FRAMEBUFFER_EXT) : GL_FRAMEBUFFER_COMPLETE_EXT;
    int err = glGetError() == 0x0505;
    glBindTexture(GL_TEXTURE_2D, (GLuint)oldtex);
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, 0);
    if (st != GL_FRAMEBUFFER_COMPLETE_EXT || err) { logf_("contorno e sombras de contato: desligados (alvo %dx%d recusado, %04x)", w, h, st); toon_free(); cfg.toon_outline = 0; toon_light_off(); return 0; }
    g_toon_w = w; g_toon_h = h;
    // profundidade da cena: mesmo formato do FBO do jogo (24 bits + stencil), para a cópia por glBlitFramebuffer
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &oldtex);
    while (glGetError() != GL_NO_ERROR) {}
    glBindTexture(GL_TEXTURE_2D, TOON_TEX_SCN);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH24_STENCIL8_EXT, w, h, 0, GL_DEPTH_STENCIL_EXT_, GL_UNSIGNED_INT_24_8_EXT_, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE_); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE_);
    x_GenFramebuffers(1, &g_toon_sfb);
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, g_toon_sfb);
    y_FramebufferTexture2D(GL_FRAMEBUFFER_EXT, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, TOON_TEX_SCN, 0);
    glDrawBuffer(GL_NONE); glReadBuffer(GL_NONE);
    st = x_CheckFramebufferStatus ? x_CheckFramebufferStatus(GL_FRAMEBUFFER_EXT) : GL_FRAMEBUFFER_COMPLETE_EXT;
    g_toon_scn_ok = st == GL_FRAMEBUFFER_COMPLETE_EXT && glGetError() == GL_NO_ERROR;
    glBindTexture(GL_TEXTURE_2D, (GLuint)oldtex);
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, 0);
    if (!g_toon_scn_ok) logf_("contorno: sem a profundidade da cena (%04x): efeitos na frente nao cobrem o traco", st);
    if (cfg.toon_outline) logf_("contorno: alvo %dx%d, espessura %d px (raio %d), forca %d%%", w, h, cfg.toon_width, toon_radius(cfg.toon_width, g_S), cfg.toon_strength);
    if (toon_light_on()) toon_ao_setup(w, h);
    if (!toon_pre_on()) { toon_free(); return 0; }   // nenhum efeito sobrou: o pré-passe não serve
    return 1;
}
static void toon_pos(void *u, int vi, float p[3]) { (void)u; if (g_ip_a[vi] >= 0) ip_point(vi, p); }
static void toon_tc(void *u, int ti, float z, double t[4]) { (void)u; ip_texcoord(g_show.cmd[ti].d, z, t); }
// passes 2 a 5 das sombras de contato: oclusão em meia resolução (AO0), desfoque horizontal (AO1) e vertical (AO0),
// composição no FBO do jogo multiplicando a cor (só escurece), por baixo do que o jogo desenhou mais perto
static void toon_ao_pass(GLint vr[4][4], float vo[4][4], int nvr, float zfar, int scene) {
    float K = toon_keff();
    if (!(K > 0) || !nvr) return;
    glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glDisable(GL_BLEND);
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, g_toon_aofb[0]);
    glViewport(0, 0, g_toon_aw, g_toon_ah);
    y_UseProgram(g_toon_aop);
    y_ActiveTexture(GL_TEXTURE0_); glBindTexture(GL_TEXTURE_2D, TOON_TEX_DEP);
    y_Uniform1i(y_GetUniformLocation(g_toon_aop, "dtex"), 0);
    y_Uniform2f(y_GetUniformLocation(g_toon_aop, "asz"), (GLfloat)g_toon_aw, (GLfloat)g_toon_ah);
    y_Uniform2f(y_GetUniformLocation(g_toon_aop, "dsz"), (GLfloat)g_toon_w, (GLfloat)g_toon_h);
    y_Uniform1f(y_GetUniformLocation(g_toon_aop, "K"), K);
    y_Uniform1f(y_GetUniformLocation(g_toon_aop, "zfar"), zfar);
    y_Uniform1f(y_GetUniformLocation(g_toon_aop, "R"), (GLfloat)cfg.toon_contact_r);
    y_Uniform1f(y_GetUniformLocation(g_toon_aop, "nvr"), (GLfloat)nvr);
    int usecol = cfg.toon_bounce && g_toon_bnc_ok && !g_fx_bypass;   // cor da cena deste quadro (toon_snap)
    y_ActiveTexture(GL_TEXTURE0_ + 1); glBindTexture(GL_TEXTURE_2D, usecol ? TOON_TEX_BNC : 0);
    y_ActiveTexture(GL_TEXTURE0_ + 2); glBindTexture(GL_TEXTURE_2D, TOON_TEX_SCN);
    y_ActiveTexture(GL_TEXTURE0_);
    y_Uniform1i(y_GetUniformLocation(g_toon_aop, "ctex"), 1); y_Uniform1i(y_GetUniformLocation(g_toon_aop, "stex"), 2);
    y_Uniform1f(y_GetUniformLocation(g_toon_aop, "usecol"), usecol ? 1.f : 0.f);
    y_Uniform1f(y_GetUniformLocation(g_toon_aop, "usescene"), scene ? 1.f : 0.f);
    for (int k = 0; k < nvr; k++) {
        char nm[8] = "vr[0]"; nm[3] = (char)('0' + k);
        y_Uniform4f(y_GetUniformLocation(g_toon_aop, nm), (GLfloat)vr[k][0] / g_toon_w, (GLfloat)vr[k][1] / g_toon_h,
                    (GLfloat)(vr[k][0] + vr[k][2]) / g_toon_w, (GLfloat)(vr[k][1] + vr[k][3]) / g_toon_h);
        nm[1] = 'o';
        y_Uniform4f(y_GetUniformLocation(g_toon_aop, nm), vo[k][0], vo[k][1], vo[k][2], vo[k][3]);
    }
    fx_quad();
    y_UseProgram(g_toon_blur);
    y_Uniform1i(y_GetUniformLocation(g_toon_blur, "atex"), 0); y_Uniform1i(y_GetUniformLocation(g_toon_blur, "dtex"), 1);
    y_Uniform2f(y_GetUniformLocation(g_toon_blur, "apx"), 1.0f / g_toon_aw, 1.0f / g_toon_ah);
    y_Uniform1f(y_GetUniformLocation(g_toon_blur, "zfar"), zfar);
    y_Uniform2f(y_GetUniformLocation(g_toon_blur, "dsz"), (GLfloat)g_toon_w, (GLfloat)g_toon_h);
    GLint u_dir = y_GetUniformLocation(g_toon_blur, "dir");
    y_ActiveTexture(GL_TEXTURE0_ + 1); glBindTexture(GL_TEXTURE_2D, TOON_TEX_DEP);
    for (int pass = 0; pass < 2; pass++) {           // AO0 -> AO1 (horizontal), AO1 -> AO0 (vertical)
        x_BindFramebuffer(GL_FRAMEBUFFER_EXT, g_toon_aofb[pass ? 0 : 1]);
        y_ActiveTexture(GL_TEXTURE0_); glBindTexture(GL_TEXTURE_2D, pass ? TOON_TEX_AO1 : TOON_TEX_AO0);
        y_Uniform2f(u_dir, pass ? 0.f : 1.f, pass ? 1.f : 0.f);
        fx_quad();
    }
    // o HUD que o jogo desenhou depois da cena: a profundidade dele recortava a luz pelo retângulo de cada figura,
    // com a sombra suave junto (uma auréola sem luz em volta dos medalhões, do relógio, da moeda). Com a cobertura no
    // alfa, a luz sai na proporção do que o HUD deixa ver, e o teste de profundidade só fica sem ela
    int hud = g_hud_cov && g_toon_view < 3 && g_fx_ok && g_fx_fb[FX_FULL] && g_fx_w[FX_FULL] == g_fbo_w && g_fx_h[FX_FULL] == g_fbo_h;
    if (hud) {
        x_BindFramebuffer(GL_READ_FRAMEBUFFER_EXT, g_fbo); x_BindFramebuffer(GL_DRAW_FRAMEBUFFER_EXT, g_fx_fb[FX_FULL]);
        x_BlitFramebuffer(0, 0, g_fbo_w, g_fbo_h, 0, 0, g_fbo_w, g_fbo_h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, g_fbo);
    glViewport(0, 0, g_fbo_w, g_fbo_h);
    if (hud) glDisable(GL_DEPTH_TEST); else { glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); }
    glDepthMask(GL_FALSE);
    if (g_toon_view >= 3) glDisable(GL_BLEND); else { glEnable(GL_BLEND); glBlendFunc(GL_DST_COLOR, GL_SRC_COLOR); glColorMask(1, 1, 1, 0); }   // modulação 2×
    y_UseProgram(g_toon_comp);
    y_ActiveTexture(GL_TEXTURE0_ + 4); glBindTexture(GL_TEXTURE_2D, hud ? g_fx_tex[FX_FULL] : 0);
    y_Uniform1i(y_GetUniformLocation(g_toon_comp, "htex"), 4);
    y_Uniform1f(y_GetUniformLocation(g_toon_comp, "hud"), hud ? 1.f : 0.f);
    { static int nl; if (hud && !nl++) logf_("sombras de contato e luz: HUD pela cobertura (alfa), sem aureola em volta"); }
    y_Uniform1f(y_GetUniformLocation(g_toon_comp, "bounce"), cfg.toon_bounce / 100.f);
    y_ActiveTexture(GL_TEXTURE0_ + 2); glBindTexture(GL_TEXTURE_2D, TOON_TEX_SCN);
    y_ActiveTexture(GL_TEXTURE0_ + 1); glBindTexture(GL_TEXTURE_2D, TOON_TEX_DEP);
    y_ActiveTexture(GL_TEXTURE0_); glBindTexture(GL_TEXTURE_2D, TOON_TEX_AO0);
    y_Uniform1i(y_GetUniformLocation(g_toon_comp, "atex"), 0); y_Uniform1i(y_GetUniformLocation(g_toon_comp, "dtex"), 1);
    y_Uniform1i(y_GetUniformLocation(g_toon_comp, "stex"), 2);
    y_Uniform1f(y_GetUniformLocation(g_toon_comp, "strength"), cfg.toon_contact / 100.f);
    y_Uniform1f(y_GetUniformLocation(g_toon_comp, "usescene"), scene ? 1.f : 0.f);
    y_Uniform1f(y_GetUniformLocation(g_toon_comp, "view"), (GLfloat)g_toon_view);
    fx_quad();
    y_UseProgram(0);
}
static void toon_frame_run(int interp);
// o pré-passe do contorno repete as viewports do jogo (h_Viewport) e o glPopAttrib volta a do jogo: a viewport que o
// passe do menu Vídeo acompanha volta junto
static void toon_frame(int interp) {
    VA_RECT vp = g_vas.vp; int has = g_vas.has_vp, nw = g_vas.vp_new, mu = g_vas.muted;
    toon_frame_run(interp);
    g_vas.vp = vp; g_vas.has_vp = has; g_vas.vp_new = nw; g_vas.muted = mu;
}
static void toon_frame_run(int interp) {
    int scene = g_toon_snap_ok; g_toon_snap_ok = 0;   // cópia da profundidade da cena feita neste quadro (toon_snap)
    int bnc = g_toon_bnc_ok; g_toon_bnc_ok = 0;       // e a da cor (luz rebatida)
    if (!toon_pre_on() || !g_toon_ok || g_fx_bypass || !g_rec_on || !g_rec_ok || g_show.overflow || g_show.n <= 0) return;
    if (!g_fbo_ok || wglGetCurrentContext() != g_fbo_rc) return;
    LARGE_INTEGER t0; QueryPerformanceCounter(&t0);
    TOON_SRC src = { toon_pos, toon_tc, NULL };
    int n = toon_collect(g_show.cmd, g_show.n, interp ? &src : NULL, g_toon_tri, TOON_MAX_TRI), nobj = 0;
    if (!n) return;                                  // menus, vídeos, telas sem 3D: nada a desenhar
    for (int i = 0; i < n; i++) nobj += g_toon_tri[i].obj;
    // traço: precisa de objeto (ou de um diagnóstico da máscara/profundidade); sombras de contato: cenário também
    int do_ink = cfg.toon_outline && g_toon_edge && g_toon_view < 3 && (nobj || g_toon_view == 1 || g_toon_view == 2);
    int do_ao = toon_light_on() && g_toon_ao_ok && g_toon_view != 1 && g_toon_view != 2;
    if (!do_ink && !do_ao) return;
    GLint fb = 0, tex0 = 0, tex1 = 0, tex2 = 0, tex3 = 0, tex4 = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING_EXT_, &fb); glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
    y_ActiveTexture(GL_TEXTURE0_ + 4); glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex4);
    y_ActiveTexture(GL_TEXTURE0_ + 1); glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex1);
    y_ActiveTexture(GL_TEXTURE0_ + 2); glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex2);
    y_ActiveTexture(GL_TEXTURE0_ + 3); glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex3); y_ActiveTexture(GL_TEXTURE0_);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glMatrixMode(GL_MODELVIEW); glPushMatrix();
    // passe 1: máscara e profundidade no alvo do contorno
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, g_toon_fb);
    glDisable(GL_SCISSOR_TEST); glDisable(GL_BLEND); glDisable(GL_ALPHA_TEST); glDisable(GL_CULL_FACE); glDisable(GL_FOG);
    glDisable(GL_LIGHTING); glDisable(GL_STENCIL_TEST); glDisable(GL_TEXTURE_2D);
    glColorMask(1, 1, 1, 1); glDepthMask(GL_TRUE); glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glViewport(0, 0, g_toon_w, g_toon_h);
    glClearColor(0, 0, 0, 0); glClearDepth(1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL);
    y_UseProgram(g_toon_pre);
    y_Uniform1i(y_GetUniformLocation(g_toon_pre, "tex"), 0);
    GLint u_cut = y_GetUniformLocation(g_toon_pre, "cut"), u_obj = y_GetUniformLocation(g_toon_pre, "obj"), u_use = y_GetUniformLocation(g_toon_pre, "usetex");
    GLint u_zf = y_GetUniformLocation(g_toon_pre, "zfar");
    int vp = -2, orr = -2, cut = -1, obj = -1, inb = 0, nvr = 0; unsigned tex = 0xFFFFFFFFu;
    GLint vr[4][4];                                  // viewports usadas (tela dividida): a borda não cruza de uma para outra
    float vo[4][4], zfar = 65536;                    // glOrtho de cada viewport (sombras de contato); l == r: sem glOrtho
    g_replaying = 1;
    for (int i = 0; i < n; i++) {
        const TOON_TRI *t = &g_toon_tri[i];
        if (t->vp != vp || t->ortho != orr) {
            if (inb) { glEnd(); inb = 0; }
            if (t->vp >= 0 && t->vp != vp) replay_cmd(&g_show.cmd[t->vp], NULL);   // viewport do jogo, com o mapeamento do mod
            GLint v[4]; glGetIntegerv(GL_VIEWPORT, v);
            int seen = 0;
            for (int k = 0; k < nvr; k++) seen |= !memcmp(vr[k], v, sizeof v);
            if (!seen && nvr < 4) {
                memcpy(vr[nvr], v, sizeof v);
                const GR_CMD *o = t->ortho >= 0 ? &g_show.cmd[t->ortho] : NULL;
                for (int k = 0; k < 4; k++) vo[nvr][k] = o ? (float)o->d[k] : 0;
                if (o && o->d[5] > o->d[4]) zfar = (float)(o->d[5] - o->d[4]);
                nvr++;
            }
            glMatrixMode(GL_PROJECTION); glLoadIdentity();
            if (t->ortho >= 0) replay_cmd(&g_show.cmd[t->ortho], NULL);
            glMatrixMode(GL_MODELVIEW); glLoadIdentity();
            {   // profundidade do pré-passe: a certa só com as sombras de contato ligadas (toon_pre_zfar)
                const GR_CMD *oc = t->ortho >= 0 ? &g_show.cmd[t->ortho] : NULL;
                y_Uniform1f(u_zf, toon_pre_zfar(cfg.toon_contact > 0, oc != NULL, oc ? oc->d[4] : 0, oc ? oc->d[5] : 0));
            }
            vp = t->vp; orr = t->ortho;
        }
        if (t->tex != tex || t->cut != cut || t->obj != obj) {
            if (inb) { glEnd(); inb = 0; }
            if (t->tex != tex) { glBindTexture(GL_TEXTURE_2D, t->tex); y_Uniform1f(u_use, t->tex ? 1.f : 0.f); tex = t->tex; }
            if (t->cut != cut) { y_Uniform1f(u_cut, (GLfloat)t->cut); cut = t->cut; }
            if (t->obj != obj) { y_Uniform1f(u_obj, (GLfloat)t->obj); obj = t->obj; }
        }
        if (!inb) { glBegin(GL_TRIANGLES); inb = 1; }
        for (int k = 0; k < 3; k++) { glTexCoord4f(t->tc[k][0], t->tc[k][1], 0, t->tc[k][2]); glVertex3fv(t->p[k]); }
    }
    if (inb) glEnd();
    g_replaying = 0;
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    float aoms = 0;
    if (do_ao) {                                     // passes 2 a 5: sombras de contato, antes do traço
        LARGE_INTEGER a0, a1; QueryPerformanceCounter(&a0);
        g_toon_bnc_ok = bnc; toon_ao_pass(vr, vo, nvr, zfar, scene && g_toon_scn_ok); g_toon_bnc_ok = 0;
        QueryPerformanceCounter(&a1);
        LARGE_INTEGER fq; QueryPerformanceFrequency(&fq); aoms = (float)((a1.QuadPart - a0.QuadPart) * 1000.0 / fq.QuadPart);
    }
    if (do_ink) {
    // passe 6: borda no FBO do jogo, por baixo do que está mais perto
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, g_fbo);
    glViewport(0, 0, g_fbo_w, g_fbo_h);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glColorMask(1, 1, 1, 0);
    y_UseProgram(g_toon_edge);
    y_ActiveTexture(GL_TEXTURE0_ + 2); glBindTexture(GL_TEXTURE_2D, TOON_TEX_SCN);
    y_ActiveTexture(GL_TEXTURE0_ + 1); glBindTexture(GL_TEXTURE_2D, TOON_TEX_DEP);
    y_ActiveTexture(GL_TEXTURE0_); glBindTexture(GL_TEXTURE_2D, TOON_TEX_COL);
    y_Uniform1i(y_GetUniformLocation(g_toon_edge, "mtex"), 0); y_Uniform1i(y_GetUniformLocation(g_toon_edge, "dtex"), 1);
    y_Uniform1i(y_GetUniformLocation(g_toon_edge, "stex"), 2);
    y_Uniform1f(y_GetUniformLocation(g_toon_edge, "usescene"), scene && g_toon_scn_ok ? 1.f : 0.f);
    y_Uniform1f(y_GetUniformLocation(g_toon_edge, "nvr"), y_Uniform4f ? (GLfloat)nvr : 0.f);
    for (int k = 0; k < nvr && y_Uniform4f; k++) {
        char nm[8] = "vr[0]"; nm[3] = (char)('0' + k);
        y_Uniform4f(y_GetUniformLocation(g_toon_edge, nm), (GLfloat)vr[k][0] / g_toon_w, (GLfloat)vr[k][1] / g_toon_h,
                    (GLfloat)(vr[k][0] + vr[k][2]) / g_toon_w, (GLfloat)(vr[k][1] + vr[k][3]) / g_toon_h);
    }
    y_Uniform2f(y_GetUniformLocation(g_toon_edge, "px"), 1.0f / g_toon_w, 1.0f / g_toon_h);
    y_Uniform1f(y_GetUniformLocation(g_toon_edge, "r"), (GLfloat)toon_radius(cfg.toon_width, g_S));
    y_Uniform1f(y_GetUniformLocation(g_toon_edge, "strength"), cfg.toon_strength / 100.f);
    y_Uniform1f(y_GetUniformLocation(g_toon_edge, "view"), (GLfloat)g_toon_view);
    GLint u_ink = y_GetUniformLocation(g_toon_edge, "ink");
    if (u_ink >= 0 && y_Uniform3f) y_Uniform3f(u_ink, 0.10f, 0.07f, 0.05f);
    fx_quad();
    }
    y_UseProgram(0);
    y_ActiveTexture(GL_TEXTURE0_ + 4); glBindTexture(GL_TEXTURE_2D, (GLuint)tex4);
    y_ActiveTexture(GL_TEXTURE0_ + 3); glBindTexture(GL_TEXTURE_2D, (GLuint)tex3);
    y_ActiveTexture(GL_TEXTURE0_ + 2); glBindTexture(GL_TEXTURE_2D, (GLuint)tex2);
    y_ActiveTexture(GL_TEXTURE0_ + 1); glBindTexture(GL_TEXTURE_2D, (GLuint)tex1);
    y_ActiveTexture(GL_TEXTURE0_); glBindTexture(GL_TEXTURE_2D, (GLuint)tex0);
    glMatrixMode(GL_MODELVIEW); glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix();
    glPopAttrib();
    x_BindFramebuffer(GL_FRAMEBUFFER_EXT, (GLuint)fb);
    if (cfg.debug) {
        static int nf; static double acc; LARGE_INTEGER t1, fq; QueryPerformanceCounter(&t1); QueryPerformanceFrequency(&fq);
        acc += (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / fq.QuadPart;
        static double aacc;
        aacc += aoms;
        if (++nf >= 300) {
            logf_("contorno: %.2f ms por quadro (cpu), %d triangulos, %d de objetos", acc / nf, n, nobj);
            if (do_ao) {
                double dsum = 0; int dn = 0;             // distância média dos objetos: calibra contact_radius
                for (int i = 0; i < n; i++) if (g_toon_tri[i].obj) for (int k = 0; k < 3; k++) { dsum += -g_toon_tri[i].p[k][2]; dn++; }
                float K = toon_keff(), D = dn ? (float)(dsum / dn) : 0;
                TOON_CAM c = { 0, 0, (float)g_toon_aw, (float)g_toon_ah, vo[0][0], vo[0][1], vo[0][2], vo[0][3], K, zfar };
                logf_("sombras de contato: %.2f ms por quadro (cpu), raio %d = %.1f px (meia resolucao) a %.0f, a distancia media dos objetos",
                      aacc / nf, cfg.toon_contact_r, nvr && vo[0][1] > vo[0][0] && D > 0 ? toon_ao_radius_px(&c, (float)cfg.toon_contact_r, D) : 0.0f, D);
            }
            nf = 0; acc = 0; aacc = 0;
        }
    }
}

// ---------------------------------------------------------------- volume (Projeto A, etapa A4)
// Antes de cada repetição de g_show, as normais dos pontos de objeto saem das posições daquele quadro (interpoladas ou
// não; toon_normals) e cada vértice de objeto ganha a cor do jogo sombreada (luz fixa em relação à câmera) com brilho
// na borda; a repetição troca a cor só nesses vértices (toon_vertex_color). O quadro do próprio jogo, quando é mostrado
// (fps=30, tela dividida), também sai pela repetição, no fim do quadro, se houver algum vértice sombreado.
#define TOON_NW_PTS 32768     // mapa de pontos: até 3/4 (24 576 pontos distintos por quadro)
#define TOON_NW_TRIS 16384
static TOON_NWORK g_toon_nw;
static float (*g_toon_nrm)[3];
static int g_toon_vol_bad;             // sem memória: volume desligado
static int g_toon_colok_n;             // quantas marcas podem estar ligadas (n de g_show da última preparação)
static int g_toon_dbg;                 // debug Shift+F2: 0 normal, 1 volume desligado, 2 argila (só o sombreado, no máximo)
static int toon_vol_on(void) {
    return (cfg.toon_volume || cfg.toon_rim || g_toon_dbg == 2) && g_toon_dbg != 1 && !g_toon_vol_bad && !g_fx_bypass && g_rec_on &&
           !g_ip_tint && !g_cls_tint;
}
static int toon_shade_prepare(int interp) {
    static LONGLONG keep_t; static int keep_ok, keep_n;   // última preparação sem interpolação (mesmo tick: mesmas cores)
    g_tv_dirty = 0;
    static int keep_dbg;
    if (!interp && keep_ok && keep_t == g_show_t && keep_dbg == g_toon_dbg && toon_vol_on() && g_rec_ok)
        return g_toon_shaded = keep_n;
    keep_ok = 0; g_toon_shaded = 0;
    if (g_toon_colok && g_toon_colok_n) memset(g_toon_colok, 0, (size_t)g_toon_colok_n);
    g_toon_colok_n = 0;
    if (!toon_vol_on() || !g_rec_ok || g_show.overflow || g_show.n <= 0) return 0;
    if (!g_toon_nrm) {
        g_toon_nrm = malloc(sizeof *g_toon_nrm * REC_CAP); g_toon_col = malloc(sizeof *g_toon_col * REC_CAP); g_toon_colok = calloc(REC_CAP, 1);
        if (!g_toon_nrm || !g_toon_col || !g_toon_colok || !toon_nwork_init(&g_toon_nw, TOON_NW_PTS, TOON_NW_TRIS)) {
            free(g_toon_nrm); free(g_toon_col); free(g_toon_colok); g_toon_nrm = NULL; g_toon_col = NULL; g_toon_colok = NULL;
            g_toon_vol_bad = 1; logf_("volume: desligado (sem memoria)"); return 0;
        }
        logf_("volume: forca %d%%, brilho na borda %d%%", cfg.toon_volume, cfg.toon_rim);
    }
    LARGE_INTEGER t0; QueryPerformanceCounter(&t0);
    float K = toon_keff();
    TOON_SRC src = { toon_pos, NULL, NULL };
    int nv = toon_normals(g_show.cmd, g_show.n, interp ? &src : NULL, K, g_toon_nrm, &g_toon_nw);
    if (nv <= 0) return 0;
    float vol = cfg.toon_volume / 100.f, rim = cfg.toon_rim / 100.f, col[3] = { 1, 1, 1 };
    int clay = g_toon_dbg == 2;
    if (clay) { vol = 1; rim = 0.6f; }
    static double f_sum, f_min = 9; static long f_n;     // debug: quanto o volume muda a cor (luminância depois / antes)
    for (int i = 0; i < g_show.n; i++) {
        const GR_CMD *c = &g_show.cmd[i];
        if (c->op == GR_COLOR) {
            if (clay) col[0] = col[1] = col[2] = 0.8f;
            else { col[0] = (float)c->d[0]; col[1] = (float)c->d[1]; col[2] = (float)c->d[2]; }
            continue;
        }
        if (c->op != GR_VERTEX) continue;
        const float *n = g_toon_nrm[i];
        if (n[0] == 0 && n[1] == 0 && n[2] == 0) continue;
        float p[3] = { (float)c->d[0], (float)c->d[1], (float)c->d[2] }, q[3];
        if (interp && g_ip_a[i] >= 0) ip_point(i, p);
        toon_view(p[0], p[1], p[2], K, q);
        float l = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
        if (!(l > 0)) continue;
        float v[3] = { -q[0] / l, -q[1] / l, -q[2] / l };
        toon_shade(col, n, v, toon_light_side, vol, rim, g_toon_col[i]);
        g_toon_colok[i] = 1; g_toon_shaded++;
        if (cfg.debug) {
            float y0 = 0.3f * col[0] + 0.59f * col[1] + 0.11f * col[2], y1 = 0.3f * g_toon_col[i][0] + 0.59f * g_toon_col[i][1] + 0.11f * g_toon_col[i][2];
            if (y0 > 0.02f) { double f = y1 / y0; f_sum += f; f_n++; if (f < f_min) f_min = f; }
        }
    }
    g_toon_colok_n = g_show.n;
    if (!interp) { keep_ok = 1; keep_t = g_show_t; keep_n = g_toon_shaded; keep_dbg = g_toon_dbg; }
    if (cfg.debug) {
        static int nf; static double acc; LARGE_INTEGER t1, f; QueryPerformanceCounter(&t1); QueryPerformanceFrequency(&f);
        acc += (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)f.QuadPart;
        if (++nf >= 300) {
            logf_("volume: %.2f ms por quadro (cpu), %d vertices sombreados, cor media x%.2f (mais escura x%.2f)%s", acc / nf, g_toon_shaded,
                  f_n ? f_sum / f_n : 1.0, f_n ? f_min : 1.0, clay ? " [argila]" : "");
            nf = 0; acc = 0; f_sum = 0; f_n = 0; f_min = 9;
        }
    }
    return g_toon_shaded;
}
// quadro do jogo mostrado (não pulado): sai de novo pela repetição, com as cores sombreadas
static void toon_live(void) {
    if (!toon_vol_on() || !g_rec_ok || g_show.overflow || g_show.n <= 0) return;
    if (toon_shade_prepare(0) <= 0) return;
    mn_new_pass();
    g_replaying = 1; gr_replay(&g_show, replay_cmd, NULL); g_replaying = 0;
}

// ---------------------------------------------------------------- 60 fps (etapa 1): quadros extras na espera do jogo
// O jogo chama a espera 0x415700 no fim de cada tick (0x4013a1). Antes dela, até o prazo do tick, o mod repete o
// instantâneo do desenho pelos ganchos e troca o quadro, nos horários de pacer_next. Prazo do tick anterior (= início
// deste) em [0x639b10], QPC por tick em [0x639af0], [0x4d07f8] = o jogo vai pular o desenho (atrasado).
static int g_extra_off;   // debug: F3 desliga os quadros extras
static void present_extra(void) {
    g_where = "contorno e luz (extra)"; toon_frame(g_toon_interp);
    g_where = "pos-processamento (extra)"; fbo_present();
    if (g_shot_r) { g_shot_r = 0; shot_save("_r"); }
    else shot_check();
    if (g_swap_gdi) r_SwapBuffersGdi(g_swap_dc); else r_wglSwapBuffers(g_swap_dc);
    fbo_rebind();
    clear_bars();
    g_frames++; frame_mark();
    g_where = "jogo";
}
static int split_screen(void) {                      // tela dividida: o jogo desenha cada jogador com a própria câmera
    int on = *(volatile BYTE *)0x4d2bd4 > 1;           // jogadores desenhados por quadro (0x40144b)
    static int last = -1;
    if (on != last) { if (last >= 0 || on) logf_("fps: tela dividida %s", on ? "ligada: quadros extras sem interpolar" : "desligada: interpolacao de volta"); last = on; }
    return on;
}
static int ip_active(void) { return g_rec_on && g_extra_on && g_tag_on && !g_extra_off && g_pair_ok && g_swap_dc && !(g_hwnd && IsIconic(g_hwnd)) && !split_screen(); }
static double ip_alpha_now(void) {                     // posição entre A e B, pelo tempo desde o fim de B
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    double span = (double)(g_show_t - g_prev_t);
    return span > 0 ? (double)(now.QuadPart - g_show_t) / span : 1;
}
static void __cdecl bbfix_pacer(void) {
    g_pacer_ran = 1;
    if (ip_active()) {                                   // etapa 2: quadro logo agora e os da grade, interpolados
        static LONGLONG g0, freq, period;
        if (!freq) { LARGE_INTEGER f; QueryPerformanceFrequency(&f); freq = f.QuadPart; period = pacer_period(freq, cfg.fps); }
        LONGLONG start = *(volatile LONGLONG *)0x639b10, end = start + *(volatile LONGLONG *)0x639af0, margin = freq / 500, t;
        if (!g0) g0 = start;
        g_where = "repeticao (extra)"; replay_ip(ip_alpha_now()); present_extra();
        LARGE_INTEGER now; QueryPerformanceCounter(&now);
        LONGLONG after = now.QuadPart;
        while (!*(volatile DWORD *)0x4d07f8 && (t = pacer_next(g0, period, start, after, end, margin)) >= 0) {
            do { QueryPerformanceCounter(&now); if (now.QuadPart < t) YieldProcessor(); } while (now.QuadPart < t);
            g_where = "repeticao (extra)"; replay_ip(ip_alpha_now()); present_extra();
            QueryPerformanceCounter(&now);
            after = now.QuadPart > t ? now.QuadPart : t;
        }
    } else if (g_rec_on && g_rec_ok && !g_extra_off && g_swap_dc && !*(volatile DWORD *)0x4d07f8 && !(g_hwnd && IsIconic(g_hwnd))) {
        static LONGLONG g0, freq, period;
        if (!freq) { LARGE_INTEGER f; QueryPerformanceFrequency(&f); freq = f.QuadPart; period = pacer_period(freq, cfg.fps); }
        LONGLONG start = *(volatile LONGLONG *)0x639b10, end = start + *(volatile LONGLONG *)0x639af0, margin = freq / 500, t;
        if (!g0) g0 = start;
        LARGE_INTEGER now; QueryPerformanceCounter(&now);
        LONGLONG after = now.QuadPart;                     // pontos que já passaram ficam para trás (sem rajada)
        while ((t = pacer_next(g0, period, start, after, end, margin)) >= 0) {
            do { QueryPerformanceCounter(&now); if (now.QuadPart < t) YieldProcessor(); } while (now.QuadPart < t);
            toon_shade_prepare(0);
            mn_new_pass();
            g_replaying = 1; gr_replay(&g_show, replay_cmd, NULL); g_replaying = 0;
            g_toon_interp = 0;
            present_extra();
            QueryPerformanceCounter(&now);
            after = now.QuadPart > t ? now.QuadPart : t;
        }
    }
    ((void (*)(void))0x415700)();
}
// ---------------------------------------------------------------- 60 fps (etapa 2): marcação das chaves no pool
static struct { DWORD p, fr; unsigned n; } g_occ[1024];   // ocorrências de cada bloco/malha no quadro
static void tag_new_frame(void) { g_tag_frame++; cls_frame_end(); }
static unsigned tag_occ(DWORD p) {
    unsigned h = (p * 2654435761u) >> 22;
    for (int k = 0; k < 64; k++, h = (h + 1) & 1023) {
        if (g_occ[h].fr != g_tag_frame) { g_occ[h].p = p; g_occ[h].fr = g_tag_frame; g_occ[h].n = 0; return 0; }
        if (g_occ[h].p == p) return ++g_occ[h].n;
    }
    return 0xffff;                                       // tabela cheia: chave fraca (o par falha e o objeto sai de B)
}
static int __cdecl bbfix_room(void *blk) {             // 0x405470(bloco*): o ponto i do bloco vai para a posição usada + i
    if (blk && G_POOL) {
        DWORD first = G_POOL_USED, n = *(volatile DWORD *)((BYTE *)blk + 0x10), oc = tag_occ((DWORD)(ULONG_PTR)blk);
        g_tag_cur_cls = TOON_CLS_BLOCK;
        for (DWORD i = 0; i < n && i < 0x4000; i++) tag_slot(first + i, (unsigned)(ULONG_PTR)blk, ip_key1(oc, n, i));
    }
    return ((int (__cdecl *)(void *))0x405470)(blk);
}
// malha = { vértices*, n }; vértice de 8 bytes, posição no pool na palavra +6. A chave é o nó da peça (o objeto do jogo
// que aponta para a malha em +0xc): a animação troca a malha do nó, o nó fica. Os chamadores têm o nó em esi ou edi;
// os stubs em assembly abaixo guardam o registro antes de seguir para bbfix_mesh_a/b.
DWORD bbfix_mesh_node, bbfix_mesh_aux;   // aux: esi do chamador de 0x464721 (a estrutura cujo +0 é o objeto atual)
static void tag_mesh(void *mesh) {
    if (!mesh || !G_POOL || !bbfix_mesh_node) return;
    BYTE here;                                             // em 0x464721 o nó é uma cópia na pilha (igual para todos os
    if (bbfix_mesh_aux && bbfix_mesh_node - (DWORD)(ULONG_PTR)&here < 0x100000)   // objetos): a chave vira o objeto
        bbfix_mesh_node = *(volatile DWORD *)(ULONG_PTR)bbfix_mesh_aux;
    if (!bbfix_mesh_node) return;
    const BYTE *v = *(BYTE *const *)mesh; int n = ((const int *)mesh)[1];
    DWORD base = G_POOL_OBJ, start = G_POOL;
    if (!v || n <= 0 || base < start) return;
    DWORD b = (base - start) >> 4, oc = tag_occ(bbfix_mesh_node);
    for (int i = 0; i < n && i < 0x4000; i++) tag_slot(b + (*(const WORD *)(v + 8 * i + 6) & 0x7fff), (unsigned)bbfix_mesh_node, ip_key1(oc, (unsigned)n, (unsigned)i));
}
int __cdecl bbfix_mesh_a(void *mesh, int a, int b);
int __cdecl bbfix_mesh_b(void *mesh);
static void mesh_site(DWORD ret) {  // volta para o jogo logo depois da chamada trocada (call rel32, 5 bytes)
    g_tag_cur_cls = ret == 0x464726 ? TOON_CLS_MESH1 : ret == 0x469b1b ? TOON_CLS_MESH2 : ret == 0x463f67 ? TOON_CLS_MESH3 : ret == 0x469ada ? TOON_CLS_MESH4 : TOON_CLS_NONE;
    g_cls_pieces[g_tag_cur_cls]++;
}
int __cdecl bbfix_mesh_a(void *mesh, int a, int b) { mesh_site((DWORD)(ULONG_PTR)__builtin_return_address(0)); tag_mesh(mesh); bbfix_mesh_node = bbfix_mesh_aux = 0; return ((int (__cdecl *)(void *, int, int))0x406d90)(mesh, a, b); }
int __cdecl bbfix_mesh_b(void *mesh) { mesh_site((DWORD)(ULONG_PTR)__builtin_return_address(0)); tag_mesh(mesh); bbfix_mesh_node = bbfix_mesh_aux = 0; return ((int (__cdecl *)(void *))0x406df0)(mesh); }
void bbfix_stub_a_edi(void); void bbfix_stub_a_esi(void); void bbfix_stub_b_esi(void);
__asm__(".text\n"
        ".globl _bbfix_stub_a_edi\n_bbfix_stub_a_edi:\n\tmovl %edi, _bbfix_mesh_node\n\tmovl %esi, _bbfix_mesh_aux\n\tjmp _bbfix_mesh_a\n"
        ".globl _bbfix_stub_a_esi\n_bbfix_stub_a_esi:\n\tmovl %esi, _bbfix_mesh_node\n\tjmp _bbfix_mesh_a\n"
        ".globl _bbfix_stub_b_esi\n_bbfix_stub_b_esi:\n\tmovl %esi, _bbfix_mesh_node\n\tjmp _bbfix_mesh_b\n");
// O jogo corta o cenário para a câmera do tick: 0x409950 tira o bloco se os 8 cantos passam do mesmo limite de tela
// [0x639f18..24] (postos por 0x409760), e os pontos fora dos limites marcam os polígonos. O quadro intermediário vê
// com a câmera entre A e B: precisa do que B cortou (sumia na borda de trás) e do que A cortou (ficava sem par na
// borda da frente). Durante a árvore de salas os limites X/Y ficam alargados; o resto do jogo vê os de sempre.
#define WALK_FX 1.75f
#define WALK_FY 1.5f
static int __cdecl bbfix_walk(void *node) {
    memcpy(g_ip_cam.r, (const void *)0x639e60, sizeof g_ip_cam.r); memcpy(g_ip_cam.o, (const void *)0x639ea0, sizeof g_ip_cam.o);
    g_ip_cam.n++;
    volatile float *lim = (volatile float *)0x639f18;
    float keep[4] = { lim[0], lim[1], lim[2], lim[3] }, w[4];
    ip_widen(keep, WALK_FX, WALK_FY, w);
    for (int i = 0; i < 4; i++) lim[i] = w[i];
    int r = ((int (__cdecl *)(void *))0x4052b0)(node);
    for (int i = 0; i < 4; i++) lim[i] = keep[i];
    return r;
}
// troca um "call alvo" (E8) do jogo por "call fn", conferindo o alvo antes
static int patch_call(DWORD site, DWORD expect, void *fn) {
    BYTE *p = (BYTE *)site;
    if (p[0] != 0xE8 || site + 5 + *(DWORD *)(p + 1) != expect) { logf_("patch %08lx: chamada inesperada, ignorado", site); return 0; }
    DWORD rel = (DWORD)(ULONG_PTR)fn - (site + 5), old;
    VirtualProtect(p + 1, 4, PAGE_EXECUTE_READWRITE, &old); memcpy(p + 1, &rel, 4); VirtualProtect(p + 1, 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 5);
    return 1;
}
// Sprites, sombras, brilhos, partículas e efeitos de tela: o renderizador OpenGL guarda as primitivas 2D em ponteiros
// globais (0x425635..0x42568f, 0x41ee1c), e 0x4281a3 chama 0x427be0 direto. Cada uma pega posições do pool somando em
// [0x4d084c]. O invólucro anota o contador antes e depois e marca as posições novas com a chave (local da chamada com
// IP_K0_SPRITE, ocorrência desse local no quadro, n, i). Todas são cdecl, com no máximo 3 argumentos na pilha.
static const struct { DWORD slot, fn; } g_prims[] = {
    { 0x63c3e4, 0x41c5b0 }, { 0x63c3e8, 0x41ca80 }, { 0x63c3ec, 0x41c820 }, { 0x63c3f0, 0x41cf40 },
    { 0x4d0738, 0x41d2f0 }, { 0x4d073c, 0x41d540 }, { 0x4d0740, 0x41d720 }, { 0x4d0780, 0x41d920 },
    { 0x63c098, 0x420450 }, { 0, 0x427be0 } };   // o último é a chamada direta de 0x4281a3
#define PRIM_N ((int)(sizeof g_prims / sizeof *g_prims))
// 0x464bb4 (0x464ab0, sprites de objetos, o HUD todo): o 1º argumento da primitiva é a peça + 8 (a peça é o nó de
// 0x78 bytes da lista +0x9c do objeto, estável entre ticks; o 2º é o contexto de desenho [0x639e40], igual para
// todos). A chave usa a peça em vez da ocorrência: quando uma peça do HUD pisca (some num tick), as outras não trocam
// de par (antes o preenchimento casava com a silhueta e os quadros extras o esticavam até o tamanho dela)
#define TAG_SITE_NODE 0x464bb4u
static void tag_sprite(DWORD site, DWORD before, DWORD after, DWORD piece) {
    if (!g_tag_on || after <= before || after - before > 0x3FFF) return;
    DWORD n = after - before, oc = tag_occ(site), node = piece;
    int by_node = site == TAG_SITE_NODE && piece >= 0x10000;
    g_tag_cur_cls = TOON_CLS_SPRITE;
    g_tag_cur_pow = by_node ? (unsigned char)hud_power_slot_of(piece, *(volatile DWORD *)0x4d6150, *(volatile DWORD *)0x4d6154) : 0;
    if (g_tag_cur_pow && cfg.debug) { static int nl; if (nl < 2) { nl++; logf_("barra do poder: peca %08lx e a do personagem %d", piece, g_tag_cur_pow - 1); } }
    for (DWORD i = 0; i < n; i++) {
        unsigned k0, k1;
        if (by_node) ip_sprite_key_id(site, node, n, i, &k0, &k1); else ip_sprite_key(site, oc, n, i, &k0, &k1);
        tag_slot(before + i, k0, k1);
    }
    g_tag_cur_pow = 0;
}
void __cdecl bbfix_tag_sprite_now(DWORD site, DWORD before, DWORD arg0) { tag_sprite(site, before, G_POOL_USED, arg0); }
// Invólucro em assembly: guarda o contador, copia os 4 argumentos para a própria pilha (só lê os do jogo: em C o
// compilador pode reescrever as posições dos argumentos, que para quem passa 2 ou 3 são variáveis do jogo), chama a
// primitiva, marca as posições novas com o endereço de retorno como local da chamada (e o 1º argumento do jogo, a
// peça + 8 em 0x464bb4) e devolve eax da primitiva.
#define PRIM_STUB(k, fn) ".globl _bbfix_prim_" #k "\n_bbfix_prim_" #k ":\n" \
    "\tpushl 0x4d084c\n\tpushl 20(%esp)\n\tpushl 20(%esp)\n\tpushl 20(%esp)\n\tpushl 20(%esp)\n" \
    "\tmovl $" #fn ", %eax\n\tcall *%eax\n\taddl $16, %esp\n" \
    "\tpushl %eax\n\tpushl 12(%esp)\n\tpushl 8(%esp)\n\tpushl 16(%esp)\n\tcall _bbfix_tag_sprite_now\n\taddl $12, %esp\n" \
    "\tpopl %eax\n\taddl $4, %esp\n\tret\n"
__asm__(".text\n" PRIM_STUB(0, 0x41c5b0) PRIM_STUB(1, 0x41ca80) PRIM_STUB(2, 0x41c820) PRIM_STUB(3, 0x41cf40)
        PRIM_STUB(4, 0x41d2f0) PRIM_STUB(5, 0x41d540) PRIM_STUB(6, 0x41d720) PRIM_STUB(7, 0x41d920)
        PRIM_STUB(8, 0x420450) PRIM_STUB(9, 0x427be0));
void bbfix_prim_0(void), bbfix_prim_1(void), bbfix_prim_2(void), bbfix_prim_3(void), bbfix_prim_4(void),
     bbfix_prim_5(void), bbfix_prim_6(void), bbfix_prim_7(void), bbfix_prim_8(void), bbfix_prim_9(void);
static void (*const g_prim_wrap[])(void) = { bbfix_prim_0, bbfix_prim_1, bbfix_prim_2, bbfix_prim_3, bbfix_prim_4,
                                             bbfix_prim_5, bbfix_prim_6, bbfix_prim_7, bbfix_prim_8, bbfix_prim_9 };
// põe os invólucros nos ponteiros que estão com a primitiva original (o renderizador pode refazê-los, por exemplo ao
// trocar de modo); ponteiro com outro valor fica como está
static void prims_refresh(void) {
    static int last = -1, direct = -1;
    if (!g_tag_on) return;
    if (direct < 0) direct = patch_call(0x4281a3, 0x427be0, (void *)g_prim_wrap[PRIM_N - 1]);
    int n = 0;
    for (int k = 0; k < PRIM_N - 1; k++) {
        volatile DWORD *g = (volatile DWORD *)g_prims[k].slot;
        if (*g == g_prims[k].fn) *g = (DWORD)g_prim_wrap[k];
        n += *g == (DWORD)g_prim_wrap[k];
    }
    if (n != last) { last = n; logf_("fps: sprites com chave (%d de %d ponteiros, chamada direta %s)", n, PRIM_N - 1, direct ? "ok" : "falhou"); }
}
static void install_tags(void) {
    if (!g_rec_on) return;
    static const DWORD rooms[] = { 0x4052df, 0x405314, 0x405349, 0x40537e, 0x4053b3, 0x4053e8, 0x405419, 0x405459 };
    int ok = 1;
    for (size_t i = 0; i < sizeof rooms / sizeof *rooms; i++) ok &= patch_call(rooms[i], 0x405470, (void *)bbfix_room);
    ok &= patch_call(0x464721, 0x406d90, (void *)bbfix_stub_a_edi) & patch_call(0x469b16, 0x406d90, (void *)bbfix_stub_a_esi);   // nó em edi / esi
    ok &= patch_call(0x463f62, 0x406df0, (void *)bbfix_stub_b_esi) & patch_call(0x469ad5, 0x406df0, (void *)bbfix_stub_b_esi);
    g_tag_on = ok;
    logf_("fps: chaves do pool %s", ok ? "ligadas (cenario e modelos)" : "DESLIGADAS (chamada inesperada): sem interpolacao");
    static const DWORD walks[] = { 0x4068a9, 0x406903, 0x406954 };   // caminhadas da árvore de salas
    int wk = 1;
    for (size_t i = 0; i < sizeof walks / sizeof *walks; i++) wk &= patch_call(walks[i], 0x4052b0, (void *)bbfix_walk);
    logf_("fps: corte do cenario alargado (x%.2f, y%.2f) %s", WALK_FX, WALK_FY, wk ? "ligado" : "com falha");
}
// Brilho do menu Vídeo: a barra volta para o valor como barra * 1.75 + 0.25 (0x41aed8, fim da rotina da barra
// 0x41ac60, que antes limita a barra a 0..1), mas a ida (0x418cf9) é valor * 0.5, e a volta roda toda vez que a tela
// de Vídeo abre: o Brilho anda 12,5% em direção a 2,0 a cada visita
// (no PC do Night, de 1,49 a 1,94 em dez dias, sem mexer na barra). O "fmul 0.5" da ida vira uma chamada que faz a
// inversa da volta, (valor - 0.25) / 1.75; a volta, a barra e a faixa do Brilho ficam como no jogo. A mesma conta em C
// (v16_brilho_barra, vid16.h) é a que os testes conferem; mudou uma, mude a outra.
void bbfix_brilho_ida(void);
const double bbfix_brilho_base = V16_BRILHO_BASE, bbfix_brilho_passo = 1.0 / V16_BRILHO_ESCALA;
__asm__(".text\n.globl _bbfix_brilho_ida\n_bbfix_brilho_ida:\n\tfsubl _bbfix_brilho_base\n\tfmull _bbfix_brilho_passo\n\tret\n");
static void install_brilho(void) {
    if (!cfg.stable_brightness) { logf_("brilho: ida original (stable_brightness=0)"); return; }
    char r[6]; DWORD rel = (DWORD)(ULONG_PTR)bbfix_brilho_ida - (0x418cff + 5);
    r[0] = (char)0xE8; memcpy(r + 1, &rel, 4); r[5] = (char)0x90;
    if (patch_bytes(0x418cff, "\xDC\x0D\xA8\x13\x48\x00", 6, r)) logf_("brilho: a tela de Video nao muda mais o Brilho sozinha");
}
static void install_pacer(void) {
    if (!g_rec_on || !g_extra_on) return;
    char r[5]; DWORD rel = (DWORD)(ULONG_PTR)bbfix_pacer - (0x4013a1 + 5);
    r[0] = (char)0xE8; memcpy(r + 1, &rel, 4);
    if (!patch_bytes(0x4013a1, "\xE8\x5A\x43\x01\x00", 5, r)) { g_rec_on = 0; logf_("fps: chamada da espera do jogo nao encontrada, usando 30"); }
}

#define H(name) { #name, (void **)&r_##name, (void *)h_##name }
static struct { const char *name; void **real; void *hook; } gl_hooks[] = {
    H(Viewport), H(Scissor), H(Ortho), H(Frustum), H(MatrixMode), H(LoadMatrixf), H(LoadMatrixd), H(Clear),
    H(ReadPixels), H(CopyTexImage2D), H(CopyTexSubImage2D), H(Enable), H(Disable), H(DrawPixels),
    H(TexParameterf), H(TexParameteri), H(TexImage2D), H(TexSubImage2D), H(DrawBuffer), H(ReadBuffer),
    H(DeleteTextures),
};
static struct { const char *name; void **real; void *hook; } gl_draw_hooks[] = {
    H(BindTexture), H(Begin), H(End), H(Vertex2f), H(Vertex2fv), H(Vertex2i), H(Vertex2s), H(Vertex3f), H(Vertex3fv),
    H(Vertex3i), H(Vertex4f), H(Vertex4fv), H(TexCoord2f), H(TexCoord2fv),
    H(TexCoord2d), H(TexCoord2dv), H(TexCoord2i),
    H(TexCoord2s), H(TexCoord3f), H(TexCoord3fv), H(TexCoord4f), H(TexCoord4fv), H(Color4ub), H(Color4ubv), H(Color4f),
    H(Color4fv), H(Color3f), H(Color3ub),
};
static struct { const char *name; void **real; void *hook; } gl_rec_hooks[] = {   // 60 fps (fps > 30)
    H(Color3fv), H(BlendFunc), H(AlphaFunc), H(DepthFunc), H(DepthRange), H(ShadeModel), H(PolygonMode), H(Hint), H(ClearColor), H(LoadIdentity),
};
#undef H

static HMODULE WINAPI h_LoadLibraryA(LPCSTR name) {
    HMODULE m = r_LoadLibraryA(name);
    logf_("LoadLibraryA(%s) -> %p", name ? name : "(null)", (void *)m);
    if (m && name) {
        const char *b = strrchr(name, '\\'); b = b ? b + 1 : name;
        if (!_stricmp(b, "opengl32.dll")) g_gl = m;
    }
    return m;
}

static FARPROC WINAPI h_GetProcAddress(HMODULE m, LPCSTR name) {
    FARPROC p = r_GetProcAddress(m, name);
    if (!p || (DWORD)name < 0x10000) return p;
    if (name[0] == 'g' && name[1] == 'l' && name[2] != 'u') {
        for (size_t i = 0; i < sizeof gl_hooks / sizeof *gl_hooks; i++)
            if (!strcmp(name + 2, gl_hooks[i].name)) { *gl_hooks[i].real = (void *)p; return (FARPROC)gl_hooks[i].hook; }
        if (g_rec_on)
            for (size_t i = 0; i < sizeof gl_rec_hooks / sizeof *gl_rec_hooks; i++)
                if (!strcmp(name + 2, gl_rec_hooks[i].name)) { *gl_rec_hooks[i].real = (void *)p; return (FARPROC)gl_rec_hooks[i].hook; }
        if (cfg.hud_shadow || cfg.hud_hd || g_rec_on || cfg.video_scene)   // sombra e HUD HD, 60 fps, marca do 3D nos vértices
            for (size_t i = 0; i < sizeof gl_draw_hooks / sizeof *gl_draw_hooks; i++)
                if (!strcmp(name + 2, gl_draw_hooks[i].name)) { *gl_draw_hooks[i].real = (void *)p; return (FARPROC)gl_draw_hooks[i].hook; }
    }
    if (name[0] == 'w' && name[1] == 'g' && name[2] == 'l') {
        if (!g_gl) g_gl = m;
        if (!strcmp(name, "wglSwapBuffers"))        { r_wglSwapBuffers = (void *)p;        return (FARPROC)h_wglSwapBuffers; }
        if (!strcmp(name, "wglMakeCurrent"))        { r_wglMakeCurrent = (void *)p;        return (FARPROC)h_wglMakeCurrent; }
        if (!strcmp(name, "wglChoosePixelFormat"))  { r_wglChoosePixelFormat = (void *)p;  return (FARPROC)h_wglChoosePixelFormat; }
        if (!strcmp(name, "wglSetPixelFormat"))     { r_wglSetPixelFormat = (void *)p;     return (FARPROC)h_wglSetPixelFormat; }
        if (!strcmp(name, "wglGetProcAddress"))     { r_wglGetProcAddress = (void *)p;     return p; }
        if (!strcmp(name, "wglCreateContext"))      { r_wglCreateContext = (void *)p;      return p; }
        if (!strcmp(name, "wglDeleteContext"))      { r_wglDeleteContext = (void *)p;      return (FARPROC)h_wglDeleteContext; }
        if (!strcmp(name, "wglDescribePixelFormat")) { r_DescribePF_wgl = (void *)p;      return (FARPROC)h_DescribePF_wgl; }
    }
    if (!strcmp(name, "SwapBuffers"))       { r_SwapBuffersGdi = (void *)p;       return (FARPROC)h_SwapBuffersGdi; }
    if (!strcmp(name, "ChoosePixelFormat")) { r_ChoosePixelFormatGdi = (void *)p; return (FARPROC)h_ChoosePixelFormatGdi; }
    if (!strcmp(name, "SetPixelFormat"))    { r_SetPixelFormatGdi = (void *)p;    return (FARPROC)h_SetPixelFormatGdi; }
    if (!strcmp(name, "DescribePixelFormat")) { r_DescribePF_gdi = (void *)p;     return (FARPROC)h_DescribePF_gdi; }
    return p;
}

// ---------------------------------------------------------------- janela / modo de vídeo
typedef HWND (WINAPI *PFN_CWEx)(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
typedef LONG (WINAPI *PFN_CDS)(DEVMODEA *, DWORD);
typedef BOOL (WINAPI *PFN_SWP)(HWND, HWND, int, int, int, int, UINT);
typedef BOOL (WINAPI *PFN_GCR)(HWND, LPRECT);
typedef int (WINAPI *PFN_GSM)(int);
typedef BOOL (WINAPI *PFN_DW)(HWND);
static PFN_CWEx r_CreateWindowExA;
static PFN_CDS r_ChangeDisplaySettingsA;
static PFN_SWP r_SetWindowPos;
static PFN_GCR r_GetClientRect;
static PFN_GSM r_GetSystemMetrics;
static PFN_DW r_DestroyWindow;
static WNDPROC g_orig_proc;

static int m16_map(int *x, int *y);
static int l16_map(int *x, int *y);
static int s16_map(int *x, int *y);
static int v16_map(int *x, int *y);
static void v16_click(int x, int y);
static int c16_map(int *x, int *y);
static LPARAM map_mouse(LPARAM lp) {
    { int mx = (short)LOWORD(lp), my = (short)HIWORD(lp); if (m16_map(&mx, &my)) return MAKELPARAM(mx, my); }   // menu 16:9
    { int mx = (short)LOWORD(lp), my = (short)HIWORD(lp); if (l16_map(&mx, &my)) return MAKELPARAM(mx, my); }   // carregar 16:9
    { int mx = (short)LOWORD(lp), my = (short)HIWORD(lp); if (s16_map(&mx, &my)) return MAKELPARAM(mx, my); }   // som 16:9
    { int mx = (short)LOWORD(lp), my = (short)HIWORD(lp); if (v16_map(&mx, &my)) return MAKELPARAM(mx, my); }   // vídeo 16:9
    { int mx = (short)LOWORD(lp), my = (short)HIWORD(lp); if (c16_map(&mx, &my)) return MAKELPARAM(mx, my); }   // controles 16:9
    if (!scaling_active() || !g_vw || !g_vh) return lp;
    int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
    int gx = (int)((double)(x - g_vx) * g_gw / g_vw), gy = (int)((double)(y - g_vy) * g_gh / g_vh);
    if (gx < 0) gx = 0; if (gx >= g_gw) gx = g_gw - 1;
    if (gy < 0) gy = 0; if (gy >= g_gh) gy = g_gh - 1;
    return MAKELPARAM(gx, gy);
}
// cursor do mouse: some enquanto o controle navega pelos menus 2D e volta quando o mouse de verdade se move.
// Vai pela imagem do cursor (SetCursor e WM_SETCURSOR), não pelo contador do ShowCursor, que o jogo também mexe.
static PADCUR g_padcur;
static void padcur_apply(int act) {
    if (act == PADCUR_HIDE) SetCursor(NULL);
    else if (act == PADCUR_SHOW) SetCursor(LoadCursorA(NULL, (LPCSTR)IDC_ARROW));
    if (act != PADCUR_KEEP) { static int nl; if (nl++ < 6) logf_("controle no menu: cursor do mouse %s", act == PADCUR_HIDE ? "escondido" : "de volta"); }
}
static LRESULT CALLBACK game_proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_MOUSEMOVE && g_padcur.hidden) { POINT c; if (GetCursorPos(&c)) padcur_apply(padcur_mouse(&g_padcur, c.x, c.y)); }
    if (m == WM_SETCURSOR && g_padcur.hidden && LOWORD(lp) == HTCLIENT) { SetCursor(NULL); return TRUE; }
    switch (m) {
    case WM_ACTIVATE:
        // o jogo "suspende" (destrói o OpenGL e recria a janela) ao perder o foco; com background=1 ele segue rodando
        if (cfg.background && LOWORD(wp) == WA_INACTIVE) { static int n; if (n++ < 5) logf_("perda de foco ignorada (background=1)"); return DefWindowProcA(w, m, wp, lp); }
        break;
    case WM_ACTIVATEAPP:
        if (cfg.background && !wp) return DefWindowProcA(w, m, wp, lp);
        break;
    case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_RBUTTONDBLCLK: case WM_MBUTTONDOWN: case WM_MBUTTONUP:
        if (m == WM_LBUTTONDOWN) v16_click((short)LOWORD(lp), (short)HIWORD(lp));   // linha do monitor (tela de Vídeo 16:9)
        lp = map_mouse(lp); break;
    case WM_SIZE:
        update_rect(); lp = MAKELPARAM(g_gw, g_gh); break;
    case WM_DISPLAYCHANGE:
        lp = MAKELPARAM(g_gw, g_gh); break;
    case WM_ERASEBKGND:
        if (!g_gl_on) { if (g_vdc) present_2d(1); else { RECT r; GetClientRect(w, &r); FillRect((HDC)wp, &r, (HBRUSH)GetStockObject(BLACK_BRUSH)); } }
        return 1;
    }
    return CallWindowProcA(g_orig_proc, w, m, wp, lp);
}

static HWND WINAPI h_CreateWindowExA(DWORD ex, LPCSTR cls, LPCSTR title, DWORD st, int x, int y, int w, int h, HWND par, HMENU menu, HINSTANCE inst, LPVOID lp) {
    int game = HIWORD(cls) && !strcmp(cls, "BBLIT Game");
    if (game && cfg.enabled && cfg.background) ex &= ~WS_EX_TOPMOST;   // sem "sempre no topo": Alt+Tab e o outro monitor funcionam
    HWND r = r_CreateWindowExA(ex, cls, title, st, x, y, w, h, par, menu, inst, lp);
    logf_("CreateWindowExA(%s, %s, estilo %08lx, %d,%d %dx%d) -> %p", HIWORD(cls) ? cls : "#atom", title ? title : "", st, x, y, w, h, (void *)r);
    if (game && r && cfg.enabled) {
        if (g_hwnd && !IsWindow(g_hwnd)) g_hwnd = NULL;
        g_hwnd = r;
        if (w > 0 && h > 0 && w < 10000) { g_gw = w; g_gh = h; }
        g_orig_proc = (WNDPROC)SetWindowLongA(r, GWL_WNDPROC, (LONG)game_proc);
        fit_window();
        paint_black();
    }
    return r;
}
static BOOL WINAPI h_DestroyWindow(HWND w) {
    if (w == g_hwnd) { logf_("DestroyWindow(janela do jogo)"); g_hwnd = NULL; g_winw = g_winh = 0; }
    return r_DestroyWindow(w);
}
static BOOL WINAPI h_SetWindowPos(HWND w, HWND after, int x, int y, int cx, int cy, UINT fl) {
    if (!is_game_wnd(w)) return r_SetWindowPos(w, after, x, y, cx, cy, fl);
    static int n; if (n++ < 20) logf_("SetWindowPos(jogo, %d,%d %dx%d, %04x)", x, y, cx, cy, fl);
    if (!(fl & SWP_NOSIZE) && cx > 0 && cy > 0) { g_gw = cx; g_gh = cy; }
    monitor_rect();
    if (cfg.background && after == HWND_TOPMOST) after = HWND_TOP;
    BOOL r = r_SetWindowPos(w, after, g_mon.left, g_mon.top, g_mon.right - g_mon.left, g_mon.bottom - g_mon.top, fl & ~(SWP_NOSIZE | SWP_NOMOVE));
    update_rect();
    return r;
}
static BOOL WINAPI h_GetClientRect(HWND w, LPRECT r) {
    if (is_game_wnd(w) && r) { SetRect(r, 0, 0, g_gw, g_gh); return TRUE; }
    return r_GetClientRect(w, r);
}
static int WINAPI h_GetSystemMetrics(int i) {
    if (g_hwnd && cfg.enabled) { if (i == SM_CXSCREEN) return g_gw; if (i == SM_CYSCREEN) return g_gh; }
    return r_GetSystemMetrics(i);
}

// O jogo exige área de trabalho em 16 bits e troca a resolução do monitor; o Windows 10/11 não tem modo de 16 bits.
// Aqui o modo de vídeo nunca é trocado: o pedido só define o tamanho "virtual" que o jogo pensa ter.
typedef BOOL (WINAPI *PFN_EDS)(LPCSTR, DWORD, DEVMODEA *);
typedef int (WINAPI *PFN_GDC)(HDC, int);
static PFN_EDS r_EnumDisplaySettingsA;
static PFN_GDC r_GetDeviceCaps;

static LONG WINAPI h_ChangeDisplaySettingsA(DEVMODEA *dm, DWORD fl) {
    if (!dm) { logf_("ChangeDisplaySettingsA(NULL): nada a restaurar"); return DISP_CHANGE_SUCCESSFUL; }
    DWORD w = (dm->dmFields & DM_PELSWIDTH) ? dm->dmPelsWidth : 0, h = (dm->dmFields & DM_PELSHEIGHT) ? dm->dmPelsHeight : 0;
    logf_("ChangeDisplaySettingsA(%lux%lu %lubpp, %08lx) -> virtual", w, h, dm->dmBitsPerPel, fl);
    if (!(fl & CDS_TEST) && w && h) {
        g_gw = w; g_gh = h;
        if (g_hwnd) { fit_window(); paint_black(); }
    }
    return DISP_CHANGE_SUCCESSFUL;
}

static BOOL WINAPI h_EnumDisplaySettingsA(LPCSTR dev, DWORD mode, DEVMODEA *dm) {
    if (mode == ENUM_CURRENT_SETTINGS || mode == ENUM_REGISTRY_SETTINGS) {
        BOOL r = r_EnumDisplaySettingsA(dev, mode, dm);
        if (r && dm) dm->dmBitsPerPel = 16;
        return r;
    }
    // modos de 32 bits do monitor apresentados como 16 bits, sem repetir resolução
    static DWORD map[1024]; static int nmap = -1;
    if (nmap < 0) {
        nmap = 0;
        DEVMODEA t; memset(&t, 0, sizeof t); t.dmSize = sizeof t;
        static DWORD seen[512][2]; int ns = 0;
        for (DWORD i = 0; nmap < 1024 && r_EnumDisplaySettingsA(dev, i, &t); i++) {
            if (t.dmBitsPerPel != 32 || t.dmPelsWidth < 640) continue;
            int dup = 0;
            for (int k = 0; k < ns; k++) if (seen[k][0] == t.dmPelsWidth && seen[k][1] == t.dmPelsHeight) dup = 1;
            if (dup || ns >= 512) continue;
            seen[ns][0] = t.dmPelsWidth; seen[ns][1] = t.dmPelsHeight; ns++;
            map[nmap++] = i;
        }
        logf_("EnumDisplaySettings: %d resolucoes", nmap);
    }
    // modo extra: a resolução 4:3 nativa (não existe como modo do monitor, mas aqui nada é trocado de verdade)
    if (g_nat_w && mode == (DWORD)nmap) {
        if (!r_EnumDisplaySettingsA(dev, ENUM_CURRENT_SETTINGS, dm)) return FALSE;
        dm->dmPelsWidth = g_nat_w; dm->dmPelsHeight = g_nat_h; dm->dmBitsPerPel = 16;
        return TRUE;
    }
    if ((int)mode >= nmap) return FALSE;
    BOOL r = r_EnumDisplaySettingsA(dev, map[mode], dm);
    if (r && dm) dm->dmBitsPerPel = 16;
    return r;
}

static int WINAPI h_GetDeviceCaps(HDC dc, int idx) {
    int r = r_GetDeviceCaps(dc, idx);
    if (idx == BITSPIXEL && r > 16) return 16;
    if (is_game_dc(dc)) { if (idx == HORZRES) return g_gw; if (idx == VERTRES) return g_gh; }
    return r;
}

// ---------------------------------------------------------------- 2D (GDI): tela virtual
// Tudo o que o jogo desenha com GDI na janela vai para uma tela virtual g_gw x g_gh; essa tela é ampliada
// (com suavização) para o retângulo 4:3 na resolução nativa. O DC real continua sendo do jogo (OpenGL precisa dele).
typedef BOOL (WINAPI *PFN_BB)(HDC, int, int, int, int, HDC, int, int, DWORD);
typedef int (WINAPI *PFN_SDIB)(HDC, int, int, int, int, int, int, int, int, const VOID *, const BITMAPINFO *, UINT, DWORD);
typedef int (WINAPI *PFN_FR)(HDC, const RECT *, HBRUSH);
typedef int (WINAPI *PFN_DT)(HDC, LPCSTR, int, LPRECT, UINT);
typedef HGDIOBJ (WINAPI *PFN_SO)(HDC, HGDIOBJ);
typedef COLORREF (WINAPI *PFN_SC)(HDC, COLORREF);
typedef int (WINAPI *PFN_SBM)(HDC, int);
typedef UINT (WINAPI *PFN_STA)(HDC, UINT);
typedef int (WINAPI *PFN_RDC)(HWND, HDC);
typedef BOOL (WINAPI *PFN_EP2)(HWND, const PAINTSTRUCT *);
typedef BOOL (WINAPI *PFN_PM)(LPMSG, HWND, UINT, UINT, UINT);
static PFN_BB r_BitBlt; static PFN_SDIB r_StretchDIBits; static PFN_FR r_FillRect; static PFN_DT r_DrawTextA;
static PFN_SO r_SelectObject; static PFN_SC r_SetBkColor, r_SetTextColor; static PFN_SBM r_SetBkMode; static PFN_STA r_SetTextAlign;
static PFN_RDC r_ReleaseDC; static PFN_EP2 r_EndPaint; static PFN_PM r_PeekMessageA;
typedef HDC (WINAPI *PFN_BP)(HWND, LPPAINTSTRUCT);
static PFN_BP r_BeginPaint;
// WM_PAINT: o jogo redesenha só o pedaço inválido (rcPaint) e conta com o recorte do Windows para não apagar o
// resto (telas de opções: fundo inteiro + só o item que mudou). Na tela virtual o mesmo recorte é aplicado.
static HDC g_paint_dc; static RECT g_paint_rc;

static HBITMAP g_vbmp, g_vold; static int g_vdw, g_vdh;
static int g_dirty; static DWORD g_last_present;

static int gdi_redirect(HDC dc) { return cfg.enabled && is_game_dc(dc); }
// Tela virtual 2D em alta resolução: o jogo desenha os menus em 640x480; aqui cada coordenada é multiplicada por
// g_k (= altura da imagem na janela / 480) e as fontes são recriadas no tamanho final. Texto nítido; as imagens
// de fundo (bitmaps 640x480) são ampliadas com suavização.
static double g_k = 1.0;
static int KX(int v) { return (int)floor(v * g_k + 0.5); }
static double want_k(void) {
    if (!cfg.hires_menu || !g_gh || !g_vh) return 1.0;
    double k = (double)g_vh / g_gh;
    return k < 1.0 ? 1.0 : k > 4.0 ? 4.0 : k;
}
// menus da Opção 1: a fonte de texto do jogo (menu principal, Configuração) vira a Lilita One das letras novas,
// que o make_pack.py copia para hd\letras (fonte só deste processo; a das teclas fica)
static int g_lilita;
static HDC vdc(void);
static void menu_font_init(void) {
    char p[MAX_PATH]; snprintf(p, sizeof p, "%s\\hd\\letras\\LilitaOne-Regular.ttf", g_dir);
    if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES) return;
    g_lilita = AddFontResourceExA(p, FR_PRIVATE, 0) > 0;
    logf_("menus: fonte %s %s", p, g_lilita ? "carregada (texto do menu principal e da Configuracao)" : "nao carregou");
}
static struct { HFONT src, dst; double k; int dy[3]; float cap, inkb; } g_fc[32]; static int g_fcn;   // cap/inkb: px da Lilita
static struct { HFONT src; double k, s; HFONT dst; } g_ff[8]; static int g_ffn;   // linhas de lista: Lilita menor (fit_font)
static HFONT scaled_font(HFONT f) {
    if (!f || (g_k == 1.0 && !g_lilita)) return f;
    for (int i = 0; i < g_fcn; i++) if (g_fc[i].src == f && g_fc[i].k == g_k) return g_fc[i].dst;
    LOGFONTA lf; if (!GetObjectA(f, sizeof lf, &lf)) return f;
    int sw = g_lilita && menu_font_swap(lf.lfFaceName);
    if (g_k == 1.0 && !sw) return f;                 // sem ampliar (hires_menu=0): só a fonte trocada é recriada
    {
        static char seen[8][LF_FACESIZE]; static int ns; int k = 0;
        while (k < ns && strcmp(seen[k], lf.lfFaceName)) k++;
        if (k == ns && ns < 8) { lstrcpynA(seen[ns++], lf.lfFaceName, LF_FACESIZE);
            logf_("menu: fonte do jogo '%s' altura %ld peso %ld%s", lf.lfFaceName, (long)lf.lfHeight, (long)lf.lfWeight, sw ? " -> Lilita One" : ""); }
    }
    LOGFONTA o = lf;
    if (sw) {                                       // Lilita One no tamanho da do jogo, estreitada se ocupar mais espaço
        lstrcpynA(lf.lfFaceName, "Lilita One", LF_FACESIZE); lf.lfWeight = FW_NORMAL; lf.lfItalic = 0; lf.lfWidth = 0;
        lf.lfHeight = (LONG)floor(lf.lfHeight * 0.88 + (lf.lfHeight < 0 ? -0.5 : 0.5));   // as pernas (g, j) cabem no retângulo do jogo
        static const char smp[] = "Ponta dos pes / Camera para a esquerda Jogador configurado ABCDEFGHIJKLMNOPQRSTUVWXYZ";
        HDC v = vdc(); HFONT fa = CreateFontIndirectA(&o), fb = CreateFontIndirectA(&lf);
        if (fa && fb) {
            SIZE sa = { 0, 0 }, sb = { 0, 0 }; TEXTMETRICA tb;
            HGDIOBJ old = r_SelectObject(v, fa); GetTextExtentPoint32A(v, smp, (int)sizeof smp - 1, &sa);
            r_SelectObject(v, fb); GetTextExtentPoint32A(v, smp, (int)sizeof smp - 1, &sb); GetTextMetricsA(v, &tb);
            lf.lfWeight = menu_font_weight(sa.cx, sb.cx);  // estreitada: negrito do Windows, medida de novo já em negrito
            if (lf.lfWeight != FW_NORMAL) {
                HFONT fc = CreateFontIndirectA(&lf);
                if (fc) { r_SelectObject(v, fc); GetTextExtentPoint32A(v, smp, (int)sizeof smp - 1, &sb); GetTextMetricsA(v, &tb);
                          DeleteObject(fb); fb = fc; }  // fb já fora do DC (fc selecionada): pode apagar
                else lf.lfWeight = FW_NORMAL;           // sem o negrito, a largura vem da medida em normal
            }
            r_SelectObject(v, old);
            lf.lfWidth = menu_font_width(sa.cx, sb.cx, tb.tmAveCharWidth);
            static int nl; if (nl++ < 6) logf_("menu: '%s' %ld px, Lilita One %ld px%s: largura media %ld", o.lfFaceName, (long)sa.cx, (long)sb.cx,
                                             lf.lfWeight != FW_NORMAL ? " (negrito)" : "", (long)lf.lfWidth);
        }
        if (fa) DeleteObject(fa);
        if (fb) DeleteObject(fb);
    }
    lf.lfHeight = (LONG)floor(lf.lfHeight * g_k + (lf.lfHeight < 0 ? -0.5 : 0.5));
    lf.lfWidth = (LONG)floor(lf.lfWidth * g_k + 0.5);
    lf.lfQuality = ANTIALIASED_QUALITY;
    HFONT n = CreateFontIndirectA(&lf);
    if (!n) return f;
    int dy[3] = { 0, 0, 0 }; float capn = 0, inkbn = 0;
    if (sw) {   // a Lilita tem o topo das maiúsculas mais alto na célula: desce até onde o da fonte do jogo ficava
        o.lfHeight = (LONG)floor(o.lfHeight * g_k + (o.lfHeight < 0 ? -0.5 : 0.5)); o.lfWidth = (LONG)floor(o.lfWidth * g_k + 0.5);
        HDC v = vdc(); HFONT fo = CreateFontIndirectA(&o); float cap[2], cell[2]; int ok = fo != NULL;
        HFONT ff[2] = { fo, n };
        for (int i = 0; i < 2 && ok; i++) {
            HGDIOBJ old = r_SelectObject(v, ff[i]); TEXTMETRICA tm; GLYPHMETRICS gm; MAT2 id = { {0,1}, {0,0}, {0,0}, {0,1} };
            ok = GetTextMetricsA(v, &tm) && GetGlyphOutlineA(v, 'H', GGO_METRICS, &gm, 0, NULL, &id) != GDI_ERROR;
            cap[i] = (float)(tm.tmAscent - gm.gmptGlyphOrigin.y); cell[i] = (float)tm.tmHeight;
            r_SelectObject(v, old);
        }
        if (ok) for (int m = 0; m < 3; m++) dy[m] = menu_font_dy(m, cap[0], cell[0], cap[1], cell[1]);
        if (ok) {                                    // pé do g da Lilita: a tinta toda de uma linha de lista
            HGDIOBJ old = r_SelectObject(v, n); TEXTMETRICA tm; GLYPHMETRICS gm; MAT2 id = { {0,1}, {0,0}, {0,0}, {0,1} };
            if (GetTextMetricsA(v, &tm) && GetGlyphOutlineA(v, 'g', GGO_METRICS, &gm, 0, NULL, &id) != GDI_ERROR) {
                capn = cap[1]; inkbn = (float)tm.tmAscent + (float)((int)gm.gmBlackBoxY - gm.gmptGlyphOrigin.y);
            }
            r_SelectObject(v, old);
        }
        if (fo) DeleteObject(fo);
        static int nl; if (ok && nl++ < 4) logf_("menu: Lilita One desce %d px (topo das maiusculas %.0f -> %.0f px, celula %.0f -> %.0f)",
                                                 dy[0], cap[1], cap[0], cell[1], cell[0]);
    }
    int slot = g_fcn < 32 ? g_fcn++ : 0;
    if (slot == 0 && g_fcn == 32 && g_fc[0].dst) {
        for (int k = 0; k < g_ffn; k++) if (g_ff[k].src == g_fc[0].dst) { if (g_ff[k].dst) DeleteObject(g_ff[k].dst); g_ff[k].src = NULL; g_ff[k].dst = NULL; }
        DeleteObject(g_fc[0].dst);
    }
    g_fc[slot].src = f; g_fc[slot].dst = n; g_fc[slot].k = g_k; memcpy(g_fc[slot].dy, dy, sizeof dy);
    g_fc[slot].cap = capn; g_fc[slot].inkb = inkbn;
    return n;
}
static HDC vdc(void) {
    update_rect();
    double k = want_k();
    int vw = (int)floor(g_gw * k + 0.5), vh = (int)floor(g_gh * k + 0.5);
    if (g_vdc && g_vdw == vw && g_vdh == vh) return g_vdc;
    HDC scr = GetDC(NULL);
    HDC nd = CreateCompatibleDC(scr);
    HBITMAP nb = CreateCompatibleBitmap(scr, vw, vh);
    ReleaseDC(NULL, scr);
    HBITMAP no = (HBITMAP)SelectObject(nd, nb);
    RECT r = { 0, 0, vw, vh }; FillRect(nd, &r, (HBRUSH)GetStockObject(BLACK_BRUSH));
    if (g_vdc) {  // preserva o conteúdo ao trocar de tamanho
        SetStretchBltMode(nd, HALFTONE); SetBrushOrgEx(nd, 0, 0, NULL);
        StretchBlt(nd, 0, 0, vw, vh, g_vdc, 0, 0, g_vdw, g_vdh, SRCCOPY);
        SelectObject(g_vdc, g_vold); DeleteObject(g_vbmp); DeleteDC(g_vdc);
    }
    g_vdc = nd; g_vbmp = nb; g_vold = no; g_vdw = vw; g_vdh = vh; g_k = k;
    SetBkMode(g_vdc, TRANSPARENT);
    logf_("tela virtual 2D %dx%d (jogo %dx%d, escala %.2f)", vw, vh, g_gw, g_gh, k);
    return g_vdc;
}
static void stretch_mode(HDC d, DWORD rop) {
    SetStretchBltMode(d, rop == SRCCOPY ? HALFTONE : COLORONCOLOR);
    if (rop == SRCCOPY) SetBrushOrgEx(d, 0, 0, NULL);
}

// ---- fundo das laterais das telas 2D (menu_fill=1): a própria tela, desfocada e escurecida
static HDC g_fdc; static HBITMAP g_fbmp, g_fold; static DWORD *g_fbits; static int g_fw, g_fh;
static HDC g_sdc; static HBITMAP g_sbmp, g_sold; static DWORD *g_sbits;
static DWORD g_fsmall[32 * 24], g_ftime; static int g_fvalid, g_fill_pending;
#define FSW 32
#define FSH 24
static HBITMAP dib32(HDC dc, int w, int h, DWORD **bits) {
    BITMAPINFO bi; memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    return CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)bits, NULL, 0);
}
// ---- laterais que continuam o fundo (menu_fill=3): os fundos das telas 2D são anéis concêntricos (levemente
// achatados) ou uma cor lisa. O mod mede isso na própria tela (centro, achatamento e a cor de cada raio, com a
// mediana para ignorar o que estiver desenhado por cima) e desenha a continuação nas laterais: 16:9 de verdade.
// Fundo que não é nenhum dos dois: volta ao desfoque (menu_fill=1).
static BYTE *fe_menu(void);
static int m16_present(HDC dc);
static int l16_present(HDC dc);
static int s16_present(HDC dc);
static int v16_present(HDC dc);
static int c16_present(HDC dc);
static void l16_capture(HDC d, LPCSTR t, int n, const RECT *rc);
static void c16_capture(HDC d, LPCSTR t, int n, const RECT *rc);
#define BG_BIN 0.5
#define BG_NB 1400
typedef struct { int kind; double cx, cy, sx, P, rmax; int nb; float prof[BG_NB][3]; DWORD solid[4]; DWORD sig[48];
                 float (*hp)[3]; int hnb; double hbin; } BGMODEL;      // hp: perfil medido na imagem HD (faixas finas)
static BGMODEL g_bgm[6]; static int g_bgm_n, g_bgm_cur = -1, g_bgm_drawn = -1, g_bgm_dw, g_bgm_dh;
static HDC g_gdc; static HBITMAP g_gbmp, g_gold; static DWORD *g_gbits; static int g_gbw, g_gbh;
static int bg_lum(DWORD v) { return ((v & 255) * 29 + (v >> 8 & 255) * 150 + (v >> 16 & 255) * 77) >> 8; }
static float bg_cost(const float *xs, const float *ys, const float *ls, int n, double cx, double cy, double sx) {
    static float sum[700]; static int cnt[700]; static short bins[9000];
    memset(sum, 0, sizeof sum); memset(cnt, 0, sizeof cnt);
    float fcx = (float)cx, fcy = (float)cy, fsx = (float)sx;
    for (int i = 0; i < n; i++) {
        float dx = (xs[i] - fcx) * fsx, dy = ys[i] - fcy; int b = (int)sqrtf(dx * dx + dy * dy);
        if (b >= 700) b = 699;
        bins[i] = (short)b; sum[b] += ls[i]; cnt[b]++;
    }
    for (int b = 0; b < 700; b++) if (cnt[b]) sum[b] /= cnt[b];
    float c = 0;
    for (int i = 0; i < n; i++) { float d = fabsf(ls[i] - sum[bins[i]]); c += d < 30 ? d : 30; }
    return c / (n ? n : 1);
}
static float bg_med(float *a, int n) {                // mediana (seleção parcial)
    int k = n / 2, lo = 0, hi = n - 1;
    while (lo < hi) {
        float piv = a[(lo + hi) / 2]; int i = lo, j = hi;
        while (i <= j) { while (a[i] < piv) i++; while (a[j] > piv) j--; if (i <= j) { float t = a[i]; a[i] = a[j]; a[j] = t; i++; j--; } }
        if (k <= j) hi = j; else if (k >= i) lo = i; else break;
    }
    return a[k];
}
static void bg_binmean(const float *xs, const float *ys, const float *ls, int n, double cx, double cy, double sx, float *mean) {
    static int cnt[700]; memset(cnt, 0, sizeof cnt); memset(mean, 0, 700 * sizeof *mean);
    float fcx = (float)cx, fcy = (float)cy, fsx = (float)sx;
    for (int i = 0; i < n; i++) {
        float dx = (xs[i] - fcx) * fsx, dy = ys[i] - fcy; int b = (int)sqrtf(dx * dx + dy * dy);
        if (b >= 700) b = 699;
        mean[b] += ls[i]; cnt[b]++;
    }
    for (int b = 0; b < 700; b++) mean[b] = cnt[b] ? mean[b] / cnt[b] : -1000.0f;
}
// quanto a luminância l foge do perfil médio no raio r (descontando a inclinação: nas bordas dos anéis a cor muda rápido)
static float bg_dev(const float *mean, float r, float l) {
    float f = r - 0.5f; int b = (int)f; if (b < 0) b = 0; if (b > 698) b = 698;
    float t = f - b; if (t < 0) t = 0; if (t > 1) t = 1;
    float a = mean[b], c = mean[b + 1];
    if (a < -500) a = c; if (c < -500) c = a;
    if (a < -500) return 0;
    return fabsf(l - (a + (c - a) * t)) - fabsf(c - a) * 0.75f;
}
// clean = imagem do fundo sem nada do menu por cima (lida do bitmap que o jogo carregou)
static int bg_fit(const DWORD *px, int w, int h, BGMODEL *m, int clean) {
    static BYTE ex[480][640];
    if (w != 640 || h != 480) return 0;
    memset(ex, 0, sizeof ex);
    BYTE *d = clean ? NULL : fe_menu();               // o que o menu desenha por cima não entra na medida
    for (int pn = 0; d && pn < 16 && !IsBadReadPtr(d, 0x20); pn++, d = *(BYTE **)(d + 0x18)) {
        BYTE *it = *(BYTE **)(d + 8);
        for (int k = 0; it && k < 96 && !IsBadReadPtr(it, 0x118); k++, it = *(BYTE **)(it + 0x110)) {
            int x0 = *(int *)(it + 0x70) - 4, y0 = *(int *)(it + 0x74) - 4, x1 = x0 + *(int *)(it + 0x78) + 8, y1 = y0 + *(int *)(it + 0x7c) + 8;
            if (*(int *)(it + 0x6c) == 4) { x0 -= 24; x1 += 24; y1 += 34; }   // imagem: o nome vai escrito embaixo
            if (x1 - x0 <= 8 || y1 - y0 <= 8) continue;
            if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > 640) x1 = 640; if (y1 > 480) y1 = 480;
            for (int y = y0; y < y1; y++) memset(&ex[y][x0 < 640 ? x0 : 640], 1, x1 > x0 ? x1 - x0 : 0);
        }
    }
    // cor lisa nas bordas (telas de abertura)
    double ss[2][4] = { { 0 } }; int ok = 1;
    for (int side = 0; side < 2 && ok; side++) {
        double a[3] = { 0 }, a2 = 0, al = 0; int n = 0;
        for (int y = 0; y < h; y++) for (int x = side ? w - 6 : 0; x < (side ? w : 6); x++) {
            DWORD v = px[y * w + x]; int l = bg_lum(v);
            a[0] += v & 255; a[1] += v >> 8 & 255; a[2] += v >> 16 & 255; al += l; a2 += (double)l * l; n++;
        }
        double mean = al / n, var = a2 / n - mean * mean;
        if (var > 6.0) ok = 0;
        for (int c = 0; c < 3; c++) ss[side][c] = a[c] / n;
    }
    if (ok) {
        m->kind = 1;
        for (int side = 0; side < 2; side++) m->solid[side] = (DWORD)(ss[side][0] + 0.5) | (DWORD)(ss[side][1] + 0.5) << 8 | (DWORD)(ss[side][2] + 0.5) << 16;
        m->solid[2] = m->solid[0]; m->solid[3] = m->solid[1];
        return 1;
    }
    // anéis: amostras das faixas laterais
    static float xs[9000], ys[9000], ls[9000];
    int tot = 0;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if ((x < 110 || x >= 530) && !ex[y][x]) tot++;
    if (tot < 2000) return 0;
    int step = tot / 8000 + 1, n = 0, q = 0;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if ((x < 110 || x >= 530) && !ex[y][x]) {
        if (q++ % step) continue;
        if (n < 9000) { xs[n] = x + 0.5f; ys[n] = y + 0.5f; ls[n] = (float)bg_lum(px[y * w + x]); n++; }
    }
    double bx = 320, by = 240, bs = 1.0; float bc = 1e9f;
    for (int cy = 150; cy <= 410; cy += 16) for (int cx = 240; cx <= 400; cx += 16) {
        float c = bg_cost(xs, ys, ls, n, cx, cy, 1.0);
        if (c < bc) { bc = c; bx = cx; by = cy; }
    }
    static const double st[] = { 8, 4, 2, 1, 0.5, 0.25 }, sst[] = { 0.02, 0.02, 0.01, 0.005, 0.0025, 0.0025 };
    for (int si = 0; si < 6; si++) {
        for (int it = 0, moved = 1; moved && it < 40; it++) {
            moved = 0;
            for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) for (int dz = -1; dz <= 1; dz++) {
                if (!dx && !dy && !dz) continue;
                double cx = bx + dx * st[si], cy = by + dy * st[si], sx = bs + dz * sst[si];
                if (sx < 0.8 || sx > 1.25) continue;
                float c = bg_cost(xs, ys, ls, n, cx, cy, sx);
                if (c < bc - 1e-4f) { bc = c; bx = cx; by = cy; bs = sx; moved = 1; }
            }
        }
    }
    // segunda passada sem o que não segue os anéis (painel, setas e ícones desenhados na própria imagem)
    static float bmean[700]; int n0 = n;
    bg_binmean(xs, ys, ls, n, bx, by, bs, bmean);
    { int k = 0;
      for (int i = 0; i < n; i++) {
          float dx = (xs[i] - (float)bx) * (float)bs, dy = ys[i] - (float)by;
          if (bg_dev(bmean, sqrtf(dx * dx + dy * dy), ls[i]) <= 10.0f) { xs[k] = xs[i]; ys[k] = ys[i]; ls[k] = ls[i]; k++; }
      }
      if (k < n0 * 6 / 10 || k < 1500) { static int nr; if (nr++ < 16) logf_("fundo 2D: so %d de %d pontos seguem aneis", k, n0); return 0; }
      n = k; }
    bc = bg_cost(xs, ys, ls, n, bx, by, bs);
    for (int si = 2; si < 6; si++) {
        for (int it = 0, moved = 1; moved && it < 40; it++) {
            moved = 0;
            for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) for (int dz = -1; dz <= 1; dz++) {
                if (!dx && !dy && !dz) continue;
                double cx = bx + dx * st[si], cy = by + dy * st[si], sx = bs + dz * sst[si];
                if (sx < 0.8 || sx > 1.25) continue;
                float c = bg_cost(xs, ys, ls, n, cx, cy, sx);
                if (c < bc - 1e-4f) { bc = c; bx = cx; by = cy; bs = sx; moved = 1; }
            }
        }
    }
    bg_binmean(xs, ys, ls, n, bx, by, bs, bmean);
    static int nl; if (nl++ < 24) logf_("fundo 2D: aneis centro %.2f,%.2f achatamento %.3f desvio %.2f (%d%% dos pontos)", bx, by, bs, bc, n * 100 / n0);
    if (bc > 3.0f || bx < 200 || bx > 440 || by < 120 || by > 420) return 0;   // não é de anéis (ou o centro fugiu da tela)
    // perfil: mediana de cada cor por faixa de raio (0,5 pixel), com todos os pixels das laterais
    static float *chan[3]; static int *bin, *start, *cntb; static float *tmp;
    if (!bin) { bin = malloc(640 * 480 * 4); start = malloc((BG_NB + 1) * 4); cntb = malloc(BG_NB * 4); tmp = malloc(640 * 480 * 4); for (int c = 0; c < 3; c++) chan[c] = malloc(640 * 480 * 4); }
    if (!bin || !start || !cntb || !tmp || !chan[0] || !chan[1] || !chan[2]) return 0;
    memset(cntb, 0, BG_NB * 4);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        int i = y * w + x; bin[i] = -1;
        if (!((x < 110 || x >= 530) && !ex[y][x])) continue;
        double dx = (x + 0.5 - bx) * bs, dy = y + 0.5 - by, rr = sqrt(dx * dx + dy * dy); int b = (int)(rr / BG_BIN);
        if (b >= BG_NB) continue;
        if (bg_dev(bmean, (float)rr, (float)bg_lum(px[i])) > 12.0f) continue;   // fora dos anéis (painel, ícones)
        bin[i] = b; cntb[b]++;
    }
    start[0] = 0; for (int b = 0; b < BG_NB; b++) start[b + 1] = start[b] + cntb[b];
    { static int fillp[BG_NB]; memcpy(fillp, start, BG_NB * 4);
      for (int i = 0; i < w * h; i++) if (bin[i] >= 0) { DWORD v = px[i]; int o = fillp[bin[i]]++; chan[0][o] = (float)(v & 255); chan[1][o] = (float)(v >> 8 & 255); chan[2][o] = (float)(v >> 16 & 255); } }
    int last = -1;
    for (int b = 0; b < BG_NB; b++) {
        if (cntb[b] < 3) { m->prof[b][0] = -1; continue; }
        for (int c = 0; c < 3; c++) { memcpy(tmp, chan[c] + start[b], cntb[b] * 4); m->prof[b][c] = bg_med(tmp, cntb[b]); }
        if (cntb[b] >= 6) last = b;
    }
    if (last < 100) return 0;
    for (int b = 0; b <= last; b++) if (m->prof[b][0] < 0) {        // buracos: interpola dos vizinhos
        int a = b - 1, z = b + 1;
        while (a >= 0 && m->prof[a][0] < 0) a--;
        while (z <= last && m->prof[z][0] < 0) z++;
        for (int c = 0; c < 3; c++) m->prof[b][c] = a < 0 ? m->prof[z][c] : z > last ? m->prof[a][c] : m->prof[a][c] + (m->prof[z][c] - m->prof[a][c]) * (b - a) / (float)(z - a);
    }
    m->nb = last + 1; m->rmax = last * BG_BIN; m->cx = bx; m->cy = by; m->sx = bs;
    // período dos anéis (para continuar além do último raio medido)
    int a0 = last - (int)(200 / BG_BIN); if (a0 < 0) a0 = 0;
    double best = -1; int bl = 0; static float corr[402];
    memset(corr, 0, sizeof corr);
    for (int lag = (int)(20 / BG_BIN); lag <= (int)(200 / BG_BIN) && lag < last - a0; lag++) {
        double sxy = 0, sxx = 0, syy = 0, mx = 0, my = 0; int k = 0;
        for (int b = a0; b + lag <= last; b++) { mx += m->prof[b][1]; my += m->prof[b + lag][1]; k++; }
        if (k < 20) break;
        mx /= k; my /= k;
        for (int b = a0; b + lag <= last; b++) { double u = m->prof[b][1] - mx, v = m->prof[b + lag][1] - my; sxy += u * v; sxx += u * u; syy += v * v; }
        double r = sxy / sqrt(sxx * syy + 1e-9);
        corr[lag] = (float)r;
        if (r > best) { best = r; bl = lag; }
    }
    {   // o melhor pode ser meio período (os anéis claro e escuro se parecem): confere perto do dobro
        int lo = bl * 2 - bl / 10, hi = bl * 2 + bl / 10, b2 = -1;
        for (int lag = lo; lag <= hi && lag <= (int)(200 / BG_BIN) && lag < last - a0; lag++) if (b2 < 0 || corr[lag] > corr[b2]) b2 = lag;
        if (b2 > 0 && corr[b2] >= best - 0.06) bl = b2;
    }
    m->P = best > 0.8 ? bl * BG_BIN : 0;
    if (nl < 24) logf_("fundo 2D: perfil ate o raio %.1f, periodo %.1f (correlacao %.3f)", m->rmax, m->P, best);
    if (m->P < 60) return 0;                          // sem repetição clara (anéis largos): não é o fundo de anéis
    m->kind = 2;
    return 1;
}
// laterais (e faixas de cima/baixo) de uma imagem W x H cuja parte 4:3 (640x480) fica em (vx,vy) com vw x vh
static void bg_render_to(const BGMODEL *m, DWORD *dst, int W, int H, int vx, int vy, int vw, int vh) {
    float kx = 640.0f / vw, ky = 480.0f / vh, fsx = (float)m->sx, fcx = (float)m->cx, fcy = (float)m->cy;
    const float (*prof)[3] = m->hp ? (const float (*)[3])m->hp : (const float (*)[3])m->prof;
    float bin = m->hp ? (float)m->hbin : (float)BG_BIN; int nb2 = (m->hp ? m->hnb : m->nb) - 2;
    float rmax = (float)m->rmax, P = (float)m->P, inv = 1.0f / bin;
    if (m->hp && (nb2 + 1) * bin < rmax) rmax = (nb2 + 1) * bin;
    for (int Y = 0; Y < H; Y++) {
        int inside_y = Y >= vy && Y < vy + vh;
        float dy = (Y + 0.5f - vy) * ky - fcy, dy2 = dy * dy;
        DWORD *row = dst + (size_t)Y * W;
        for (int X = 0; X < W; X++) {
            if (inside_y && X >= vx && X < vx + vw) { X = vx + vw - 1; continue; }
            if (m->kind == 1) { row[X] = m->solid[X < vx ? 0 : X >= vx + vw ? 1 : Y < vy ? 2 : 3]; continue; }
            float dx = ((X + 0.5f - vx) * kx - fcx) * fsx, r = sqrtf(dx * dx + dy2);
            if (r > rmax) r -= P * ceilf((r - rmax) / P);
            float f = r * inv; int i = (int)f; if (i < 0) i = 0; if (i > nb2) i = nb2;
            float t = f - i; if (t < 0) t = 0; if (t > 1) t = 1;
            const float *a = prof[i], *b = prof[i + 1];
            int c0 = (int)(a[0] + (b[0] - a[0]) * t + 0.5f), c1 = (int)(a[1] + (b[1] - a[1]) * t + 0.5f), c2 = (int)(a[2] + (b[2] - a[2]) * t + 0.5f);
            if (c0 > 255) c0 = 255; if (c1 > 255) c1 = 255; if (c2 > 255) c2 = 255;
            if (c0 < 0) c0 = 0; if (c1 < 0) c1 = 0; if (c2 < 0) c2 = 0;
            row[X] = (DWORD)c0 | (DWORD)c1 << 8 | (DWORD)c2 << 16;
        }
    }
}
static void bg_render(const BGMODEL *m) { bg_render_to(m, g_fbits, g_winw, g_winh, g_vx, g_vy, g_vw, g_vh); GdiFlush(); }
// atualiza o modelo do fundo quando as bordas da tela mudam; 1 = laterais prontas em g_fdc
static int bg_update(void) {
    DWORD sig[48];
    for (int y = 0; y < FSH; y++) { sig[y] = g_sbits[y * FSW] & 0xfcfcfc; sig[24 + y] = g_sbits[y * FSW + FSW - 1] & 0xfcfcfc; }
    int cur = -1;
    for (int i = 0; i < g_bgm_n; i++) if (!memcmp(g_bgm[i].sig, sig, sizeof sig)) { cur = i; break; }
    if (cur < 0) {
        if (!g_gdc || g_gbw != g_gw || g_gbh != g_gh) {
            if (g_gdc) { SelectObject(g_gdc, g_gold); DeleteObject(g_gbmp); DeleteDC(g_gdc); g_gdc = NULL; }
            HDC scr = GetDC(NULL); g_gdc = CreateCompatibleDC(scr); g_gbmp = dib32(scr, g_gw, g_gh, &g_gbits); ReleaseDC(NULL, scr);
            if (!g_gbmp) { DeleteDC(g_gdc); g_gdc = NULL; return 0; }
            g_gold = SelectObject(g_gdc, g_gbmp); g_gbw = g_gw; g_gbh = g_gh;
        }
        SetStretchBltMode(g_gdc, COLORONCOLOR);
        StretchBlt(g_gdc, 0, 0, g_gw, g_gh, g_vdc, 0, 0, g_vdw, g_vdh, SRCCOPY);
        GdiFlush();
        int slot = g_bgm_n < 6 ? g_bgm_n++ : (g_bgm_cur + 1) % 6;
        if (slot == g_bgm_drawn) g_bgm_drawn = -1;
        BGMODEL *m = &g_bgm[slot];
        m->kind = 0;
        DWORD t0 = GetTickCount();
        if (!bg_fit(g_gbits, g_gw, g_gh, m, 0)) m->kind = 0;
        memcpy(m->sig, sig, sizeof sig);
        static int nl; if (nl++ < 16) logf_("fundo 2D: %s (%u ms)", m->kind == 2 ? "aneis, laterais continuam o desenho" : m->kind == 1 ? "cor lisa nas bordas" : "outro, laterais desfocadas", GetTickCount() - t0);
        cur = slot;
    }
    g_bgm_cur = cur;
    if (!g_bgm[cur].kind) return 0;
    if (g_bgm_drawn != cur || g_bgm_dw != g_winw || g_bgm_dh != g_winh) { bg_render(&g_bgm[cur]); g_bgm_drawn = cur; g_bgm_dw = g_winw; g_bgm_dh = g_winh; }
    return 1;
}
static int fill_update(void) {
    if (!g_vdc || g_winw <= 0 || g_winh <= 0) return 0;
    if (!g_fdc || g_fw != g_winw || g_fh != g_winh) {
        if (g_fdc) { SelectObject(g_fdc, g_fold); DeleteObject(g_fbmp); DeleteDC(g_fdc); g_fdc = NULL; }
        HDC scr = GetDC(NULL);
        g_fdc = CreateCompatibleDC(scr); g_fbmp = dib32(scr, g_winw, g_winh, &g_fbits);
        if (!g_sdc) { g_sdc = CreateCompatibleDC(scr); g_sbmp = dib32(scr, FSW, FSH, &g_sbits); g_sold = SelectObject(g_sdc, g_sbmp); }
        ReleaseDC(NULL, scr);
        if (!g_fbmp || !g_sbmp) { if (g_fdc) DeleteDC(g_fdc); g_fdc = NULL; return 0; }
        g_fold = SelectObject(g_fdc, g_fbmp); g_fw = g_winw; g_fh = g_winh; g_fvalid = 0;
    }
    DWORD now = GetTickCount();
    if (g_fvalid && now - g_ftime < 120) { g_fill_pending = 1; return 1; }   // no máximo ~8 vezes por segundo
    g_ftime = now; g_fill_pending = 0;
    SetStretchBltMode(g_sdc, HALFTONE); SetBrushOrgEx(g_sdc, 0, 0, NULL);
    StretchBlt(g_sdc, 0, 0, FSW, FSH, g_vdc, 0, 0, g_vdw, g_vdh, SRCCOPY);
    GdiFlush();
    if (cfg.menu_fill == 3) {
        if (bg_update()) { g_fvalid = 1; memset(g_fsmall, 0, sizeof g_fsmall); return 1; }
        g_bgm_drawn = -1;                             // fundo sem modelo: desfoque
    }
    if (g_fvalid && !memcmp(g_fsmall, g_sbits, sizeof g_fsmall)) return 1;
    memcpy(g_fsmall, g_sbits, sizeof g_fsmall);
    // desfoque (3 passadas de caixa 3x3) em ponto flutuante
    static float buf[2][FSH][FSW][3];
    for (int y = 0; y < FSH; y++) for (int x = 0; x < FSW; x++) { DWORD v = g_fsmall[y * FSW + x]; buf[0][y][x][0] = v & 255; buf[0][y][x][1] = v >> 8 & 255; buf[0][y][x][2] = v >> 16 & 255; }
    int cur = 0;
    for (int pass = 0; pass < 3; pass++) {
        for (int y = 0; y < FSH; y++) for (int x = 0; x < FSW; x++) for (int c = 0; c < 3; c++) {
            float a = 0; int n = 0;
            for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
                int yy = y + dy, xx = x + dx; if (yy < 0 || xx < 0 || yy >= FSH || xx >= FSW) continue;
                a += buf[cur][yy][xx][c]; n++;
            }
            buf[!cur][y][x][c] = a / n;
        }
        cur = !cur;
    }
    // amplia (bilinear) cobrindo a janela, só nas faixas fora da imagem; escurece e faz sombra junto da imagem
    double sc = (double)g_winw / FSW > (double)g_winh / FSH ? (double)g_winw / FSW : (double)g_winh / FSH;
    double ox = (g_winw - FSW * sc) / 2, oy = (g_winh - FSH * sc) / 2;
    for (int Y = 0; Y < g_winh; Y++) {
        int inside_y = Y >= g_vy && Y < g_vy + g_vh;
        for (int X = 0; X < g_winw; X++) {
            if (inside_y && X >= g_vx && X < g_vx + g_vw) { X = g_vx + g_vw - 1; continue; }
            double u = (X - ox) / sc - 0.5, v = (Y - oy) / sc - 0.5;
            int x0 = (int)floor(u), y0 = (int)floor(v); double fx = u - x0, fy = v - y0;
            int x1 = x0 + 1, y1 = y0 + 1;
            if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 >= FSW) x1 = FSW - 1; if (y1 >= FSH) y1 = FSH - 1;
            if (x0 >= FSW) x0 = FSW - 1; if (y0 >= FSH) y0 = FSH - 1; if (x1 < 0) x1 = 0; if (y1 < 0) y1 = 0;
            // distância até a imagem central (sombra suave de ~60 px)
            int dx = X < g_vx ? g_vx - X : X >= g_vx + g_vw ? X - (g_vx + g_vw - 1) : 0;
            int dy = Y < g_vy ? g_vy - Y : Y >= g_vy + g_vh ? Y - (g_vy + g_vh - 1) : 0;
            double d = dx > dy ? dx : dy, shade = 0.42 * (0.55 + 0.45 * (d > 60 ? 1.0 : d / 60.0));
            DWORD o = 0;
            for (int c = 0; c < 3; c++) {
                double val = (buf[cur][y0][x0][c] * (1 - fx) + buf[cur][y0][x1][c] * fx) * (1 - fy) +
                             (buf[cur][y1][x0][c] * (1 - fx) + buf[cur][y1][x1][c] * fx) * fy;
                int iv = (int)(val * shade + 0.5); if (iv > 255) iv = 255;
                o |= (DWORD)iv << (8 * c);
            }
            g_fbits[(size_t)Y * g_winw + X] = o;
        }
    }
    GdiFlush();
    g_fvalid = 1;
    return 1;
}
// ---- fundos 2D prontos em 16:9 (menu_fill=3). Cada bitmap 640x480 que o jogo carrega (LoadImageA) é medido na
// hora, limpo, sem nada do menu por cima. Na primeira vez que aparece vira uma imagem do tamanho da janela: o meio é
// o próprio bitmap ampliado e as laterais continuam os anéis. Daí em diante, quando o jogo desenha o fundo, a tela
// inteira sai pronta de uma vez (sem medir nada nem esperar). O que não for um desses fundos usa o caminho acima.
// Pacote HD opcional (pasta hd ao lado do mod, gerado por tools/hd_menu): hd\<nome>.bmp é a imagem 4x e
// hd\1x\<nome>.bmp substitui a original em 1x (é assim que a tela inicial fica com o azul escuro).
typedef struct { DWORD hash; int kind; BGMODEL *m; DWORD *spx; HDC sdc; HBITMAP sbm; HGDIOBJ sold; char hd[MAX_PATH];
                 HDC wdc; HBITMAP wbmp; HGDIOBJ wold; DWORD *wbits; int ww, wh, wvx, wvy, wvw, wvh; DWORD used, wver; } BGIMG;
#define BGI_MAX 16
static BGIMG g_bgi[BGI_MAX]; static int g_bgi_n;
static struct { HBITMAP h; int e; } g_bgh[64]; static int g_bgh_n;   // bitmaps do jogo -> fundo
static int g_bg_live = -1;                            // fundo inteiro na tela agora (-1: outro desenho)
static void bg_wfree_idx(int i);
static void bg_live(int e, const char *why) {
    if (e == g_bg_live) return;
    int old = g_bg_live; g_bg_live = e;
    if (old >= 0 && g_bgi[old].kind == 1) bg_wfree_idx(old);   // aberturas: aparecem uma vez só
    static int nl; if (nl++ < 40) logf_("fundo 2D na tela: %d -> %d (%s)", old, e, why);
}
static HDC dib_dc(int w, int h, DWORD **bits, HBITMAP *bm, HGDIOBJ *old) {
    HDC scr = GetDC(NULL); HDC d = CreateCompatibleDC(scr); *bm = dib32(scr, w, h, bits); ReleaseDC(NULL, scr);
    if (!d || !*bm) { if (*bm) DeleteObject(*bm); if (d) DeleteDC(d); *bm = NULL; return NULL; }
    *old = SelectObject(d, *bm); return d;
}
static int bmp_pixels(HBITMAP hb, int w, int h, DWORD *dst) {   // bitmap (fora de qualquer DC) -> 32 bits, de cima p/ baixo
    BITMAPINFO bi; memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    HDC scr = GetDC(NULL); int r = GetDIBits(scr, hb, 0, h, dst, &bi, DIB_RGB_COLORS); ReleaseDC(NULL, scr);
    return r == h;
}
static void bg_map(HBITMAP hb, int e) {
    for (int i = 0; i < g_bgh_n; i++) if (g_bgh[i].h == hb) { g_bgh[i].e = e; return; }
    if (g_bgh_n < 64) { g_bgh[g_bgh_n].h = hb; g_bgh[g_bgh_n].e = e; g_bgh_n++; }
}
static int bg_entry_px(const DWORD *px, const char *hd) {   // fundo com estes pixels (cria e mede na 1ª vez)
    DWORD h = 2166136261u; for (int i = 0; i < 640 * 480; i++) h = (h ^ (px[i] & 0xffffff)) * 16777619u;
    for (int i = 0; i < g_bgi_n; i++) if (g_bgi[i].hash == h) { if (hd && !g_bgi[i].hd[0]) snprintf(g_bgi[i].hd, MAX_PATH, "%s", hd); return i; }
    if (g_bgi_n >= BGI_MAX) return -1;
    BGIMG *b = &g_bgi[g_bgi_n]; memset(b, 0, sizeof *b); b->hash = h;
    b->sdc = dib_dc(640, 480, &b->spx, &b->sbm, &b->sold);
    if (!b->sdc) return -1;
    memcpy(b->spx, px, 640 * 480 * 4); GdiFlush();
    if (hd) snprintf(b->hd, MAX_PATH, "%s", hd);
    b->m = (BGMODEL *)calloc(1, sizeof(BGMODEL));
    DWORD t0 = GetTickCount();
    if (b->m && bg_fit(px, 640, 480, b->m, 1)) b->kind = b->m->kind;
    int e = g_bgi_n++;
    logf_("fundo 2D %d: %s%s (%u ms)", e, b->kind == 2 ? "aneis" : b->kind == 1 ? "cor lisa" : "outro (laterais desfocadas)", b->hd[0] ? ", com imagem HD" : "", GetTickCount() - t0);
    return e;
}
static HDC g_pdc; static HBITMAP g_pbmp; static HGDIOBJ g_pold; static DWORD *g_pbits;
static int bg_entry_for(HDC s) {                       // fundo do bitmap selecionado em s (-1: não é 640x480)
    HBITMAP hb = (HBITMAP)GetCurrentObject(s, OBJ_BITMAP);
    if (!hb) return -1;
    for (int i = 0; i < g_bgh_n; i++) if (g_bgh[i].h == hb) return g_bgh[i].e;
    BITMAP bm; if (!GetObjectA(hb, sizeof bm, &bm) || bm.bmWidth != 640 || bm.bmHeight != 480) return -1;
    if (!g_pdc && !(g_pdc = dib_dc(640, 480, &g_pbits, &g_pbmp, &g_pold))) return -1;
    BitBlt(g_pdc, 0, 0, 640, 480, s, 0, 0, SRCCOPY); GdiFlush();
    int e = bg_entry_px(g_pbits, NULL);
    bg_map(hb, e);
    return e;
}
static void bg_forget(HDC d) {                         // o jogo desenhou num bitmap: medir de novo se for fundo
    if (!g_bgh_n || !d) return;
    HBITMAP hb = (HBITMAP)GetCurrentObject(d, OBJ_BITMAP);
    for (int i = 0; i < g_bgh_n; i++) if (g_bgh[i].h == hb) { g_bgh[i] = g_bgh[--g_bgh_n]; return; }
}
static int bg_wready(int e) {
    BGIMG *b = &g_bgi[e];
    return b->wdc && b->ww == g_winw && b->wh == g_winh && b->wvx == g_vx && b->wvy == g_vy && b->wvw == g_vw && b->wvh == g_vh;
}
static void bg_wfree(BGIMG *b) { if (b->wdc) { SelectObject(b->wdc, b->wold); DeleteObject(b->wbmp); DeleteDC(b->wdc); b->wdc = NULL; b->wbits = NULL; } }
static void bg_wfree_idx(int i) { bg_wfree(&g_bgi[i]); }
static void bg_release(void) { for (int i = 0; i < g_bgi_n; i++) bg_wfree(&g_bgi[i]); bg_live(-1, "OpenGL"); }
static int bg_walive(int except) { int n = 0; for (int i = 0; i < g_bgi_n; i++) if (i != except && g_bgi[i].wdc && g_bgi[i].kind == 2) n++; return n; }
// perfil dos anéis medido na própria imagem HD (mesmo centro e achatamento do 1x, faixas 4x mais finas): as
// laterais ficam com as bordas tão nítidas quanto o meio, sem emenda
static void bg_hdprof(BGMODEL *m, HBITMAP hb) {
    DIBSECTION ds; if (!GetObjectA(hb, sizeof ds, &ds) || !ds.dsBm.bmBits || (ds.dsBm.bmBitsPixel != 24 && ds.dsBm.bmBitsPixel != 32)) return;
    int W = ds.dsBm.bmWidth, H = ds.dsBm.bmHeight, bpp = ds.dsBm.bmBitsPixel / 8, stride = ds.dsBm.bmWidthBytes, up = ds.dsBmih.biHeight > 0;
    double f = W / 640.0; if (f < 1.5 || fabs(H / 480.0 - f) > 0.01) return;
    double bin = BG_BIN / f; int nb = (int)(m->rmax / bin) + 2;
    double *acc = (double *)calloc((size_t)nb * 4, sizeof(double)); if (!acc) return;
    const BYTE *bits = (const BYTE *)ds.dsBm.bmBits; int x0 = (int)(110 * f), x1 = (int)(530 * f);
    for (int y = 0; y < H; y++) {
        const BYTE *row = bits + (size_t)(up ? H - 1 - y : y) * stride;
        double dy = (y + 0.5) / f - m->cy, dy2 = dy * dy;
        for (int x = 0; x < W; x++) {
            if (x == x0) { x = x1 - 1; continue; }
            double dx = ((x + 0.5) / f - m->cx) * m->sx, r = sqrt(dx * dx + dy2); int b = (int)(r / bin);
            if (b >= nb) continue;
            const BYTE *p = row + x * bpp; float l = (float)((p[0] * 29 + p[1] * 150 + p[2] * 77) >> 8);
            // fora dos anéis (painel, ícones): compara com o perfil 1x perto deste raio
            float lo = 1e9f, hi = -1e9f;
            for (int k = -1; k <= 1; k++) {
                int i = (int)((r + k * 0.75) / BG_BIN); if (i < 0) i = 0; if (i > m->nb - 1) i = m->nb - 1;
                float ml = (m->prof[i][0] * 29 + m->prof[i][1] * 150 + m->prof[i][2] * 77) / 256.0f;
                if (ml < lo) lo = ml; if (ml > hi) hi = ml;
            }
            if (l < lo - 12 || l > hi + 12) continue;
            double *a = acc + (size_t)b * 4; a[0] += p[0]; a[1] += p[1]; a[2] += p[2]; a[3] += 1;
        }
    }
    float (*hp)[3] = (float (*)[3])malloc((size_t)nb * sizeof *hp); int last = -1, first = -1;
    if (!hp) { free(acc); return; }
    for (int b = 0; b < nb; b++) {
        double *a = acc + (size_t)b * 4;
        if (a[3] >= 2) { for (int c = 0; c < 3; c++) hp[b][c] = (float)(a[c] / a[3]); last = b; if (first < 0) first = b; }
        else hp[b][0] = -1;
    }
    free(acc);
    if (last < 0) { free(hp); return; }
    for (int b = 0; b <= last; b++) if (hp[b][0] < 0) {           // buracos e o começo (sem amostras): do 1x / vizinhos
        int a = b - 1, z = b + 1;
        while (a >= 0 && hp[a][0] < 0) a--;
        while (z <= last && hp[z][0] < 0) z++;
        if (a < 0) { int i = (int)(b * bin / BG_BIN); if (i > m->nb - 1) i = m->nb - 1; for (int c = 0; c < 3; c++) hp[b][c] = m->prof[i][c]; continue; }
        for (int c = 0; c < 3; c++) hp[b][c] = z > last ? hp[a][c] : hp[a][c] + (hp[z][c] - hp[a][c]) * (b - a) / (float)(z - a);
    }
    m->hp = hp; m->hnb = last + 1; m->hbin = bin;
    logf_("fundo 2D: perfil dos aneis medido na imagem HD (%d faixas de %.3f)", m->hnb, bin);
}
static int bg_wbuild(int e) {                          // imagem do tamanho da janela com o fundo e as laterais
    BGIMG *b = &g_bgi[e];
    if (!b->kind || g_winw <= 0 || g_winh <= 0 || g_vw <= 0 || g_vh <= 0) return 0;
    if (bg_wready(e)) { b->used = GetTickCount(); return 1; }
    while (b->kind == 2 && bg_walive(e) >= 3) {       // no máximo 3 de anéis prontas (cada uma tem o tamanho da janela)
        int lru = -1;
        for (int i = 0; i < g_bgi_n; i++) if (i != e && i != g_bg_live && g_bgi[i].wdc && g_bgi[i].kind == 2 && (lru < 0 || g_bgi[i].used - g_bgi[lru].used > 0x80000000u)) lru = i;
        if (lru < 0) break;
        bg_wfree(&g_bgi[lru]);
    }
    if (b->wdc && (b->ww != g_winw || b->wh != g_winh)) bg_wfree(b);
    if (!b->wdc) {
        if (!(b->wdc = dib_dc(g_winw, g_winh, &b->wbits, &b->wbmp, &b->wold))) return 0;
        b->ww = g_winw; b->wh = g_winh;
    }
    DWORD t0 = GetTickCount(); int hd = 0;
    SetStretchBltMode(b->wdc, HALFTONE); SetBrushOrgEx(b->wdc, 0, 0, NULL);
    if (b->hd[0]) {                                   // imagem HD do pacote: lida só agora (é grande)
        HBITMAP hb = (HBITMAP)LoadImageA(NULL, b->hd, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION);
        BITMAP bm;
        if (hb && GetObjectA(hb, sizeof bm, &bm) && bm.bmWidth >= 640 && bm.bmHeight >= 480) {
            if (b->kind == 2 && !b->m->hp) bg_hdprof(b->m, hb);
            HDC t = CreateCompatibleDC(NULL); HGDIOBJ o = SelectObject(t, hb);
            StretchBlt(b->wdc, g_vx, g_vy, g_vw, g_vh, t, 0, 0, bm.bmWidth, bm.bmHeight, SRCCOPY);
            SelectObject(t, o); DeleteDC(t); hd = 1;
        }
        if (hb) DeleteObject(hb);
    }
    if (!hd) StretchBlt(b->wdc, g_vx, g_vy, g_vw, g_vh, b->sdc, 0, 0, 640, 480, SRCCOPY);
    GdiFlush();
    bg_render_to(b->m, b->wbits, g_winw, g_winh, g_vx, g_vy, g_vw, g_vh);
    GdiFlush();
    b->wvx = g_vx; b->wvy = g_vy; b->wvw = g_vw; b->wvh = g_vh; b->used = GetTickCount(); b->wver++;
    static int nl; if (nl++ < 24) logf_("fundo 2D %d: tela %dx%d pronta%s (%u ms)", e, g_winw, g_winh, hd ? " (HD)" : "", GetTickCount() - t0);
    return 1;
}
// BitBlt do jogo vindo de um bitmap: se for um fundo conhecido, copia da imagem pronta (1 = desenhado)
static int bg_blit(HDC v, int x, int y, int w, int h, HDC s, int sx, int sy, DWORD rop) {
    if (cfg.menu_fill != 3 || g_gl_on) return 0;
    int full = x <= 0 && y <= 0 && x + w >= g_gw && y + h >= g_gh;
    if (!s || rop != SRCCOPY || x != sx || y != sy || g_gw != 640 || g_gh != 480) { if (full) bg_live(-1, s ? "copia de outra imagem" : "tela pintada"); return 0; }
    int e = bg_entry_for(s);
    if (e < 0 || !g_bgi[e].kind) {
        if (full) {
            // nas trocas de menu o jogo copia a tela inteira de um DC com um ícone pequeno selecionado: só o canto
            // muda e o resto da tela continua igual, então o fundo das laterais também continua
            BITMAP bm; HGDIOBJ hb = GetCurrentObject(s, OBJ_BITMAP); char why[64];
            if (hb && GetObjectA(hb, sizeof bm, &bm)) {
                if (bm.bmWidth < g_gw || bm.bmHeight < g_gh) return 0;
                snprintf(why, sizeof why, "imagem %dx%d %d bits", (int)bm.bmWidth, (int)bm.bmHeight, (int)bm.bmBitsPixel);
            } else snprintf(why, sizeof why, "imagem desconhecida");
            bg_live(-1, why);
        }
        return 0;
    }
    if (full) bg_live(e, "fundo");
    if (g_vdw != g_vw || g_vdh != g_vh || !bg_wbuild(e)) return 0;
    BGIMG *b = &g_bgi[e];
    r_BitBlt(v, KX(x), KX(y), KX(x + w) - KX(x), KX(y + h) - KX(y), b->wdc, b->wvx + KX(x), b->wvy + KX(y), SRCCOPY);
    return 1;
}
static void bg_fullcover(int x, int y, int w, int h, const char *why) { if (x <= 0 && y <= 0 && x + w >= g_gw && y + h >= g_gh) bg_live(-1, why); }

// ---- ícones e outras imagens dos menus com o pacote HD: o ícone ampliado do pacote é misturado ao fundo pronto
// (os ícones do jogo trazem um pedaço do fundo desenhado junto; onde o ícone é só fundo, vale a imagem pronta,
// para não aparecer o retângulo do ícone)
typedef struct { HBITMAP h; int w, hh, own1x; DWORD *base; HDC bdc; HBITMAP bbm; HGDIOBJ bold;
                 HDC hdc; HBITMAP hbm; HGDIOBJ hold; int hdw, hdh;
                 HDC cdc; HBITMAP cbm; HGDIOBJ cold; DWORD *cbits; int cw, ch, cox, coy, cbg; double ck; DWORD cver; } MIMG;
#define MIMG_MAX 160
static MIMG g_mi[MIMG_MAX]; static int g_min;
static void mimg_free(MIMG *m) {
    if (m->cdc) { SelectObject(m->cdc, m->cold); DeleteObject(m->cbm); DeleteDC(m->cdc); }
    if (m->hdc) { SelectObject(m->hdc, m->hold); DeleteObject(m->hbm); DeleteDC(m->hdc); }
    if (m->bdc) { SelectObject(m->bdc, m->bold); DeleteObject(m->bbm); DeleteDC(m->bdc); }
    memset(m, 0, sizeof *m);
}
static MIMG *mimg_find(HBITMAP h) { for (int i = 0; i < g_min; i++) if (g_mi[i].h == h) return &g_mi[i]; return NULL; }
static int g_mimg_hd_n, g_mimg_1x_n;            // contadores do pacote HD dos menus (nome próprio: g_hd_n é a lista de texturas HD)
static void mimg_add(HBITMAP r, const char *name) {
    BITMAP bm; if (!GetObjectA(r, sizeof bm, &bm) || bm.bmWidth <= 0 || bm.bmHeight <= 0 || bm.bmWidth > 4096 || bm.bmHeight > 4096) return;
    int w = bm.bmWidth, h = bm.bmHeight, isbg = w == 640 && h == 480;
    const char *bn = name; for (const char *q = name; *q; q++) if (*q == '\\' || *q == '/') bn = q + 1;
    char p1[MAX_PATH], p4[MAX_PATH];
    snprintf(p1, sizeof p1, "%s\\hd\\1x\\%s", g_dir, bn); snprintf(p4, sizeof p4, "%s\\hd\\%s", g_dir, bn);
    int has1 = cfg.menu_hd && GetFileAttributesA(p1) != INVALID_FILE_ATTRIBUTES, has4 = cfg.menu_hd && GetFileAttributesA(p4) != INVALID_FILE_ATTRIBUTES;
    if (!isbg && !has1 && !has4) return;
    if (isbg && cfg.menu_fill != 3 && !has1 && !has4) return;
    DWORD *px = (DWORD *)malloc((size_t)w * h * 4); if (!px) return;
    int own1x = 0;
    if (has1) {                                       // versão 1x do pacote no lugar da original
        HBITMAP o1 = (HBITMAP)LoadImageA(NULL, p1, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION);
        BITMAP b1; if (o1 && GetObjectA(o1, sizeof b1, &b1) && b1.bmWidth == w && b1.bmHeight == h && bmp_pixels(o1, w, h, px)) own1x = 1;
        if (o1) DeleteObject(o1);
    }
    if (!own1x && !bmp_pixels(r, w, h, px)) { free(px); return; }
    if (isbg) {
        if (cfg.menu_fill == 3) {
            int e = bg_entry_px(px, has4 ? p4 : NULL);
            if (e >= 0) {
                bg_map(r, e);
                if (g_bgi[e].kind == 2 && g_vdc && !g_gl_on && g_vdw == g_vw && g_vdh == g_vh) bg_wbuild(e);
            }
            static int nl; if (nl++ < 32) logf_("imagem %s -> fundo %d%s", bn, e, own1x ? " (versao 1x do pacote)" : "");
        }
        free(px); return;
    }
    if (g_min >= MIMG_MAX) { free(px); return; }
    MIMG *m = &g_mi[g_min]; memset(m, 0, sizeof *m);
    m->h = r; m->w = w; m->hh = h; m->own1x = own1x; m->cbg = -2;
    if (!(m->bdc = dib_dc(w, h, &m->base, &m->bbm, &m->bold))) { free(px); return; }
    memcpy(m->base, px, (size_t)w * h * 4); free(px); GdiFlush();
    if (has4) {
        HBITMAP hb = (HBITMAP)LoadImageA(NULL, p4, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION);
        BITMAP b4;
        if (hb && GetObjectA(hb, sizeof b4, &b4) && b4.bmWidth >= w * 2 && b4.bmWidth % w == 0 && b4.bmHeight == b4.bmWidth / w * h) {
            m->hdc = CreateCompatibleDC(NULL); m->hbm = hb; m->hold = SelectObject(m->hdc, hb); m->hdw = b4.bmWidth; m->hdh = b4.bmHeight;
        } else if (hb) DeleteObject(hb);
    }
    g_min++; if (m->hdc) g_mimg_hd_n++; if (own1x) g_mimg_1x_n++;
    static int nl; if (nl++ < 8) logf_("imagem %s %dx%d: %s%s", bn, w, h, m->hdc ? "HD do pacote" : "sem HD", own1x ? ", versao 1x do pacote" : "");
}
// desenha a imagem m com origem (ox, oy) em pixels do jogo na memória cdc, na escala da tela virtual
static int mimg_render(MIMG *m, int ox, int oy) {
    int e = (cfg.menu_fill == 3 && !g_gl_on && g_bg_live >= 0 && bg_wready(g_bg_live) && g_vdw == g_vw && g_vdh == g_vh) ? g_bg_live : -1;
    DWORD ver = e >= 0 ? g_bgi[e].wver : 0;
    int cw = KX(ox + m->w) - KX(ox), ch = KX(oy + m->hh) - KX(oy);
    if (cw <= 0 || ch <= 0) return 0;
    if (m->cdc && m->cox == ox && m->coy == oy && m->ck == g_k && m->cbg == e && m->cver == ver && m->cw == cw && m->ch == ch) return 1;
    if (m->cdc && (m->cw != cw || m->ch != ch)) { SelectObject(m->cdc, m->cold); DeleteObject(m->cbm); DeleteDC(m->cdc); m->cdc = NULL; }
    if (!m->cdc && !(m->cdc = dib_dc(cw, ch, &m->cbits, &m->cbm, &m->cold))) return 0;
    SetStretchBltMode(m->cdc, HALFTONE); SetBrushOrgEx(m->cdc, 0, 0, NULL);
    if (m->hdc) StretchBlt(m->cdc, 0, 0, cw, ch, m->hdc, 0, 0, m->hdw, m->hdh, SRCCOPY);
    else StretchBlt(m->cdc, 0, 0, cw, ch, m->bdc, 0, 0, m->w, m->hh, SRCCOPY);
    GdiFlush();
    if (e >= 0) {
        BGIMG *b = &g_bgi[e]; int w = m->w, h = m->hh;
        float *al = (float *)malloc((size_t)w * h * sizeof(float) * 2);
        if (al) {
            float *tmp = al + (size_t)w * h;
            for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
                int gx = ox + i, gy = oy + j; float a = 1;
                if (gx >= 0 && gy >= 0 && gx < 640 && gy < 480) {
                    DWORD p = m->base[j * w + i], q = b->spx[gy * 640 + gx]; int d = 0;
                    for (int c = 0; c < 24; c += 8) { int t = abs((int)(p >> c & 255) - (int)(q >> c & 255)); if (t > d) d = t; }
                    a = (d - 3) / 7.0f; a = a < 0 ? 0 : a > 1 ? 1 : a;
                }
                al[j * w + i] = a;
            }
            for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {     // alarga 1 pixel (borda do desenho)
                float mx = 0;
                for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
                    int ii = i + dx, jj = j + dy; if (ii < 0 || jj < 0 || ii >= w || jj >= h) continue;
                    if (al[jj * w + ii] > mx) mx = al[jj * w + ii];
                }
                tmp[j * w + i] = mx;
            }
            for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {     // e suaviza
                float sum = 0; int n = 0;
                for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
                    int ii = i + dx, jj = j + dy; if (ii < 0 || jj < 0 || ii >= w || jj >= h) continue;
                    sum += tmp[jj * w + ii]; n++;
                }
                al[j * w + i] = sum / n;
            }
            int bx0 = b->wvx + KX(ox), by0 = b->wvy + KX(oy);
            for (int Y = 0; Y < ch; Y++) {
                int wy = by0 + Y; if (wy < 0 || wy >= b->wh) continue;
                float v = (Y + 0.5f) * h / ch - 0.5f; int j0 = (int)floorf(v); float fy = v - j0; int j1 = j0 + 1;
                if (j0 < 0) j0 = 0; if (j1 >= h) j1 = h - 1; if (j0 >= h) j0 = h - 1;
                DWORD *row = m->cbits + (size_t)Y * cw, *wr = b->wbits + (size_t)wy * b->ww;
                for (int X = 0; X < cw; X++) {
                    int wx = bx0 + X; if (wx < 0 || wx >= b->ww) continue;
                    float u = (X + 0.5f) * w / cw - 0.5f; int i0 = (int)floorf(u); float fx = u - i0; int i1 = i0 + 1;
                    if (i0 < 0) i0 = 0; if (i1 >= w) i1 = w - 1; if (i0 >= w) i0 = w - 1;
                    float a = (al[j0 * w + i0] * (1 - fx) + al[j0 * w + i1] * fx) * (1 - fy) + (al[j1 * w + i0] * (1 - fx) + al[j1 * w + i1] * fx) * fy;
                    if (a >= 0.999f) continue;
                    DWORD p = row[X], q = wr[wx], o = 0;
                    for (int c = 0; c < 24; c += 8) o |= (DWORD)((int)((q >> c & 255) * (1 - a) + (p >> c & 255) * a + 0.5f)) << c;
                    row[X] = o;
                }
            }
            free(al); GdiFlush();
        }
    }
    m->cox = ox; m->coy = oy; m->ck = g_k; m->cbg = e; m->cver = ver; m->cw = cw; m->ch = ch;
    return 1;
}
static int mimg_blit(HDC v, int x, int y, int w, int h, HDC s, int sx, int sy, DWORD rop) {
    if (!g_min || !s || rop != SRCCOPY || g_gl_on) return 0;
    MIMG *m = mimg_find((HBITMAP)GetCurrentObject(s, OBJ_BITMAP));
    if (!m || (!m->hdc && !m->own1x)) return 0;
    if (sx < 0 || sy < 0 || w <= 0 || h <= 0 || sx + w > m->w || sy + h > m->hh) return 0;
    int ox = x - sx, oy = y - sy;
    if (!mimg_render(m, ox, oy)) return 0;
    r_BitBlt(v, KX(x), KX(y), KX(x + w) - KX(x), KX(y + h) - KX(y), m->cdc, KX(x) - KX(ox), KX(y) - KX(oy), SRCCOPY);
    return 1;
}
typedef HANDLE (WINAPI *PFN_LI)(HINSTANCE, LPCSTR, UINT, int, int, UINT);
typedef BOOL (WINAPI *PFN_DO)(HGDIOBJ);
static PFN_LI r_LoadImageA; static PFN_DO r_DeleteObject;
static HANDLE WINAPI h_LoadImageA(HINSTANCE hi, LPCSTR name, UINT type, int cx, int cy, UINT fl) {
    HANDLE r = r_LoadImageA(hi, name, type, cx, cy, fl);
    if (r && type == IMAGE_BITMAP && cfg.enabled && (ULONG_PTR)name > 0xffff) mimg_add((HBITMAP)r, name);
    return r;
}
static BOOL WINAPI h_DeleteObject(HGDIOBJ o) {
    for (int i = 0; i < g_bgh_n; i++) if (g_bgh[i].h == (HBITMAP)o) { g_bgh[i] = g_bgh[--g_bgh_n]; break; }
    for (int i = 0; i < g_min; i++) if (g_mi[i].h == (HBITMAP)o) { mimg_free(&g_mi[i]); g_mi[i] = g_mi[--g_min]; memset(&g_mi[g_min], 0, sizeof g_mi[g_min]); break; }
    return r_DeleteObject(o);
}
static void present_2d(int force) {
    if (!g_vdc || !g_hwnd || g_gl_on) return;
    DWORD now = GetTickCount();
    if (!force && now - g_last_present < 8) return;
    g_last_present = now; g_dirty = 0;
    update_rect();
    HDC dc = GetDC(g_hwnd);
    if (m16_present(dc)) { g_fill_pending = 0; ReleaseDC(g_hwnd, dc); return; }   // menu principal 16:9 (pacote hd\menu16x9): sem laterais
    if (l16_present(dc)) { g_fill_pending = 0; ReleaseDC(g_hwnd, dc); return; }   // tela de carregar 16:9 (hd\carregar16x9)
    if (s16_present(dc)) { g_fill_pending = 0; ReleaseDC(g_hwnd, dc); return; }   // tela de Som 16:9 (hd\som16x9)
    if (v16_present(dc)) { g_fill_pending = 0; ReleaseDC(g_hwnd, dc); return; }   // tela de Vídeo 16:9 (hd\video16x9)
    if (c16_present(dc)) { g_fill_pending = 0; ReleaseDC(g_hwnd, dc); return; }   // telas de Controles 16:9 (hd\controles16x9)
    if (g_vdw == g_vw && g_vdh == g_vh) BitBlt(dc, g_vx, g_vy, g_vw, g_vh, g_vdc, 0, 0, SRCCOPY);
    else { SetStretchBltMode(dc, HALFTONE); SetBrushOrgEx(dc, 0, 0, NULL); StretchBlt(dc, g_vx, g_vy, g_vw, g_vh, g_vdc, 0, 0, g_vdw, g_vdh, SRCCOPY); }
    if (g_vx > 0 || g_vy > 0) {
        HDC fd = NULL;
        if (cfg.menu_fill == 3 && g_bg_live >= 0 && bg_wready(g_bg_live)) { fd = g_bgi[g_bg_live].wdc; g_fill_pending = 0; }   // fundo pronto
        else if ((cfg.menu_fill == 1 || cfg.menu_fill == 3) && fill_update()) fd = g_fdc;
        if (fd) {
            if (g_vx > 0) { BitBlt(dc, 0, 0, g_vx, g_winh, fd, 0, 0, SRCCOPY); BitBlt(dc, g_vx + g_vw, 0, g_winw - g_vx - g_vw, g_winh, fd, g_vx + g_vw, 0, SRCCOPY); }
            if (g_vy > 0) { BitBlt(dc, 0, 0, g_winw, g_vy, fd, 0, 0, SRCCOPY); BitBlt(dc, 0, g_vy + g_vh, g_winw, g_winh - g_vy - g_vh, fd, 0, g_vy + g_vh, SRCCOPY); }
        } else {
            HBRUSH k = (HBRUSH)GetStockObject(BLACK_BRUSH);
            if (g_vx > 0) { RECT l = { 0, 0, g_vx, g_winh }, rr = { g_vx + g_vw, 0, g_winw, g_winh }; FillRect(dc, &l, k); FillRect(dc, &rr, k); }
            if (g_vy > 0) { RECT t = { 0, 0, g_winw, g_vy }, bb = { 0, g_vy + g_vh, g_winw, g_winh }; FillRect(dc, &t, k); FillRect(dc, &bb, k); }
        }
    }
    ReleaseDC(g_hwnd, dc);
}
static void touched(void) { g_dirty = 1; present_2d(0); }

static int vclip_begin(HDC d, HDC v) {
    if (!g_paint_dc || d != g_paint_dc) return 0;
    int id = SaveDC(v);
    IntersectClipRect(v, KX(g_paint_rc.left), KX(g_paint_rc.top), KX(g_paint_rc.right), KX(g_paint_rc.bottom));
    return id;
}
static void vclip_end(HDC v, int id) { if (id) RestoreDC(v, id); }
static BOOL WINAPI h_BitBlt(HDC d, int x, int y, int w, int h, HDC s, int sx, int sy, DWORD rop) {
    int dg = gdi_redirect(d), sg = s && gdi_redirect(s);
    if (dg) {
        HDC v = vdc(); BOOL r; int cl = vclip_begin(d, v);
        if (sg) { r = r_BitBlt(v, KX(x), KX(y), KX(x + w) - KX(x), KX(y + h) - KX(y), v, KX(sx), KX(sy), rop); bg_fullcover(x, y, w, h, "copia da propria tela"); }
        else if (bg_blit(v, x, y, w, h, s, sx, sy, rop)) r = TRUE;
        else if (mimg_blit(v, x, y, w, h, s, sx, sy, rop)) r = TRUE;
        else if (g_k == 1.0 || !s) r = r_BitBlt(v, KX(x), KX(y), KX(x + w) - KX(x), KX(y + h) - KX(y), s, sx, sy, rop);
        else { stretch_mode(v, rop); r = StretchBlt(v, KX(x), KX(y), KX(x + w) - KX(x), KX(y + h) - KX(y), s, sx, sy, w, h, rop); }
        vclip_end(v, cl);
        touched(); return r;
    }
    bg_forget(d);
    if (sg) {   // o jogo lendo da tela: reduz da tela virtual
        HDC v = vdc();
        if (g_k == 1.0) return r_BitBlt(d, x, y, w, h, v, sx, sy, rop);
        stretch_mode(d, rop);
        return StretchBlt(d, x, y, w, h, v, KX(sx), KX(sy), KX(sx + w) - KX(sx), KX(sy + h) - KX(sy), rop);
    }
    return r_BitBlt(d, x, y, w, h, s, sx, sy, rop);
}
static int WINAPI h_StretchDIBits(HDC d, int x, int y, int w, int h, int sx, int sy, int sw, int sh, const VOID *bits, const BITMAPINFO *bi, UINT u, DWORD rop) {
    if (gdi_redirect(d)) {
        HDC v = vdc(); stretch_mode(v, rop); int cl = vclip_begin(d, v); bg_fullcover(x, y, w, h, "StretchDIBits");
        int r = r_StretchDIBits(v, KX(x), KX(y), KX(x + w) - KX(x), KX(y + h) - KX(y), sx, sy, sw, sh, bits, bi, u, rop);
        vclip_end(v, cl);
        touched(); return r;
    }
    return r_StretchDIBits(d, x, y, w, h, sx, sy, sw, sh, bits, bi, u, rop);
}
static int WINAPI h_FillRect(HDC d, const RECT *rc, HBRUSH b) {
    if (!gdi_redirect(d)) bg_forget(d);
    if (gdi_redirect(d) && rc) { HDC v = vdc(); int cl = vclip_begin(d, v); bg_fullcover(rc->left, rc->top, rc->right - rc->left, rc->bottom - rc->top, "FillRect"); RECT r2 = { KX(rc->left), KX(rc->top), KX(rc->right), KX(rc->bottom) }; int r = r_FillRect(v, &r2, b); vclip_end(v, cl); touched(); return r; }
    return r_FillRect(d, rc, b);
}
// Nomes embaixo dos ícones dos menus: o jogo centraliza cada nome sob o ícone, na largura exata do texto. Em
// português alguns ficam mais largos que o espaço ("Carregar Jogo" entra em "Configuração"); esses são
// desenhados um pouco mais estreitos, centralizados no mesmo lugar (sempre dentro do retângulo original, que é
// o que o jogo redesenha quando o mouse passa por cima).
static double label_squeeze(HDC d, LPCSTR t, int n, const RECT *rc) {
    BYTE *m = fe_menu();
    if (!m || !t || !rc) return 1.0;
    int len = n < 0 ? (int)strlen(t) : n;
    struct { RECT r; } lab[64]; int nl = 0, me = -1;
    for (int pn = 0; m && pn < 16 && !IsBadReadPtr(m, 0x20); pn++, m = *(BYTE **)(m + 0x18)) {
        BYTE *it = *(BYTE **)(m + 8);
        for (int k = 0; it && k < 96 && nl < 64 && !IsBadReadPtr(it, 0x118); k++, it = *(BYTE **)(it + 0x110)) {
            if (*(int *)(it + 0x6c) != 4) continue;              // só itens de imagem com nome embaixo
            const char *tx = (const char *)(it + 0x2c); int tl = 0;
            while (tl < 64 && tx[tl]) tl++;
            if (!tl || tl >= 64) continue;
            SIZE sz; if (!GetTextExtentPoint32A(d, tx, tl, &sz) || sz.cx <= 0) continue;
            int x = *(int *)(it + 0x70), y = *(int *)(it + 0x74), w = *(int *)(it + 0x78), h = *(int *)(it + 0x7c);
            RECT r = { x + w / 2 - sz.cx / 2, y + h, x + w / 2 - sz.cx / 2 + sz.cx, y + h + sz.cy };
            // enquanto o nome é desenhado o jogo soma a altura do texto à do item: o próprio usa o retângulo recebido
            if (me < 0 && r.left == rc->left && r.right == rc->right && !strncmp(tx, t, len < tl ? len : tl)) { me = nl; r = *rc; }
            lab[nl++].r = r;
        }
    }
    if (me < 0) return 1.0;
    const RECT *a = &lab[me].r; double fct = 1.0;
    for (int i = 0; i < nl; i++) {
        if (i == me) continue;
        const RECT *b = &lab[i].r;
        if (a->top >= b->bottom || b->top >= a->bottom || a->left >= b->right || b->left >= a->right) continue;   // não encostam
        double ca = (a->left + a->right) / 2.0, cb = (b->left + b->right) / 2.0, half = ((a->right - a->left) + (b->right - b->left)) / 2.0;
        double need = (fabs(cb - ca) - 6.0) / half;
        if (need < fct) fct = need;
    }
    return fct < 0.7 ? 0.7 : fct;
}
static struct { HFONT src; double k, f; HFONT dst; } g_cf[16]; static int g_cfn;
static HFONT condensed_font(HFONT f, double fct) {       // fonte já ampliada, só mais estreita
    for (int i = 0; i < g_cfn; i++) if (g_cf[i].src == f && g_cf[i].k == g_k && g_cf[i].f == fct) return g_cf[i].dst;
    LOGFONTA lf; if (!GetObjectA(f, sizeof lf, &lf)) return NULL;
    HDC v = vdc(); HGDIOBJ o = r_SelectObject(v, f); TEXTMETRICA tm; GetTextMetricsA(v, &tm); r_SelectObject(v, o);
    lf.lfWidth = (LONG)floor(tm.tmAveCharWidth * fct + 0.5); if (lf.lfWidth < 1) lf.lfWidth = 1;
    HFONT nf = CreateFontIndirectA(&lf); if (!nf) return NULL;
    int slot = g_cfn < 16 ? g_cfn++ : 0;
    if (g_cfn == 16 && slot == 0 && g_cf[0].dst) DeleteObject(g_cf[0].dst);
    g_cf[slot].src = f; g_cf[slot].k = g_k; g_cf[slot].f = fct; g_cf[slot].dst = nf;
    return nf;
}
// linha de uma lista (item tipo 7, como a dos jogos salvos): o jogo apaga cada linha antes de escrever, por cima do que
// a de cima passou da altura dela; a fonte nova tem de caber na linha (menu_fit_row)
static int in_list_item(const RECT *rc) {
    BYTE *m = fe_menu();
    for (int pn = 0; m && pn < 16 && !IsBadReadPtr(m, 0x20); pn++, m = *(BYTE **)(m + 0x18)) {
        BYTE *it = *(BYTE **)(m + 8);
        for (int k = 0; it && k < 96 && !IsBadReadPtr(it, 0x118); k++, it = *(BYTE **)(it + 0x110)) {
            if (*(int *)(it + 0x6c) != 7) continue;
            int x = *(int *)(it + 0x70), y = *(int *)(it + 0x74), w = *(int *)(it + 0x78), h = *(int *)(it + 0x7c);
            if (rc->left >= x && rc->right <= x + w + 1 && rc->top >= y && rc->bottom <= y + h + 1) return 1;
        }
    }
    return 0;
}
static HFONT fit_font(HFONT f, double s) {              // fonte já ampliada, menor por igual (altura e largura)
    for (int i = 0; i < g_ffn; i++) if (g_ff[i].src == f && g_ff[i].k == g_k && fabs(g_ff[i].s - s) < 1e-3) return g_ff[i].dst;
    LOGFONTA lf; if (!GetObjectA(f, sizeof lf, &lf)) return NULL;
    lf.lfHeight = (LONG)floor(lf.lfHeight * s + (lf.lfHeight < 0 ? -0.5 : 0.5)); lf.lfWidth = (LONG)floor(lf.lfWidth * s + 0.5);
    if (!lf.lfHeight) return NULL;
    HFONT nf = CreateFontIndirectA(&lf); if (!nf) return NULL;
    int slot = g_ffn < 8 ? g_ffn++ : 0;
    if (g_ffn == 8 && slot == 0 && g_ff[0].dst) DeleteObject(g_ff[0].dst);
    g_ff[slot].src = f; g_ff[slot].k = g_k; g_ff[slot].s = s; g_ff[slot].dst = nf;
    return nf;
}
static int WINAPI h_DrawTextA(HDC d, LPCSTR t, int n, LPRECT rc, UINT f) {
    if (!(f & DT_CALCRECT) && !gdi_redirect(d)) bg_forget(d);
    if (gdi_redirect(d) && rc && !(f & DT_CALCRECT)) l16_capture(d, t, n, rc);   // linhas da lista de jogos salvos
    if (gdi_redirect(d) && rc && !(f & DT_CALCRECT)) c16_capture(d, t, n, rc);   // teclas e aviso da tela de Controles
    if (gdi_redirect(d) && rc && !(f & DT_CALCRECT)) {
        HDC v = vdc();
        RECT r2 = { KX(rc->left), KX(rc->top), KX(rc->right), KX(rc->bottom) };
        HFONT vf = (HFONT)GetCurrentObject(v, OBJ_FONT), ff = NULL; int dyl = 0;
        char tb[28] = ""; { int tl = !t ? 0 : n < 0 ? (int)strlen(t) : n; if (tl > 24) tl = 24; if (tl > 0) memcpy(tb, t, (size_t)tl); tb[tl > 0 ? tl : 0] = 0; }   // para o log
        for (int i = 0; i < g_fcn; i++) if (g_fc[i].dst == vf) {       // Lilita: topo das letras onde o jogo esperava
            int m = (f & DT_SINGLELINE) ? ((f & DT_VCENTER) ? MN_DT_VCENTER : (f & DT_BOTTOM) ? MN_DT_BOTTOM : MN_DT_TOP) : MN_DT_TOP;   // VCENTER vence
            dyl = g_fc[i].dy[m];
            long rh = rc->bottom - rc->top;
            if (m == MN_DT_TOP && !(f & (DT_WORDBREAK | DT_SINGLELINE)) && rh >= 12 && rh <= 40 && g_fc[i].inkb > g_fc[i].cap &&
                in_list_item(rc)) {                                            // linha de lista: cabe na linha
                float fdy, sc; menu_fit_row((float)(r2.bottom - r2.top), g_fc[i].cap, g_fc[i].inkb, &fdy, &sc);
                if (sc < 0.999f) ff = fit_font(vf, sc);
                if (sc >= 0.999f || ff) dyl = (int)floorf(fdy + 0.5f);       // sem a fonte menor: fica como as outras
                static int nl; if (nl++ < 4) logf_("menu: linha de lista '%.20s' cabe na altura %ld px (desce %d, tamanho %.0f%%)", tb, (long)(r2.bottom - r2.top), dyl, sc * 100);
            }
            r2.top += dyl; r2.bottom += dyl; break;
        }
        if (cfg.debug) {                                 // diagnóstico: retângulo, alinhamento e recorte de cada texto (uma vez)
            static unsigned seen[96]; static int ns; unsigned h = 5381;
            for (int k = 0; t && k < 24 && (n < 0 ? t[k] : k < n); k++) h = h * 33 + (unsigned char)t[k];
            h ^= (unsigned)(rc->bottom - rc->top) << 20;
            int k = 0; while (k < ns && seen[k] != h) k++;
            if (k == ns && ns < 96) {
                seen[ns++] = h; TEXTMETRICA tm = { 0 }; GetTextMetricsA(v, &tm);
                logf_("texto '%.24s' ret %ld,%ld-%ld,%ld (alt %ld) flags %04x desce %d | celula %ld px, recorte %s %ld,%ld-%ld,%ld",
                      tb, (long)rc->left, (long)rc->top, (long)rc->right, (long)rc->bottom, (long)(rc->bottom - rc->top), f, dyl,
                      (long)tm.tmHeight, g_paint_dc == d ? "pintura" : "nenhum", (long)g_paint_rc.left, (long)g_paint_rc.top,
                      (long)g_paint_rc.right, (long)g_paint_rc.bottom);
            }
        }
        int cl = vclip_begin(d, v);
        HGDIOBJ fo = ff ? r_SelectObject(v, ff) : NULL;
        double sq = (f & (DT_CENTER | DT_RIGHT | DT_WORDBREAK)) ? 1.0 : label_squeeze(d, t, n, rc);
        HFONT cf = sq < 0.999 ? condensed_font((HFONT)GetCurrentObject(v, OBJ_FONT), sq) : NULL;
        if (cf) {
            static int nl; if (nl++ < 8) logf_("menu: nome '%.24s' estreitado para %.0f%% (encostava no vizinho)", t, sq * 100);
            HGDIOBJ o = r_SelectObject(v, cf); r_DrawTextA(v, t, n, &r2, f | DT_CENTER); r_SelectObject(v, o);
        } else r_DrawTextA(v, t, n, &r2, f);
        if (fo) r_SelectObject(v, fo);
        vclip_end(v, cl);
        touched();
        RECT m = *rc; return r_DrawTextA(d, t, n, &m, f | DT_CALCRECT);   // altura em unidades do jogo
    }
    return r_DrawTextA(d, t, n, rc, f);
}
// estado do DC (fonte, cores, alinhamento) é espelhado na tela virtual; a fonte vai no tamanho ampliado
static HGDIOBJ WINAPI h_SelectObject(HDC d, HGDIOBJ o) {
    HGDIOBJ r = r_SelectObject(d, o);
    if (gdi_redirect(d) && o) {
        DWORD t = GetObjectType(o);
        if (t == OBJ_FONT) r_SelectObject(vdc(), scaled_font((HFONT)o));
        else if (t == OBJ_BRUSH || t == OBJ_PEN) r_SelectObject(vdc(), o);
    }
    return r;
}
static COLORREF WINAPI h_SetBkColor(HDC d, COLORREF c) { if (gdi_redirect(d)) r_SetBkColor(vdc(), c); return r_SetBkColor(d, c); }
static COLORREF WINAPI h_SetTextColor(HDC d, COLORREF c) { if (gdi_redirect(d)) r_SetTextColor(vdc(), c); return r_SetTextColor(d, c); }
static int WINAPI h_SetBkMode(HDC d, int m) { if (gdi_redirect(d)) r_SetBkMode(vdc(), m); return r_SetBkMode(d, m); }
static UINT WINAPI h_SetTextAlign(HDC d, UINT a) { if (gdi_redirect(d)) r_SetTextAlign(vdc(), a); return r_SetTextAlign(d, a); }
static int WINAPI h_ReleaseDC(HWND w, HDC d) { if (is_game_wnd(w) && g_dirty) present_2d(1); return r_ReleaseDC(w, d); }
static HDC WINAPI h_BeginPaint(HWND w, LPPAINTSTRUCT ps) {
    HDC d = r_BeginPaint(w, ps);
    if (d && ps && is_game_wnd(w)) { g_paint_dc = d; g_paint_rc = ps->rcPaint; }
    return d;
}
static BOOL WINAPI h_EndPaint(HWND w, const PAINTSTRUCT *ps) { if (is_game_wnd(w)) { g_paint_dc = NULL; present_2d(1); } return r_EndPaint(w, ps); }
// ---------------------------------------------------------------- menus 2D do início (GDI): itens clicáveis
// Menu atual: [0x63972c] = índice; descritor em [0x639324 + 36*índice]: +0x04 nº de itens, +0x08 primeiro item,
// +0x10 item sob o mouse. Item: +0x2c texto, +0x6c tipo, +0x70/+0x74 x,y, +0x78/+0x7c largura/altura (640x480),
// +0x110 próximo.
static BYTE *fe_menu(void) {
    if (g_gl_on) return NULL;                                  // em jogo (OpenGL na janela)
    int idx = *(volatile int *)0x63972c;
    if (idx < 0 || idx > 64) return NULL;
    BYTE *d = *(BYTE **)(0x639324 + 36 * idx);
    if (!d || IsBadReadPtr(d, 0x20)) return NULL;
    return d;
}
static void fe_dump(void) {
    static int last_idx = -1; static BYTE *last_d; static DWORD last_t;
    static int ls = -99, li = -99; static void *lp = (void *)1;
    int st = *(volatile int *)0x4d0800, ii = *(volatile int *)0x63972c;
    void *pp = (ii >= 0 && ii <= 64) ? *(void **)(0x639324 + 36 * ii) : NULL;
    if (st != ls || ii != li || pp != lp) { ls = st; li = ii; lp = pp; logf_("frontend: estado %d menu %d descritor %p ocupado %d", st, ii, pp, *(volatile int *)0x639730); }
    BYTE *d = fe_menu();
    int idx = *(volatile int *)0x63972c;
    if (!d) { last_d = NULL; return; }
    if (d == last_d && idx == last_idx && GetTickCount() - last_t < 3000) return;
    if (d == last_d && idx == last_idx) { last_t = GetTickCount(); return; }
    last_d = d; last_idx = idx; last_t = GetTickCount();
    for (int pn = 0; d && pn < 8 && !IsBadReadPtr(d, 0x20); pn++, d = *(BYTE **)(d + 0x18)) {
    logf_("menu %d painel %d: descritor %p n=%d itens %p hover %p ocupado=%d", idx, pn, (void *)d, *(int *)(d + 4), *(void **)(d + 8), *(void **)(d + 0x10), *(volatile int *)0x639730);
    BYTE *it = *(BYTE **)(d + 8);
    for (int k = 0; it && k < 64 && !IsBadReadPtr(it, 0x118); k++, it = *(BYTE **)(it + 0x110)) {
        if (*(int *)(it + 0x6c) == 7) {
            char hx[1200]; int o = 0;
            for (int q = 0; q < 0x118 / 4 && o < 1150; q++) o += snprintf(hx + o, sizeof hx - o, "%s%x", q % 8 ? " " : (q ? " | " : ""), (unsigned)((DWORD *)it)[q]);
            logf_("  lista %p: %s", (void *)it, hx);
        }
        char txt[40]; int j = 0;
        for (; j < 39 && it[0x2c + j] >= 32 && it[0x2c + j] < 255; j++) txt[j] = (char)it[0x2c + j];
        txt[j] = 0;
        logf_("  item %d %p tipo %d ret %d,%d %dx%d +24=%d +88=%d +ac=%d cb=%p e8=%p '%s'", k, (void *)it, *(int *)(it + 0x6c),
              *(int *)(it + 0x70), *(int *)(it + 0x74), *(int *)(it + 0x78), *(int *)(it + 0x7c), *(int *)(it + 0x24),
              *(int *)(it + 0x88), *(int *)(it + 0xac), *(void **)(it + 0x8c), *(void **)(it + 0xe8), txt);
    }
    }
}
static void fe_pad(void);
static BOOL WINAPI h_PeekMessageA(LPMSG m, HWND w, UINT a, UINT b, UINT f) {
    if (cfg.debug) fe_dump();
    if (cfg.xinput && cfg.menu_pad) fe_pad();
    if (g_dirty) present_2d(0);
    else if (g_fill_pending && GetTickCount() - g_ftime >= 120) present_2d(1);   // atualiza o fundo das laterais
    return r_PeekMessageA(m, w, a, b, f);
}

// ---------------------------------------------------------------- controle XInput -> teclas do jogo
typedef struct { WORD wButtons; BYTE bLeftTrigger, bRightTrigger; SHORT sThumbLX, sThumbLY, sThumbRX, sThumbRY; } XPAD;
typedef struct { DWORD dwPacketNumber; XPAD Gamepad; } XSTATE;
typedef DWORD (WINAPI *PFN_XGetState)(DWORD, XSTATE *);
static PFN_XGetState x_GetState;
enum { XB_UP = 1, XB_DOWN = 2, XB_LEFT = 4, XB_RIGHT = 8, XB_START = 0x10, XB_BACK = 0x20, XB_LS = 0x40, XB_RS = 0x80,
       XB_LB = 0x100, XB_RB = 0x200, XB_A = 0x1000, XB_B = 0x2000, XB_X = 0x4000, XB_Y = 0x8000 };

// ordem das 12 ações do jogador 1 em config.pc (offset 0x4c), conferida com o readme:
enum { K_UP, K_DOWN, K_RIGHT, K_LEFT, K_FRIEND, K_CAML, K_CAMSW, K_CAMR, K_ACTION, K_EARS, K_JUMP, K_KICK, K_COUNT };
static BYTE g_vk[K_COUNT] = { VK_UP, VK_DOWN, VK_RIGHT, VK_LEFT, 'E', 'Q', 'R', 'W', 'A', 'S', 'D', 'F' };
static BYTE g_padkeys[256];   // por código virtual (GetKeyboardState)
static BYTE g_paddik[256];    // por código DirectInput (DIK), que é o que o jogo lê nas fases e menus
static BYTE g_dik[K_COUNT] = { 0xC8, 0xD0, 0xCD, 0xCB, 0x12, 0x10, 0x13, 0x11, 0x1E, 0x1F, 0x20, 0x21 };

static BYTE sc_to_vk(DWORD sc) {
    switch (sc) {
    case 0x148: return VK_UP;    case 0x150: return VK_DOWN; case 0x14b: return VK_LEFT; case 0x14d: return VK_RIGHT;
    case 0x147: return VK_HOME;  case 0x14f: return VK_END;  case 0x149: return VK_PRIOR; case 0x151: return VK_NEXT;
    case 0x152: return VK_INSERT; case 0x153: return VK_DELETE; case 0x11d: return VK_RCONTROL; case 0x138: return VK_RMENU;
    case 0x11c: return VK_RETURN; case 0x135: return VK_DIVIDE;
    case 0x48: return VK_NUMPAD8; case 0x4c: return VK_NUMPAD5; case 0x4b: return VK_NUMPAD4; case 0x4d: return VK_NUMPAD6;
    case 0x50: return VK_NUMPAD2; case 0x47: return VK_NUMPAD7; case 0x49: return VK_NUMPAD9; case 0x4f: return VK_NUMPAD1; case 0x51: return VK_NUMPAD3;
    }
    if (sc < 0x100) return (BYTE)MapVirtualKeyA(sc, 3 /* MAPVK_VSC_TO_VK_EX */);
    return 0;
}

static void load_keymap(void) {
    char path[MAX_PATH]; snprintf(path, sizeof path, "%s\\config.pc", g_dir);
    FILE *f = fopen(path, "rb");
    if (!f) { logf_("config.pc nao encontrado, usando teclas padrao"); return; }
    DWORD sc[K_COUNT];
    if (fseek(f, 0x4c, SEEK_SET) == 0 && fread(sc, 4, K_COUNT, f) == K_COUNT) {
        for (int i = 0; i < K_COUNT; i++) {
            BYTE v = sc_to_vk(sc[i]); if (v) g_vk[i] = v;
            if (sc[i] && sc[i] < 0x200) g_dik[i] = (BYTE)(sc[i] >= 0x100 ? ((sc[i] & 0x7F) | 0x80) : sc[i]);
        }
        logf_("teclas do jogador 1 (vk): cima %02x baixo %02x dir %02x esq %02x amigo %02x camE %02x camTroca %02x camD %02x acao %02x orelhas %02x pulo %02x chute %02x",
              g_vk[0], g_vk[1], g_vk[2], g_vk[3], g_vk[4], g_vk[5], g_vk[6], g_vk[7], g_vk[8], g_vk[9], g_vk[10], g_vk[11]);
    }
    fclose(f);
}

static int game_has_focus(void) {
    HWND fg = GetForegroundWindow(); DWORD pid = 0;
    if (fg) GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

static void init_xinput(void);
static volatile int g_sim_pad;                  // debug F8: 0 = controle real, 1 = finge desconectado, 2 = finge conectado
static void poll_pad(void) {
    static int xi_init;
    if (!xi_init) { xi_init = 1; init_xinput(); }
    static DWORD last_tick, last_ok_log;
    static int have_pad = -1;
    DWORD now = GetTickCount();
    if (now - last_tick < 4) return;  // GetKeyboardState pode ser chamado várias vezes por quadro
    last_tick = now;
    memset(g_padkeys, 0, sizeof g_padkeys); memset(g_paddik, 0, sizeof g_paddik);
    if (!x_GetState || !cfg.xinput) return;
    XSTATE st; int got = -1;
    for (DWORD i = 0; i < 4 && got < 0; i++) if (x_GetState(i, &st) == 0) got = (int)i;
    if (g_sim_pad == 1) got = -1;                   // debug F8: finge que o controle foi desconectado
    int shown = g_sim_pad == 2 || got >= 0;         // debug F8: finge que há controle (só para os ícones)
    if (shown != (have_pad == 1)) { have_pad = shown; g_pad_on = have_pad; logf_(have_pad ? "controle XInput conectado (porta %d)" : "controle XInput desconectado", got); }
    (void)last_ok_log;
    if (got < 0 || !game_has_focus()) return;
    XPAD *p = &st.Gamepad;
    WORD b = p->wButtons;
    if (cfg.swap_ab) { WORD a = b & XB_A, bb = b & XB_B; b &= ~(XB_A | XB_B); if (a) b |= XB_B; if (bb) b |= XB_A; }
    int dz = 32767 * cfg.deadzone / 100;
    double lx = p->sThumbLX, ly = p->sThumbLY, mag = sqrt(lx * lx + ly * ly);
    int up = 0, down = 0, left = 0, right = 0;
    if (mag > dz) {  // 8 direções com setores de 45°
        double a = atan2(ly, lx) * 180.0 / 3.14159265358979;
        if (a > 22.5 && a < 157.5) up = 1;
        if (a < -22.5 && a > -157.5) down = 1;
        if (a > 112.5 || a < -112.5) left = 1;
        if (a < 67.5 && a > -67.5) right = 1;
    }
    if (b & XB_UP) up = 1;
    if (b & XB_DOWN) down = 1;
    if (b & XB_LEFT) left = 1;
    if (b & XB_RIGHT) right = 1;
    BYTE *k = g_padkeys, *d = g_paddik;
#define PRESS(vk, dik) do { k[(vk)] = 0x80; d[(dik)] = 0x80; } while (0)
    if (up)    { PRESS(g_vk[K_UP], g_dik[K_UP]);       PRESS(VK_UP, 0xC8); }
    if (down)  { PRESS(g_vk[K_DOWN], g_dik[K_DOWN]);   PRESS(VK_DOWN, 0xD0); }
    if (left)  { PRESS(g_vk[K_LEFT], g_dik[K_LEFT]);   PRESS(VK_LEFT, 0xCB); }
    if (right) { PRESS(g_vk[K_RIGHT], g_dik[K_RIGHT]); PRESS(VK_RIGHT, 0xCD); }
    if (b & XB_A) { PRESS(g_vk[K_JUMP], g_dik[K_JUMP]); if (cfg.a_enter) PRESS(VK_RETURN, 0x1C); }
    if (b & XB_X) PRESS(g_vk[K_KICK], g_dik[K_KICK]);
    if (b & XB_B) PRESS(g_vk[K_EARS], g_dik[K_EARS]);
    if (b & XB_Y) PRESS(g_vk[K_ACTION], g_dik[K_ACTION]);
    if (b & XB_LB) PRESS(g_vk[K_FRIEND], g_dik[K_FRIEND]);
    if (b & XB_RB) PRESS(g_vk[K_CAMSW], g_dik[K_CAMSW]);
    if (b & XB_START) PRESS(VK_ESCAPE, 0x01);          // menu / pausa
    if (b & XB_BACK) PRESS(VK_F4, 0x3E);               // "F4 menu anterior"
    if ((b & XB_B) && pad_menu_back(now, g_f4_prompt_tick)) {   // com "menu anterior" na tela, B também volta
        PRESS(VK_F4, 0x3E);
        static int nl; if (nl++ < 5) logf_("controle: B volta ao menu anterior (F4)");
    }
    int caml = 0, camr = 0;
    {   // gatilhos: LT/RT (invert_camera_triggers troca o lado)
        int lt = p->bLeftTrigger > 60, rt = p->bRightTrigger > 60;
        if (cfg.inv_trig) { int t = lt; lt = rt; rt = t; }
        caml |= lt; camr |= rt;
    }
    if (cfg.cam_stick) {   // analógico direito (invert_camera_stick troca o lado)
        int sl = p->sThumbRX < -16000, sr = p->sThumbRX > 16000;
        if (cfg.inv_stick) { int t = sl; sl = sr; sr = t; }
        caml |= sl; camr |= sr;
    }
    if (b & XB_RS) caml = camr = 1;   // visão em primeira pessoa = as duas teclas de câmera
    if (caml) PRESS(g_vk[K_CAML], g_dik[K_CAML]);
    if (camr) PRESS(g_vk[K_CAMR], g_dik[K_CAMR]);
#undef PRESS
    static WORD lastb; if (b != lastb) { lastb = b; static int nb; if (nb++ < 30) logf_("controle: botoes %04x LX %d LY %d", b, p->sThumbLX, p->sThumbLY); }
}

typedef BOOL (WINAPI *PFN_GKS)(PBYTE);
typedef SHORT (WINAPI *PFN_GAKS)(int);
static PFN_GKS r_GetKeyboardState;
static PFN_GAKS r_GetAsyncKeyState;

static BOOL WINAPI h_GetKeyboardState(PBYTE keys) {
    BOOL r = r_GetKeyboardState(keys);
    if (r && cfg.xinput) { poll_pad(); for (int i = 0; i < 256; i++) keys[i] |= g_padkeys[i]; }
    return r;
}
static SHORT WINAPI h_GetAsyncKeyState(int vk) {
    SHORT r = r_GetAsyncKeyState(vk);
    if (cfg.xinput && vk >= 0 && vk < 256) { poll_pad(); if (g_padkeys[vk]) r |= (SHORT)0x8000; }
    return r;
}

static void init_xinput(void) {
    const char *names[] = { "xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll" };
    for (int i = 0; i < 3 && !x_GetState; i++) {
        HMODULE m = LoadLibraryA(names[i]);
        if (m) { x_GetState = (PFN_XGetState)GetProcAddress(m, "XInputGetState"); if (x_GetState) logf_("XInput: %s", names[i]); }
    }
    if (!x_GetState) logf_("XInput indisponivel");
}

// ---------------------------------------------------------------- controle nos menus 2D do início
// Os menus do início (GDI) só respondem ao mouse: o jogo ignora o teclado ali. Com o controle, o direcional ou o
// analógico pula entre os itens do menu atual (o cursor vai para o centro do item e o jogo realça o item como faria
// com o mouse), A/Start clica e B clica em "Voltar". Itens: todos os painéis do menu atual (+0x18), tipos texto
// clicável (0), caixa de marcar (1), imagem (4) e as linhas visíveis da lista de jogos salvos (7); teclas a
// redefinir (5) ficam de fora, porque pedem uma tecla do teclado.
typedef struct { BYTE *it; int row, x, y, w, h; } FEITEM;
static int fe_collect(BYTE *d, FEITEM *o, int max) {
    int n = 0;
    for (int pn = 0; d && pn < 16 && !IsBadReadPtr(d, 0x20); pn++, d = *(BYTE **)(d + 0x18)) {
        BYTE *it = *(BYTE **)(d + 8);
        for (int k = 0; it && k < 96 && n < max && !IsBadReadPtr(it, 0x118); k++, it = *(BYTE **)(it + 0x110)) {
            int ty = *(int *)(it + 0x6c), x = *(int *)(it + 0x70), y = *(int *)(it + 0x74), w = *(int *)(it + 0x78), h = *(int *)(it + 0x7c);
            if (!*(int *)(it + 0xac) || w <= 0 || h <= 0 || x < 0 || y < 0 || x >= 640 || y >= 480) continue;
            if (ty == 7) {                                  // lista: uma entrada por linha visível (22 pixels)
                int cnt = *(volatile int *)0x4d226c, top = *(int *)(it + 0xec);
                if (top < 0) top = 0;
                for (int r = 0; top + r < cnt && (r + 1) * 22 <= h && n < max; r++)
                    o[n++] = (FEITEM){ it, top + r, x + 10, y + r * 22, w - 20, 22 };
            } else if (ty == 0 || ty == 1 || ty == 4) o[n++] = (FEITEM){ it, -1, x, y, w, h };
        }
    }
    return n;
}
// ---------------------------------------------------------------- menu principal em 16:9 (pacote hd\menu16x9)
// tools/hd_menu/menu16x9.py faz, a partir de uma imagem 16:9 do usuário, o fundo (com os ícones e sem os rótulos), os
// ícones recortados, o brilho de cada um, os rótulos normal e realçado e o layout.ini. Com o menu principal na tela
// (os itens de imagem com esses nomes), a janela inteira sai daqui; o jogo continua com os itens dele: o mouse e o
// controle são traduzidos da área de cada item na imagem para o centro do item no jogo.
// Um pacote por tela desse tipo (ícones com nome): o menu principal e a Configuração. Vale o pacote cujos itens são
// os únicos clicáveis visíveis da tela (m16_pick); cada um guarda as imagens já no tamanho da janela.
typedef struct {
    const char *dir;                                    // pasta em bin\hd
    M16_LAYOUT L; int state;                            // 0 = não lido, 1 = pronto, -1 = sem pacote
    M16_IMG src[1 + 4 * M16_ITEMS];                     // 0 = fundo; 1+4i: ícone, brilho, rótulo, rótulo realçado
    struct { int W, H; M16_FIT f; M16_IMG base, img[4 * M16_ITEMS]; int pos[4 * M16_ITEMS][2]; } c;
} M16_PACK;
enum { M16_PACKS = 2 };
static M16_PACK g_m16p[M16_PACKS] = { { .dir = "menu16x9" }, { .dir = "config16x9" } };
static int g_m16_cur;                                   // pacote da tela atual (m16_scan)
static HDC g_m16_dc; static HBITMAP g_m16_bm; static HGDIOBJ g_m16_old; static unsigned char *g_m16_bits; static int g_m16_bw, g_m16_bh;
static struct { BYTE *it; int x, y, w, h; } g_m16_map[M16_ITEMS]; static int g_m16_hover = -1;
static int m16_read(const M16_PACK *P, const char *name, unsigned char **buf, long *size) {
    char p[MAX_PATH]; snprintf(p, sizeof p, "%s\\hd\\%s\\%s", g_dir, P->dir, name);
    FILE *f = fopen(p, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *b = n > 0 ? malloc((size_t)n + 1) : NULL;
    int ok = b && fread(b, 1, (size_t)n, f) == (size_t)n; fclose(f);
    if (!ok) { free(b); return 0; }
    b[n] = 0; *buf = b; *size = n; return 1;
}
static int m16_load_pack(M16_PACK *P) {
    if (P->state) return P->state > 0;
    P->state = -1;
    if (!cfg.menu_hd) return 0;
    unsigned char *b; long n;
    if (!m16_read(P, "layout.ini", &b, &n)) return 0;
    int items = m16_parse((const char *)b, &P->L); free(b);
    if (!items) { logf_("%s: layout.ini invalido", P->dir); return 0; }
    int ok = m16_read(P, "fundo.bmp", &b, &n) && m16_bmp_any(b, n, &P->src[0]);
    if (ok) free(b);
    static const char *fmt[4] = { "icone_%d.bmp", "brilho_%d.bmp", "rotulo_%d.bmp", "rotulo_%d_hl.bmp" };
    for (int i = 0; ok && i < P->L.n; i++)
        for (int k = 0; ok && k < 4; k++) {
            char nm[32]; snprintf(nm, sizeof nm, fmt[k], i);
            ok = m16_read(P, nm, &b, &n) && m16_bmp32(b, n, &P->src[1 + 4 * i + k]);
            if (ok) free(b);
            else logf_("%s: falta %s", P->dir, nm);
        }
    if (!ok) { for (int i = 0; i < 1 + 4 * M16_ITEMS; i++) m16_free(&P->src[i]); return 0; }
    P->state = 1;
    logf_("%s: pacote com %d itens, fundo %dx%d", P->dir, P->L.n, P->L.w, P->L.h);
    return 1;
}
static int m16_load(void) {                            // algum pacote pronto?
    int any = 0;
    for (int k = 0; k < M16_PACKS; k++) any |= m16_load_pack(&g_m16p[k]);
    return any;
}
static int m16_scan(void) {                           // uma tela com pacote está na tela? (itens e realce do jogo)
    if (g_gl_on || !g_hwnd || !m16_load()) return 0;
    BYTE *d = fe_menu(); if (!d) return 0;
    enum { GMAX = 160 };
    static BYTE *its[GMAX]; static char nms[GMAX][32]; static M16_GITEM gi[GMAX]; static unsigned char hov[GMAX];
    int n = 0, map[M16_ITEMS];
    memset(g_m16_map, 0, sizeof g_m16_map); g_m16_hover = -1;
    for (int pn = 0; d && pn < 16 && !IsBadReadPtr(d, 0x20); pn++, d = *(BYTE **)(d + 0x18)) {
        BYTE *it = *(BYTE **)(d + 8), *h = *(BYTE **)(d + 0x10);
        for (int k = 0; it && k < 96 && n < GMAX && !IsBadReadPtr(it, 0x118); k++, it = *(BYTE **)(it + 0x110)) {
            memcpy(nms[n], it + 0x2c, 32);
            if (!memchr(nms[n], 0, 32)) nms[n][0] = 0;          // nome sem fim nos 32 bytes: não casa com nada
            gi[n] = (M16_GITEM){ *(int *)(it + 0x6c), *(int *)(it + 0xac) != 0, nms[n] };
            its[n] = it; hov[n] = h == it; n++;
        }
    }
    const M16_LAYOUT *packs[M16_PACKS];
    for (int k = 0; k < M16_PACKS; k++) packs[k] = g_m16p[k].state > 0 ? &g_m16p[k].L : NULL;
    int cur = m16_pick(packs, M16_PACKS, gi, n, map);
    if (cur < 0) {
        static int nl;                                          // os itens de um pacote estão lá, mas há outro clicável
        for (int k = 0; k < M16_PACKS; k++) {
            if (!packs[k]) continue;
            int named = 0;
            for (int j = 0; j < n; j++) for (int i = 0; i < packs[k]->n; i++) if (gi[j].type == 4 && !strcmp(gi[j].name, packs[k]->it[i].name)) named++;
            if (named >= packs[k]->n && nl++ < 5) logf_("%s: menu com os itens do pacote e outro item clicavel visivel (%d itens): desenho normal", g_m16p[k].dir, n);
        }
        return 0;
    }
    g_m16_cur = cur;
    for (int i = 0; i < g_m16p[cur].L.n; i++) {
        BYTE *it = its[map[i]];
        g_m16_map[i].it = it; g_m16_map[i].x = *(int *)(it + 0x70); g_m16_map[i].y = *(int *)(it + 0x74);
        g_m16_map[i].w = *(int *)(it + 0x78); g_m16_map[i].h = *(int *)(it + 0x7c);
        if (hov[map[i]]) g_m16_hover = i;
    }
    return 1;
}
static void m16_uncache(M16_PACK *P) {
    m16_free(&P->c.base);
    for (int i = 0; i < 4 * M16_ITEMS; i++) m16_free(&P->c.img[i]);
    P->c.W = P->c.H = 0;
}
static int m16_scaled(const M16_IMG *s, double k, M16_IMG *d) {
    d->w = (int)(s->w * k + 0.5); d->h = (int)(s->h * k + 0.5);
    if (d->w < 1) d->w = 1;
    if (d->h < 1) d->h = 1;
    if (!(d->px = malloc((size_t)d->w * d->h * 4))) return 0;
    m16_scale(s, d); return 1;
}
static int m16_cache(int W, int H) {                  // tudo já no tamanho da janela (uma vez por tamanho)
    M16_PACK *P = &g_m16p[g_m16_cur];
    if (P->c.W == W && P->c.H == H && P->c.base.px) return 1;
    m16_uncache(P);
    M16_FIT f = m16_fit(P->L.w, P->L.h, W, H); double s = f.s;
    M16_IMG pl; if (!m16_scaled(&P->src[0], s, &pl)) return 0;
    P->c.base.w = W; P->c.base.h = H;
    if (!(P->c.base.px = calloc((size_t)W * H, 4))) { m16_free(&pl); return 0; }
    for (int i = 0; i < W * H; i++) P->c.base.px[i * 4 + 3] = 255;
    m16_over(&P->c.base, &pl, f.ox, f.oy); m16_free(&pl);
    for (int i = 0; i < P->L.n; i++) {
        const M16_ITEM *it = &P->L.it[i];
        int px[4][2] = { { it->icon_x, it->icon_y }, { it->glow_x, it->glow_y }, { it->lbl_x, it->lbl_y }, { it->hl_x, it->hl_y } };
        for (int k = 0; k < 4; k++) {
            const M16_IMG *src = &P->src[1 + 4 * i + k];
            double kk = k == 0 ? s * 1.06 : s;        // ícone realçado: 6% maior, no mesmo centro
            if (!m16_scaled(src, kk, &P->c.img[4 * i + k])) { m16_uncache(P); return 0; }
            double cx = px[k][0] + src->w / 2.0, cy = px[k][1] + src->h / 2.0;
            P->c.pos[4 * i + k][0] = f.ox + (int)(cx * s - P->c.img[4 * i + k].w / 2.0 + 0.5);
            P->c.pos[4 * i + k][1] = f.oy + (int)(cy * s - P->c.img[4 * i + k].h / 2.0 + 0.5);
        }
    }
    P->c.W = W; P->c.H = H; P->c.f = f;
    logf_("%s: imagens prontas para %dx%d (escala %.3f)", P->dir, W, H, s);
    return 1;
}
static int m16_present(HDC dc) {
    if (!m16_scan() || g_winw <= 0 || g_winh <= 0 || !m16_cache(g_winw, g_winh)) return 0;
    M16_PACK *P = &g_m16p[g_m16_cur];
    if (!g_m16_dc || g_m16_bw != g_winw || g_m16_bh != g_winh) {
        if (g_m16_dc) { SelectObject(g_m16_dc, g_m16_old); DeleteObject(g_m16_bm); DeleteDC(g_m16_dc); g_m16_dc = NULL; }
        BITMAPINFO bi; memset(&bi, 0, sizeof bi);
        bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = g_winw; bi.bmiHeader.biHeight = -g_winh;
        bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
        HDC scr = GetDC(NULL); g_m16_dc = CreateCompatibleDC(scr);
        g_m16_bm = CreateDIBSection(scr, &bi, DIB_RGB_COLORS, (void **)&g_m16_bits, NULL, 0); ReleaseDC(NULL, scr);
        if (!g_m16_dc || !g_m16_bm) { if (g_m16_bm) DeleteObject(g_m16_bm); if (g_m16_dc) DeleteDC(g_m16_dc); g_m16_dc = NULL; return 0; }
        g_m16_old = SelectObject(g_m16_dc, g_m16_bm); g_m16_bw = g_winw; g_m16_bh = g_winh;
    }
    M16_IMG out = { g_winw, g_winh, g_m16_bits };
    memcpy(out.px, P->c.base.px, (size_t)g_winw * g_winh * 4);
    for (int i = 0; i < P->L.n; i++) {
        if (i == g_m16_hover) {
            m16_over(&out, &P->c.img[4 * i + 1], P->c.pos[4 * i + 1][0], P->c.pos[4 * i + 1][1]);   // brilho
            m16_over(&out, &P->c.img[4 * i + 0], P->c.pos[4 * i + 0][0], P->c.pos[4 * i + 0][1]);   // ícone maior
            m16_over(&out, &P->c.img[4 * i + 3], P->c.pos[4 * i + 3][0], P->c.pos[4 * i + 3][1]);   // rótulo realçado
        } else m16_over(&out, &P->c.img[4 * i + 2], P->c.pos[4 * i + 2][0], P->c.pos[4 * i + 2][1]);
    }
    GdiFlush();
    BitBlt(dc, 0, 0, g_winw, g_winh, g_m16_dc, 0, 0, SRCCOPY);
    static int last = -2, lastp = -1;                  // troca de realce ou de tela
    if (g_m16_hover != last || g_m16_cur != lastp) { last = g_m16_hover; lastp = g_m16_cur; static int nl; if (nl++ < 24) logf_("%s: realce no item %d", P->dir, g_m16_hover); }
    return 1;
}
// ponto da janela -> ponto do jogo no menu principal: dentro da área de um item, o centro do item no jogo; fora, um
// canto vazio (nada é realçado)
static int m16_map(int *x, int *y) {
    if (!m16_scan()) return 0;
    M16_PACK *P = &g_m16p[g_m16_cur];
    M16_FIT f = m16_fit(P->L.w, P->L.h, g_winw, g_winh);
    int i = m16_hit(&P->L, f, *x, *y);
    if (i >= 0) { *x = g_m16_map[i].x + g_m16_map[i].w / 2; *y = g_m16_map[i].y + g_m16_map[i].h / 2; }
    else { *x = 4; *y = 4; }
    return 1;
}
// controle: os itens do menu principal ganham a posição da imagem (em pixels do jogo, podem sair do 640x480), para
// as setas seguirem o desenho e o cursor ir para o centro visual de cada um
// item na posição original do jogo (x, y): as telas 16:9 trocam a posição em v para a do desenho
static int fe_at(const FEITEM *v, int x, int y) { return *(int *)(v->it + 0x70) == x && *(int *)(v->it + 0x74) == y; }
static void m16_fe_fix(FEITEM *v, int n) {
    if (!m16_scan() || !g_vw || !g_vh) return;
    M16_PACK *P = &g_m16p[g_m16_cur];
    M16_FIT f = m16_fit(P->L.w, P->L.h, g_winw, g_winh);
    for (int k = 0; k < n; k++)
        for (int i = 0; i < P->L.n; i++) if (v[k].it == g_m16_map[i].it && v[k].row < 0) {
            const M16_RECT *a = &P->L.it[i].area;
            double wx0 = f.ox + a->x0 * f.s, wy0 = f.oy + a->y0 * f.s, wx1 = f.ox + a->x1 * f.s, wy1 = f.oy + a->y1 * f.s;
            v[k].x = (int)floor((wx0 - g_vx) * g_gw / g_vw); v[k].y = (int)floor((wy0 - g_vy) * g_gh / g_vh);
            v[k].w = (int)ceil((wx1 - wx0) * g_gw / g_vw); v[k].h = (int)ceil((wy1 - wy0) * g_gh / g_vh);
        }
}

// ---------------------------------------------------------------- tela de carregar 16:9 (pacote hd\carregar16x9)
// Como o menu principal: o mod desenha a tela inteira a partir do pacote e traduz mouse e controle para os itens do
// jogo. As linhas da lista são as do jogo: o texto que ele escreve em cada linha (a escolhida em branco).
enum { L16I_FUNDO, L16I_TITULO, L16I_FAIXA, L16I_CENOURA, L16I_UP, L16I_UP_OFF, L16I_DOWN, L16I_DOWN_OFF, L16I_OFF1,
       L16I_BTN, L16I_NSRC = L16I_BTN + 4 * L16_BUTTONS,   // botão k: ícone, brilho, rótulo, rótulo realçado
       L16I_FAIXA_H = L16I_NSRC, L16I_UP_H, L16I_DOWN_H, L16I_N };   // feitas no cache: linha e setas sob o cursor
static L16_LAYOUT g_l16; static int g_l16_state;        // 0 = não lido, 1 = pronto, -1 = sem pacote
static M16_IMG g_l16_src[L16I_N];
static struct { int W, H; M16_FIT f; M16_IMG base, img[L16I_N]; int cap_px; HFONT font; int asc, cap_top; } g_l16c;
static HDC g_l16_dc; static HBITMAP g_l16_bm; static HGDIOBJ g_l16_old; static unsigned char *g_l16_bits; static int g_l16_bw, g_l16_bh;
static L16_ROWSET g_l16_rows;
static struct { BYTE *it; int x, y, w, h; } g_l16_btn[L16_BUTTONS], g_l16_arr[2], g_l16_lst;
static int g_l16_hover = -1, g_l16_sup_on, g_l16_top, g_l16_count, g_l16_vis, g_l16_sel = -1, g_l16_hrow = -1, g_l16_harr = -1;
static int l16_read(const char *name, unsigned char **buf, long *size) {
    char p[MAX_PATH]; snprintf(p, sizeof p, "%s\\hd\\carregar16x9\\%s", g_dir, name);
    FILE *f = fopen(p, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *b = n > 0 ? malloc((size_t)n + 1) : NULL;
    int ok = b && fread(b, 1, (size_t)n, f) == (size_t)n; fclose(f);
    if (!ok) { free(b); return 0; }
    b[n] = 0; *buf = b; *size = n; return 1;
}
static int l16_load(void) {
    if (g_l16_state) return g_l16_state > 0;
    g_l16_state = -1;
    if (!cfg.menu_hd) return 0;
    unsigned char *b; long n;
    if (!l16_read("layout.ini", &b, &n)) return 0;
    int ok = l16_parse((const char *)b, &g_l16); free(b);
    if (!ok) { logf_("tela de carregar 16:9: layout.ini invalido"); return 0; }
    static const char *nm[L16I_BTN] = { "fundo.bmp", "titulo.bmp", "faixa.bmp", "cenoura.bmp", "seta_cima.bmp",
                                        "seta_cima_off.bmp", "seta_baixo.bmp", "seta_baixo_off.bmp", "rotulo_1_off.bmp" };
    static const char *bf[4] = { "icone_%d.bmp", "brilho_%d.bmp", "rotulo_%d.bmp", "rotulo_%d_hl.bmp" };
    for (int i = 0; ok && i < L16I_NSRC; i++) {
        char f[32];
        if (i < L16I_BTN) snprintf(f, sizeof f, "%s", nm[i]); else snprintf(f, sizeof f, bf[(i - L16I_BTN) % 4], (i - L16I_BTN) / 4);
        ok = l16_read(f, &b, &n) && (i == L16I_FUNDO ? m16_bmp_any(b, n, &g_l16_src[i]) : m16_bmp32(b, n, &g_l16_src[i]));
        if (ok) free(b); else logf_("tela de carregar 16:9: falta %s", f);
    }
    if (!ok) { for (int i = 0; i < L16I_NSRC; i++) m16_free(&g_l16_src[i]); return 0; }
    g_l16_state = 1;
    logf_("tela de carregar 16:9: pacote com %d linhas, fundo %dx%d", g_l16.row_n, g_l16.w, g_l16.h);
    return 1;
}
// item tipo 7 (lista) do menu atual que contém o retângulo rc (pixels do jogo), ou NULL
static BYTE *l16_list_at(const RECT *rc) {
    BYTE *m = fe_menu();
    for (int pn = 0; m && pn < 16 && !IsBadReadPtr(m, 0x20); pn++, m = *(BYTE **)(m + 0x18)) {
        BYTE *it = *(BYTE **)(m + 8);
        for (int k = 0; it && k < 96 && !IsBadReadPtr(it, 0x118); k++, it = *(BYTE **)(it + 0x110)) {
            if (*(int *)(it + 0x6c) != 7) continue;
            int x = *(int *)(it + 0x70), y = *(int *)(it + 0x74), w = *(int *)(it + 0x78), h = *(int *)(it + 0x7c);
            if (rc->left >= x && rc->right <= x + w + 1 && rc->top >= y && rc->bottom <= y + h + 1) return it;
        }
    }
    return NULL;
}
static void l16_capture(HDC d, LPCSTR t, int n, const RECT *rc) {
    if (!t || g_l16_state < 0 || !l16_load()) return;
    BYTE *it = l16_list_at(rc); if (!it) return;
    int y = *(int *)(it + 0x74), top = *(int *)(it + 0xec), cnt = *(volatile int *)0x4d226c;
    if (top < 0) top = 0;
    (void)d;
    l16_rows_set(&g_l16_rows, top, cnt, (rc->top - y) / 22, t, n);
}
static int l16_scan(void) {                           // a tela de carregar está na tela? (itens, lista, realce)
    if (g_gl_on || !g_hwnd || !l16_load()) return 0;
    BYTE *d = fe_menu(); if (!d) return 0;
    enum { GMAX = 160 };
    static BYTE *its[GMAX], *hov[GMAX]; static char nms[GMAX][32]; static L16_GITEM gi[GMAX];
    int n = 0;
    for (int pn = 0; d && pn < 16 && !IsBadReadPtr(d, 0x20); pn++, d = *(BYTE **)(d + 0x18)) {
        BYTE *it = *(BYTE **)(d + 8), *h = *(BYTE **)(d + 0x10);
        for (int k = 0; it && k < 96 && n < GMAX && !IsBadReadPtr(it, 0x118); k++, it = *(BYTE **)(it + 0x110)) {
            memcpy(nms[n], it + 0x2c, 32);
            if (!memchr(nms[n], 0, 32)) nms[n][0] = 0;
            gi[n] = (L16_GITEM){ *(int *)(it + 0x6c), *(int *)(it + 0xac) != 0, *(int *)(it + 0x74), nms[n] };
            its[n] = it; hov[n] = h; n++;
        }
    }
    int map[L16_BUTTONS], lst, arr[2];
    if (!l16_match(&g_l16, gi, n, map, &lst, arr)) return 0;
#define L16_SET(dst, p_) do { (dst).it = (p_); (dst).x = *(int *)((p_) + 0x70); (dst).y = *(int *)((p_) + 0x74); \
                              (dst).w = *(int *)((p_) + 0x78); (dst).h = *(int *)((p_) + 0x7c); } while (0)
    g_l16_hover = -1; g_l16_harr = -1;
    for (int k = 0; k < L16_BUTTONS; k++) { L16_SET(g_l16_btn[k], its[map[k]]); if (hov[map[k]] == its[map[k]]) g_l16_hover = k; }
    for (int k = 0; k < 2; k++) { L16_SET(g_l16_arr[k], its[arr[k]]); if (hov[arr[k]] == its[arr[k]]) g_l16_harr = k; }
    L16_SET(g_l16_lst, its[lst]);
#undef L16_SET
    g_l16_top = *(int *)(its[lst] + 0xec); if (g_l16_top < 0) g_l16_top = 0;
    g_l16_count = *(volatile int *)0x4d226c;
    g_l16_vis = g_l16_lst.h / 22;
    if (g_l16_vis > g_l16.row_n) {                     // a lista do jogo mostra mais linhas que o painel: tela normal
        static int nl; if (!nl++) logf_("tela de carregar 16:9: a lista do jogo tem %d linhas e o pacote %d: desenho normal (gere o pacote de novo)", g_l16_vis, g_l16.row_n);
        return 0;
    }
    // o item da lista guarda a linha escolhida em +0xfc e a que está sob o cursor em +0xf4 (-1 = nenhuma; log de 26/11)
    g_l16_sel = *(int *)(its[lst] + 0xfc); g_l16_hrow = *(int *)(its[lst] + 0xf4);
    return 1;
}
static void l16_uncache(void) {
    m16_free(&g_l16c.base);
    for (int i = 0; i < L16I_N; i++) m16_free(&g_l16c.img[i]);
    if (g_l16c.font) DeleteObject(g_l16c.font);
    g_l16c.font = NULL; g_l16c.W = g_l16c.H = 0;
}
static int l16_cache(int W, int H) {                  // tudo já no tamanho da janela (uma vez por tamanho)
    if (g_l16c.W == W && g_l16c.H == H && g_l16c.base.px) return 1;
    l16_uncache();
    M16_FIT f = m16_fit(g_l16.w, g_l16.h, W, H); double s = f.s;
    M16_IMG pl; if (!m16_scaled(&g_l16_src[L16I_FUNDO], s, &pl)) return 0;
    g_l16c.base.w = W; g_l16c.base.h = H;
    if (!(g_l16c.base.px = calloc((size_t)W * H, 4))) { m16_free(&pl); return 0; }
    for (int i = 0; i < W * H; i++) g_l16c.base.px[i * 4 + 3] = 255;
    m16_over(&g_l16c.base, &pl, f.ox, f.oy); m16_free(&pl);
    for (int i = 1; i < L16I_NSRC; i++) {
        double k = (i >= L16I_BTN && (i - L16I_BTN) % 4 == 0) ? s * 1.06 : s;   // ícone realçado: 6% maior
        if (!m16_scaled(&g_l16_src[i], k, &g_l16c.img[i])) { l16_uncache(); return 0; }
    }
    // linha sob o cursor: a faixa mais fraca; setas sob o cursor: acesas e 15% maiores
    if (!m16_scaled(&g_l16_src[L16I_FAIXA], s, &g_l16c.img[L16I_FAIXA_H]) || !m16_scaled(&g_l16_src[L16I_UP], s * 1.15, &g_l16c.img[L16I_UP_H]) ||
        !m16_scaled(&g_l16_src[L16I_DOWN], s * 1.15, &g_l16c.img[L16I_DOWN_H])) { l16_uncache(); return 0; }
    { M16_IMG *h = &g_l16c.img[L16I_FAIXA_H]; for (int i = 0; i < h->w * h->h * 4; i++) h->px[i] = (unsigned char)(h->px[i] * 45 / 100); }
    // Lilita One com as maiúsculas na altura do pacote: tamanho medido pelo H numa fonte de prova
    int cap = (int)(g_l16.row_cap * s + 0.5); if (cap < 6) cap = 6;
    HDC sc = GetDC(NULL), m = CreateCompatibleDC(sc); ReleaseDC(NULL, sc);
    HFONT probe = CreateFontA(-200, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, g_lilita ? "Lilita One" : "Arial");
    HGDIOBJ o = SelectObject(m, probe); GLYPHMETRICS gm; MAT2 id = { { 0, 1 }, { 0, 0 }, { 0, 0 }, { 0, 1 } };
    int capH = GetGlyphOutlineA(m, 'H', GGO_METRICS, &gm, 0, NULL, &id) != GDI_ERROR && gm.gmBlackBoxY ? (int)gm.gmBlackBoxY : 140;
    SelectObject(m, o); DeleteObject(probe);
    int em = (int)(200.0 * cap / capH + 0.5);
    g_l16c.font = CreateFontA(-em, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, g_lilita ? "Lilita One" : "Arial");
    o = SelectObject(m, g_l16c.font); TEXTMETRICA tm; GetTextMetricsA(m, &tm);
    g_l16c.asc = tm.tmAscent; g_l16c.cap_top = tm.tmAscent - cap;
    if (GetGlyphOutlineA(m, 'H', GGO_METRICS, &gm, 0, NULL, &id) != GDI_ERROR) g_l16c.cap_top = tm.tmAscent - gm.gmptGlyphOrigin.y;
    SelectObject(m, o); DeleteDC(m);
    g_l16c.cap_px = cap; g_l16c.W = W; g_l16c.H = H; g_l16c.f = f;
    logf_("tela de carregar 16:9: imagens prontas para %dx%d (escala %.3f, letra %d px)", W, H, s, cap);
    return 1;
}
static void l16_put(M16_IMG *out, int i, double x, double y, int center) {   // imagem i do cache em (x, y) do pacote
    M16_FIT f = g_l16c.f; const M16_IMG *im = &g_l16c.img[i];
    int px = f.ox + (int)(x * f.s + 0.5), py = f.oy + (int)(y * f.s + 0.5);
    if (center) { px -= im->w / 2; py -= im->h / 2; }
    m16_over(out, im, px, py);
}
static void l16_text_row(HDC m, int r, const char *t, int sel) {   // linha r do painel em Lilita One
    M16_FIT f = g_l16c.f;
    int x = f.ox + (int)(g_l16.row_x * f.s + 0.5), avail = (int)((g_l16.row_end - g_l16.row_x) * f.s);
    int cy = f.oy + (int)((g_l16.row_y + r * (double)g_l16.row_pitch) * f.s + 0.5);
    int len = (int)strlen(t), pct = l16_split_pct(t);
    SIZE sz; GetTextExtentPoint32A(m, t, len, &sz);
    double k = l16_text_scale(sz.cx, avail);
    HFONT small = NULL; HGDIOBJ o = NULL; int cap_top = g_l16c.cap_top, capp = g_l16c.cap_px;
    if (k < 0.999) {                                 // nome comprido: letra menor para caber antes da cenoura
        LOGFONTA lf; GetObjectA(g_l16c.font, sizeof lf, &lf); LONG h0 = lf.lfHeight; lf.lfHeight = (LONG)(lf.lfHeight * k - 0.5);
        if (lf.lfHeight > -6) lf.lfHeight = -6;     // nome enorme: letra mínima legível (a ponta passa da cenoura)
        if (h0 < 0) k = (double)lf.lfHeight / h0;
        if ((small = CreateFontIndirectA(&lf)) != NULL) { o = SelectObject(m, small); cap_top = (int)(cap_top * k + 0.5); capp = (int)(capp * k + 0.5); }
    }
    int top = cy - capp / 2 - cap_top, sh = f.s * 3 < 1 ? 1 : (int)(f.s * 3 + 0.5);
    SetTextColor(m, RGB(10, 15, 40)); TextOutA(m, x + sh, top + sh, t, len);
    int split = sel && pct > 0 ? pct : len;           // a porcentagem em azul claro na escolhida (como na imagem)
    SetTextColor(m, sel ? RGB(255, 205, 90) : RGB(255, 255, 255)); TextOutA(m, x, top, t, split);
    if (split < len) {
        GetTextExtentPoint32A(m, t, split, &sz);
        SetTextColor(m, RGB(110, 200, 255)); TextOutA(m, x + sz.cx, top, t + split, len - split);
    }
    if (small) { SelectObject(m, o); DeleteObject(small); }
}
// ponto da janela -> ponto do jogo na tela de carregar: linha do painel -> centro da linha da lista do jogo; setas e
// botões -> centro do item; fora deles, um canto vazio
static int l16_map(int *x, int *y) {
    if (!l16_scan()) return 0;
    M16_FIT f = m16_fit(g_l16.w, g_l16.h, g_winw, g_winh); int idx = -1;
    int k = l16_hit(&g_l16, f, g_l16_src[L16I_UP].w, g_l16_src[L16I_UP].h, *x, *y, &idx);
    int gx = 4, gy = 4;
    if (k == L16_ROW && idx < g_l16_vis && g_l16_top + idx < g_l16_count) { gx = g_l16_lst.x + g_l16_lst.w / 2; gy = g_l16_lst.y + idx * 22 + 11; }
    else if (k == L16_UP || k == L16_DOWN) { int a = k == L16_DOWN; gx = g_l16_arr[a].x + g_l16_arr[a].w / 2; gy = g_l16_arr[a].y + g_l16_arr[a].h / 2; }
    else if (k == L16_BUTTON) { gx = g_l16_btn[idx].x + g_l16_btn[idx].w / 2; gy = g_l16_btn[idx].y + g_l16_btn[idx].h / 2; }
    *x = gx; *y = gy;
    return 1;
}
// controle: linhas, setas e botões ganham a posição do desenho (em pixels do jogo, podem sair do 640x480), para as
// setas seguirem a tela e o cursor ir ao centro visual de cada um
static void l16_fe_rect(FEITEM *v, double wx0, double wy0, double wx1, double wy1) {
    v->x = (int)floor((wx0 - g_vx) * g_gw / g_vw); v->y = (int)floor((wy0 - g_vy) * g_gh / g_vh);
    v->w = (int)ceil((wx1 - wx0) * g_gw / g_vw); v->h = (int)ceil((wy1 - wy0) * g_gh / g_vh);
}
static void fe_hover(const FEITEM *f);
static void fe_click(const FEITEM *f);
// item de controle da seta a (0 cima, 1 baixo) no lugar do desenho
static void l16_arrow_fe(int a, FEITEM *o) {
    M16_FIT f = m16_fit(g_l16.w, g_l16.h, g_winw, g_winh);
    double ax = a ? g_l16.down_x : g_l16.up_x, ay = a ? g_l16.down_y : g_l16.up_y;
    o->it = g_l16_arr[a].it; o->row = -1;
    const M16_IMG *im = &g_l16_src[a ? L16I_DOWN : L16I_UP];
    l16_fe_rect(o, f.ox + ax * f.s, f.oy + ay * f.s, f.ox + (ax + im->w) * f.s, f.oy + (ay + im->h) * f.s);
}
// as setas saem da navegação do controle (passar da linha de cima ou de baixo rola a lista: l16_pad_scroll); devolve
// o novo número de itens
static int l16_fe_fix(FEITEM *v, int n) {
    if (!l16_scan() || !g_vw || !g_vh) return n;
    M16_FIT f = m16_fit(g_l16.w, g_l16.h, g_winw, g_winh);
    int m = 0;
    for (int k = 0; k < n; k++) if (v[k].it != g_l16_arr[0].it && v[k].it != g_l16_arr[1].it) v[m++] = v[k];
    n = m;
    for (int k = 0; k < n; k++) {
        if (v[k].it == g_l16_lst.it && v[k].row >= 0) {
            int r = v[k].row - g_l16_top; if (r < 0 || r >= g_l16.row_n) continue;
            M16_RECT rc; l16_row_rect(&g_l16, f, r, &rc);
            l16_fe_rect(&v[k], rc.x0, rc.y0, rc.x1, rc.y1);
            continue;
        }
        for (int b = 0; b < L16_BUTTONS; b++) if (v[k].it == g_l16_btn[b].it && v[k].row < 0) {
            const M16_RECT *a = &g_l16.b[b].area;
            l16_fe_rect(&v[k], f.ox + a->x0 * f.s, f.oy + a->y0 * f.s, f.ox + a->x1 * f.s, f.oy + a->y1 * f.s);
        }
    }
    return n;
}
// controle numa linha da lista andando para cima ou para baixo: na ponta, clica a seta (a lista rola) e o foco fica
// na mesma posição da tela, que passa a mostrar o jogo seguinte. 1 = rolou (*row = novo índice do foco)
static int l16_pad_scroll(const FEITEM *cur, int dy, int *row) {
    if (!cur || cur->row < 0 || cur->it != g_l16_lst.it || !l16_scan()) return 0;
    int d = l16_scroll_dir(cur->row, g_l16_top, g_l16_vis, g_l16_count, dy);
    if (!d) return 0;
    FEITEM a; l16_arrow_fe(d < 0 ? 0 : 1, &a);
    fe_click(&a); fe_hover(cur);
    *row = cur->row + d;
    return 1;
}
static int l16_present(HDC dc) {
    if (!l16_scan() || g_winw <= 0 || g_winh <= 0 || !l16_cache(g_winw, g_winh)) return 0;
    if (!g_l16_dc || g_l16_bw != g_winw || g_l16_bh != g_winh) {
        if (g_l16_dc) { SelectObject(g_l16_dc, g_l16_old); DeleteObject(g_l16_bm); DeleteDC(g_l16_dc); g_l16_dc = NULL; }
        BITMAPINFO bi; memset(&bi, 0, sizeof bi);
        bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = g_winw; bi.bmiHeader.biHeight = -g_winh;
        bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
        HDC scr = GetDC(NULL); g_l16_dc = CreateCompatibleDC(scr);
        g_l16_bm = CreateDIBSection(scr, &bi, DIB_RGB_COLORS, (void **)&g_l16_bits, NULL, 0); ReleaseDC(NULL, scr);
        if (!g_l16_dc || !g_l16_bm) { if (g_l16_bm) DeleteObject(g_l16_bm); if (g_l16_dc) DeleteDC(g_l16_dc); g_l16_dc = NULL; g_l16_bm = NULL; return 0; }
        g_l16_old = SelectObject(g_l16_dc, g_l16_bm); g_l16_bw = g_winw; g_l16_bh = g_winh;
    }
    l16_rows_view(&g_l16_rows, g_l16_top, g_l16_count, g_l16_vis);
    g_l16_sup_on = g_l16_sel >= 0 && g_l16_sel < g_l16_count;   // Suprimir aceso com um jogo escolhido (o jogo não o apaga)
    M16_IMG out = { g_winw, g_winh, g_l16_bits };
    memcpy(out.px, g_l16c.base.px, (size_t)g_winw * g_winh * 4);
    l16_put(&out, L16I_TITULO, g_l16.title_x, g_l16.title_y, 0);
    const M16_IMG *au = &g_l16_src[L16I_UP], *ad = &g_l16_src[L16I_DOWN];
    if (g_l16_harr == 0 && g_l16_top > 0) l16_put(&out, L16I_UP_H, g_l16.up_x + au->w / 2.0, g_l16.up_y + au->h / 2.0, 1);
    else l16_put(&out, g_l16_top > 0 ? L16I_UP : L16I_UP_OFF, g_l16.up_x, g_l16.up_y, 0);
    if (g_l16_harr == 1 && g_l16_top + g_l16_vis < g_l16_count) l16_put(&out, L16I_DOWN_H, g_l16.down_x + ad->w / 2.0, g_l16.down_y + ad->h / 2.0, 1);
    else l16_put(&out, g_l16_top + g_l16_vis < g_l16_count ? L16I_DOWN : L16I_DOWN_OFF, g_l16.down_x, g_l16.down_y, 0);
    for (int r = 0; r < g_l16_vis && r < L16_ROWS; r++) {
        if (!g_l16_rows.has[r]) continue;
        double dy = r * (double)g_l16.row_pitch;
        if (g_l16_top + r == g_l16_sel) {
            l16_put(&out, L16I_FAIXA, g_l16.bar_x, g_l16.bar_y + dy, 0);
            l16_put(&out, L16I_CENOURA, g_l16.carrot_x, g_l16.carrot_y + dy, 0);
        } else if (g_l16_top + r == g_l16_hrow) l16_put(&out, L16I_FAIXA_H, g_l16.bar_x, g_l16.bar_y + dy, 0);
    }
    for (int k = 0; k < L16_BUTTONS; k++) {
        int b = L16I_BTN + 4 * k;
        if (k == g_l16_hover) {
            const M16_IMG *ic = &g_l16_src[b];
            l16_put(&out, b + 1, g_l16.b[k].glow_x, g_l16.b[k].glow_y, 0);
            l16_put(&out, b, g_l16.b[k].icon_x + ic->w / 2.0, g_l16.b[k].icon_y + ic->h / 2.0, 1);
            l16_put(&out, b + 3, g_l16.b[k].hl_x, g_l16.b[k].hl_y, 0);
        } else if (k == 1 && !g_l16_sup_on) l16_put(&out, L16I_OFF1, g_l16.b[1].off_x, g_l16.b[1].off_y, 0);
        else l16_put(&out, b + 2, g_l16.b[k].lbl_x, g_l16.b[k].lbl_y, 0);
    }
    GdiFlush();
    HGDIOBJ o = SelectObject(g_l16_dc, g_l16c.font); SetBkMode(g_l16_dc, TRANSPARENT);
    for (int r = 0; r < g_l16_vis && r < L16_ROWS; r++) if (g_l16_rows.has[r]) l16_text_row(g_l16_dc, r, g_l16_rows.text[r], g_l16_top + r == g_l16_sel);
    SelectObject(g_l16_dc, o); GdiFlush();
    BitBlt(dc, 0, 0, g_winw, g_winh, g_l16_dc, 0, 0, SRCCOPY);
    static int last = -2; if (g_l16_hover != last) { last = g_l16_hover; static int nl; if (nl++ < 12) logf_("tela de carregar 16:9: realce no botao %d", g_l16_hover); }
    return 1;
}
// ---------------------------------------------------------------- tela de Som 16:9 (pacote hd\som16x9)
// Como as outras telas 16:9: o mod desenha a tela inteira a partir do pacote, com o volume do jogo (float em +0xF0 de
// cada barra), e traduz mouse e controle para os itens do jogo. A barra só mostra o volume, como no jogo; "–" e "+"
// mudam (o jogo soma passo × 1/8). As contas ficam em som16.c.
enum { S16I_FUNDO, S16I_CHEIA, S16I_PUX, S16I_PUX_HL, S16I_MENOS_HL, S16I_MAIS_HL, S16I_ICONE, S16I_BRILHO, S16I_ROTULO,
       S16I_ROTULO_HL, S16I_N };
static S16_LAYOUT g_s16; static int g_s16_state;        // 0 = não lido, 1 = pronto, -1 = sem pacote
static M16_IMG g_s16_src[S16I_N];
static struct { int W, H; M16_FIT f; M16_IMG base, img[S16I_N]; } g_s16c;
static HDC g_s16_dc; static HBITMAP g_s16_bm; static HGDIOBJ g_s16_old; static unsigned char *g_s16_bits; static int g_s16_bw, g_s16_bh;
static struct { BYTE *it; int x, y, w, h; } g_s16_bar[2], g_s16_minus[2], g_s16_plus[2], g_s16_back;
static float g_s16_vol[2];
static int g_s16_hbar = -1, g_s16_hminus = -1, g_s16_hplus = -1, g_s16_hback, g_s16_lit = -1;
static int s16_read(const char *name, unsigned char **buf, long *size) {
    char p[MAX_PATH]; snprintf(p, sizeof p, "%s\\hd\\som16x9\\%s", g_dir, name);
    FILE *f = fopen(p, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *b = n > 0 ? malloc((size_t)n + 1) : NULL;
    int ok = b && fread(b, 1, (size_t)n, f) == (size_t)n; fclose(f);
    if (!ok) { free(b); return 0; }
    b[n] = 0; *buf = b; *size = n; return 1;
}
static int s16_load(void) {
    if (g_s16_state) return g_s16_state > 0;
    g_s16_state = -1;
    if (!cfg.menu_hd) return 0;
    unsigned char *b; long n;
    if (!s16_read("layout.ini", &b, &n)) return 0;
    int ok = s16_parse((const char *)b, &g_s16); free(b);
    if (!ok) { logf_("som16x9: layout.ini invalido"); return 0; }
    static const char *nm[S16I_N] = { "fundo.bmp", "cheia.bmp", "puxador.bmp", "puxador_hl.bmp", "menos_hl.bmp",
                                      "mais_hl.bmp", "icone.bmp", "brilho.bmp", "rotulo.bmp", "rotulo_hl.bmp" };
    for (int i = 0; ok && i < S16I_N; i++) {
        ok = s16_read(nm[i], &b, &n) && (i == S16I_FUNDO ? m16_bmp_any(b, n, &g_s16_src[i]) : m16_bmp32(b, n, &g_s16_src[i]));
        if (ok) free(b); else logf_("som16x9: falta %s", nm[i]);
    }
    if (!ok) { for (int i = 0; i < S16I_N; i++) m16_free(&g_s16_src[i]); return 0; }
    g_s16_state = 1;
    logf_("som16x9: pacote com fundo %dx%d", g_s16.w, g_s16.h);
    return 1;
}
static int s16_scan(void) {                           // a tela de Som está na tela? (itens, volumes, realce)
    if (g_gl_on || !g_hwnd || !s16_load()) return 0;
    BYTE *d = fe_menu(); if (!d) return 0;
    enum { GMAX = 160 };
    static BYTE *its[GMAX], *hov[GMAX]; static char nms[GMAX][32]; static S16_GITEM gi[GMAX];
    int n = 0;
    for (int pn = 0; d && pn < 16 && !IsBadReadPtr(d, 0x20); pn++, d = *(BYTE **)(d + 0x18)) {
        BYTE *it = *(BYTE **)(d + 8), *h = *(BYTE **)(d + 0x10);
        for (int k = 0; it && k < 96 && n < GMAX && !IsBadReadPtr(it, 0x118); k++, it = *(BYTE **)(it + 0x110)) {
            memcpy(nms[n], it + 0x2c, 32);
            if (!memchr(nms[n], 0, 32)) nms[n][0] = 0;
            gi[n] = (S16_GITEM){ *(int *)(it + 0x6c), *(int *)(it + 0xac) != 0, -1, *(int *)(it + 0xec), nms[n] };
            its[n] = it; hov[n] = h; n++;
        }
    }
    for (int i = 0; i < n; i++) {                     // "-" e "+" apontam a barra deles em +0xE8
        if (gi[i].type != 0) continue;
        BYTE *p = *(BYTE **)(its[i] + 0xe8);
        for (int j = 0; j < n; j++) if (its[j] == p) { gi[i].link = j; break; }
    }
    int bar[2], minus[2], plus[2], back;
    if (!s16_match(&g_s16, gi, n, bar, minus, plus, &back)) return 0;
#define S16_SET(dst, i_) do { BYTE *p_ = its[i_]; (dst).it = p_; (dst).x = *(int *)(p_ + 0x70); (dst).y = *(int *)(p_ + 0x74); \
                              (dst).w = *(int *)(p_ + 0x78); (dst).h = *(int *)(p_ + 0x7c); } while (0)
    int hover = -1;
    for (int k = 0; k < 2; k++) {
        S16_SET(g_s16_bar[k], bar[k]); S16_SET(g_s16_minus[k], minus[k]); S16_SET(g_s16_plus[k], plus[k]);
        g_s16_vol[k] = *(float *)(its[bar[k]] + 0xf0);
    }
    S16_SET(g_s16_back, back);
#undef S16_SET
    for (int i = 0; i < n; i++) if (hov[i] == its[i]) { hover = i; break; }
    g_s16_hbar = g_s16_hminus = g_s16_hplus = -1; g_s16_hback = hover >= 0 && hover == back;
    for (int k = 0; k < 2; k++) {
        if (hover == bar[k]) g_s16_hbar = k;
        if (hover == minus[k]) g_s16_hminus = k;
        if (hover == plus[k]) g_s16_hplus = k;
    }
    g_s16_lit = s16_lit_bar(bar, minus, plus, hover);
    return 1;
}
static void s16_uncache(void) {
    m16_free(&g_s16c.base);
    for (int i = 0; i < S16I_N; i++) m16_free(&g_s16c.img[i]);
    g_s16c.W = g_s16c.H = 0;
}
static int s16_cache(int W, int H) {                  // tudo já no tamanho da janela (uma vez por tamanho)
    if (g_s16c.W == W && g_s16c.H == H && g_s16c.base.px) return 1;
    s16_uncache();
    M16_FIT f = m16_fit(g_s16.w, g_s16.h, W, H); double s = f.s;
    M16_IMG pl; if (!m16_scaled(&g_s16_src[S16I_FUNDO], s, &pl)) return 0;
    g_s16c.base.w = W; g_s16c.base.h = H;
    if (!(g_s16c.base.px = calloc((size_t)W * H, 4))) { m16_free(&pl); return 0; }
    for (int i = 0; i < W * H; i++) g_s16c.base.px[i * 4 + 3] = 255;
    m16_over(&g_s16c.base, &pl, f.ox, f.oy); m16_free(&pl);
    for (int i = 1; i < S16I_N; i++) {                // "–"/"+" acesos 10% maiores; o ícone do Voltar 6%, como o menu
        double k = i == S16I_MENOS_HL || i == S16I_MAIS_HL ? s * 1.10 : i == S16I_ICONE ? s * 1.06 : s;
        if (!m16_scaled(&g_s16_src[i], k, &g_s16c.img[i])) { s16_uncache(); return 0; }
    }
    g_s16c.W = W; g_s16c.H = H; g_s16c.f = f;
    logf_("som16x9: imagens prontas para %dx%d (escala %.3f)", W, H, s);
    return 1;
}
static void s16_put(M16_IMG *out, int i, double x, double y, int center) {   // imagem i do cache em (x, y) do pacote
    M16_FIT f = g_s16c.f; const M16_IMG *im = &g_s16c.img[i];
    int px = f.ox + (int)(x * f.s + 0.5), py = f.oy + (int)(y * f.s + 0.5);
    if (center) { px -= im->w / 2; py -= im->h / 2; }
    m16_over(out, im, px, py);
}
static void s16_put_w(M16_IMG *out, int i, double x, double y, int w) {    // só as w primeiras colunas (faixa cheia)
    M16_FIT f = g_s16c.f; const M16_IMG *im = &g_s16c.img[i];
    int px = f.ox + (int)(x * f.s + 0.5), py = f.oy + (int)(y * f.s + 0.5);
    if (w > im->w) w = im->w;
    for (int r = 0; w > 0 && r < im->h; r++) { M16_IMG row = { w, 1, im->px + (size_t)r * im->w * 4 }; m16_over(out, &row, px, py + r); }
}
static int s16_present(HDC dc) {
    if (!s16_scan() || g_winw <= 0 || g_winh <= 0 || !s16_cache(g_winw, g_winh)) return 0;
    if (!g_s16_dc || g_s16_bw != g_winw || g_s16_bh != g_winh) {
        if (g_s16_dc) { SelectObject(g_s16_dc, g_s16_old); DeleteObject(g_s16_bm); DeleteDC(g_s16_dc); g_s16_dc = NULL; }
        BITMAPINFO bi; memset(&bi, 0, sizeof bi);
        bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = g_winw; bi.bmiHeader.biHeight = -g_winh;
        bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
        HDC scr = GetDC(NULL); g_s16_dc = CreateCompatibleDC(scr);
        g_s16_bm = CreateDIBSection(scr, &bi, DIB_RGB_COLORS, (void **)&g_s16_bits, NULL, 0); ReleaseDC(NULL, scr);
        if (!g_s16_dc || !g_s16_bm) { if (g_s16_bm) DeleteObject(g_s16_bm); if (g_s16_dc) DeleteDC(g_s16_dc); g_s16_dc = NULL; g_s16_bm = NULL; return 0; }
        g_s16_old = SelectObject(g_s16_dc, g_s16_bm); g_s16_bw = g_winw; g_s16_bh = g_winh;
    }
    M16_IMG out = { g_winw, g_winh, g_s16_bits };
    memcpy(out.px, g_s16c.base.px, (size_t)g_winw * g_winh * 4);
    double s = g_s16c.f.s;
    for (int k = 0; k < 2; k++) {
        s16_put_w(&out, S16I_CHEIA, g_s16.bar[k].strip_x, g_s16.bar[k].strip_y, (int)(s16_fill_px(&g_s16, k, g_s16_vol[k]) * s + 0.5));
        double cy = g_s16.bar[k].knob_y + g_s16_src[S16I_PUX].h / 2.0;
        s16_put(&out, k == g_s16_lit ? S16I_PUX_HL : S16I_PUX, s16_knob_cx(&g_s16, k, g_s16_vol[k]), cy, 1);
        const M16_RECT *m = &g_s16.bar[k].minus, *p = &g_s16.bar[k].plus;
        if (k == g_s16_hminus) s16_put(&out, S16I_MENOS_HL, (m->x0 + m->x1) / 2.0, (m->y0 + m->y1) / 2.0, 1);
        if (k == g_s16_hplus) s16_put(&out, S16I_MAIS_HL, (p->x0 + p->x1) / 2.0, (p->y0 + p->y1) / 2.0, 1);
    }
    if (g_s16_hback) {
        const M16_IMG *ic = &g_s16_src[S16I_ICONE];
        s16_put(&out, S16I_BRILHO, g_s16.back.glow_x, g_s16.back.glow_y, 0);
        s16_put(&out, S16I_ICONE, g_s16.back.icon_x + ic->w / 2.0, g_s16.back.icon_y + ic->h / 2.0, 1);
        s16_put(&out, S16I_ROTULO_HL, g_s16.back.hl_x, g_s16.back.hl_y, 0);
    } else s16_put(&out, S16I_ROTULO, g_s16.back.lbl_x, g_s16.back.lbl_y, 0);
    GdiFlush();
    BitBlt(dc, 0, 0, g_winw, g_winh, g_s16_dc, 0, 0, SRCCOPY);
    static int last = -99;                             // troca de realce (barra acesa, "-", "+", Voltar)
    int now = g_s16_hback ? 100 : g_s16_hminus >= 0 ? 10 + g_s16_hminus : g_s16_hplus >= 0 ? 20 + g_s16_hplus : g_s16_hbar >= 0 ? 30 + g_s16_hbar : -1;
    if (now != last) { last = now; static int nl; if (nl++ < 16) logf_("som16x9: realce %d, volumes %.3f %.3f", now, g_s16_vol[0], g_s16_vol[1]); }
    return 1;
}
// ponto da janela -> ponto do jogo na tela de Som: sobre a barra, o "-", o "+" ou o Voltar da arte, o centro do item
// do jogo (na barra só acende: o jogo não faz nada com o clique nela); fora, um canto vazio
static int s16_map(int *x, int *y) {
    if (!s16_scan()) return 0;
    M16_FIT f = m16_fit(g_s16.w, g_s16.h, g_winw, g_winh); int k = -1;
    int h = s16_hit(&g_s16, f, *x, *y, &k);
    int gx = 4, gy = 4;
#define S16_C(r) do { gx = (r).x + (r).w / 2; gy = (r).y + (r).h / 2; } while (0)
    if (h == S16_BAR && k >= 0 && k < 2) S16_C(g_s16_bar[k]);
    else if (h == S16_MINUS && k >= 0 && k < 2) S16_C(g_s16_minus[k]);
    else if (h == S16_PLUS && k >= 0 && k < 2) S16_C(g_s16_plus[k]);
    else if (h == S16_BACK) S16_C(g_s16_back);
#undef S16_C
    *x = gx; *y = gy;
    return 1;
}
// controle: "-", "+" e Voltar ganham a posição do desenho (as barras não entram na navegação, como no jogo)
static void s16_fe_fix(FEITEM *v, int n) {
    if (!s16_scan() || !g_vw || !g_vh) return;
    M16_FIT f = m16_fit(g_s16.w, g_s16.h, g_winw, g_winh);
    for (int k = 0; k < n; k++) {
        if (v[k].row >= 0) continue;
        const M16_RECT *a = NULL;
        for (int b = 0; b < 2; b++) {
            if (v[k].it == g_s16_minus[b].it) a = &g_s16.bar[b].minus;
            if (v[k].it == g_s16_plus[b].it) a = &g_s16.bar[b].plus;
        }
        if (v[k].it == g_s16_back.it) a = &g_s16.back.area;
        if (a) l16_fe_rect(&v[k], f.ox + a->x0 * f.s, f.oy + a->y0 * f.s, f.ox + a->x1 * f.s, f.oy + a->y1 * f.s);
    }
}
// ---------------------------------------------------------------- tela de Vídeo 16:9 (pacote hd\video16x9)
// Como a de Som: o mod desenha a tela inteira a partir do pacote. As caixinhas seguem o que o jogo marca (+0xA8) e
// esconde (+0xAC); a sexta linha da Resolução é a resolução do monitor (a do native_res), marcada quando o jogo está
// nela. O clique nela (mouse ou controle) grava essa resolução no jogo (0x639f90, como o native_res ao abrir) e
// desmarca a resolução do jogo que estiver marcada. O Brilho é a barra do Som. As contas ficam em vid16.c.
enum { V16I_FUNDO, V16I_CAIXA, V16I_CAIXA_ON, V16I_FAIXA, V16I_GL, V16I_GL_COR, V16I_GLON, V16I_GLON_COR, V16I_GLOFF,
       V16I_GLOFF_COR, V16I_CHEIA, V16I_PUX, V16I_PUX_HL, V16I_MENOS_HL, V16I_MAIS_HL, V16I_ICONE, V16I_BRILHO,
       V16I_ROTULO, V16I_ROTULO_HL, V16I_OPT, V16I_N = V16I_OPT + 2 * V16_OPTS };   // opcao%d e opcao%d_on
enum { V16X_CAIXA_HL, V16X_CAIXA_ON_HL, V16X_CAIXA_OFF, V16X_CAIXA_ON_OFF, V16X_N };   // 6% maiores e apagadas
enum { V16G_BAR = V16_GAME_RES + V16_OPTS, V16G_MINUS, V16G_PLUS, V16G_BACK, V16G_N };  // peças do jogo (g_v16_it)
enum { V16H_OPT = 10, V16H_MINUS = 20, V16H_PLUS, V16H_BAR, V16H_BACK };            // realce: 0..5 linhas da Resolução
static V16_LAYOUT g_v16; static int g_v16_state;        // 0 = não lido, 1 = pronto, -1 = sem pacote
static M16_IMG g_v16_src[V16I_N];
static struct { int W, H; M16_FIT f; M16_IMG base, img[V16I_N], x[V16X_N]; } g_v16c;
static HDC g_v16_dc; static HBITMAP g_v16_bm; static HGDIOBJ g_v16_old; static unsigned char *g_v16_bits; static int g_v16_bw, g_v16_bh;
static struct { BYTE *it; int x, y, w, h; } g_v16_it[V16G_N];
static int g_v16_vis[V16_GAME_RES], g_v16_chk[V16_GAME_RES + V16_OPTS], g_v16_hover = -1, g_v16_mouse = -1;
static float g_v16_val;
static BYTE g_v16_virt[0x120];                          // item do controle para a linha do monitor (não é do jogo)
static int v16_read(const char *name, unsigned char **buf, long *size) {
    char p[MAX_PATH]; snprintf(p, sizeof p, "%s\\hd\\video16x9\\%s", g_dir, name);
    FILE *f = fopen(p, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *b = n > 0 ? malloc((size_t)n + 1) : NULL;
    int ok = b && fread(b, 1, (size_t)n, f) == (size_t)n; fclose(f);
    if (!ok) { free(b); return 0; }
    b[n] = 0; *buf = b; *size = n; return 1;
}
static int v16_load(void) {
    if (g_v16_state) return g_v16_state > 0;
    g_v16_state = -1;
    if (!cfg.menu_hd) return 0;
    unsigned char *b; long n;
    if (!v16_read("layout.ini", &b, &n)) return 0;
    int ok = v16_parse((const char *)b, &g_v16); free(b);
    if (!ok) { logf_("video16x9: layout.ini invalido"); return 0; }
    static const char *nm[V16I_OPT] = { "fundo.bmp", "caixa.bmp", "caixa_on.bmp", "faixa.bmp", "glifos.bmp", "glifos_cor.bmp",
        "glifos_on.bmp", "glifos_on_cor.bmp", "glifos_off.bmp", "glifos_off_cor.bmp", "cheia.bmp", "puxador.bmp",
        "puxador_hl.bmp", "menos_hl.bmp", "mais_hl.bmp", "icone.bmp", "brilho.bmp", "rotulo.bmp", "rotulo_hl.bmp" };
    for (int i = 0; ok && i < V16I_N; i++) {
        char opt[24]; const char *f = nm[i < V16I_OPT ? i : 0];
        if (i >= V16I_OPT) { snprintf(opt, sizeof opt, "opcao%d%s.bmp", (i - V16I_OPT) / 2, (i - V16I_OPT) % 2 ? "_on" : ""); f = opt; }
        if (!v16_read(f, &b, &n)) { ok = 0; logf_("video16x9: falta %s", f); break; }
        ok = i == V16I_FUNDO ? m16_bmp_any(b, n, &g_v16_src[i]) : m16_bmp32(b, n, &g_v16_src[i]);
        free(b);
        if (!ok) logf_("video16x9: %s invalido", f);
    }
    for (int i = V16I_GL; ok && i <= V16I_GLOFF_COR; i++)   // as faixas de glifos cobrem os glifos do layout
        for (int g = 0; g < V16_GLYPHS; g++)
            if (g_v16.gl.x[g] < 0 || g_v16.gl.x[g] + g_v16.gl.w[g] > g_v16_src[i].w) { ok = 0; logf_("video16x9: glifos fora da faixa"); break; }
    if (!ok) { for (int i = 0; i < V16I_N; i++) m16_free(&g_v16_src[i]); return 0; }
    g_v16_state = 1;
    logf_("video16x9: pacote com fundo %dx%d", g_v16.w, g_v16.h);
    return 1;
}
static int v16_nat(int *w, int *h) {                   // resolução do monitor (a do native_res); 0 = sem a sexta linha
    *w = cfg.game_res == 1 ? g_nat_w : 0; *h = cfg.game_res == 1 ? g_nat_h : 0;
    return v16_native_ok(*w, *h);
}
static int v16_row_state(int k) {                       // estado da linha k da Resolução (ver v16_res_state)
    int nw, nh; v16_nat(&nw, &nh);
    int vis = k < V16_GAME_RES ? g_v16_vis[k] : 1, chk = 0;
    if (k < V16_GAME_RES) chk = g_v16_chk[k];
    else for (int r = 0; r < V16_GAME_RES; r++) chk |= g_v16_chk[r];   // uma do jogo marcada: a do monitor não
    return v16_res_state(k, vis, chk, *(volatile WORD *)0x639f90, *(volatile WORD *)0x639f92, nw, nh);
}
static int v16_scan(void) {                           // a tela de Vídeo está na tela? (itens, marcações, realce)
    if (g_gl_on || !g_hwnd || !v16_load()) return 0;
    BYTE *d = fe_menu(); if (!d) { g_v16_mouse = -1; return 0; }
    enum { GMAX = 160 };
    static BYTE *its[GMAX]; static char nms[GMAX][32]; static V16_GITEM gi[GMAX];
    int n = 0;
    for (int pn = 0; d && pn < 16 && !IsBadReadPtr(d, 0x20); pn++, d = *(BYTE **)(d + 0x18)) {
        BYTE *it = *(BYTE **)(d + 8);
        for (int k = 0; it && k < 96 && n < GMAX && !IsBadReadPtr(it, 0x118); k++, it = *(BYTE **)(it + 0x110)) {
            memcpy(nms[n], it + 0x2c, 32);
            if (!memchr(nms[n], 0, 32)) nms[n][0] = 0;
            gi[n] = (V16_GITEM){ *(int *)(it + 0x6c), *(int *)(it + 0xac) != 0, *(int *)(it + 0xa8) != 0, -1, *(int *)(it + 0xec), nms[n] };
            its[n] = it; n++;
        }
    }
    for (int i = 0; i < n; i++) {                     // "-" e "+" apontam a barra deles em +0xE8
        if (gi[i].type != 0) continue;
        BYTE *p = *(BYTE **)(its[i] + 0xe8);
        for (int j = 0; j < n; j++) if (its[j] == p) { gi[i].link = j; break; }
    }
    V16_SCREEN S;
    if (!v16_match(&g_v16, gi, n, &S)) { g_v16_mouse = -1; return 0; }
    int idx[V16G_N];
    for (int k = 0; k < V16_GAME_RES; k++) { idx[k] = S.res[k]; g_v16_vis[k] = gi[S.res[k]].visible; }
    for (int k = 0; k < V16_OPTS; k++) idx[V16_GAME_RES + k] = S.opt[k];
    idx[V16G_BAR] = S.bar; idx[V16G_MINUS] = S.minus; idx[V16G_PLUS] = S.plus; idx[V16G_BACK] = S.back;
    for (int g = 0; g < V16G_N; g++) {
        BYTE *p = its[idx[g]];
        g_v16_it[g].it = p; g_v16_it[g].x = *(int *)(p + 0x70); g_v16_it[g].y = *(int *)(p + 0x74);
        g_v16_it[g].w = *(int *)(p + 0x78); g_v16_it[g].h = *(int *)(p + 0x7c);
        if (g < V16_GAME_RES + V16_OPTS) g_v16_chk[g] = gi[idx[g]].checked;
    }
    g_v16_val = *(float *)(its[S.bar] + 0xf0);
    static DWORD last_ok; DWORD now = GetTickCount();
    if (now - last_ok > 250) {                        // de volta à tela: o realce pelo ponteiro de agora, não o da saída
        POINT c; g_v16_mouse = -1; last_ok = now;
        if (GetCursorPos(&c) && ScreenToClient(g_hwnd, &c)) { int x = c.x, y = c.y; v16_map(&x, &y); }
    }
    last_ok = now;
    g_v16_hover = g_v16_mouse;                        // o realce vem do desenho sob o ponteiro (v16_map): o jogo guarda
                                                      // um realce por painel, e o de outro painel ficava velho
    return 1;
}
static void v16_uncache(void) {
    m16_free(&g_v16c.base);
    for (int i = 0; i < V16I_N; i++) m16_free(&g_v16c.img[i]);
    for (int i = 0; i < V16X_N; i++) m16_free(&g_v16c.x[i]);
    g_v16c.W = g_v16c.H = 0;
}
static int v16_cache(int W, int H) {                  // tudo já no tamanho da janela (uma vez por tamanho)
    if (g_v16c.W == W && g_v16c.H == H && g_v16c.base.px) return 1;
    v16_uncache();
    M16_FIT f = m16_fit(g_v16.w, g_v16.h, W, H); double s = f.s;
    M16_IMG pl; if (!m16_scaled(&g_v16_src[V16I_FUNDO], s, &pl)) return 0;
    g_v16c.base.w = W; g_v16c.base.h = H;
    if (!(g_v16c.base.px = calloc((size_t)W * H, 4))) { m16_free(&pl); return 0; }
    for (int i = 0; i < W * H; i++) g_v16c.base.px[i * 4 + 3] = 255;
    m16_over(&g_v16c.base, &pl, f.ox, f.oy); m16_free(&pl);
    for (int i = 1; i < V16I_N; i++) {                // "–"/"+" acesos 10% maiores; o ícone do Voltar 6%, como o menu
        double k = i == V16I_MENOS_HL || i == V16I_MAIS_HL ? s * 1.10 : i == V16I_ICONE ? s * 1.06 : s;
        if (!m16_scaled(&g_v16_src[i], k, &g_v16c.img[i])) { v16_uncache(); return 0; }
    }
    if (!m16_scaled(&g_v16_src[V16I_CAIXA], s * 1.06, &g_v16c.x[V16X_CAIXA_HL]) ||
        !m16_scaled(&g_v16_src[V16I_CAIXA_ON], s * 1.06, &g_v16c.x[V16X_CAIXA_ON_HL]) ||
        !m16_scaled(&g_v16_src[V16I_CAIXA], s, &g_v16c.x[V16X_CAIXA_OFF]) ||
        !m16_scaled(&g_v16_src[V16I_CAIXA_ON], s, &g_v16c.x[V16X_CAIXA_ON_OFF])) { v16_uncache(); return 0; }
    for (int j = V16X_CAIXA_OFF; j <= V16X_CAIXA_ON_OFF; j++) {   // apagadas: meio alfa (a cor é pré-multiplicada)
        M16_IMG *off = &g_v16c.x[j];
        for (size_t i = 0; i < (size_t)off->w * off->h * 4; i++) off->px[i] = (unsigned char)(off->px[i] / 2);
    }
    g_v16c.W = W; g_v16c.H = H; g_v16c.f = f;
    logf_("video16x9: imagens prontas para %dx%d (escala %.3f)", W, H, s);
    return 1;
}
static void v16_put(M16_IMG *out, const M16_IMG *im, double x, double y, int center) {   // em (x, y) do pacote
    M16_FIT f = g_v16c.f;
    int px = f.ox + (int)(x * f.s + 0.5), py = f.oy + (int)(y * f.s + 0.5);
    if (center) { px -= im->w / 2; py -= im->h / 2; }
    m16_over(out, im, px, py);
}
static void v16_cols(M16_IMG *out, const M16_IMG *im, int c0, int c1, int px, int py) {   // colunas c0..c1-1 de im
    if (c0 < 0) c0 = 0;
    if (c1 > im->w) c1 = im->w;
    for (int r = 0; c1 > c0 && r < im->h; r++) { M16_IMG row = { c1 - c0, 1, im->px + ((size_t)r * im->w + c0) * 4 }; m16_over(out, &row, px, py + r); }
}
static void v16_res_name(M16_IMG *out, int k, int st) {   // nome da linha k: glifos inteiros, depois só as letras
    char t[24]; int nw, nh; v16_nat(&nw, &nh);
    if (!v16_res_text(k, nw, nh, t, sizeof t)) return;
    int idx[24], xs[24], wd, n = v16_glyphs(&g_v16, t, idx, xs, 24, &wd);
    if (n <= 0) return;
    int base = st == 2 ? V16I_GLON : st == 1 ? V16I_GL : V16I_GLOFF;   // 0 e 3 (apagadas): cinza
    M16_FIT f = g_v16c.f;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < n; i++) {
            int g = idx[i];
            double X = g_v16.res[k].text_x + xs[i] - g_v16.gl.pen_dx, Y = g_v16.res[k].text_y - g_v16.gl.cap_dy;
            v16_cols(out, &g_v16c.img[base + pass], (int)(g_v16.gl.x[g] * f.s + 0.5), (int)((g_v16.gl.x[g] + g_v16.gl.w[g]) * f.s + 0.5),
                     f.ox + (int)(X * f.s + 0.5), f.oy + (int)(Y * f.s + 0.5));
        }
}
static void v16_row(M16_IMG *out, const V16_ROW *r, int st, int hl) {   // faixa do realce e a caixinha (estado st)
    if (hl) v16_put(out, &g_v16c.img[V16I_FAIXA], r->area.x0, (r->area.y0 + r->area.y1) / 2.0 - g_v16_src[V16I_FAIXA].h / 2.0, 0);
    const M16_IMG *src = &g_v16_src[st == 2 ? V16I_CAIXA_ON : V16I_CAIXA];
    double cx = r->box_x + src->w / 2.0, cy = r->box_y + src->h / 2.0;
    if (hl) v16_put(out, &g_v16c.x[st == 2 ? V16X_CAIXA_ON_HL : V16X_CAIXA_HL], cx, cy, 1);
    else v16_put(out, st == 2 ? &g_v16c.img[V16I_CAIXA_ON] : st == 1 ? &g_v16c.img[V16I_CAIXA] :
                      st == 3 ? &g_v16c.x[V16X_CAIXA_ON_OFF] : &g_v16c.x[V16X_CAIXA_OFF], r->box_x, r->box_y, 0);
}
static int v16_present(HDC dc) {
    if (!v16_scan() || g_winw <= 0 || g_winh <= 0 || !v16_cache(g_winw, g_winh)) return 0;
    if (!g_v16_dc || g_v16_bw != g_winw || g_v16_bh != g_winh) {
        if (g_v16_dc) { SelectObject(g_v16_dc, g_v16_old); DeleteObject(g_v16_bm); DeleteDC(g_v16_dc); g_v16_dc = NULL; }
        BITMAPINFO bi; memset(&bi, 0, sizeof bi);
        bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = g_winw; bi.bmiHeader.biHeight = -g_winh;
        bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
        HDC scr = GetDC(NULL); g_v16_dc = CreateCompatibleDC(scr);
        g_v16_bm = CreateDIBSection(scr, &bi, DIB_RGB_COLORS, (void **)&g_v16_bits, NULL, 0); ReleaseDC(NULL, scr);
        if (!g_v16_dc || !g_v16_bm) { if (g_v16_bm) DeleteObject(g_v16_bm); if (g_v16_dc) DeleteDC(g_v16_dc); g_v16_dc = NULL; g_v16_bm = NULL; return 0; }
        g_v16_old = SelectObject(g_v16_dc, g_v16_bm); g_v16_bw = g_winw; g_v16_bh = g_winh;
    }
    M16_IMG out = { g_winw, g_winh, g_v16_bits };
    memcpy(out.px, g_v16c.base.px, (size_t)g_winw * g_winh * 4);
    int states[V16_RES];
    for (int k = 0; k < V16_RES; k++) {
        int st = states[k] = v16_row_state(k);
        if (st < 0) continue;
        v16_row(&out, &g_v16.res[k], st, g_v16_hover == k && (st == 1 || st == 2));
        v16_res_name(&out, k, st);
    }
    for (int k = 0; k < V16_OPTS; k++) {
        int st = g_v16_chk[V16_GAME_RES + k] ? 2 : 1;
        v16_row(&out, &g_v16.opt[k], st, g_v16_hover == V16H_OPT + k);
        v16_put(&out, &g_v16c.img[V16I_OPT + 2 * k + (st == 2)], g_v16.opt[k].text_x, g_v16.opt[k].text_y, 0);
    }
    double s = g_v16c.f.s;                            // Brilho, como a barra do Som
    M16_IMG *ch = &g_v16c.img[V16I_CHEIA]; int fw = (int)(v16_fill_px(&g_v16, g_v16_val) * s + 0.5);
    v16_cols(&out, ch, 0, fw, g_v16c.f.ox + (int)(g_v16.bar.strip_x * s + 0.5), g_v16c.f.oy + (int)(g_v16.bar.strip_y * s + 0.5));
    int lit = g_v16_hover == V16H_BAR || g_v16_hover == V16H_MINUS || g_v16_hover == V16H_PLUS;
    v16_put(&out, &g_v16c.img[lit ? V16I_PUX_HL : V16I_PUX], v16_knob_cx(&g_v16, g_v16_val), g_v16.bar.knob_y + g_v16_src[V16I_PUX].h / 2.0, 1);
    const M16_RECT *mn = &g_v16.bar.minus, *pl = &g_v16.bar.plus;
    if (g_v16_hover == V16H_MINUS) v16_put(&out, &g_v16c.img[V16I_MENOS_HL], (mn->x0 + mn->x1) / 2.0, (mn->y0 + mn->y1) / 2.0, 1);
    if (g_v16_hover == V16H_PLUS) v16_put(&out, &g_v16c.img[V16I_MAIS_HL], (pl->x0 + pl->x1) / 2.0, (pl->y0 + pl->y1) / 2.0, 1);
    if (g_v16_hover == V16H_BACK) {
        const M16_IMG *ic = &g_v16_src[V16I_ICONE];
        v16_put(&out, &g_v16c.img[V16I_BRILHO], g_v16.back.glow_x, g_v16.back.glow_y, 0);
        v16_put(&out, &g_v16c.img[V16I_ICONE], g_v16.back.icon_x + ic->w / 2.0, g_v16.back.icon_y + ic->h / 2.0, 1);
        v16_put(&out, &g_v16c.img[V16I_ROTULO_HL], g_v16.back.hl_x, g_v16.back.hl_y, 0);
    } else v16_put(&out, &g_v16c.img[V16I_ROTULO], g_v16.back.lbl_x, g_v16.back.lbl_y, 0);
    GdiFlush();
    BitBlt(dc, 0, 0, g_winw, g_winh, g_v16_dc, 0, 0, SRCCOPY);
    static int last_h = -99, last_m = -1; static float last_v = -1;   // troca de realce ou de marcação
    int marks = 0;
    for (int k = 0; k < V16_RES; k++) marks = marks * 5 + states[k] + 1;
    for (int k = 0; k < V16_OPTS; k++) marks = marks * 2 + g_v16_chk[V16_GAME_RES + k];
    if (g_v16_hover != last_h || marks != last_m || g_v16_val != last_v) {
        static int nl; if (nl++ < 24) logf_("video16x9: realce %d, resolucoes %d%d%d%d%d%d, opcoes %d%d%d%d%d, brilho %.3f", g_v16_hover,
            states[0], states[1], states[2], states[3], states[4], states[5], g_v16_chk[5], g_v16_chk[6], g_v16_chk[7], g_v16_chk[8], g_v16_chk[9], g_v16_val);
        last_h = g_v16_hover; last_m = marks; last_v = g_v16_val;
    }
    return 1;
}
// ponto da janela -> ponto do jogo na tela de Vídeo: linha visível, barra, "-", "+" ou Voltar da arte -> centro do item
// do jogo; a linha do monitor, as apagadas e o resto -> um canto vazio (a do monitor é do mod: v16_click)
static int v16_map(int *x, int *y) {
    if (!v16_scan()) return 0;
    M16_FIT f = m16_fit(g_v16.w, g_v16.h, g_winw, g_winh); int k = -1;
    int h = v16_hit(&g_v16, f, *x, *y, &k), g = -1, hl = -1;
    if (h == V16_RES_ROW && k >= 0 && k < V16_GAME_RES && g_v16_vis[k]) g = hl = k;
    else if (h == V16_RES_ROW && k == V16_GAME_RES && v16_row_state(k) >= 0) hl = k;
    else if (h == V16_OPT_ROW && k >= 0 && k < V16_OPTS) { g = V16_GAME_RES + k; hl = V16H_OPT + k; }
    else if (h == V16_BAR) { g = V16G_BAR; hl = V16H_BAR; }
    else if (h == V16_MINUS) { g = V16G_MINUS; hl = V16H_MINUS; }
    else if (h == V16_PLUS) { g = V16G_PLUS; hl = V16H_PLUS; }
    else if (h == V16_BACK) { g = V16G_BACK; hl = V16H_BACK; }
    if (hl != g_v16_mouse) { g_v16_mouse = hl; g_dirty = 1; }
    int gx = 4, gy = 4;
    if (g >= 0) { gx = g_v16_it[g].x + g_v16_it[g].w / 2; gy = g_v16_it[g].y + g_v16_it[g].h / 2; }
    *x = gx; *y = gy;
    return 1;
}
// clique (botão esquerdo, ponto da janela) na linha do monitor: a resolução do monitor no jogo, a outra desmarcada
static void v16_click(int x, int y) {
    if (!v16_scan()) return;
    M16_FIT f = m16_fit(g_v16.w, g_v16.h, g_winw, g_winh); int k = -1;
    if (v16_hit(&g_v16, f, x, y, &k) != V16_RES_ROW || k != V16_GAME_RES || v16_row_state(k) < 0) return;
    int nw, nh; v16_nat(&nw, &nh);
    if (*(volatile DWORD *)0x639f80 != 0x14) { logf_("video16x9: config.pc com versao inesperada, resolucao nao alterada"); return; }
    volatile WORD *res = (volatile WORD *)0x639f90;
    int was_w = res[0], was_h = res[1], unchecked = 0;
    res[0] = (WORD)nw; res[1] = (WORD)nh;
    for (int r = 0; r < V16_GAME_RES; r++) {
        BYTE *it = g_v16_it[r].it;
        if (!it || !*(int *)(it + 0xa8)) continue;
        *(int *)(it + 0xa8) = 0; unchecked++;
        BYTE *grp = *(BYTE **)(it + 0xa4);             // o grupo guarda a marcada em +0xC (0x41aa10)
        if (grp && !IsBadWritePtr(grp + 0xc, 4) && *(BYTE **)(grp + 0xc) == it) *(BYTE **)(grp + 0xc) = NULL;
    }
    if (was_w != nw || was_h != nh || unchecked) logf_("video16x9: resolucao %dx%d -> %dx%d (a do monitor), %d desmarcada(s)", was_w, was_h, nw, nh, unchecked);
    g_dirty = 1;
}
// controle: linhas, "-", "+" e Voltar ganham a posição do desenho, e a linha do monitor entra como um item a mais
// (o clique dele cai em v16_click). Devolve o novo número de itens
static int v16_fe_fix(FEITEM *v, int n, int max) {
    if (!v16_scan() || !g_vw || !g_vh) return n;
    M16_FIT f = m16_fit(g_v16.w, g_v16.h, g_winw, g_winh);
    for (int k = 0; k < n; k++) {
        if (v[k].row >= 0) continue;
        const M16_RECT *a = NULL;
        for (int r = 0; r < V16_GAME_RES; r++) if (v[k].it == g_v16_it[r].it) a = &g_v16.res[r].area;
        for (int o = 0; o < V16_OPTS; o++) if (v[k].it == g_v16_it[V16_GAME_RES + o].it) a = &g_v16.opt[o].area;
        if (v[k].it == g_v16_it[V16G_MINUS].it) a = &g_v16.bar.minus;
        if (v[k].it == g_v16_it[V16G_PLUS].it) a = &g_v16.bar.plus;
        if (v[k].it == g_v16_it[V16G_BACK].it) a = &g_v16.back.area;
        if (a) l16_fe_rect(&v[k], f.ox + a->x0 * f.s, f.oy + a->y0 * f.s, f.ox + a->x1 * f.s, f.oy + a->y1 * f.s);
    }
    if (n < max && v16_row_state(V16_GAME_RES) >= 0) {
        const M16_RECT *a = &g_v16.res[V16_GAME_RES].area;
        if (!g_v16_virt[0x2c]) snprintf((char *)g_v16_virt + 0x2c, 32, "resolucao do monitor");   // nome no log do controle
        v[n].it = g_v16_virt; v[n].row = -1;
        l16_fe_rect(&v[n], f.ox + a->x0 * f.s, f.oy + a->y0 * f.s, f.ox + a->x1 * f.s, f.oy + a->y1 * f.s);
        n++;
    }
    return n;
}
// ---------------------------------------------------------------- tela de Controles 16:9 (pacote hd\controles16x9)
// As três telas de Controles do jogo (menu 2: Jogador 1 no teclado; 5: Jogador 2 no teclado; 6: joystick) com a arte
// do pacote. As teclas são o que o jogo escreve com DrawTextA em cada linha (guardadas em c16_capture); as caixinhas
// saem do número do menu; a linha esperando a tecla nova é a única cuja tecla o jogo escreve em outra cor, com o
// aviso dele na tela. O controle continua só nas caixinhas e no Voltar (o A gravaria a si mesmo como tecla nova).
// As contas ficam em ctl16.c.
enum { C16I_FUNDO, C16I_ACT, C16I_ACT_HL = C16I_ACT + C16_ACTIONS, C16I_ROT = C16I_ACT_HL + C16_ACTIONS,
       C16I_OPT = C16I_ROT + 2, C16I_CAIXA = C16I_OPT + 3 * C16_OPTS, C16I_CAIXA_ON, C16I_FAIXA, C16I_FAIXA_D, C16I_ICONE,
       C16I_BRILHO, C16I_ROTULO, C16I_ROTULO_HL, C16I_NSRC,
       C16I_CAIXA_OFF = C16I_NSRC, C16I_OPT_HL, C16I_N = C16I_OPT_HL + 2 * C16_OPTS };   // só no cache
static C16_LAYOUT g_c16; static int g_c16_state;        // 0 = não lido, 1 = pronto, -1 = sem pacote
static M16_IMG g_c16_src[C16I_NSRC];
static struct { int W, H; M16_FIT f; M16_IMG base, img[C16I_N]; HFONT key, warn; int key_cap, key_top, warn_cap, warn_top; } g_c16c;
static HDC g_c16_dc; static HBITMAP g_c16_bm; static HGDIOBJ g_c16_old; static unsigned char *g_c16_bits; static int g_c16_bw, g_c16_bh;
enum { C16_GMAX = 160 };
static BYTE *g_c16_its[C16_GMAX], *g_c16_hov[C16_GMAX]; static char g_c16_nms[C16_GMAX][32]; static C16_GITEM g_c16_gi[C16_GMAX];
static int g_c16_n, g_c16_menu, g_c16_hover = -1;       // item do jogo sob o ponteiro (índice em g_c16_gi)
static int g_c16_mouse = -1;                            // item sob o mouse pelo desenho (c16_map)
static C16_SCREEN g_c16s; static C16_KEYS g_c16k;
static int c16_read(const char *name, unsigned char **buf, long *size) {
    char p[MAX_PATH]; snprintf(p, sizeof p, "%s\\hd\\controles16x9\\%s", g_dir, name);
    FILE *f = fopen(p, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *b = n > 0 ? malloc((size_t)n + 1) : NULL;
    int ok = b && fread(b, 1, (size_t)n, f) == (size_t)n; fclose(f);
    if (!ok) { free(b); return 0; }
    b[n] = 0; *buf = b; *size = n; return 1;
}
static int c16_load(void) {
    if (g_c16_state) return g_c16_state > 0;
    g_c16_state = -1;
    if (!cfg.menu_hd) return 0;
    unsigned char *b; long n;
    if (!c16_read("layout.ini", &b, &n)) return 0;
    int ok = c16_parse((const char *)b, &g_c16); free(b);
    if (!ok) { logf_("controles 16:9: layout.ini invalido"); return 0; }
    char nm[C16I_NSRC][24];
    snprintf(nm[C16I_FUNDO], 24, "fundo.bmp");
    for (int a = 0; a < C16_ACTIONS; a++) { snprintf(nm[C16I_ACT + a], 24, "acao%02d.bmp", a); snprintf(nm[C16I_ACT_HL + a], 24, "acao%02d_hl.bmp", a); }
    for (int r = 0; r < 2; r++) snprintf(nm[C16I_ROT + r], 24, "rotulo%d.bmp", r);
    for (int k = 0; k < C16_OPTS; k++) {               // por opção: desmarcada, marcada, apagada
        snprintf(nm[C16I_OPT + 3 * k], 24, "opcao%d.bmp", k); snprintf(nm[C16I_OPT + 3 * k + 1], 24, "opcao%d_on.bmp", k);
        snprintf(nm[C16I_OPT + 3 * k + 2], 24, "opcao%d_off.bmp", k);
    }
    snprintf(nm[C16I_CAIXA], 24, "caixa.bmp"); snprintf(nm[C16I_CAIXA_ON], 24, "caixa_on.bmp");
    snprintf(nm[C16I_FAIXA], 24, "faixa.bmp"); snprintf(nm[C16I_FAIXA_D], 24, "faixa_dourada.bmp");
    snprintf(nm[C16I_ICONE], 24, "icone.bmp"); snprintf(nm[C16I_BRILHO], 24, "brilho.bmp");
    snprintf(nm[C16I_ROTULO], 24, "rotulo.bmp"); snprintf(nm[C16I_ROTULO_HL], 24, "rotulo_hl.bmp");
    for (int i = 0; ok && i < C16I_NSRC; i++) {
        ok = c16_read(nm[i], &b, &n) && (i == C16I_FUNDO ? m16_bmp_any(b, n, &g_c16_src[i]) : m16_bmp32(b, n, &g_c16_src[i]));
        if (ok) free(b); else logf_("controles 16:9: falta %s", nm[i]);
    }
    if (!ok) { for (int i = 0; i < C16I_NSRC; i++) m16_free(&g_c16_src[i]); return 0; }
    g_c16_state = 1;
    logf_("controles 16:9: pacote com fundo %dx%d", g_c16.w, g_c16.h);
    return 1;
}
static int c16_scan(void) {                           // uma das telas de Controles está na tela? (itens, menu, realce)
    if (g_gl_on || !g_hwnd || !c16_load()) return 0;
    int menu = *(volatile int *)0x63972c;
    if (!c16_menu(&g_c16k, menu)) { g_c16_mouse = -1; return 0; }   // fora dos Controles: nada de antes vale na volta
    BYTE *d = fe_menu(); if (!d) return 0;
    int n = 0;
    for (int pn = 0; d && pn < 16 && !IsBadReadPtr(d, 0x20); pn++, d = *(BYTE **)(d + 0x18)) {
        BYTE *it = *(BYTE **)(d + 8), *h = *(BYTE **)(d + 0x10);
        for (int k = 0; it && k < 96 && n < C16_GMAX && !IsBadReadPtr(it, 0x118); k++, it = *(BYTE **)(it + 0x110)) {
            memcpy(g_c16_nms[n], it + 0x2c, 32);
            if (!memchr(g_c16_nms[n], 0, 32)) g_c16_nms[n][0] = 0;
            g_c16_gi[n] = (C16_GITEM){ *(int *)(it + 0x6c), *(int *)(it + 0xac) != 0, *(int *)(it + 0x70), *(int *)(it + 0x74),
                                       *(int *)(it + 0x78), *(int *)(it + 0x7c), g_c16_nms[n] };
            g_c16_its[n] = it; g_c16_hov[n] = h; n++;
        }
    }
    if (!c16_match(&g_c16, g_c16_gi, n, &g_c16s)) return 0;
    g_c16_n = n;
    if (menu != g_c16_menu) { g_c16_menu = menu; logf_("controles 16:9: menu %d, %d linhas", menu, g_c16s.nrows); }
    g_c16_hover = -1;
    for (int i = 0; i < n; i++) if (g_c16_hov[i] == g_c16_its[i]) { g_c16_hover = i; break; }
    return 1;
}
// texto que o jogo escreve na tela de Controles: nome de linha (zera a tecla), tecla (com a cor) ou o aviso de espera
static void c16_capture(HDC d, LPCSTR t, int n, const RECT *rc) {
    if (!t || !rc || g_c16_state < 0 || !c16_scan()) return;
    int slot = -1, kind = c16_classify(g_c16_gi, &g_c16s, rc->left, rc->top, rc->right, t, n, &slot);
    if (kind == C16_T_NONE) return;
    unsigned col = (unsigned)GetTextColor(d) & 0xffffff;
    if (kind == C16_T_KEY && cfg.debug) {
        static unsigned seen[8]; static int ns;
        int i = 0; while (i < ns && seen[i] != col) i++;
        if (i == ns && ns < 8) { seen[ns++] = col; logf_("controles 16:9: tecla na vaga %d cor %06x", slot, col); }
    }
    c16_keys_put(&g_c16k, slot, kind, rc->left, t, n, col);
    g_dirty = 1;
}
static void c16_uncache(void) {
    m16_free(&g_c16c.base);
    for (int i = 0; i < C16I_N; i++) m16_free(&g_c16c.img[i]);
    if (g_c16c.key) DeleteObject(g_c16c.key);
    if (g_c16c.warn) DeleteObject(g_c16c.warn);
    g_c16c.key = g_c16c.warn = NULL; g_c16c.W = g_c16c.H = 0;
}
static HFONT c16_font(int cap, int *top) {             // Lilita One com a maiúscula de cap px; *top = do topo ao topo do H
    HDC sc = GetDC(NULL), m = CreateCompatibleDC(sc); ReleaseDC(NULL, sc);
    const char *face = g_lilita ? "Lilita One" : "Arial";
    HFONT probe = CreateFontA(-200, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, face);
    HGDIOBJ o = SelectObject(m, probe); GLYPHMETRICS gm; MAT2 id = { { 0, 1 }, { 0, 0 }, { 0, 0 }, { 0, 1 } };
    int capH = GetGlyphOutlineA(m, 'H', GGO_METRICS, &gm, 0, NULL, &id) != GDI_ERROR && gm.gmBlackBoxY ? (int)gm.gmBlackBoxY : 140;
    SelectObject(m, o); DeleteObject(probe);
    HFONT f = CreateFontA(-(int)(200.0 * cap / capH + 0.5), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, face);
    o = SelectObject(m, f); TEXTMETRICA tm; GetTextMetricsA(m, &tm);
    *top = tm.tmAscent - cap;
    if (GetGlyphOutlineA(m, 'H', GGO_METRICS, &gm, 0, NULL, &id) != GDI_ERROR) *top = tm.tmAscent - gm.gmptGlyphOrigin.y;
    SelectObject(m, o); DeleteDC(m);
    return f;
}
static int c16_cache(int W, int H) {                  // tudo já no tamanho da janela (uma vez por tamanho)
    if (g_c16c.W == W && g_c16c.H == H && g_c16c.base.px) return 1;
    c16_uncache();
    M16_FIT f = m16_fit(g_c16.w, g_c16.h, W, H); double s = f.s;
    M16_IMG pl; if (!m16_scaled(&g_c16_src[C16I_FUNDO], s, &pl)) return 0;
    g_c16c.base.w = W; g_c16c.base.h = H;
    if (!(g_c16c.base.px = calloc((size_t)W * H, 4))) { m16_free(&pl); return 0; }
    for (int i = 0; i < W * H; i++) g_c16c.base.px[i * 4 + 3] = 255;
    m16_over(&g_c16c.base, &pl, f.ox, f.oy); m16_free(&pl);
    for (int i = 1; i < C16I_NSRC; i++)                // ícone do Voltar realçado 6% maior, como no menu
        if (!m16_scaled(&g_c16_src[i], i == C16I_ICONE ? s * 1.06 : s, &g_c16c.img[i])) { c16_uncache(); return 0; }
    if (!m16_scaled(&g_c16_src[C16I_CAIXA], s, &g_c16c.img[C16I_CAIXA_OFF])) { c16_uncache(); return 0; }
    { M16_IMG *o = &g_c16c.img[C16I_CAIXA_OFF]; for (int i = 0; i < o->w * o->h * 4; i++) o->px[i] = (unsigned char)(o->px[i] / 2); }
    for (int k = 0; k < C16_OPTS; k++) for (int st = 0; st < 2; st++) {   // texto da opção sob o ponteiro
        M16_IMG *o = &g_c16c.img[C16I_OPT_HL + 2 * k + st];
        if (!m16_scaled(&g_c16_src[C16I_OPT + 3 * k + st], s, o)) { c16_uncache(); return 0; }
        if (!st) { m16_tint(o, 255, 218, 95); continue; }  // desmarcada (branca): dourada, como os nomes realçados
        for (int i = 0; i < o->w * o->h; i++) {           // marcada (azul-clara): mais clara
            unsigned char *p = o->px + i * 4;
            for (int c = 0; c < 3; c++) { int v = p[c] + (p[3] - p[c]) * 35 / 100; p[c] = (unsigned char)(v > p[3] ? p[3] : v); }
        }
    }
    g_c16c.key_cap = (int)(g_c16.key_cap * s + 0.5); if (g_c16c.key_cap < 6) g_c16c.key_cap = 6;
    g_c16c.warn_cap = (int)(g_c16.warn_cap * s + 0.5); if (g_c16c.warn_cap < 6) g_c16c.warn_cap = 6;
    g_c16c.key = c16_font(g_c16c.key_cap, &g_c16c.key_top);
    g_c16c.warn = c16_font(g_c16c.warn_cap, &g_c16c.warn_top);
    g_c16c.W = W; g_c16c.H = H; g_c16c.f = f;
    logf_("controles 16:9: imagens prontas para %dx%d (escala %.3f, tecla %d px)", W, H, s, g_c16c.key_cap);
    return 1;
}
static void c16_put(M16_IMG *out, int i, double x, double y, int center) {   // imagem i do cache em (x, y) do pacote
    M16_FIT f = g_c16c.f; const M16_IMG *im = &g_c16c.img[i];
    int px = f.ox + (int)(x * f.s + 0.5), py = f.oy + (int)(y * f.s + 0.5);
    if (center) { px -= im->w / 2; py -= im->h / 2; }
    m16_over(out, im, px, py);
}
// texto com contorno escuro (8 deslocamentos de 1/12 da letra): alinhado à direita em x (right) ou centrado em x, com
// a maiúscula centrada em cy; reduzido para caber em avail (pixels da janela)
static void c16_text(HDC m, const char *t, HFONT font, int cap, int cap_top, int x, int right, int cy, int avail, COLORREF col) {
    int len = (int)strlen(t); if (!len) return;
    HGDIOBJ o = SelectObject(m, font); HFONT small = NULL;
    SIZE sz; GetTextExtentPoint32A(m, t, len, &sz);
    double k = 1; c16_key_fit(sz.cx, avail, &k);
    if (k < 0.999) {
        LOGFONTA lf; GetObjectA(font, sizeof lf, &lf); lf.lfHeight = (LONG)(lf.lfHeight * k - 0.5);
        if (lf.lfHeight > -6) lf.lfHeight = -6;
        if ((small = CreateFontIndirectA(&lf)) != NULL) { SelectObject(m, small); cap = (int)(cap * k + 0.5); cap_top = (int)(cap_top * k + 0.5); GetTextExtentPoint32A(m, t, len, &sz); }
    }
    int tx = right ? x - sz.cx : x - sz.cx / 2, ty = cy - cap / 2 - cap_top, d = cap / 12 < 1 ? 1 : cap / 12;
    SetTextColor(m, RGB(16, 20, 44));
    for (int dx = -1; dx <= 1; dx++) for (int dy = -1; dy <= 1; dy++) if (dx || dy) TextOutA(m, tx + dx * d, ty + dy * d, t, len);
    SetTextColor(m, col); TextOutA(m, tx, ty, t, len);
    SelectObject(m, o); if (small) DeleteObject(small);
}
static int c16_present(HDC dc) {
    if (!c16_scan() || g_winw <= 0 || g_winh <= 0 || !c16_cache(g_winw, g_winh)) return 0;
    if (!g_c16_dc || g_c16_bw != g_winw || g_c16_bh != g_winh) {
        if (g_c16_dc) { SelectObject(g_c16_dc, g_c16_old); DeleteObject(g_c16_bm); DeleteDC(g_c16_dc); g_c16_dc = NULL; }
        BITMAPINFO bi; memset(&bi, 0, sizeof bi);
        bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = g_winw; bi.bmiHeader.biHeight = -g_winh;
        bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
        HDC scr = GetDC(NULL); g_c16_dc = CreateCompatibleDC(scr);
        g_c16_bm = CreateDIBSection(scr, &bi, DIB_RGB_COLORS, (void **)&g_c16_bits, NULL, 0); ReleaseDC(NULL, scr);
        if (!g_c16_dc || !g_c16_bm) { if (g_c16_bm) DeleteObject(g_c16_bm); if (g_c16_dc) DeleteDC(g_c16_dc); g_c16_dc = NULL; g_c16_bm = NULL; return 0; }
        g_c16_old = SelectObject(g_c16_dc, g_c16_bm); g_c16_bw = g_winw; g_c16_bh = g_winh;
    }
    M16_IMG out = { g_winw, g_winh, g_c16_bits };
    memcpy(out.px, g_c16c.base.px, (size_t)g_winw * g_winh * 4);
    const C16_LAYOUT *L = &g_c16; const C16_SCREEN *S = &g_c16s;
    unsigned on = 0;                                     // linhas que se clicam: só elas contam para a espera
    for (int s = 0; s < S->nrows; s++) if (g_c16_gi[S->row[s]].visible) on |= 1u << s;
    int wait = g_c16k.warn[0] ? c16_waiting(&g_c16k, S->nrows, on) : -1;   // só com o aviso do jogo na tela
    for (int s = 0; s < S->nrows; s++) {
        int a = S->act[s]; double cy = L->row_y + (double)s * L->row_pitch;
        int clickable = g_c16_gi[S->row[s]].visible;
        if (s == wait) c16_put(&out, C16I_FAIXA_D, L->band_x0, cy - L->band_h / 2.0, 0);
        else if (clickable && (g_c16_hover == S->row[s] || g_c16_mouse == S->row[s])) c16_put(&out, C16I_FAIXA, L->band_x0, cy - L->band_h / 2.0, 0);
        c16_put(&out, (s == wait ? C16I_ACT_HL : C16I_ACT) + a, L->name_x + L->act_dx[a], cy + L->act_dy[a], 0);
    }
    for (int r = 0; r < 2; r++) c16_put(&out, C16I_ROT + r, L->label_x[r], L->label_y[r], 0);
    for (int k = 0; k < C16_OPTS; k++) {
        int st = c16_opt_state(g_c16_menu, k, g_c16_gi[S->opt[k]].visible);
        c16_put(&out, st == 2 ? C16I_CAIXA_ON : st == 1 ? C16I_CAIXA : C16I_CAIXA_OFF, L->opt[k].box_x, L->opt[k].box_y, 0);
        int lit = st > 0 && g_c16_hover == S->opt[k];
        int img = lit ? C16I_OPT_HL + 2 * k + (st == 2) : C16I_OPT + 3 * k + (st == 2 ? 1 : st == 1 ? 0 : 2);
        c16_put(&out, img, L->opt[k].txt_x, L->opt[k].txt_y, 0);
    }
    if (g_c16_hover == S->back) {
        const M16_IMG *ic = &g_c16_src[C16I_ICONE];
        c16_put(&out, C16I_BRILHO, L->back.glow_x, L->back.glow_y, 0);
        c16_put(&out, C16I_ICONE, L->back.icon_x + ic->w / 2.0, L->back.icon_y + ic->h / 2.0, 1);
        c16_put(&out, C16I_ROTULO_HL, L->back.hl_x, L->back.hl_y, 0);
    } else c16_put(&out, C16I_ROTULO, L->back.lbl_x, L->back.lbl_y, 0);   // a mão fica no fundo
    GdiFlush();
    M16_FIT f = g_c16c.f; SetBkMode(g_c16_dc, TRANSPARENT);
    int kend = f.ox + (int)(L->key_end * f.s + 0.5), avail = (int)((L->key_end - L->key_x0) * f.s);
    for (int s = 0; s < S->nrows; s++) {
        char kt[96]; if (!c16_key_text(&g_c16k, s, kt, sizeof kt)) continue;
        int cy = f.oy + (int)((L->row_y + (double)s * L->row_pitch) * f.s + 0.5);
        c16_text(g_c16_dc, kt, g_c16c.key, g_c16c.key_cap, g_c16c.key_top, kend, 1, cy, avail, RGB(252, 253, 254));
    }
    if (wait >= 0)
        c16_text(g_c16_dc, g_c16k.warn, g_c16c.warn, g_c16c.warn_cap, g_c16c.warn_top, f.ox + (int)(L->warn_cx * f.s + 0.5), 0,
                 f.oy + (int)(L->warn_cy * f.s + 0.5), (int)(L->warn_w * f.s), RGB(255, 236, 150));
    GdiFlush();
    BitBlt(dc, 0, 0, g_winw, g_winh, g_c16_dc, 0, 0, SRCCOPY);
    return 1;
}
// ponto da janela -> ponto do jogo nas telas de Controles: linha clicável, opção ativa ou Voltar -> centro do item do
// jogo; fora deles, um canto vazio. A faixa sob o ponteiro só muda com o jogo redesenhando: marca para desenhar de novo
static int c16_map(int *x, int *y) {
    if (!c16_scan()) return 0;
    M16_FIT f = m16_fit(g_c16.w, g_c16.h, g_winw, g_winh); int idx = -1;
    int h = c16_hit(&g_c16, &g_c16s, f, *x, *y, &idx), g = -1;
    if (h == C16_ROW && idx >= 0 && idx < g_c16s.nrows && g_c16_gi[g_c16s.row[idx]].visible) g = g_c16s.row[idx];
    else if (h == C16_OPT && idx >= 0 && idx < C16_OPTS && g_c16_gi[g_c16s.opt[idx]].visible) g = g_c16s.opt[idx];
    else if (h == C16_BACK) g = g_c16s.back;
    if (g != g_c16_mouse) { g_c16_mouse = g; g_dirty = 1; }
    int gx = 4, gy = 4;
    if (g >= 0) { gx = g_c16_gi[g].x + g_c16_gi[g].w / 2; gy = g_c16_gi[g].y + g_c16_gi[g].h / 2; }
    *x = gx; *y = gy;
    return 1;
}
// controle: as opções e o Voltar ganham a posição do desenho (as linhas não entram: o jogo espera uma tecla)
static void c16_fe_fix(FEITEM *v, int n) {
    if (!c16_scan() || !g_vw || !g_vh) return;
    M16_FIT f = m16_fit(g_c16.w, g_c16.h, g_winw, g_winh);
    for (int k = 0; k < n; k++) {
        if (v[k].row >= 0) continue;
        const M16_RECT *a = NULL;
        for (int o = 0; o < C16_OPTS; o++) if (v[k].it == g_c16_its[g_c16s.opt[o]]) a = &g_c16.opt[o].area;
        if (v[k].it == g_c16_its[g_c16s.back]) a = &g_c16.back.area;
        if (a) l16_fe_rect(&v[k], f.ox + a->x0 * f.s, f.oy + a->y0 * f.s, f.ox + a->x1 * f.s, f.oy + a->y1 * f.s);
    }
}
static void fe_point(const FEITEM *f, POINT *p) {      // centro do item em coordenadas da janela
    double mx = f->x + f->w / 2.0, my = f->y + f->h / 2.0;
    p->x = g_vx + (int)(mx * g_vw / g_gw); p->y = g_vy + (int)(my * g_vh / g_gh);
}
static void fe_hover(const FEITEM *f) {
    POINT p; fe_point(f, &p);
    POINT s = p; ClientToScreen(g_hwnd, &s);
    SetCursorPos(s.x, s.y);
    padcur_apply(padcur_nav(&g_padcur, s.x, s.y));
    PostMessageA(g_hwnd, WM_MOUSEMOVE, 0, MAKELPARAM(p.x, p.y));
}
static void fe_click(const FEITEM *f) {
    POINT p; fe_point(f, &p);
    fe_hover(f);
    PostMessageA(g_hwnd, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(p.x, p.y));
    PostMessageA(g_hwnd, WM_LBUTTONUP, 0, MAKELPARAM(p.x, p.y));
}
static int fe_find(const FEITEM *v, int n, BYTE *it, int row) {
    for (int i = 0; i < n; i++) if (v[i].it == it && v[i].row == row) return i;
    return -1;
}
static int fe_under_cursor(const FEITEM *v, int n) {     // item sob o cursor do mouse, se houver
    POINT c; if (!GetCursorPos(&c) || !ScreenToClient(g_hwnd, &c) || !g_vw || !g_vh) return -1;
    double mx = (double)(c.x - g_vx) * g_gw / g_vw, my = (double)(c.y - g_vy) * g_gh / g_vh;
    for (int i = 0; i < n; i++) if (mx >= v[i].x && mx < v[i].x + v[i].w && my >= v[i].y && my < v[i].y + v[i].h) return i;
    return -1;
}
static int fe_first(const FEITEM *v, int n) {            // a 1ª linha da lista de jogos salvos, senão o mais acima
    for (int i = 0; i < n; i++) if (v[i].row >= 0) return i;
    int b = -1;
    for (int i = 0; i < n; i++) if (b < 0 || v[i].y + v[i].h / 2 < v[b].y + v[b].h / 2 - 8 || (abs(v[i].y + v[i].h / 2 - (v[b].y + v[b].h / 2)) <= 8 && v[i].x < v[b].x)) b = i;
    return b;
}
static int fe_step(const FEITEM *v, int n, int cur, int dx, int dy) {
    double cx = v[cur].x + v[cur].w / 2.0, cy = v[cur].y + v[cur].h / 2.0, best = 1e9; int b = -1;
    for (int i = 0; i < n; i++) {
        if (i == cur) continue;
        double vx = v[i].x + v[i].w / 2.0 - cx, vy = v[i].y + v[i].h / 2.0 - cy;
        double along = vx * dx + vy * dy, side = fabs(vx * dy - vy * dx);
        if (along <= 4) continue;                       // só o que está na direção pedida
        double sc = along + 2.5 * side;
        if (sc < best) { best = sc; b = i; }
    }
    return b;
}
static void fe_pad(void) {
    static DWORD last; static WORD prev; static int dir_prev, have_focus, f_row; static BYTE *f_it, *f_menu;
    static DWORD dir_next;
    DWORD now = GetTickCount();
    if (now - last < 10) return;
    last = now;
    BYTE *d = fe_menu();
    if (!d || *(volatile int *)0x639730 || !g_hwnd || !game_has_focus()) { prev = 0xffff; dir_prev = 0; padcur_apply(padcur_leave(&g_padcur)); return; }
    if (!x_GetState) { static int tried; if (tried) return; tried = 1; init_xinput(); if (!x_GetState) return; }
    XSTATE st; int got = -1;
    for (DWORD i = 0; i < 4 && got < 0; i++) if (x_GetState(i, &st) == 0) got = (int)i;
    if (got < 0) memset(&st, 0, sizeof st);
    if (cfg.debug) {                                      // debug: I/K/J/L = direcional, U = A, O = B (sem controle)
        static const struct { int vk; WORD bit; } sim[] = { { 'I', XB_UP }, { 'K', XB_DOWN }, { 'J', XB_LEFT }, { 'L', XB_RIGHT }, { 'U', XB_A }, { 'O', XB_B } };
        for (int i = 0; i < 6; i++) if (GetAsyncKeyState(sim[i].vk) & 0x8000) { st.Gamepad.wButtons |= sim[i].bit; got = 0; }
    }
    if (got < 0) { prev = 0; dir_prev = 0; return; }
    WORD b = st.Gamepad.wButtons;
    if (cfg.swap_ab) { WORD a = b & XB_A, bb = b & XB_B; b &= ~(XB_A | XB_B); if (a) b |= XB_B; if (bb) b |= XB_A; }
    int lx = st.Gamepad.sThumbLX, ly = st.Gamepad.sThumbLY, dir = 0;
    if ((b & XB_UP) || ly > 16000) dir = 1; else if ((b & XB_DOWN) || ly < -16000) dir = 2;
    else if ((b & XB_LEFT) || lx < -16000) dir = 3; else if ((b & XB_RIGHT) || lx > 16000) dir = 4;
    if (prev == 0xffff) { prev = b; dir_prev = dir; return; }   // botões já apertados ao entrar no menu: ignora
    WORD pressed = b & ~prev; prev = b;
    if (d != f_menu) { f_menu = d; have_focus = 0; }     // trocou de tela
    FEITEM v[96]; int n = fe_collect(d, v, 96);
    if (!n) return;
    m16_fe_fix(v, n);
    n = l16_fe_fix(v, n);
    s16_fe_fix(v, n);
    n = v16_fe_fix(v, n, 96);
    c16_fe_fix(v, n);
    int cur = have_focus ? fe_find(v, n, f_it, f_row) : -1;
    int fire = 0;
    if (dir && dir != dir_prev) { fire = 1; dir_next = now + 380; }
    else if (dir && (int)(now - dir_next) >= 0) { fire = 1; dir_next = now + 130; }
    dir_prev = dir;
    if (fire) {
        int u = fe_under_cursor(v, n);
        if (u >= 0 && u != cur && !have_focus) cur = u;   // começa de onde o mouse estava
        int nx;
        if (cur >= 0 && (dir == 1 || dir == 2)) {         // tela de carregar 16:9: rola a lista nas pontas
            int row; if (l16_pad_scroll(&v[cur], dir == 1 ? -1 : 1, &row)) { f_it = v[cur].it; f_row = row; have_focus = 1; return; }
        }
        if (cur < 0) nx = u >= 0 ? u : fe_first(v, n);
        else nx = fe_step(v, n, cur, dir == 3 ? -1 : dir == 4 ? 1 : 0, dir == 1 ? -1 : dir == 2 ? 1 : 0);
        if (nx < 0) nx = cur;
        if (nx >= 0) { f_it = v[nx].it; f_row = v[nx].row; have_focus = 1; fe_hover(&v[nx]); }
        return;
    }
    if (pressed & (XB_A | XB_START)) {
        if (cur < 0) cur = fe_under_cursor(v, n);
        if (cur < 0) { int f0 = fe_first(v, n); if (f0 >= 0) { f_it = v[f0].it; f_row = v[f0].row; have_focus = 1; fe_hover(&v[f0]); } return; }
        f_it = v[cur].it; f_row = v[cur].row; have_focus = 1;
        fe_click(&v[cur]);
        if (v[cur].row >= 0)                              // escolheu um jogo salvo: o foco vai para "Carregar"
            for (int i = 0; i < n; i++) if (v[i].row < 0 && fe_at(&v[i], 539, 355)) { f_it = v[i].it; f_row = -1; fe_hover(&v[i]); break; }
        static int nlog; if (nlog++ < 20) { char t[24]; int j = 0; BYTE *tx = v[cur].it + 0x2c; for (; j < 23 && tx[j] >= 32; j++) t[j] = (char)tx[j]; t[j] = 0; logf_("controle no menu: clique em '%s'", t); }
        return;
    }
    if (pressed & XB_B) {                                 // "Voltar": a mãozinha em (35,375) de cada tela
        for (int i = 0; i < n; i++) if (v[i].row < 0 && fe_at(&v[i], 35, 375)) { have_focus = 0; fe_click(&v[i]); return; }
    }
}


// ---------------------------------------------------------------- diagnóstico
typedef UINT (WINAPI *PFN_GDT)(LPCSTR);
typedef BOOL (WINAPI *PFN_GVI)(LPCSTR, LPSTR, DWORD, LPDWORD, LPDWORD, LPDWORD, LPSTR, DWORD);
typedef HANDLE (WINAPI *PFN_CFA)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
typedef int (WINAPI *PFN_MBA)(HWND, LPCSTR, LPCSTR, UINT);
typedef HWND (WINAPI *PFN_FWA)(LPCSTR, LPCSTR);
typedef void (WINAPI *PFN_EP)(UINT);
static PFN_GDT r_GetDriveTypeA; static PFN_GVI r_GetVolumeInformationA; static PFN_CFA r_CreateFileA;
static PFN_MBA r_MessageBoxA; static PFN_FWA r_FindWindowA; static PFN_EP r_ExitProcess;
static int n_cf;
static UINT WINAPI h_GetDriveTypeA(LPCSTR p) { UINT r = r_GetDriveTypeA(p); static int n; if (cfg.debug && n++ < 40) logf_("GetDriveTypeA(%s) -> %u", p ? p : "(null)", r); return r; }
static BOOL WINAPI h_GetVolumeInformationA(LPCSTR root, LPSTR name, DWORD nl, LPDWORD sn, LPDWORD ml, LPDWORD fl, LPSTR fs, DWORD fsl) {
    BOOL r = r_GetVolumeInformationA(root, name, nl, sn, ml, fl, fs, fsl);
    static int n; if (n++ < 40) logf_("GetVolumeInformationA(%s) -> %d rotulo '%s'", root ? root : "(null)", r, (r && name) ? name : "");
    return r;
}
static HANDLE WINAPI h_CreateFileA(LPCSTR f, DWORD a, DWORD sh, LPSECURITY_ATTRIBUTES sa, DWORD c, DWORD fl, HANDLE t) {
    HANDLE h = r_CreateFileA(f, a, sh, sa, c, fl, t);
    if (cfg.debug ? n_cf++ < 300 : (h == INVALID_HANDLE_VALUE && f && (strstr(f, "speech") || strstr(f, "SPEECH")) && n_cf++ < 20))
        logf_("CreateFileA(%s) -> %s", f ? f : "(null)", h == INVALID_HANDLE_VALUE ? "FALHOU" : "ok");
    return h;
}
static int WINAPI h_MessageBoxA(HWND w, LPCSTR t, LPCSTR c, UINT u) { logf_("MessageBoxA('%s', '%s')", c ? c : "", t ? t : ""); return r_MessageBoxA(w, t, c, u); }
static HWND WINAPI h_FindWindowA(LPCSTR c, LPCSTR t) { HWND r = r_FindWindowA(c, t); logf_("FindWindowA(%s, %s) -> %p", HIWORD(c) ? c : "#", t ? t : "(null)", (void *)r); return r; }
static void WINAPI h_ExitProcess(UINT c) { logf_("ExitProcess(%u)", c); r_ExitProcess(c); }
static LONG CALLBACK veh(EXCEPTION_POINTERS *e) {
    DWORD code = e->ExceptionRecord->ExceptionCode;
    if (code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_ILLEGAL_INSTRUCTION || code == EXCEPTION_INT_DIVIDE_BY_ZERO || code == EXCEPTION_STACK_OVERFLOW || code == EXCEPTION_PRIV_INSTRUCTION) {
        static int n; if (n++ < 10) logf_("EXCECAO %08lx em %p (eip %08lx) dados %08lx %08lx", code, e->ExceptionRecord->ExceptionAddress, e->ContextRecord->Eip,
            e->ExceptionRecord->NumberParameters > 0 ? (DWORD)e->ExceptionRecord->ExceptionInformation[0] : 0,
            e->ExceptionRecord->NumberParameters > 1 ? (DWORD)e->ExceptionRecord->ExceptionInformation[1] : 0);
        if (n <= 3) {                                  // onde: módulo + deslocamento, registradores e endereços de retorno na pilha
            CONTEXT *c = e->ContextRecord;
            char mod[MAX_PATH] = "?"; HMODULE hm = NULL;
            if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)e->ExceptionRecord->ExceptionAddress, &hm))
                GetModuleFileNameA(hm, mod, sizeof mod);
            const char *b = strrchr(mod, '\\');
            logf_("  modulo %s + %lx | eax %08lx ebx %08lx ecx %08lx edx %08lx esi %08lx edi %08lx ebp %08lx esp %08lx",
                  b ? b + 1 : mod, (DWORD)((BYTE *)e->ExceptionRecord->ExceptionAddress - (BYTE *)hm),
                  c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp);
            const DWORD *sp = (const DWORD *)c->Esp; int k = 0;
            for (int i = 0; i < 256 && k < 8; i++) {
                MEMORY_BASIC_INFORMATION mi;
                if (!VirtualQuery(sp + i, &mi, sizeof mi) || mi.State != MEM_COMMIT) break;
                HMODULE rm = NULL; DWORD v = sp[i];
                if (v < 0x10000 || !GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)v, &rm)) continue;
                char rn[MAX_PATH]; GetModuleFileNameA(rm, rn, sizeof rn);
                const char *rb = strrchr(rn, '\\');
                logf_("  pilha+%03x: %s + %lx", i * 4, rb ? rb + 1 : rn, v - (DWORD)rm);
                k++;
            }
        }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
static DWORD g_main_tid;
// diagnóstico de travamento: endereço de código (de um módulo carregado), "modulo+deslocamento" e a memória
static int diag_is_code(uint32_t v, void *ctx) {
    (void)ctx; HMODULE m = NULL;
    return GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)(uintptr_t)v, &m) && m;
}
static void diag_modoff(DWORD a, char *buf, size_t n) {
    HMODULE m = NULL; char p[MAX_PATH] = "?";
    if (a && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)(uintptr_t)a, &m) && m)
        GetModuleFileNameA(m, p, sizeof p);
    const char *b = strrchr(p, '\\');
    if (m) snprintf(buf, n, "%s+%lx", b ? b + 1 : p, (unsigned long)(a - (DWORD)(uintptr_t)m));
    else snprintf(buf, n, "%08lx", (unsigned long)a);
}
static void diag_mem(char *buf, size_t n) {
    MEMORYSTATUSEX ms; memset(&ms, 0, sizeof ms); ms.dwLength = sizeof ms; GlobalMemoryStatusEx(&ms);
    SIZE_T big = 0; MEMORY_BASIC_INFORMATION mi; BYTE *p = (BYTE *)0x10000;
    while (VirtualQuery(p, &mi, sizeof mi) == sizeof mi) {
        if (mi.State == MEM_FREE && mi.RegionSize > big) big = mi.RegionSize;
        BYTE *q = (BYTE *)mi.BaseAddress + mi.RegionSize;
        if (q <= p) break;
        p = q;
    }
    snprintf(buf, n, "enderecos usados %lu MB de %lu, maior bloco livre %lu MB",
             (unsigned long)((ms.ullTotalVirtual - ms.ullAvailVirtual) >> 20), (unsigned long)(ms.ullTotalVirtual >> 20), (unsigned long)(big >> 20));
}
// pool de nós de 0x78 bytes do jogo (base em 0x4d28c4, quantidade em 0x4d28c8, vem da fase + 5): quando ele
// enche, o pedido de nó (0x460970) devolve 0 e o jogo fica preso num "jmp $" (0x469142..0x469158)
static volatile short g_node_count;     // quantidade que o alocador 0x460970 lê depois da 1ª fase (pool maior do mod)
static volatile LONG g_alloc_patched;   // 1 = alocador lendo g_node_count; -1 = bytes inesperados, nada mudou
static BYTE *g_node_pool;               // pool maior do mod (32767 nós de 0x78 bytes)
static void diag_nodes(int *used, int *total, DWORD *base_out) {
    *used = -1; *total = 0; *base_out = 0;
    DWORD base = *(volatile DWORD *)0x4d28c4;   // durante o carregamento a base volta a ser a da fase: aí vale a word do jogo
    short cnt = g_alloc_patched > 0 && base == (DWORD)(ULONG_PTR)g_node_pool ? g_node_count : *(volatile short *)0x4d28c8;
    if (cnt <= 0 || !base) return;
    MEMORY_BASIC_INFORMATION mi;
    if (!VirtualQuery((LPCVOID)(uintptr_t)base, &mi, sizeof mi) || mi.State != MEM_COMMIT
        || (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS))
        || (BYTE *)mi.BaseAddress + mi.RegionSize < (BYTE *)(uintptr_t)base + (size_t)cnt * 0x78) return;
    *total = cnt; *base_out = base;
    *used = diag_pool_used((const uint8_t *)(uintptr_t)base, cnt, 0x78, 4);
}
static DWORD WINAPI heartbeat(LPVOID p) {
    (void)p;
    HANDLE th = OpenThread(THREAD_GET_CONTEXT | THREAD_SUSPEND_RESUME, FALSE, g_main_tid);
    for (int i = 0; i < 15; i++) {
        Sleep(2000);
        DWORD eip = 0;
        if (th && SuspendThread(th) != (DWORD)-1) {
            CONTEXT c; c.ContextFlags = CONTEXT_CONTROL;
            if (GetThreadContext(th, &c)) eip = c.Eip;
            ResumeThread(th);
        }
        logf_("vivo: quadros %ld, janela %p, eip da thread principal %08lx", g_frames, (void *)g_hwnd, eip);
    }
    // depois da abertura, vigia a sessão toda: jogo parado (nenhum quadro novo) anota onde a thread principal está,
    // e a cada 2 minutos anota a memória (o jogo é de 32 bits, sem LAA: 2 GB de endereços)
    long last = g_frames; int stalled = 0, reports = 0, node_peak = 0, node_logged = -1, node_total = 0; LONG node_level = 0;
    for (unsigned tick = 1; th; tick++) {
        Sleep(1000);
        long f = g_frames;
        if (f > 0 && f == last) stalled++; else { stalled = 0; last = f; }
        int nu, nt; DWORD nb; diag_nodes(&nu, &nt, &nb); (void)nb;
        if (g_level_loads != node_level || nt != node_total) { node_level = g_level_loads; node_total = nt; node_peak = 0; node_logged = -1; }
        if (nu > node_peak) node_peak = nu;
        if (!stalled && tick % 10 == 0 && nt && node_peak != node_logged) {
            logf_("nos do jogo (0x78): %d de %d em uso, pico %d nesta fase", nu, nt, node_peak); node_logged = node_peak;
        }
        if (!stalled && tick % 120 == 0) { char m[160]; diag_mem(m, sizeof m); logf_("memoria: %s", m); }
        if (!stalled || !diag_stall_report(stalled) || reports >= 20) continue;
        reports++;
        CONTEXT c; memset(&c, 0, sizeof c); c.ContextFlags = CONTEXT_FULL;
        uint32_t stk[512]; int ns = 0, got = 0;
        if (SuspendThread(th) != (DWORD)-1) {             // só copia com a thread parada: nada de log nem malloc aqui
            if (GetThreadContext(th, &c)) {
                got = 1;
                MEMORY_BASIC_INFORMATION mi;
                if (VirtualQuery((LPCVOID)(uintptr_t)c.Esp, &mi, sizeof mi) && mi.State == MEM_COMMIT) {
                    size_t room = ((BYTE *)mi.BaseAddress + mi.RegionSize - (BYTE *)(uintptr_t)c.Esp) / 4;
                    ns = room < 512 ? (int)room : 512;
                    memcpy(stk, (const void *)(uintptr_t)c.Esp, (size_t)ns * 4);
                }
            }
            ResumeThread(th);
        }
        char m[160], where[MAX_PATH + 16]; diag_mem(m, sizeof m);
        diag_modoff(got ? c.Eip : 0, where, sizeof where);
        logf_("parado ha %d s (quadros %ld): eip %s | eax %08lx ebx %08lx ecx %08lx edx %08lx esi %08lx edi %08lx ebp %08lx esp %08lx | %s",
              stalled, f, where, c.Eax, c.Ebx, c.Ecx, c.Edx, c.Esi, c.Edi, c.Ebp, c.Esp, m);
        uint32_t ra[14]; int nr = diag_ret_addrs(stk, ns, diag_is_code, NULL, ra, 14);
        char line[1400]; size_t at = 0; line[0] = 0;
        for (int i = 0; i < nr && at < sizeof line - 80; i++) {
            char one[MAX_PATH + 16]; diag_modoff(ra[i], one, sizeof one);
            at += (size_t)snprintf(line + at, sizeof line - at, "%s%s", i ? ", " : "", one);
        }
        logf_("  pilha: %s", nr ? line : "(nada)");
        logf_("  nos do jogo (0x78): %d de %d em uso, pico %d nesta fase", nu, nt, node_peak);
    }
    if (th) CloseHandle(th);
    return 0;
}


// ---------------------------------------------------------------- idioma
// O idioma vem do registro (HKCU\Software\Infogrames\...\language). Se ele não bater com as falas do CD
// (o disco PT-BR só tem SPEECH\05), o jogo fica em inglês e sem vozes. language=-1 no ini: detecta pelo CD.
typedef LONG (WINAPI *PFN_RQV)(HKEY, LPCSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
static PFN_RQV r_RegQueryValueExA;
static int g_lang = -1;
static int detect_language(void) {
    if (cfg.language >= 0) return cfg.language;
    for (char d = 'C'; d <= 'Z'; d++) {
        char root[4] = { d, ':', '\\', 0 };
        if (GetDriveTypeA(root) != DRIVE_CDROM) continue;
        char pat[MAX_PATH]; snprintf(pat, sizeof pat, "%c:\\Datas\\SPEECH\\*", d);
        WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(pat, &fd);
        if (h == INVALID_HANDLE_VALUE) continue;
        int found = -1;
        do { if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] >= '0' && fd.cFileName[0] <= '9') found = atoi(fd.cFileName); } while (found < 0 && FindNextFileA(h, &fd));
        FindClose(h);
        if (found >= 0) { logf_("idioma detectado pelas falas do CD (%c:): %02d", d, found); return found; }
    }
    // sem CD: procura falas copiadas para a pasta do jogo
    char pat[MAX_PATH]; snprintf(pat, sizeof pat, "%s\\..\\SPEECH\\*", g_dir);
    WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        int found = -1;
        do { if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] >= '0' && fd.cFileName[0] <= '9') found = atoi(fd.cFileName); } while (found < 0 && FindNextFileA(h, &fd));
        FindClose(h);
        if (found >= 0) return found;
    }
    return -1;
}
static int fake_install_path(char *out, DWORD cap);
#define FAKE_KEY_ ((HKEY)(ULONG_PTR)0x7B1B2001)
static int dir_is_bin(void) { const char *b = strrchr(g_dir, '\\'); return b && !_stricmp(b + 1, "bin"); }
static LONG WINAPI h_RegQueryValueExA(HKEY k, LPCSTR name, LPDWORD res, LPDWORD type, LPBYTE data, LPDWORD cb) {
    LONG r;
    DWORD cap = cb ? *cb : 0;
    if (k != FAKE_KEY_ && name && !_stricmp(name, "installation path")) {
        r = r_RegQueryValueExA(k, name, res, type, data, cb);
        // cópia da pasta do jogo: usa a pasta de onde ele está rodando, não a da instalação original
        char want[MAX_PATH], got[MAX_PATH] = "";
        if (r == ERROR_SUCCESS && data && cb && dir_is_bin() && fake_install_path(want, sizeof want)) {
            snprintf(got, sizeof got, "%.*s", (int)(*cb < sizeof got ? *cb : sizeof got - 1), (char *)data);
            size_t n = strlen(got); while (n && got[n - 1] == '\\') got[--n] = 0;
            if (_stricmp(got, want) && strlen(want) + 1 <= cap) {
                logf_("installation path: %s -> %s (pasta atual do jogo)", got, want);
                strcpy((char *)data, want); *cb = (DWORD)strlen(want) + 1;
            } else logf_("installation path: %s", got);
        }
        return r;
    }
    if (k == FAKE_KEY_) {
        r = ERROR_FILE_NOT_FOUND;
        if (name && !_stricmp(name, "installation path") && data && cb && fake_install_path((char *)data, *cb)) {
            *cb = (DWORD)strlen((char *)data) + 1; if (type) *type = REG_SZ; r = ERROR_SUCCESS;
            logf_("installation path (sem registro) -> %s", (char *)data);
        }
        if (!name || _stricmp(name, "language")) return r;
    } else r = r_RegQueryValueExA(k, name, res, type, data, cb);
    if (name && !_stricmp(name, "language")) {
        if (g_lang < 0) g_lang = detect_language();
        DWORD orig = (r == ERROR_SUCCESS && data && cb && *cb >= 1) ? data[0] : 0xffffffff;
        if (g_lang >= 0 && data && cb && *cb >= 4) {
            *(DWORD *)data = (DWORD)g_lang; *cb = 4; if (type) *type = REG_DWORD; r = ERROR_SUCCESS;
        }
        logf_("registro language: %ld -> %d", (long)orig, g_lang);
    }
    return r;
}

// ---------------------------------------------------------------- resolução nativa 4:3
// O motor desenha em pixels da resolução configurada; com 16:9 a imagem fica esticada. native_res=1 grava no
// config.pc a maior resolução 4:3 que cabe no monitor (ex.: 1920x1440 num monitor 2560x1440).
static void *detour(DWORD va, const BYTE *expect, int n, void *hook, const char *name);
typedef void (__cdecl *PFN_LoadCfg)(void);
static PFN_LoadCfg r_LoadCfg;
static void apply_config_mem(void) {
    BYTE *c = (BYTE *)0x639f80;
    if (*(DWORD *)c != 0x14) { logf_("config.pc: versao %lu inesperada, nada alterado", *(DWORD *)c); return; }
    int *renderer = (int *)(c + 0x04);             // 2 = OpenGL padrão do sistema (4/5 = a última tentativa falhou; 0 e 1 = os
                                                   // outros drivers OpenGL da lista do jogo, 3dfx e SGI por software: o exe não tem Direct3D)
    if (cfg.force_gl && *renderer != 2) { logf_("config.pc: renderizador %d -> 2 (OpenGL)", *renderer); *renderer = 2; }
    WORD *res = (WORD *)(c + 0x10);
    if (cfg.game_res == 1 && g_nat_w > 0) {
        if (res[0] != g_nat_w || res[1] != g_nat_h) { logf_("config.pc: resolucao %ux%u -> %dx%d", res[0], res[1], g_nat_w, g_nat_h); res[0] = (WORD)g_nat_w; res[1] = (WORD)g_nat_h; }
        else logf_("config.pc: resolucao %dx%d", g_nat_w, g_nat_h);
    }
}
static void __cdecl h_LoadCfg(void) { r_LoadCfg(); apply_config_mem(); }
// O jogo ajusta matiz/saturação/brilho (menu Vídeo) em cada paleta antes de montar as texturas (0x407d30). Com
// saturação alta, cores originais diferentes podem virar a mesma, e o desenho da textura mudaria conforme o ajuste do
// jogador. Aqui elas continuam diferentes (no máximo 1 ou 2 níveis num canal, invisível): a lista HD e os ícones do
// controle reconhecem as texturas pelo desenho, com qualquer ajuste de cor.
typedef void (__cdecl *PFN_AdjPal)(BYTE *pal);
static PFN_AdjPal r_AdjPal;
static void __cdecl h_AdjPal(BYTE *pal) {
    if (va_decide() == VA_SCENE) return;            // 0.15: cores originais; o ajuste do menu Vídeo vai no fim da cena
    int n = *(int *)(pal + 0x0c); DWORD *e = *(DWORD **)(pal + 0x14);
    DWORD *orig = (n > 1 && n <= 4096 && e) ? malloc((size_t)n * 4) : NULL;
    if (orig) memcpy(orig, e, (size_t)n * 4);
    r_AdjPal(pal);
    if (!orig) return;
    // canal que passou de 255 na conta do jogo e "deu a volta" vira 255 (ver ca_fix_wrap): era a pele manchada da
    // Vovó e do Piu-Piu com o Brilho alto
    double hue = *(volatile double *)0x63a050, sat = *(volatile double *)0x63a058, val = *(volatile double *)0x63a060;
    int wraps = 0;
    for (int i = 0; i < n; i++) wraps += ca_fix_wrap((const unsigned char *)&orig[i], (unsigned char *)&e[i], hue, sat, val);
    static int nw; if (wraps && nw++ < 10) logf_("paleta de %d cores: %d canais estourados pelo ajuste de cor do jogo, corrigidos (matiz %.0f, saturacao %.2f, brilho %.2f)", n, wraps, hue, sat, val);
    int fixed = 0;
    for (int i = 1; i < n; i++) {
        int same = -1;
        for (int j = 0; j < i; j++) if (!((orig[j] ^ orig[i]) & 0xffffff)) { same = j; break; }
        if (same >= 0) { e[i] = (e[i] & 0xff000000u) | (e[same] & 0xffffffu); continue; }   // mesma cor: igual
        DWORD a0 = e[i];
        for (int k = 0; k <= 48; k++) {
            DWORD c = a0;
            if (k) {                                // ±1, ±2 ... em cada canal
                int d = (k - 1) / 6 + 1, ch = ((k - 1) / 2) % 3, sg = (k - 1) % 2 ? -1 : 1;
                int v = (int)((a0 >> (8 * ch)) & 255) + sg * d;
                if (v < 0 || v > 255) continue;
                c = (a0 & ~(255u << (8 * ch))) | ((DWORD)v << (8 * ch));
            }
            int clash = 0;
            for (int j = 0; j < i; j++) if (!((e[j] ^ c) & 0xffffff)) { clash = 1; break; }
            if (!clash) { if (k) fixed++; e[i] = c; break; }
        }
    }
    free(orig);
    static int nlog; if (fixed && nlog++ < 10) logf_("paleta de %d cores: %d cores separadas apos o ajuste de cor do jogo", n, fixed);
}
static void install_pal_hook(void) {
    if (!cfg.hd_tex && !cfg.dump_tex && !(cfg.xinput && cfg.pad_prompts == 2) && !cfg.video_scene) return;
    static const BYTE e[] = { 0x55, 0x8b, 0xec, 0x83, 0xe4, 0xf8 };
    r_AdjPal = (PFN_AdjPal)detour(0x407d30, e, sizeof e, (void *)h_AdjPal, "ajuste de cor das paletas");
}
static void native_res(void) {
    HMONITOR m = MonitorFromPoint((POINT){0, 0}, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi; mi.cbSize = sizeof mi;
    if (!GetMonitorInfoA(m, &mi)) return;
    int w = mi.rcMonitor.right - mi.rcMonitor.left, h = mi.rcMonitor.bottom - mi.rcMonitor.top;
    if (cfg.aspect == 1) { if (w * 3 > h * 4) w = h * 4 / 3; else h = w * 3 / 4; }
    else if (cfg.aspect == 2 && w * 3 < h * 4) h = w * 3 / 4;   // monitor mais "quadrado" que 4:3 (5:4): faixas em cima e embaixo
    w &= ~7; h &= ~1;
    g_nat_w = w; g_nat_h = h;
    // o jogo carrega o config.pc em 0x415e10; depois dele a DLL ajusta resolução e renderizador na memória
    // (o jogo grava o arquivo sozinho logo em seguida). Sem o gancho, grava direto no arquivo.
    static const BYTE e[] = { 0x56, 0x6a, 0x00, 0x6a, 0x00 };
    r_LoadCfg = (PFN_LoadCfg)detour(0x415e10, e, sizeof e, (void *)h_LoadCfg, "config.pc");
    if (r_LoadCfg || cfg.game_res != 1) return;
    char path[MAX_PATH]; snprintf(path, sizeof path, "%s\\config.pc", g_dir);
    FILE *f = fopen(path, "r+b");
    if (!f) return;
    unsigned short cur[2];
    if (fseek(f, 0x10, SEEK_SET) == 0 && fread(cur, 2, 2, f) == 2 && (cur[0] != w || cur[1] != h)) {
        unsigned short nw[2] = { (unsigned short)w, (unsigned short)h };
        fseek(f, 0x10, SEEK_SET); fwrite(nw, 2, 2, f);
        logf_("config.pc (arquivo): resolucao %ux%u -> %dx%d", cur[0], cur[1], w, h);
    }
    fclose(f);
}


// ---------------------------------------------------------------- DirectInput: teclado do jogo
// O jogo lê o teclado com IDirectInputDevice::GetDeviceState(256 bytes, códigos DIK). O controle é somado ali.
typedef HRESULT (WINAPI *PFN_DI_CreateDevice)(void *self, REFGUID g, void **dev, void *outer);
typedef HRESULT (WINAPI *PFN_DID_GetDeviceState)(void *self, DWORD cb, void *data);
static PFN_DI_CreateDevice r_DI_CreateDevice;
static PFN_DID_GetDeviceState r_DID_GetDeviceState;
static void *g_kbd;
static const GUID k_GUID_SysKeyboard = { 0x6F1D2B61, 0xD5A0, 0x11CF, { 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00 } };

static void patch_vtbl(void **vtbl, int idx, void *hook, void **orig) {
    if (vtbl[idx] == hook) return;
    if (!*orig) *orig = vtbl[idx];
    DWORD old; VirtualProtect(&vtbl[idx], 4, PAGE_EXECUTE_READWRITE, &old);
    vtbl[idx] = hook;
    VirtualProtect(&vtbl[idx], 4, old, &old);
}
static int vk_down(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }
static HRESULT WINAPI h_DID_GetDeviceState(void *self, DWORD cb, void *data) {
    HRESULT r = r_DID_GetDeviceState(self, cb, data);
    if (self == g_kbd && cb == 256 && data && cfg.debug && SUCCEEDED(r) && g_hwnd && GetForegroundWindow() == g_hwnd)
        kbd_merge(data, vk_down);                   // debug: teclas que o Windows vê (Esc, Enter, setas), para testar de longe
    if (self == g_kbd && cb == 256 && data && cfg.xinput) {
        poll_pad();
        BYTE *k = data; int any = 0;
        for (int i = 0; i < 256; i++) if (g_paddik[i]) { any = 1; break; }
        if (any) {
            if (FAILED(r)) memset(k, 0, 256);   // teclado não adquirido: entrega só o controle
            for (int i = 0; i < 256; i++) k[i] |= g_paddik[i];
            r = 0;
        }
    }
    return r;
}

static HRESULT WINAPI h_DI_CreateDevice(void *self, REFGUID g, void **dev, void *outer) {
    HRESULT r = r_DI_CreateDevice(self, g, dev, outer);
    if (r == 0 && dev && *dev && g && IsEqualGUID(g, &k_GUID_SysKeyboard)) {
        g_kbd = *dev;
        patch_vtbl(*(void ***)*dev, 9, (void *)h_DID_GetDeviceState, (void **)&r_DID_GetDeviceState);
        static int n; if (n++ < 5) logf_("DirectInput: teclado %p (controle ligado nele)", *dev);
    }
    return r;
}
static void hook_dinput(void *di) {
    if (!di || !cfg.enabled) return;
    patch_vtbl(*(void ***)di, 3, (void *)h_DI_CreateDevice, (void **)&r_DI_CreateDevice);
}


// ---------------------------------------------------------------- widescreen (Hor+)
// O motor projeta em "pixels de PlayStation" (512x240) e escala por sx = largura/512 e sy = altura/240.
// Em 16:9 isso estica a imagem. Aqui a função de tela (0x405ef0) roda como se a tela fosse 4:3 (mesma altura),
// o que mantém todas as escalas certas, e depois os limites de tela/recorte recebem a largura real:
// a projeção passa a mostrar mais cenário dos lados em vez de esticar.
static volatile LONG g_kx;
typedef void (__cdecl *PFN_SetScreen)(int w, int h, int bw, int bh);
typedef void (__cdecl *PFN_SetClip)(int n, int f, int w, int h);
static PFN_SetScreen r_SetScreen;
static int g_ws_on;
// Modelos 3D presos à tela (ícones do HUD: cenoura, moeda de ouro, claquete; objetos de menus): 0x404d40 posiciona
// cada um em x * largura / 512. No widescreen isso os empurrava para as bordas, longe dos números 2D, que ficam no
// 4:3 central. O operando de largura dessa conta passa a ler g_hud_w (= largura 4:3 no widescreen).
static volatile DWORD g_hud_w = 640;
static void __cdecl h_SetScreen(int w, int h, int bw, int bh) {
    w &= 0xffff; h &= 0xffff;
    if (cfg.aspect == 2 && w * 3 > h * 4 + 3) {
        int w43 = (h * 4 / 3) & ~1;
        bw &= 0xffff; bh &= 0xffff;
        r_SetScreen(w43, h, bw, bh);
        int hw = w / 2;
        *(WORD *)0x639ec4 = (WORD)w;
        *(WORD *)0x639ec8 = (WORD)hw;
        *(float *)0x63c054 = (float)-hw;
        *(float *)0x63bf90 = (float)(hw - 1);
        *(int *)0x63c050 = -hw;
        *(int *)0x63bf8c = hw - 1;
        *(int *)0x639f64 = hw;
        *(WORD *)0x639ed0 = (WORD)((bw * w + w43 / 2) / w43);   // caminho 2D que usa largura/base: mesma escala sx
        ((PFN_SetClip)0x409760)(0, 0x7fff, w, h);
        g_ws_on = 1;
        g_kx = (LONG)((long long)4096 * w43 / w);
        g_hud_w = (DWORD)w43;
        logf_("widescreen: tela %dx%d com escalas de %dx%d (base %dx%d), sx %.3f sy %.3f", w, h, w43, h, bw, bh, *(float *)0x639ef0, *(float *)0x639ef4);
    } else {
        r_SetScreen(w, h, bw, bh);
        g_ws_on = 0;
        g_kx = 4096;
        g_hud_w = (DWORD)w;
        logf_("tela %dx%d (base %dx%d)", w, h, bw, bh);
    }
}
static void patch_dword(DWORD va, DWORD expect, DWORD val, const char *name);
static void install_widescreen(void) {
    static const BYTE expect[] = { 0x8b, 0x4c, 0x24, 0x04, 0x8b, 0x44, 0x24, 0x0c };
    BYTE *site = (BYTE *)0x405ef0;
    if (memcmp(site, expect, sizeof expect)) { logf_("widescreen: bytes inesperados em 0x405ef0, desligado"); return; }
    BYTE *tr = VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tr) return;
    memcpy(tr, site, 8);
    tr[8] = 0xE9; *(DWORD *)(tr + 9) = (DWORD)(site + 8) - (DWORD)(tr + 13);
    r_SetScreen = (PFN_SetScreen)tr;
    DWORD old; VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old);
    site[0] = 0xE9; *(DWORD *)(site + 1) = (DWORD)h_SetScreen - (DWORD)(site + 5);
    VirtualProtect(site, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, 5);
    logf_("widescreen: gancho em 0x405ef0 instalado");
    patch_dword(0x404dda, 0x639ec4, (DWORD)&g_hud_w, "HUD 3D");   // mov ecx, [0x639ec4] -> mov ecx, [g_hud_w]
    if (*(DWORD *)0x404dda == (DWORD)&g_hud_w) logf_("HUD 3D: icones alinhados ao 4:3 central");
}


// ---------------------------------------------------------------- distância de visão
// 0x409840(a, b): corte de profundidade de cada parte do mundo. "Nível de Detalhes" escolhe a (baixo), a meia (médio)
// ou b (alto); b também é o limite máximo (malha simplificada e objetos fixos). Os dois são multiplicados por
// draw_distance/100, até 0x7FFF (tamanho da tabela de ordenação). O céu/fundo (0x7D00) fica como está.
typedef void (__cdecl *PFN_SetCut)(int a, int b);
static PFN_SetCut r_SetCut;
static void __cdecl h_SetCut(int a, int b) {
    {   // registra os pares (a, b) distintos que as fases usam (diagnóstico da distância de visão)
        static int seen[64][2], ns;
        int k, found = 0;
        for (k = 0; k < ns; k++) if (seen[k][0] == a && seen[k][1] == b) { found = 1; break; }
        if (!found && ns < 64) { seen[ns][0] = a; seen[ns][1] = b; ns++; logf_("corte de profundidade da fase: a=%d b=%d", a, b); }
    }
    if (cfg.draw_dist != 100 && b > 0 && b < 0x7d00 && a >= 0 && a <= 0x7fff) {
        long long k = cfg.draw_dist;
        int a2 = (int)(a * k / 100), b2 = (int)(b * k / 100);
        if (a2 > 0x7fff) a2 = 0x7fff;
        if (b2 > 0x7fff) b2 = 0x7fff;
        static int last_a = -1, last_b = -1, n;
        if ((a != last_a || b != last_b) && n < 40) { n++; last_a = a; last_b = b; logf_("distancia: corte %d/%d -> %d/%d", a, b, a2, b2); }
        a = a2; b = b2;
    }
    r_SetCut(a, b);
}

// desvio genérico: copia n bytes (instruções inteiras, sem endereços relativos) para um trampolim
static void *detour(DWORD va, const BYTE *expect, int n, void *hook, const char *name) {
    BYTE *site = (BYTE *)va;
    if (memcmp(site, expect, n)) { logf_("%s: bytes inesperados em %08lx, desligado", name, va); return NULL; }
    BYTE *tr = VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tr) return NULL;
    memcpy(tr, site, n);
    tr[n] = 0xE9; *(DWORD *)(tr + n + 1) = (DWORD)(site + n) - (DWORD)(tr + n + 5);
    DWORD old; VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old);
    site[0] = 0xE9; *(DWORD *)(site + 1) = (DWORD)hook - (DWORD)(site + 5);
    VirtualProtect(site, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, 5);
    logf_("%s: gancho em %08lx", name, va);
    return tr;
}
static void patch_dword(DWORD va, DWORD expect, DWORD val, const char *name) {
    DWORD *p = (DWORD *)va;
    if (*p != expect) { logf_("%s: valor inesperado em %08lx", name, va); return; }
    DWORD old; VirtualProtect(p, 4, PAGE_EXECUTE_READWRITE, &old);
    *p = val;
    VirtualProtect(p, 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 4);
}
static void install_draw_distance(void) {
    // buffers do motor 4x maiores: mais cenário visível = mais polígonos por quadro
    patch_dword(0x459f9e, 0xf4240, 0x3d0900, "buffer de primitivas (tamanho)");
    patch_dword(0x459fa9, 0xf4240, 0x3d0900, "buffer de primitivas (fim)");
    patch_dword(0x424f90, 0x111700, 0x445c00, "buffer de vertices GL");
    if (cfg.draw_dist == 100) return;
    static const BYTE e[] = { 0x8b, 0x4c, 0x24, 0x04, 0xa1, 0x74, 0x08, 0x4d, 0x00 };
    r_SetCut = (PFN_SetCut)detour(0x409840, e, sizeof e, (void *)h_SetCut, "distancia de visao");
    logf_("distancia de visao: %d%%", cfg.draw_dist);
}


// ---------------------------------------------------------------- instalação sem registro (pasta copiada)
// O jogo lê HKCU\Software\Infogrames\Bugs Bunny & Taz - Time Busters\"installation path" e muda a pasta de
// trabalho para <caminho>\bin; sem a chave ele fecha. Se ela não existir, a DLL responde com a pasta dela.
#define FAKE_KEY ((HKEY)(ULONG_PTR)0x7B1B2001)
typedef LONG (WINAPI *PFN_ROK)(HKEY, LPCSTR, DWORD, REGSAM, PHKEY);
typedef LONG (WINAPI *PFN_RCK)(HKEY);
static PFN_ROK r_RegOpenKeyExA;
static PFN_RCK r_RegCloseKey;
static LONG WINAPI h_RegOpenKeyExA(HKEY k, LPCSTR sub, DWORD o, REGSAM sam, PHKEY out) {
    LONG r = r_RegOpenKeyExA(k, sub, o, sam, out);
    if (r != ERROR_SUCCESS && k == HKEY_CURRENT_USER && sub && out && !_stricmp(sub, "Software\\Infogrames\\Bugs Bunny & Taz - Time Busters")) {
        logf_("registro do jogo ausente: usando a pasta da DLL como instalacao");
        *out = FAKE_KEY; r = ERROR_SUCCESS;
    }
    return r;
}
static LONG WINAPI h_RegCloseKey(HKEY k) { return k == FAKE_KEY ? ERROR_SUCCESS : r_RegCloseKey(k); }
static int fake_install_path(char *out, DWORD cap) {
    char p[MAX_PATH]; snprintf(p, sizeof p, "%s", g_dir);
    char *s = strrchr(p, '\\'); if (s) *s = 0;                 // pasta acima de bin
    if (strlen(p) + 1 > cap) return 0;
    strcpy(out, p);
    return 1;
}

// ---------------------------------------------------------------- objetos: alcance e frustum
// Lista de visão 0x45eee0: objeto com +0x6e & 2 é desligado (nem atualiza, nem desenha) quando a distância até a
// câmera passa do alcance word[+0x76] — é o "brotar" de itens e personagens. O alcance é multiplicado por
// object_distance/100. No widescreen, o teste de frustum (coeficientes do 4:3) recebe x * 4:3/largura, para os
// objetos das laterais não sumirem.
static volatile LONG g_kr = 512;     // alcance x g_kr / 256
static volatile LONG g_klod = 1024;  // distância da câmera / (g_klod / 256) antes de escolher o LOD do modelo
static volatile LONG g_kx = 4096;    // x do frustum x g_kx / 4096 (declarado antes, valor inicial aqui)
static BYTE *stub_mem(int n) { return VirtualAlloc(NULL, n, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); }
static int put_jmp(BYTE *at, void *to) { at[0] = 0xE9; *(DWORD *)(at + 1) = (DWORD)to - (DWORD)(at + 5); return 5; }
static int put_jcc(BYTE *at, BYTE cc, void *to) { at[0] = 0x0F; at[1] = cc; *(DWORD *)(at + 2) = (DWORD)to - (DWORD)(at + 6); return 6; }
static void write_site(DWORD va, const BYTE *expect, int n, void *stub, const char *name) {
    BYTE *site = (BYTE *)va;
    DWORD old; VirtualProtect(site, n, PAGE_EXECUTE_READWRITE, &old);
    put_jmp(site, stub);
    for (int i = 5; i < n; i++) site[i] = 0x90;
    VirtualProtect(site, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, n);
    (void)expect;
    logf_("%s: gancho em %08lx", name, va);
}
// Alcance de cada objeto: o jogo compara a distância com o alcance do objeto (word +0x76) e desliga quem está fora.
// O mod multiplica esse alcance.
static DWORD __cdecl range_decide(const BYTE *o, DWORD dist, DWORD range) {
    (void)dist;
    // objetos de lógica (categoria 0x10: sem modelo, gatilhos e pontos de passagem) não ganham nada visível com o
    // alcance maior e, ligados de longe, mexem no jogo (o Piu-Piu ia parar num ponto distante): alcance original
    if (o[0x31] == 0x10) return range;
    return (DWORD)(((unsigned long long)range * (DWORD)g_kr) >> 8);
}
static void install_object_hooks(void) {
    g_kr = cfg.actor_dist * 256 / 100;
    // alcance: 0x45f36b  mov ecx,[esi] / cmp ecx,eax / jbe 0x45f381   (fora: 0x45f371)
    static const BYTE e1[] = { 0x8b, 0x0e, 0x3b, 0xc8, 0x76, 0x10 };
    if (!memcmp((void *)0x45f36b, e1, sizeof e1)) {
        BYTE *st = stub_mem(64), *p = st;
        *p++ = 0x51; *p++ = 0x52;                                         // push ecx / push edx
        *p++ = 0x50;                                                      // push eax (alcance do objeto)
        *p++ = 0xff; *p++ = 0x36;                                         // push dword [esi] (distância)
        *p++ = 0x53;                                                      // push ebx (objeto)
        *p++ = 0xe8; *(DWORD *)p = (DWORD)range_decide - (DWORD)(p + 4); p += 4;   // call range_decide -> eax
        *p++ = 0x83; *p++ = 0xc4; *p++ = 0x0c;                            // add esp, 12
        *p++ = 0x5a; *p++ = 0x59;                                         // pop edx / pop ecx
        *p++ = 0x8b; *p++ = 0x0e;                                         // mov ecx, [esi]
        *p++ = 0x3b; *p++ = 0xc8;                                         // cmp ecx, eax
        p += put_jcc(p, 0x86, (void *)0x45f381);                         // jbe dentro
        p += put_jmp(p, (void *)0x45f371);                               // fora
        write_site(0x45f36b, e1, sizeof e1, st, "alcance dos objetos");
        logf_("alcance dos objetos: %d%%", cfg.actor_dist);
    } else logf_("alcance dos objetos: bytes inesperados, desligado");

    // frustum, bloco 1: 0x45f6db  mov si,[esi] / test si,si   -> volta em 0x45f6e1
    static const BYTE f1[] = { 0x66, 0x8b, 0x36, 0x66, 0x85, 0xf6 };
    // bloco 2: 0x45f8ea  mov si,[esi] / add edx,ecx            -> volta em 0x45f8ef
    static const BYTE f2[] = { 0x66, 0x8b, 0x36, 0x03, 0xd1 };
    // bloco 3: 0x45fa7f  mov ecx,[edi] / add esp,0x30          -> volta em 0x45fa84
    static const BYTE f3[] = { 0x8b, 0x0f, 0x83, 0xc4, 0x30 };
    if (!memcmp((void *)0x45f6db, f1, sizeof f1) && !memcmp((void *)0x45f8ea, f2, sizeof f2) && !memcmp((void *)0x45fa7f, f3, sizeof f3)) {
        BYTE *st, *p;
        st = stub_mem(64); p = st;
        *p++ = 0x0f; *p++ = 0xbf; *p++ = 0x36;                            // movsx esi, word [esi]
        *p++ = 0x0f; *p++ = 0xaf; *p++ = 0x35; *(DWORD *)p = (DWORD)&g_kx; p += 4;   // imul esi, [g_kx]
        *p++ = 0xc1; *p++ = 0xfe; *p++ = 0x0c;                            // sar esi, 12
        *p++ = 0x66; *p++ = 0x85; *p++ = 0xf6;                            // test si, si
        p += put_jmp(p, (void *)0x45f6e1);
        write_site(0x45f6db, f1, sizeof f1, st, "frustum 1");
        st = stub_mem(64); p = st;
        *p++ = 0x0f; *p++ = 0xbf; *p++ = 0x36;                            // movsx esi, word [esi]
        *p++ = 0x0f; *p++ = 0xaf; *p++ = 0x35; *(DWORD *)p = (DWORD)&g_kx; p += 4;   // imul esi, [g_kx]
        *p++ = 0xc1; *p++ = 0xfe; *p++ = 0x0c;                            // sar esi, 12
        *p++ = 0x03; *p++ = 0xd1;                                         // add edx, ecx
        p += put_jmp(p, (void *)0x45f8ef);
        write_site(0x45f8ea, f2, sizeof f2, st, "frustum 2");
        st = stub_mem(64); p = st;
        *p++ = 0x8b; *p++ = 0x0f;                                         // mov ecx, [edi]
        *p++ = 0x0f; *p++ = 0xaf; *p++ = 0x0d; *(DWORD *)p = (DWORD)&g_kx; p += 4;   // imul ecx, [g_kx]
        *p++ = 0xc1; *p++ = 0xf9; *p++ = 0x0c;                            // sar ecx, 12
        *p++ = 0x83; *p++ = 0xc4; *p++ = 0x30;                            // add esp, 0x30
        p += put_jmp(p, (void *)0x45fa84);
        write_site(0x45fa7f, f3, sizeof f3, st, "frustum 3");
    } else logf_("frustum dos objetos: bytes inesperados, desligado");

    // LOD dos modelos: 0x45f3f2 compara a distância (em [esi]) com byte[+0x121]*256 e byte[+0x122]*256 para trocar
    // para os modelos simplificados. A distância é dividida por lod_distance/100 logo antes (histerese incluída).
    g_klod = cfg.lod_dist * 256 / 100;
    static const BYTE l1[] = { 0x33, 0xc0, 0x8a, 0xa3, 0x21, 0x01, 0x00, 0x00 };   // xor eax,eax / mov ah,[ebx+0x121]
    if (cfg.lod_dist == 100) logf_("LOD dos modelos: original");
    else if (!memcmp((void *)0x45f3f2, l1, sizeof l1)) {
        BYTE *st = stub_mem(64), *p = st;
        *p++ = 0x51; *p++ = 0x52;                                          // push ecx / push edx
        *p++ = 0x8b; *p++ = 0x06;                                          // mov eax, [esi]
        *p++ = 0xb9; *(DWORD *)p = 0x100; p += 4;                          // mov ecx, 256
        *p++ = 0xf7; *p++ = 0xe1;                                          // mul ecx
        *p++ = 0xf7; *p++ = 0x35; *(DWORD *)p = (DWORD)&g_klod; p += 4;   // div dword [g_klod]
        *p++ = 0x89; *p++ = 0x06;                                          // mov [esi], eax
        *p++ = 0x5a; *p++ = 0x59;                                          // pop edx / pop ecx
        memcpy(p, l1, sizeof l1); p += sizeof l1;                         // instruções originais
        p += put_jmp(p, (void *)0x45f3fa);
        write_site(0x45f3f2, l1, sizeof l1, st, "LOD dos modelos");
        logf_("LOD dos modelos: %d%%", cfg.lod_dist);
    } else logf_("LOD dos modelos: bytes inesperados, desligado");
}


// ---------------------------------------------------------------- dicas de botão com controle conectado
// As mensagens do jogo mostram a tecla configurada entre aspas ("'d' para pular"), pelo op 0x14 do texto
// (0x467667 chama 0x40fbe0 = GetKeyNameText). Com o controle conectado, a chamada passa por aqui e devolve o botão
// do Xbox: um byte de ícone da fonte (button_prompts=2, ícones redesenhados) ou o nome ("A", "LB"...).
static volatile BYTE g_kn_icon;  // a última chamada devolveu um ícone (o texto sai sem aspas)
static int btn_for_scancode(int sc) {
    const DWORD *keys = (const DWORD *)(0x639f80 + 0x4c);     // teclas atuais do jogador 1 (config.pc na memória)
    int a = cfg.swap_ab ? BTN_B : BTN_A, b = cfg.swap_ab ? BTN_A : BTN_B;
    if (sc == (int)keys[K_JUMP]) return a;
    if (sc == (int)keys[K_KICK]) return BTN_X;
    if (sc == (int)keys[K_EARS]) return b;
    if (sc == (int)keys[K_ACTION]) return BTN_Y;
    if (sc == (int)keys[K_FRIEND]) return BTN_LB;
    if (sc == (int)keys[K_CAMSW]) return BTN_RB;
    if (sc == (int)keys[K_CAML]) return cfg.inv_trig ? BTN_RT : BTN_LT;
    if (sc == (int)keys[K_CAMR]) return cfg.inv_trig ? BTN_LT : BTN_RT;
    if (sc == 0x1c && cfg.a_enter) return a;
    if (sc == 0x01) return BTN_START;
    if (sc == 0x3e) return b;                               // "menu anterior": B volta, como no Xbox (o View também)
    return -1;
}
typedef int (__cdecl *PFN_KeyName)(int sc, char *buf);
static int __cdecl kn_text(int sc, char *buf) {
    if (sc == 0x3e) { DWORD t = GetTickCount(); g_f4_prompt_tick = t ? t : 1; }
    if (cfg.xinput && cfg.pad_prompts && g_pad_on && buf) {
        int b = btn_for_scancode(sc);
        if (b >= 0) {
            if (cfg.pad_prompts == 2 && pad_icon_char(b)) { buf[0] = (char)pad_icon_char(b); buf[1] = 0; g_kn_icon = 1; return 1; }
            strcpy(buf, k_btn_name[b]); g_kn_icon = 0;
            return (int)strlen(buf);
        }
    }
    g_kn_icon = 0;
    return ((PFN_KeyName)0x40fbe0)(sc, buf);
}
// ---- menus "nome ... valor" centrados (Configuração > Som etc.): os x dos textos do jogo são trocados na memória,
// antes de a função de texto lê-los, pelo original + o deslocamento medido no quadro anterior (menu_center.c)
static struct { BYTE *p; short orig, written; } g_mc_x[96]; static int g_mc_xn;   // x original de cada trecho visto
static struct { BYTE *p; MC_RUN r; } g_mc_cur[64]; static int g_mc_curn;           // trechos do quadro atual
static BYTE *g_mc_used[64]; static int g_mc_usedn, g_mc_shift;                     // decisão do quadro anterior
static int mc_orig(BYTE *p) {                         // x original guardado (ou o atual, se o texto é novo/mudou)
    short cur = (short)(p[0] << 8 | p[1]);
    for (int i = 0; i < g_mc_xn; i++) if (g_mc_x[i].p == p) {
        if (cur != g_mc_x[i].written) { g_mc_x[i].orig = cur; g_mc_x[i].written = cur; }
        return i;
    }
    int i = g_mc_xn < 96 ? g_mc_xn++ : (int)(GetTickCount() % 96);
    g_mc_x[i].p = p; g_mc_x[i].orig = cur; g_mc_x[i].written = cur;
    return i;
}
static void mc_text(BYTE *s) {
    int len = 0;                                       // tamanho até o 0x18, com cada op conferido
    for (int o = 0; o < 4096; ) {
        if (IsBadReadPtr(s + o, 3)) return;
        int code = s[o], l = s[o + 1] << 8 | s[o + 2];
        if (code == 0x18) { len = o + 3; break; }
        if (l < 3) return;
        o += l;
    }
    if (!len || IsBadReadPtr(s, len)) return;
    float sc = *(volatile float *)0x639efc; if (!(sc > 0.25f && sc < 4)) sc = 1;
    MC_RUN r[24]; int n = mc_scan(s, len, (const BYTE *)0x4cf370, sc, r, 24);
    for (int k = 0; k < n; k++) {
        if (r[k].align != MC_LEFT && r[k].align != MC_RIGHT) continue;
        BYTE *p = s + r[k].xoff; int i = mc_orig(p);
        r[k].x = g_mc_x[i].orig;
        if (g_mc_curn < 64) { g_mc_cur[g_mc_curn].p = p; g_mc_cur[g_mc_curn].r = r[k]; g_mc_curn++; }
        int used = 0;
        for (int j = 0; j < g_mc_usedn; j++) if (g_mc_used[j] == p) { used = 1; break; }
        short want = (short)(used ? g_mc_x[i].orig + g_mc_shift : g_mc_x[i].orig);
        if (want != g_mc_x[i].written && !IsBadWritePtr(p, 2)) { p[0] = (BYTE)((unsigned short)want >> 8); p[1] = (BYTE)want; g_mc_x[i].written = want; }
    }
}
static void mc_frame_end(void) {
    if (!cfg.center_menus) return;
    MC_RUN r[64] = { { 0 } }; unsigned char use[64]; int n = g_mc_curn;
    for (int i = 0; i < n; i++) r[i] = g_mc_cur[i].r;
    int sh = mc_shift(r, n, use), un = 0;
    for (int i = 0; i < n; i++) if (use[i] && un < 64) g_mc_used[un++] = g_mc_cur[i].p;
    if (sh != g_mc_shift || un != g_mc_usedn) {
        static int nl; if (un && nl++ < 10) logf_("menu nome/valor centralizado: %d trechos, x %+d", un, sh);
    }
    g_mc_usedn = un; g_mc_shift = sh; g_mc_curn = 0;
}
static void __cdecl txt_hook(const DWORD *sp) {
    if (cfg.center_menus && sp[2]) mc_text((BYTE *)sp[2]);
}
// ---------------------------------------------------------------- pool de nós do jogo (travamento em VICA01)
// Cada fase dimensiona o pool de nós de 0x78 bytes (cabeçalho + 5; VICA01 = 605) para o alcance original dos
// objetos. Com object_distance acima de 100%, mais objetos ficam ativos ao mesmo tempo e o pool enche; aí o pedido
// de nó (0x460970) devolve 0 e o interpretador do jogo trava num "jmp $" (0x469142..0x469158). Logo depois que o
// carregador da fase prepara o pool (0x4365e4: call 0x460880), o mod troca a base por um pool próprio e o alocador
// passa a ler a quantidade do mod (g_node_count) em vez da word do jogo (0x4d28c8). A word do jogo fica intocada:
// o cabeçalho da fase a regrava depois da preparação (0x4356e4) e o recorte do bloco da fase (0x436441) continua
// igual ao original. Só o carregador (0x436448) grava a base, sempre seguido deste gancho; os nós são liberados pelo
// próprio ponteiro. Com nós sobrando, nada muda no jogo: a diferença só existe quando o original travaria.
static void __cdecl node_pool_swap(void) {
    short cnt = *(volatile short *)0x4d28c8;
    int want = nodepool_target(cnt);
    if (want <= cnt) {                      // sem pool maior: o alocador (se já aponta para cá) usa a quantidade da fase
        if (g_alloc_patched > 0) g_node_count = cnt;
        return;
    }
    if (!g_node_pool) {
        g_node_pool = VirtualAlloc(NULL, (SIZE_T)NODEPOOL_MAX * NODEPOOL_STRIDE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!g_node_pool) { logf_("nos do jogo: sem memoria para o pool maior, fica o da fase (%d)", cnt); return; }
    }
    nodepool_init(g_node_pool, want, NODEPOOL_STRIDE);
    g_node_count = (short)want;
    *(volatile DWORD *)0x4d28c4 = (DWORD)(ULONG_PTR)g_node_pool;   // ainda com o alocador original: lê 0x4d28c8
    if (!g_alloc_patched) {                 // 1ª fase: o alocador passa a ler g_node_count (mesma instrução, outro endereço)
        BYTE *a = (BYTE *)0x460970, ins[7]; DWORD old;
        nodepool_movsx_edx(ins, 0x4d28c8);
        if (memcmp(a, ins, 7)) { logf_("nos do jogo: bytes inesperados em 0x460970, pool da fase sem mudar"); g_alloc_patched = -1; return; }
        if (!VirtualProtect(a, 7, PAGE_EXECUTE_READWRITE, &old)) { logf_("nos do jogo: sem permissao em 0x460970, pool da fase sem mudar"); g_alloc_patched = -1; return; }
        nodepool_movsx_edx(ins, (uint32_t)(ULONG_PTR)&g_node_count);
        memcpy(a, ins, 7);
        VirtualProtect(a, 7, old, &old);
        FlushInstructionCache(GetCurrentProcess(), a, 7);
        g_alloc_patched = 1;
    }
    if (g_alloc_patched < 0) return;
    logf_("nos do jogo: a fase pediu %d, o mod deu %d", cnt, want);
}
static void install_node_pool(void) {
    static const BYTE e0[] = { 0xe8, 0x97, 0xa2, 0x02, 0x00,                 // 0x4365e4: call 0x460880 (prepara o pool)
                               0x0f, 0xbf, 0x05, 0x70, 0x54, 0x4d, 0x00 };    // 0x4365e9: movsx eax, word [0x4d5470]
    if (memcmp((void *)0x4365e4, e0, sizeof e0)) { logf_("nos do jogo: bytes inesperados em 0x4365e4, pool da fase sem mudar"); return; }
    BYTE *s0 = stub_mem(64), *q = s0;
    if (!s0) { logf_("nos do jogo: sem memoria para o gancho, pool da fase sem mudar"); return; }
    *q++ = 0x60;                                                              // pushad
    *q++ = 0xe8; *(DWORD *)q = (DWORD)node_pool_swap - (DWORD)(q + 4); q += 4;   // call node_pool_swap
    *q++ = 0x61;                                                              // popad
    memcpy(q, e0 + 5, 7); q += 7;                                             // movsx eax, word [0x4d5470]
    put_jmp(q, (void *)0x4365f0);
    write_site(0x4365e9, e0 + 5, 7, s0, "nos do jogo (pool maior)");
}
static void install_text_hook(void) {
    if (!cfg.center_menus) return;
    static const BYTE e0[] = { 0x81, 0xec, 0xcc, 0x00, 0x00, 0x00 };   // 0x466ce0: sub esp, 0xcc (função de texto)
    if (memcmp((void *)0x466ce0, e0, sizeof e0)) { logf_("texto: bytes inesperados em 0x466ce0, menus sem centralizar"); return; }
    BYTE *s0 = stub_mem(64), *q = s0;
    *q++ = 0x60;                                                          // pushad
    *q++ = 0x8d; *q++ = 0x44; *q++ = 0x24; *q++ = 0x20;                   // lea eax, [esp+0x20] (esp original)
    *q++ = 0x50;                                                          // push eax
    *q++ = 0xe8; *(DWORD *)q = (DWORD)txt_hook - (DWORD)(q + 4); q += 4;  // call txt_hook
    *q++ = 0x83; *q++ = 0xc4; *q++ = 0x04; *q++ = 0x61;                   // add esp, 4 / popad
    memcpy(q, e0, sizeof e0); q += sizeof e0;
    put_jmp(q, (void *)0x466ce6);
    write_site(0x466ce0, e0, sizeof e0, s0, "texto do jogo");
}
static void install_pad_prompts(void) {
    if (!cfg.xinput || !cfg.pad_prompts) return;
    BYTE *call = (BYTE *)0x467667;
    static const BYTE e1[] = { 0xe8, 0x74, 0x85, 0xfa, 0xff };      // call 0x40fbe0
    static const BYTE e2[] = { 0x68, 0xe1, 0x5f, 0x4d, 0x00 };      // push 0x4d5fe1 (antes de minúsculas e aspas)
    if (memcmp(call, e1, 5) || memcmp((void *)0x46766c, e2, 5)) { logf_("dicas de botao: bytes inesperados, desligado"); return; }
    DWORD old; VirtualProtect(call, 10, PAGE_EXECUTE_READWRITE, &old);
    *(DWORD *)(call + 1) = (DWORD)kn_text - (DWORD)(call + 5);
    // ícone: sem aspas nem minúsculas
    BYTE *st = stub_mem(64), *p = st;
    *p++ = 0x80; *p++ = 0x3d; *(DWORD *)p = (DWORD)&g_kn_icon; p += 4; *p++ = 0x00;   // cmp byte [g_kn_icon], 0
    BYTE *jb = p; *p++ = 0x74; *p++ = 0;                                      // je normal
    *p++ = 0xa0; *(DWORD *)p = 0x4d5fe1; p += 4;                               // mov al, [0x4d5fe1]
    *p++ = 0xa2; *(DWORD *)p = 0x4d5fe0; p += 4;                               // mov [0x4d5fe0], al
    *p++ = 0xc6; *p++ = 0x05; *(DWORD *)p = 0x4d5fe1; p += 4; *p++ = 0;       // mov byte [0x4d5fe1], 0
    *p++ = 0x83; *p++ = 0xc4; *p++ = 0x08;                                    // add esp, 8 (args do 0x40fbe0)
    p += put_jmp(p, (void *)0x46769c);
    jb[1] = (BYTE)(p - (jb + 2));
    *p++ = 0x68; *(DWORD *)p = 0x4d5fe1; p += 4;                               // push 0x4d5fe1 (original)
    p += put_jmp(p, (void *)0x467671);
    put_jmp((BYTE *)0x46766c, st);
    VirtualProtect(call, 10, old, &old);
    FlushInstructionCache(GetCurrentProcess(), call, 10);
    if (cfg.pad_prompts == 2) {                         // o "START" do PS1 (0x0b) vira o ícone redondo do View: avanço de ícone
        BYTE *adv = (BYTE *)0x4cf370 + pad_icon_char(BTN_BACK);
        if (*adv == 50) { DWORD o2; VirtualProtect(adv, 1, PAGE_READWRITE, &o2); *adv = (BYTE)pad_icon_advance(BTN_BACK); VirtualProtect(adv, 1, o2, &o2); }
        else logf_("dicas de botao: avanco do BACK inesperado (%d), mantido", *adv);
    }
    logf_("dicas de botao: com controle conectado, as teclas viram botoes do Xbox (%s)", cfg.pad_prompts == 2 ? "icones" : "nomes");
}

// I largo (menus da Opção 1): com as letras novas, o pacote pode trazer o I 1 texel mais largo (hd\letras\i_largo.txt
// diz quanto o avanço sobe); a tabela da fonte do jogo (um byte por caractere) ganha isso no I, i, Í e í
static int wide_i_has(unsigned long long h) {          // o I está na lista HD e o .bmp dele está no pacote
    char p[MAX_PATH]; snprintf(p, sizeof p, "%s\\hd\\letras\\%016llx.bmp", g_dir, h);
    return hd_has(h) && GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES;
}
static void install_wide_i(void) {
    if (!glyph_wide_i_ready(cfg.hd_tex, cfg.hud_hd, g_hud_dir, wide_i_has(0xc5363aa3dd02343aULL), wide_i_has(0xf7eeee695f2cadd8ULL)))
        return;
    char p[MAX_PATH]; snprintf(p, sizeof p, "%s\\hd\\letras\\i_largo.txt", g_dir);
    FILE *f = fopen(p, "rb");
    if (!f) return;
    char b[16] = { 0 };
    size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0;
    int extra = glyph_i_extra(b);
    if (!extra) { logf_("I largo: i_largo.txt com valor inesperado, avanco do I mantido"); return; }
    unsigned char *adv = (unsigned char *)0x4cf370;
    DWORD old;
    if (!VirtualProtect(adv, 256, PAGE_READWRITE, &old)) { logf_("I largo: tabela de avanco sem acesso, mantida"); return; }
    int r = glyph_widen_i(adv, extra);
    VirtualProtect(adv, 256, old, &old);
    if (r > 0) logf_("I largo: avanco do I, do i e dos acentuados +%d (letras novas)", extra);
    else logf_("I largo: tabela de avanco inesperada, mantida");
}

// debug=1: F9 passa por alcance/LOD do mod e originais (4 combinações); F11 liga/desliga os efeitos de imagem
static void debug_keys(void) {
    static int prev2;
    int d2 = (GetAsyncKeyState(VK_F2) & 0x8000) != 0;
    if (d2 && !prev2 && g_rec_on && (GetAsyncKeyState(VK_SHIFT) & 0x8000)) {   // Shift+F2: diagnóstico do volume
        g_toon_dbg = (g_toon_dbg + 1) % 3;
        logf_("Shift+F2: volume %s", g_toon_dbg == 1 ? "DESLIGADO (para comparar)" : g_toon_dbg == 2 ? "em ARGILA (so o sombreado, no maximo)" : "normal");
    } else if (d2 && !prev2 && g_rec_on && !(GetAsyncKeyState(VK_CONTROL) & 0x8000)) {   // F2: desligada -> o que não é interpolado -> medição A1 -> desligada
        if (!g_ip_tint && !g_cls_tint) { g_ip_tint = 1; logf_("F2: pintura do que nao e interpolado LIGADA"); }
        else if (g_ip_tint) {
            g_ip_tint = 0; g_cls_tint = 1; g_cls_prev_extra = g_extra_off; g_extra_off = 1; cls_reset();
            logf_("F2: medicao A1 LIGADA (quadros extras desligados): cenario com a cor do jogo, malha 464721 vermelho, 469b16 verde, 463f62 azul, 469ad5 amarelo, sprites ciano, sem marca magenta");
        } else { g_cls_tint = 0; g_extra_off = g_cls_prev_extra; logf_("F2: pinturas desligadas"); }
    }
    prev2 = d2;
    static int prev3;
    int d3 = (GetAsyncKeyState(VK_F3) & 0x8000) != 0;
    if (d3 && !prev3 && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_SHIFT) & 0x8000)) {
        // Ctrl+Shift+F3: barras mostradas pela metade (só a largura do desenho; a vida não muda e a barra volta sozinha)
        *(volatile short *)0x4CF1AA = 40; *(volatile short *)0x4CF1BA = 40;
        logf_("Ctrl+Shift+F3: barras mostradas em 40 de 80 (conferir o corte)");
    } else if (d3 && !prev3 && (GetAsyncKeyState(VK_CONTROL) & 0x8000)) {   // Ctrl+F3: HUD preso na tela (conferir o HUD sem pausar)
        volatile unsigned char *v4 = (volatile unsigned char *)0x4D28E4;   // variável 4 do script, bit 0 = manter o HUD
        *v4 ^= 1;
        logf_("Ctrl+F3: HUD %s", (*v4 & 1) ? "PRESO na tela" : "normal");
    } else if (d3 && !prev3 && g_rec_on) { g_extra_off = !g_extra_off; logf_("F3: quadros extras %s", g_extra_off ? "DESLIGADOS" : "ligados"); }
    prev3 = d3;
    static int prev8;
    int d8 = (GetAsyncKeyState(VK_F8) & 0x8000) != 0;
    if (d8 && !prev8) { g_sim_pad = (g_sim_pad + 1) % 3; logf_("F8: controle %s", g_sim_pad == 1 ? "DESCONECTADO (simulado)" : g_sim_pad == 2 ? "CONECTADO (simulado)" : "real"); }
    prev8 = d8;
    static int prev11;
    int d11 = (GetAsyncKeyState(VK_F11) & 0x8000) != 0;
    if (d11 && !prev11) {
        if ((GetAsyncKeyState(VK_CONTROL) & 0x8000) && !g_toon_ao_ok) logf_("Ctrl+F11: passe da luz indisponivel");
        else if (GetAsyncKeyState(VK_CONTROL) & 0x8000) {  // Ctrl+F11: luz rebatida do ini -> desligada -> em dobro
            static int keep_bounce = -1, step;
            if (keep_bounce < 0) keep_bounce = cfg.toon_bounce;
            step = (step + 1) % 3;
            cfg.toon_bounce = step == 1 ? 0 : step == 2 ? (keep_bounce * 2 > 100 ? 100 : keep_bounce * 2) : keep_bounce;
            logf_("Ctrl+F11: luz rebatida %d%%", cfg.toon_bounce);
        } else if (GetAsyncKeyState(VK_SHIFT) & 0x8000) {   // Shift+F11: o que o contorno vê (diagnóstico)
            g_toon_view = (g_toon_view + 1) % 5;
            logf_("Shift+F11: mostrando %s", g_toon_view == 1 ? "a MASCARA do contorno (vermelho = objeto)" : g_toon_view == 2 ? "a PROFUNDIDADE do pre-passe" :
                  g_toon_view == 3 ? "so as SOMBRAS DE CONTATO (branco = sem sombra)" : g_toon_view == 4 ? "so a LUZ REBATIDA (cinza medio = neutro)" : "o normal");
        } else { g_fx_bypass = !g_fx_bypass; logf_("F11: efeitos de imagem e contorno %s", g_fx_bypass ? "DESLIGADOS" : "ligados"); }
    }
    prev11 = d11;
    static int prev, st;                    // F9 em 4 passos: alcance e LOD separados, para achar qual dos dois causa algo
    int down = (GetAsyncKeyState(VK_F9) & 0x8000) != 0;
    if (down && !prev) {
        st = (st + 1) % 4;
        int orig_r = st == 1 || st == 3, orig_l = st == 2 || st == 3;
        g_kr = orig_r ? 256 : cfg.actor_dist * 256 / 100;
        g_klod = orig_l ? 256 : cfg.lod_dist * 256 / 100;
        logf_("F9 (%d): alcance dos objetos %s, LOD %s", st, orig_r ? "ORIGINAL" : "do mod", orig_l ? "ORIGINAL" : "do mod");
    }
    prev = down;
}

// ---------------------------------------------------------------- proxy dinput
static HMODULE g_real_dinput;
static FARPROC real_fn(const char *n) {
    if (!g_real_dinput) {
        char p[MAX_PATH]; GetSystemDirectoryA(p, MAX_PATH); strcat(p, "\\dinput.dll");
        g_real_dinput = LoadLibraryA(p);
        logf_("dinput real: %s -> %p", p, (void *)g_real_dinput);
    }
    return g_real_dinput ? GetProcAddress(g_real_dinput, n) : NULL;
}
HRESULT WINAPI DirectInputCreateA(HINSTANCE h, DWORD v, void **o, void *u) {
    HRESULT (WINAPI *f)(HINSTANCE, DWORD, void **, void *) = (void *)real_fn("DirectInputCreateA");
    HRESULT r = f ? f(h, v, o, u) : E_FAIL;
    logf_("DirectInputCreateA(versao %lx) -> %08lx", v, r);
    if (r == 0 && o && *o) hook_dinput(*o);
    return r;
}
HRESULT WINAPI DirectInputCreateW(HINSTANCE h, DWORD v, void **o, void *u) {
    HRESULT (WINAPI *f)(HINSTANCE, DWORD, void **, void *) = (void *)real_fn("DirectInputCreateW");
    return f ? f(h, v, o, u) : E_FAIL;
}
HRESULT WINAPI DirectInputCreateEx(HINSTANCE h, DWORD v, REFIID r, void **o, void *u) {
    HRESULT (WINAPI *f)(HINSTANCE, DWORD, REFIID, void **, void *) = (void *)real_fn("DirectInputCreateEx");
    return f ? f(h, v, r, o, u) : E_FAIL;
}
HRESULT WINAPI DllCanUnloadNow(void) { return S_FALSE; }
HRESULT WINAPI DllGetClassObject(REFCLSID c, REFIID i, void **o) {
    HRESULT (WINAPI *f)(REFCLSID, REFIID, void **) = (void *)real_fn("DllGetClassObject");
    return f ? f(c, i, o) : E_FAIL;
}
HRESULT WINAPI DllRegisterServer(void) { return E_FAIL; }
HRESULT WINAPI DllUnregisterServer(void) { return E_FAIL; }

// ---------------------------------------------------------------- init
// o log da sessão anterior vai para bin\logs com a hora em que ela terminou; ficam os keep_logs mais novos
static int log_keep(const char *lp, char *kept, size_t kn) {
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (cfg.keep_logs <= 0 || !GetFileAttributesExA(lp, GetFileExInfoStandard, &a) || (!a.nFileSizeLow && !a.nFileSizeHigh)) return 0;
    FILETIME lt; SYSTEMTIME t;
    if (!FileTimeToLocalFileTime(&a.ftLastWriteTime, &lt) || !FileTimeToSystemTime(&lt, &t)) return 0;
    char dir[MAX_PATH], dst[MAX_PATH];
    snprintf(dir, sizeof dir, "%s\\logs", g_dir); CreateDirectoryA(dir, NULL);
    lk_name(kept, kn, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    snprintf(dst, sizeof dst, "%s\\%s", dir, kept);
    if (!MoveFileExA(lp, dst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED)) return 0;
    static char nm[512][32]; static const char *pn[512]; static int old[512]; int n = 0;
    char pat[MAX_PATH]; snprintf(pat, sizeof pat, "%s\\bblit2fix_*.log", dir);
    WIN32_FIND_DATAA f; HANDLE h = FindFirstFileA(pat, &f);
    if (h != INVALID_HANDLE_VALUE) {
        do if (n < 512 && strlen(f.cFileName) < sizeof nm[0]) { strcpy(nm[n], f.cFileName); pn[n] = nm[n]; n++; } while (FindNextFileA(h, &f));
        FindClose(h);
    }
    int k = lk_old(pn, n, cfg.keep_logs, old);
    for (int i = 0; i < k; i++) { snprintf(dst, sizeof dst, "%s\\%s", dir, pn[old[i]]); DeleteFileA(dst); }
    return 1;
}
static void init(HMODULE self) {
    GetModuleFileNameA(self, g_dir, MAX_PATH);
    char *s = strrchr(g_dir, '\\'); if (s) *s = 0;
    InitializeCriticalSection(&g_lock);
    load_config();
    char lp[MAX_PATH]; snprintf(lp, sizeof lp, "%s\\bblit2fix.log", g_dir);
    char kept[40]; int moved = log_keep(lp, kept, sizeof kept);
    g_log = fopen(lp, "w");
    logf_("BBLIT2 Fix %s", FIX_VERSION);
    if (moved) logf_("log da sessao anterior guardado em logs\\%s", kept);
    if (!cfg.enabled) { logf_("desativado no ini (enabled=0)"); return; }
    // cada efeito com a sua chave (0 = desligado)
    logf_("efeitos: contorno %d (%d px, %d%%), volume %d, rim %d, sombras de contato (SSAO) %d (raio %d), rebatida %d | "
          "pos: %s, bloom %d (limiar %d), nitidez %d, saturacao %d, contraste %d, vinheta %d, brilho %d",
          cfg.toon_outline, cfg.toon_width, cfg.toon_strength, cfg.toon_volume, cfg.toon_rim, cfg.toon_contact, cfg.toon_contact_r,
          cfg.toon_bounce, fx.on ? "ligado" : "DESLIGADO", fx.bloom, fx.threshold, fx.sharpen, fx.saturation,
          fx.contrast, fx.vignette, fx.brightness);
    host_ok = check_host();
    if (!host_ok) return;

    // DPI: sem isto o Windows com escala >100%% entrega uma janela em resolução menor
    HMODULE u32 = GetModuleHandleA("user32.dll");
    BOOL (WINAPI *dpi)(void) = u32 ? (void *)GetProcAddress(u32, "SetProcessDPIAware") : NULL;
    if (dpi) dpi();

    HMODULE exe = GetModuleHandleA(NULL);
    r_GetProcAddress = hook_iat(exe, "KERNEL32.dll", "GetProcAddress", h_GetProcAddress);
    r_LoadLibraryA   = hook_iat(exe, "KERNEL32.dll", "LoadLibraryA", h_LoadLibraryA);
    r_CreateWindowExA = hook_iat(exe, "USER32.dll", "CreateWindowExA", h_CreateWindowExA);
    r_SetWindowPos = hook_iat(exe, "USER32.dll", "SetWindowPos", h_SetWindowPos);
    r_GetClientRect = hook_iat(exe, "USER32.dll", "GetClientRect", h_GetClientRect);
    r_GetSystemMetrics = hook_iat(exe, "USER32.dll", "GetSystemMetrics", h_GetSystemMetrics);
    r_DestroyWindow = hook_iat(exe, "USER32.dll", "DestroyWindow", h_DestroyWindow);
    r_FillRect = hook_iat(exe, "USER32.dll", "FillRect", h_FillRect);
    r_DrawTextA = hook_iat(exe, "USER32.dll", "DrawTextA", h_DrawTextA);
    r_ReleaseDC = hook_iat(exe, "USER32.dll", "ReleaseDC", h_ReleaseDC);
    r_EndPaint = hook_iat(exe, "USER32.dll", "EndPaint", h_EndPaint);
    r_BeginPaint = hook_iat(exe, "USER32.dll", "BeginPaint", h_BeginPaint);
    r_PeekMessageA = hook_iat(exe, "USER32.dll", "PeekMessageA", h_PeekMessageA);
    r_BitBlt = hook_iat(exe, "GDI32.dll", "BitBlt", h_BitBlt);
    r_StretchDIBits = hook_iat(exe, "GDI32.dll", "StretchDIBits", h_StretchDIBits);
    r_LoadImageA = hook_iat(exe, "USER32.dll", "LoadImageA", h_LoadImageA);
    r_DeleteObject = hook_iat(exe, "GDI32.dll", "DeleteObject", h_DeleteObject);
    if (!r_DeleteObject) r_DeleteObject = DeleteObject;
    r_SelectObject = hook_iat(exe, "GDI32.dll", "SelectObject", h_SelectObject);
    r_SetBkColor = hook_iat(exe, "GDI32.dll", "SetBkColor", h_SetBkColor);
    r_SetTextColor = hook_iat(exe, "GDI32.dll", "SetTextColor", h_SetTextColor);
    r_SetBkMode = hook_iat(exe, "GDI32.dll", "SetBkMode", h_SetBkMode);
    r_SetTextAlign = hook_iat(exe, "GDI32.dll", "SetTextAlign", h_SetTextAlign);
    r_ChangeDisplaySettingsA = hook_iat(exe, "USER32.dll", "ChangeDisplaySettingsA", h_ChangeDisplaySettingsA);
    r_GetKeyboardState = hook_iat(exe, "USER32.dll", "GetKeyboardState", h_GetKeyboardState);
    r_GetAsyncKeyState = hook_iat(exe, "USER32.dll", "GetAsyncKeyState", h_GetAsyncKeyState);
    logf_("ganchos: GPA %p LLA %p CWEx %p CDS %p GKS %p GAKS %p", (void *)r_GetProcAddress, (void *)r_LoadLibraryA,
          (void *)r_CreateWindowExA, (void *)r_ChangeDisplaySettingsA, (void *)r_GetKeyboardState, (void *)r_GetAsyncKeyState);
    r_EnumDisplaySettingsA = hook_iat(exe, "USER32.dll", "EnumDisplaySettingsA", h_EnumDisplaySettingsA);
    r_GetDeviceCaps = hook_iat(exe, "GDI32.dll", "GetDeviceCaps", h_GetDeviceCaps);
    if (!r_EnumDisplaySettingsA) r_EnumDisplaySettingsA = EnumDisplaySettingsA;
    r_GetDriveTypeA = hook_iat(exe, "KERNEL32.dll", "GetDriveTypeA", h_GetDriveTypeA);
    r_GetVolumeInformationA = hook_iat(exe, "KERNEL32.dll", "GetVolumeInformationA", h_GetVolumeInformationA);
    r_CreateFileA = hook_iat(exe, "KERNEL32.dll", "CreateFileA", h_CreateFileA);
    r_ExitProcess = hook_iat(exe, "KERNEL32.dll", "ExitProcess", h_ExitProcess);
    r_MessageBoxA = hook_iat(exe, "USER32.dll", "MessageBoxA", h_MessageBoxA);
    r_FindWindowA = hook_iat(exe, "USER32.dll", "FindWindowA", h_FindWindowA);
    AddVectoredExceptionHandler(1, veh);
    g_main_tid = GetCurrentThreadId();
    if (cfg.debug) CloseHandle(CreateThread(NULL, 0, heartbeat, NULL, 0, NULL));
    if (!r_GetProcAddress) r_GetProcAddress = GetProcAddress;
    if (!r_LoadLibraryA) r_LoadLibraryA = LoadLibraryA;

    if (cfg.debug) game_log_install();                 // printf de depuração do jogo -> log
    if (cfg.unlock_joy)  // jb 0x40f1a0 ("Joystick are not supported in WinNT") -> nops
        patch_bytes(0x40ef48, "\x0f\x82\x52\x02\x00\x00", 6, "\x90\x90\x90\x90\x90\x90");

    r_RegQueryValueExA = hook_iat(exe, "ADVAPI32.dll", "RegQueryValueExA", h_RegQueryValueExA);
    r_RegOpenKeyExA = hook_iat(exe, "ADVAPI32.dll", "RegOpenKeyExA", h_RegOpenKeyExA);
    r_RegCloseKey = hook_iat(exe, "ADVAPI32.dll", "RegCloseKey", h_RegCloseKey);
    if (!r_RegCloseKey) r_RegCloseKey = RegCloseKey;
    // o jogo abre "..\bin\config.pc" etc. relativo à pasta de trabalho: garante que é a pasta bin
    if (SetCurrentDirectoryA(g_dir)) logf_("pasta de trabalho: %s", g_dir);
    native_res();
    install_widescreen();
    install_draw_distance();
    install_object_hooks();
    install_node_pool();
    install_brilho();
    hd_load_list();
    cena_load_index();
    {   char d[MAX_PATH]; snprintf(d, sizeof d, "%s\\hd", g_dir); DWORD at = GetFileAttributesA(d);
        g_hud_dir = at != INVALID_FILE_ATTRIBUTES && (at & FILE_ATTRIBUTE_DIRECTORY);
        if (cfg.hud_hd && g_hud_dir) logf_("HUD HD: pasta hd encontrada (texturas do HUD exportadas para hd\\hud\\fonte)"); }
    install_pal_hook();
    install_pad_prompts();
    install_wide_i();
    install_text_hook();
    menu_font_init();
    load_keymap();
    logf_("config: aspect=%d msaa=%d vsync=%d xinput=%d unlock_dinput_joystick=%d fps=%d", cfg.aspect, cfg.msaa, cfg.vsync, cfg.xinput, cfg.unlock_joy, cfg.fps);
    rec_init();
    install_pacer();
    install_tags();
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r) {
    (void)r;
    if (reason == DLL_PROCESS_ATTACH) { DisableThreadLibraryCalls(h); init(h); }
    else if (reason == DLL_PROCESS_DETACH && g_log) { logf_("fim (%ld quadros)", g_frames); fclose(g_log); g_log = NULL; }
    return TRUE;
}
