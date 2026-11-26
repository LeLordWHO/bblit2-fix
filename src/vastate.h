// Passe do menu Vídeo (0.15): quando ele roda e em que retângulo da imagem interna. O jogo desenha a cena 3D
// (|z| >= 50), limpa só a profundidade e desenha o HUD (z perto de 0); o passe ajusta a cena nessa limpeza. Quadros
// com 3D e sem essa limpeza são ajustados no fim, mas só se a cena ainda não foi ajustada no quadro: na pausa, a
// claquete do topo vem em z -1532 depois da limpeza e não pode levar a cena a um segundo ajuste.
// Funções puras (sem OpenGL), testadas em tests/test_vastate.c.
#ifndef VASTATE_H
#define VASTATE_H

typedef struct { int x0, y0, x1, y1; } VA_RECT;   // pixels do alvo; vazio quando x1 <= x0 ou y1 <= y0
typedef struct {
    int dirty;        // desenho 3D desde o último ajuste (ou desde a limpeza da cor)
    int done;         // a cena já foi ajustada neste quadro
    int bound;        // houve limpeza só da profundidade neste quadro (fim da cena)
    int cleared;      // o quadro começou limpando a cor
    int muted;        // 3D na viewport atual não conta (ela já foi ajustada neste quadro: é o HUD)
    int vp_new;       // a viewport mudou desde o último desenho 3D
    int has_vp;       // alguma viewport conhecida
    VA_RECT vp;       // viewport atual
    VA_RECT area;     // união das viewports com desenho 3D desde o último ajuste
    VA_RECT done_area;   // o que já foi ajustado neste quadro
} VA_STATE;

void vas_init(VA_STATE *s);
void vas_color_clear(VA_STATE *s);                          // limpeza com a cor
void vas_viewport(VA_STATE *s, int x, int y, int w, int h); // glViewport como chega ao OpenGL
void vas_mark3d(VA_STATE *s);                               // primeiro vértice 3D desde o ajuste ou da viewport nova
static inline void vas_vertex(VA_STATE *s, float z) {       // cada vértice (caminho quente)
    if (z < 50.f && z > -50.f) return;
    if (s->vp_new || (!s->dirty && !s->muted)) vas_mark3d(s);
}
// limpeza só da profundidade: 1 = rodar o passe em *r (já cortado ao alvo w x h)
int vas_scene_end(VA_STATE *s, int w, int h, VA_RECT *r);
// fim do quadro: 1 = rodar o passe em *r; só num quadro limpo com a cor, com 3D e sem a limpeza da profundidade
int vas_frame_end(VA_STATE *s, int w, int h, VA_RECT *r);
void vas_frame_reset(VA_STATE *s);                          // quadro do jogo não mostrado: o próximo começa do zero
#endif
