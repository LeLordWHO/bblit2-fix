// Passe do menu Vídeo: quando rodar e em que retângulo (ver vastate.h)
#include "vastate.h"

static const VA_RECT EMPTY = { 0, 0, 0, 0 };
static int empty(VA_RECT a) { return a.x1 <= a.x0 || a.y1 <= a.y0; }
static int overlap(VA_RECT a, VA_RECT b) { return a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1; }
static void grow(VA_RECT *a, VA_RECT b) {
    if (empty(*a)) { *a = b; return; }
    if (b.x0 < a->x0) a->x0 = b.x0;
    if (b.y0 < a->y0) a->y0 = b.y0;
    if (b.x1 > a->x1) a->x1 = b.x1;
    if (b.y1 > a->y1) a->y1 = b.y1;
}

void vas_init(VA_STATE *s) {
    s->has_vp = 0; s->vp = EMPTY;
    vas_frame_reset(s);
}
void vas_frame_reset(VA_STATE *s) {
    s->dirty = s->done = s->bound = s->cleared = s->muted = 0; s->vp_new = 1;
    s->area = s->done_area = EMPTY;
}
void vas_color_clear(VA_STATE *s) { vas_frame_reset(s); s->cleared = 1; }
void vas_viewport(VA_STATE *s, int x, int y, int w, int h) {
    VA_RECT v = { x, y, x + w, y + h };
    s->vp = v; s->has_vp = 1; s->vp_new = 1; s->muted = 0;
}
void vas_mark3d(VA_STATE *s) {
    s->vp_new = 0;
    // viewport já ajustada neste quadro (ou o alvo inteiro, sem viewport conhecida): 3D do HUD, fica como está
    if (s->done && (!s->has_vp || overlap(s->vp, s->done_area))) { s->muted = 1; return; }
    s->dirty = 1;
    if (s->has_vp) grow(&s->area, s->vp);
}
// fecha o desenho pendente: retângulo cortado ao alvo; 1 se sobrou algo
static int take(VA_STATE *s, int w, int h, VA_RECT *r) {
    VA_RECT a = (s->has_vp && !empty(s->area)) ? s->area : (VA_RECT){ 0, 0, w, h };
    s->dirty = 0; s->area = EMPTY; s->vp_new = 1;   // o próximo 3D volta a somar a viewport atual
    if (a.x0 < 0) a.x0 = 0;
    if (a.y0 < 0) a.y0 = 0;
    if (a.x1 > w) a.x1 = w;
    if (a.y1 > h) a.y1 = h;
    *r = a;
    if (empty(a)) return 0;
    s->done = 1; grow(&s->done_area, s->has_vp ? a : (VA_RECT){ 0, 0, w, h });
    return 1;
}
int vas_scene_end(VA_STATE *s, int w, int h, VA_RECT *r) {
    s->bound = 1;                                   // a cena acabou aqui, com ou sem 3D antes
    if (!s->dirty) return 0;
    return take(s, w, h, r);
}
int vas_frame_end(VA_STATE *s, int w, int h, VA_RECT *r) {
    // só quadros limpos com a cor e sem a limpeza da profundidade: o 3D depois dela é do HUD, e sem limpar a cor a
    // imagem anterior ainda está no alvo (um ajuste somaria ao dela)
    int run = s->dirty && !s->bound && s->cleared && take(s, w, h, r);
    vas_frame_reset(s);
    return run;
}
