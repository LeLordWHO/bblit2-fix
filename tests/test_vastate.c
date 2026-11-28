// Testes de quando e onde roda o passe do menu Vídeo (rodam no Linux): bash build.sh
#include <stdio.h>
#include "../src/vastate.h"

static int g_fail, g_run;
#define CHECK(c) do { g_run++; if (!(c)) { g_fail++; printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
#define RECT(r, a, b, c, d) ((r).x0 == (a) && (r).y0 == (b) && (r).x1 == (c) && (r).y1 == (d))

enum { W = 5120, H = 2880 };   // imagem interna a 2560x1440 com supersampling 2x

static void draw3d(VA_STATE *s) { vas_vertex(s, -800.f); vas_vertex(s, -1200.f); vas_vertex(s, 60.f); }

static void test_gameplay_scene_once(void) {        // cena, limpeza só da profundidade, HUD em z perto de 0
    VA_STATE s; VA_RECT r; vas_init(&s);
    vas_color_clear(&s); vas_viewport(&s, 0, 0, W, H); draw3d(&s);
    CHECK(vas_scene_end(&s, W, H, &r) == 1 && RECT(r, 0, 0, W, H));
    vas_vertex(&s, 0.f); vas_vertex(&s, -10.f); vas_vertex(&s, 49.9f);
    CHECK(vas_frame_end(&s, W, H, &r) == 0);
}
static void test_pause_clapper_not_twice(void) {    // pausa: a claquete do topo vem em z -1532 depois da cena ajustada
    VA_STATE s; VA_RECT r; vas_init(&s);
    vas_color_clear(&s); vas_viewport(&s, 0, 0, W, H); draw3d(&s);
    CHECK(vas_scene_end(&s, W, H, &r) == 1);
    vas_vertex(&s, -1532.5f);
    CHECK(vas_frame_end(&s, W, H, &r) == 0);         // a cena já foi ajustada: o fim do quadro não ajusta de novo
}
static void test_3d_without_depth_clear(void) {     // quadro com 3D e sem limpar só a profundidade: ajuste no fim
    VA_STATE s; VA_RECT r; vas_init(&s);
    vas_color_clear(&s); vas_viewport(&s, 0, 0, W, H); draw3d(&s);
    CHECK(vas_frame_end(&s, W, H, &r) == 1 && RECT(r, 0, 0, W, H));
    CHECK(vas_frame_end(&s, W, H, &r) == 0);         // sem desenho novo, nada
}
static void test_frames_without_clears(void) {      // quadro sem limpar a cor: a imagem anterior fica no alvo e um
    VA_STATE s; VA_RECT r; vas_init(&s);            // ajuste no fim somaria ao do quadro anterior (brilho estourando)
    vas_viewport(&s, 0, 0, W, H);
    draw3d(&s); CHECK(vas_frame_end(&s, W, H, &r) == 0);
    draw3d(&s); CHECK(vas_frame_end(&s, W, H, &r) == 0);
}
static void test_second_depth_clear_after_hud_3d(void) {   // HUD 3D e outra limpeza da profundidade no mesmo quadro
    VA_STATE s; VA_RECT r; vas_init(&s);
    vas_color_clear(&s); vas_viewport(&s, 0, 0, W, H); draw3d(&s);
    CHECK(vas_scene_end(&s, W, H, &r) == 1);
    vas_vertex(&s, -1532.5f);                        // claquete, cenoura ou moeda do HUD
    CHECK(vas_scene_end(&s, W, H, &r) == 0);         // a cena não leva um segundo ajuste
    CHECK(vas_frame_end(&s, W, H, &r) == 0);
}
static void test_split_hud_icon_between_players(void) {    // jogador 1, ícone do HUD em tela cheia, jogador 2
    VA_STATE s; VA_RECT r; vas_init(&s);
    vas_color_clear(&s);
    vas_viewport(&s, 0, H / 2, W, H / 2); draw3d(&s);
    CHECK(vas_scene_end(&s, W, H, &r) == 1 && RECT(r, 0, H / 2, W, H));
    vas_viewport(&s, 0, 0, W, H); vas_vertex(&s, -1532.5f);
    vas_viewport(&s, 0, 0, W, H / 2); draw3d(&s);
    CHECK(vas_scene_end(&s, W, H, &r) == 1 && RECT(r, 0, 0, W, H / 2));   // só a metade do jogador 2
    CHECK(vas_frame_end(&s, W, H, &r) == 0);
}
static void test_3d_after_boundary_without_scene(void) {    // fundo 2D, limpeza da profundidade, ícones 3D: como o HUD
    VA_STATE s; VA_RECT r; vas_init(&s);
    vas_color_clear(&s); vas_viewport(&s, 0, 0, W, H); vas_vertex(&s, 0.f);
    CHECK(vas_scene_end(&s, W, H, &r) == 0);
    draw3d(&s);
    CHECK(vas_frame_end(&s, W, H, &r) == 0);
}
static void test_frame_reset_after_skipped_swap(void) {     // troca do jogo pulada (interpolação): o quadro seguinte é novo
    VA_STATE s; VA_RECT r; vas_init(&s);
    vas_color_clear(&s); vas_viewport(&s, 0, 0, W, H); draw3d(&s);
    CHECK(vas_scene_end(&s, W, H, &r) == 1);
    vas_frame_reset(&s);
    draw3d(&s);                                      // a área ajustada do quadro pulado não silencia o novo
    CHECK(vas_scene_end(&s, W, H, &r) == 1 && RECT(r, 0, 0, W, H));
}
static void test_no_3d(void) {
    VA_STATE s; VA_RECT r; vas_init(&s);
    vas_color_clear(&s); vas_viewport(&s, 0, 0, W, H); vas_vertex(&s, 0.f);
    CHECK(vas_scene_end(&s, W, H, &r) == 0);
    CHECK(vas_frame_end(&s, W, H, &r) == 0);
}
static void test_split_union(void) {                // dois jogadores com uma só limpeza: as duas metades
    VA_STATE s; VA_RECT r; vas_init(&s);
    vas_color_clear(&s);
    vas_viewport(&s, 0, H / 2, W, H / 2); draw3d(&s);
    vas_viewport(&s, 0, 0, W, H / 2); draw3d(&s);
    vas_viewport(&s, 0, 0, W, H);                    // HUD em tela cheia antes da limpeza
    CHECK(vas_scene_end(&s, W, H, &r) == 1 && RECT(r, 0, 0, W, H));
}
static void test_split_each_clear(void) {           // uma limpeza por jogador: cada metade só na sua vez
    VA_STATE s; VA_RECT r; vas_init(&s);
    vas_color_clear(&s);
    vas_viewport(&s, 0, H / 2, W, H / 2); draw3d(&s);
    CHECK(vas_scene_end(&s, W, H, &r) == 1 && RECT(r, 0, H / 2, W, H));
    vas_viewport(&s, 0, 0, W, H / 2); draw3d(&s);
    CHECK(vas_scene_end(&s, W, H, &r) == 1 && RECT(r, 0, 0, W, H / 2));
}
static void test_viewport_clipped(void) {           // viewport maior que o alvo: corta; fora dele: nada
    VA_STATE s; VA_RECT r; vas_init(&s);
    vas_color_clear(&s); vas_viewport(&s, -100, -50, W + 300, H + 80); draw3d(&s);
    CHECK(vas_scene_end(&s, W, H, &r) == 1 && RECT(r, 0, 0, W, H));
    vas_viewport(&s, W + 10, 0, 100, 100); draw3d(&s);
    CHECK(vas_scene_end(&s, W, H, &r) == 0);
}
static void test_no_viewport_full_target(void) {    // nenhuma viewport conhecida: o alvo inteiro
    VA_STATE s; VA_RECT r; vas_init(&s);
    vas_color_clear(&s); draw3d(&s);
    CHECK(vas_scene_end(&s, W, H, &r) == 1 && RECT(r, 0, 0, W, H));
}
static void test_color_clear_forgets(void) {        // 3D seguido de limpeza da cor: o desenho sumiu, nada a ajustar
    VA_STATE s; VA_RECT r; vas_init(&s);
    vas_viewport(&s, 0, 0, W, H); draw3d(&s);
    vas_color_clear(&s);
    CHECK(vas_scene_end(&s, W, H, &r) == 0);
    CHECK(vas_frame_end(&s, W, H, &r) == 0);
}

int main(void) {
    test_gameplay_scene_once(); test_pause_clapper_not_twice(); test_3d_without_depth_clear();
    test_frames_without_clears(); test_no_3d(); test_split_union(); test_split_each_clear();
    test_viewport_clipped(); test_no_viewport_full_target(); test_color_clear_forgets();
    test_second_depth_clear_after_hud_3d(); test_split_hud_icon_between_players(); test_3d_after_boundary_without_scene();
    test_frame_reset_after_skipped_swap();
    printf("%d/%d verificações ok\n", g_run - g_fail, g_run);
    return g_fail != 0;
}
