// Testes da tela de Controles em 16:9 (rodam no Linux): bash build.sh
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include "../src/ctl16.h"

static int g_fail, g_run;
#define CHECK(c) do { g_run++; if (!(c)) { g_fail++; printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static const char *ACT[C16_ACTIONS] = {
    "Correr", "Recuar", "Esquerda", "Direita", "Saltar", "Chutar", "Ponta dos p\xe9s / Careta", "Chamar Her\xf3i",
    "Mudar de Her\xf3i", "A\xe7\xe3o", "Vis\xe3o Primeira Pessoa", "C\xe2mera para a esquerda", "C\xe2mera para a direita" };
static const char *OPT[C16_OPTS] = { "Jogador 1", "Jogador 2", "Teclado", "Joystick" };

static char g_layout[8192];
static const char *layout(int cut_opt3) {                    // layout de exemplo (fundo 2688x1512)
    int n = snprintf(g_layout, sizeof g_layout,
        "; controles 16:9\r\n[fundo]\r\nw=2688\r\nh=1512\r\n"
        "[linhas]\r\nnome_x=1156\r\ntecla_x0=1700\r\ntecla_fim=2256\r\ny=234\r\npasso=95\r\nletra=40\r\nfaixa=1130,2290,80\r\n");
    for (int k = 0; k < C16_ACTIONS; k++)
        n += snprintf(g_layout + n, sizeof g_layout - n, "[acao%d]\r\nnome=%s\r\ndesloc=-6,%d\r\n", k, ACT[k], -40 - k);
    n += snprintf(g_layout + n, sizeof g_layout - n,
        "[rotulo0]\r\nnome=Jogador configurar:\r\npos=352,500\r\n[rotulo1]\r\nnome=Tipo de controle:\r\npos=352,850\r\n");
    for (int k = 0; k < (cut_opt3 ? 3 : C16_OPTS); k++)
        n += snprintf(g_layout + n, sizeof g_layout - n, "[opcao%d]\r\nnome=%s\r\ncaixa=452,%d\r\ntexto=524,%d\r\narea=440,%d,900,%d\r\n",
                      k, OPT[k], 600 + 90 * k, 590 + 90 * k, 590 + 90 * k, 660 + 90 * k);
    snprintf(g_layout + n, sizeof g_layout - n,
        "[aviso]\r\ncentro=1700,1475\r\nletra=36\r\nlargura=1300\r\n"
        "[voltar]\r\nnome=Voltar\r\nicone=470,1210\r\nbrilho=370,1110\r\nrotulo=448,1416\r\nrotulo_hl=448,1416\r\n"
        "area=448,1210,660,1490\r\n");
    return g_layout;
}

// itens dos menus do log de 26/11, na ordem dos painéis (0: ações e Voltar; 1: rótulos e jogadores; 2: tipo)
static int menu_items(int joy, C16_GITEM *g) {
    int n = 0;
    g[n++] = (C16_GITEM){ 4, 0, 42, 23, 106, 127, "xxx" };
    static const int ky[10] = { 50, 80, 110, 140, 170, 200, 230, 260, 290, 320 };
    for (int k = joy ? 4 : 0; k < 10; k++) g[n++] = (C16_GITEM){ 5, 1, 260, ky[k], 350, k >= 8 ? 25 : 20, ACT[k] };
    g[n++] = (C16_GITEM){ 5, 0, 260, 350, 440, 40, ACT[10] };
    g[n++] = (C16_GITEM){ 5, 0, 500, 350, 70, 35, "xxx" };
    g[n++] = (C16_GITEM){ 5, 0, 575, 350, 25, joy ? 0 : 35, "+" };
    g[n++] = (C16_GITEM){ 5, 0, 590, 350, 120, 35, "xxx" };
    g[n++] = (C16_GITEM){ 5, 1, 260, 380, 350, 25, ACT[11] };
    g[n++] = (C16_GITEM){ 5, 1, 260, 410, 350, 25, ACT[12] };
    g[n++] = (C16_GITEM){ 4, 1, 35, 375, 77, 64, "Voltar" };
    g[n++] = (C16_GITEM){ 3, 0, 5, 150, 110, 26, "Jogador configurar:" };
    g[n++] = (C16_GITEM){ 1, 1, 60, 180, 110, 26, "Jogador 1" };
    g[n++] = (C16_GITEM){ 1, 1, 60, 210, 110, 26, "Jogador 2" };
    g[n++] = (C16_GITEM){ 3, 0, 5, 260, 110, 26, "Tipo de controle:" };
    g[n++] = (C16_GITEM){ 1, 1, 60, 290, 125, 30, "Teclado" };
    g[n++] = (C16_GITEM){ 1, 1, 60, 320, 125, 30, "Joystick" };
    return n;
}

static void test_parse(void) {
    C16_LAYOUT L;
    CHECK(c16_parse(layout(0), &L) == 1);
    CHECK(L.w == 2688 && L.h == 1512);
    CHECK(L.name_x == 1156 && L.key_x0 == 1700 && L.key_end == 2256 && L.row_y == 234 && L.row_pitch == 95 && L.key_cap == 40);
    CHECK(L.band_x0 == 1130 && L.band_x1 == 2290 && L.band_h == 80);
    CHECK(!strcmp(L.act[6], "Ponta dos p\xe9s / Careta") && L.act_dx[6] == -6 && L.act_dy[6] == -46);
    CHECK(!strcmp(L.label[1], "Tipo de controle:") && L.label_y[1] == 850);
    CHECK(!strcmp(L.opt[3].name, "Joystick") && L.opt[3].area.x1 == 900 && L.opt[3].box_y == 870 && L.opt[3].txt_x == 524);
    CHECK(L.warn_cx == 1700 && L.warn_cy == 1475 && L.warn_cap == 36 && L.warn_w == 1300);
    CHECK(!strcmp(L.back.name, "Voltar") && L.back.area.y1 == 1490 && L.back.hl_x == 448);
    CHECK(c16_parse(layout(1), &L) == 0);                    // sem a [opcao3]
}

static void test_match_keyboard(void) {
    C16_LAYOUT L; c16_parse(layout(0), &L);
    C16_GITEM g[32]; int n = menu_items(0, g);
    C16_SCREEN S;
    CHECK(c16_match(&L, g, n, &S) == 1);
    CHECK(S.nrows == 13);
    int ok = 1; for (int s = 0; s < 13; s++) ok &= S.act[s] == s && !strcmp(g[S.row[s]].name, ACT[s]);
    CHECK(ok);
    CHECK(S.row[11 - 1] == 11 && g[S.row[10]].y == 350);          // Visão Primeira Pessoa
    CHECK(!strcmp(g[S.back].name, "Voltar") && !strcmp(g[S.opt[3]].name, "Joystick") && !strcmp(g[S.label[0]].name, "Jogador configurar:"));
    g[n++] = (C16_GITEM){ 4, 1, 77, 190, 110, 141, "Controles" };   // a tela de Configuração não é esta
    CHECK(c16_match(&L, g, n, &S) == 0);
}

static void test_match_joystick(void) {
    C16_LAYOUT L; c16_parse(layout(0), &L);
    C16_GITEM g[32]; int n = menu_items(1, g);
    C16_SCREEN S;
    CHECK(c16_match(&L, g, n, &S) == 1);
    CHECK(S.nrows == 9 && S.act[0] == 4 && S.act[8] == 12);
    CHECK(!strcmp(g[S.row[0]].name, "Saltar") && !strcmp(g[S.row[8]].name, ACT[12]));
}

static void test_opt_state(void) {
    CHECK(c16_opt_state(2, 0, 1) == 2 && c16_opt_state(2, 1, 1) == 1 && c16_opt_state(2, 2, 1) == 2 && c16_opt_state(2, 3, 1) == 1);
    CHECK(c16_opt_state(5, 1, 1) == 2 && c16_opt_state(5, 0, 1) == 1 && c16_opt_state(5, 2, 1) == 2);
    CHECK(c16_opt_state(5, 3, 0) == 0);                           // Joystick do Jogador 2: apagado
    CHECK(c16_opt_state(6, 3, 1) == 2 && c16_opt_state(6, 2, 1) == 1 && c16_opt_state(6, 0, 1) == 2);
    CHECK(c16_opt_state(9, 0, 1) == 1);
}

static void put(C16_KEYS *K, const C16_GITEM *g, const C16_SCREEN *S, int x0, int y0, int x1, const char *t, unsigned color, int want_kind, int want_slot) {
    int slot = -1, kind = c16_classify(g, S, x0, y0, x1, t, -1, &slot);
    CHECK(kind == want_kind);
    if (want_slot >= 0) CHECK(slot == want_slot);
    if (kind != C16_T_NONE) c16_keys_put(K, slot, kind, x0, t, -1, color);
}

static void test_classify_and_keys(void) {
    C16_LAYOUT L; c16_parse(layout(0), &L);
    C16_GITEM g[32]; int n = menu_items(0, g); C16_SCREEN S; c16_match(&L, g, n, &S);
    static C16_KEYS K; memset(&K, 0, sizeof K); c16_keys_menu(&K, 2);
    const unsigned W = 0xffffff, P = 0xff00c0;
    put(&K, g, &S, 260, 50, 610, "Correr", W, C16_T_NAME, 0);
    put(&K, g, &S, 362, 50, 610, "UP", W, C16_T_KEY, 0);
    put(&K, g, &S, 260, 170, 610, "Saltar", W, C16_T_NAME, 4);
    put(&K, g, &S, 351, 170, 610, "D", W, C16_T_KEY, 4);
    put(&K, g, &S, 260, 350, 700, "Vis\xe3o Primeira Pessoa", W, C16_T_NAME, 10);
    put(&K, g, &S, 500, 350, 570, "Q", W, C16_T_KEY, 10);
    put(&K, g, &S, 575, 350, 600, "+", W, C16_T_KEY, 10);
    put(&K, g, &S, 590, 350, 710, "W", W, C16_T_KEY, 10);
    put(&K, g, &S, 570, 380, 610, "Q", W, C16_T_KEY, 11);
    put(&K, g, &S, 36, 439, 110, "Voltar", W, C16_T_NONE, -1);      // o nome do Voltar não é tecla da última linha
    put(&K, g, &S, 5, 150, 115, "Jogador configurar:", W, C16_T_NONE, -1);
    put(&K, g, &S, 103, 460, 753, "Configure uma tecla ou clique em Voltar para cancelar!", 0x00ff00, C16_T_WARN, -1);
    char o[64];
    CHECK(c16_key_text(&K, 0, o, sizeof o) == 2 && !strcmp(o, "UP"));
    CHECK(c16_key_text(&K, 10, o, sizeof o) > 0 && !strcmp(o, "Q + W"));
    CHECK(c16_key_text(&K, 11, o, sizeof o) > 0 && !strcmp(o, "Q"));
    CHECK(!strncmp(K.warn, "Configure uma tecla", 19));
    put(&K, g, &S, 351, 170, 610, "D", P, C16_T_KEY, 4);           // o jogo reescreve só a tecla, em roxo
    CHECK(c16_key_text(&K, 4, o, sizeof o) == 1 && !strcmp(o, "D") && K.color[4] == P);
    put(&K, g, &S, 352, 170, 610, "F", W, C16_T_KEY, 4);           // tecla nova, quase no mesmo x: troca
    CHECK(c16_key_text(&K, 4, o, sizeof o) == 1 && !strcmp(o, "F"));
    put(&K, g, &S, 260, 170, 610, "Saltar", W, C16_T_NAME, 4);     // o nome reescrito zera a tecla
    CHECK(c16_key_text(&K, 4, o, sizeof o) == 0);
    CHECK(c16_key_text(&K, 12, o, sizeof o) == 0);                 // vaga sem tecla escrita
}

static void test_waiting(void) {
    static C16_KEYS K; memset(&K, 0, sizeof K); c16_keys_menu(&K, 2);
    for (int s = 0; s < 13; s++) { c16_keys_put(&K, s, C16_T_KEY, 400, "K", -1, 0xffffff); }
    CHECK(c16_waiting(&K, 13, 0x1fff) == -1);
    K.color[5] = C16_WAIT_COLOR;
    CHECK(c16_waiting(&K, 13, 0x1fff) == 5);
    K.color[7] = C16_WAIT_COLOR;
    CHECK(c16_waiting(&K, 13, 0x1fff) == -1);                       // duas esperando: nenhuma
}

static void test_waiting_ignores_hover(void) {                  // a tecla da linha sob o mouse vem em outra cor: não é espera
    static C16_KEYS K; memset(&K, 0, sizeof K); c16_keys_menu(&K, 2);
    for (int s = 0; s < 13; s++) c16_keys_put(&K, s, C16_T_KEY, 400, "K", -1, 0xffffff);
    K.color[1] = 0xff0020;                                          // cor do jogo sob o mouse
    CHECK(c16_waiting(&K, 13, 0x1fff) == -1);
    K.color[4] = C16_WAIT_COLOR;                                    // Saltar esperando, o mouse em Recuar
    CHECK(c16_waiting(&K, 13, 0x1fff) == 4);
}

static void test_waiting_skips_rows_off(void) {                // linhas que não se clicam (Visão Primeira Pessoa) ficam fora
    static C16_KEYS K; memset(&K, 0, sizeof K); c16_keys_menu(&K, 2);
    for (int s = 0; s < 13; s++) c16_keys_put(&K, s, C16_T_KEY, 400, "K", -1, 0xffffff);
    unsigned on = 0x1fffu & ~(1u << 10);
    K.color[10] = 0x808080;                                         // tecla cinza numa linha apagada
    CHECK(c16_waiting(&K, 13, on) == -1);
    K.color[4] = C16_WAIT_COLOR;                                    // Saltar esperando a tecla nova
    CHECK(c16_waiting(&K, 13, on) == 4);
    K.color[4] = 0xffffff; K.color[10] = C16_WAIT_COLOR;            // a cor de espera numa linha apagada não conta
    CHECK(c16_waiting(&K, 13, on) == -1);
}

static void test_menu_leave(void) {                             // sair das telas de Controles esquece tudo, mesmo voltando ao mesmo menu
    static C16_KEYS K; memset(&K, 0, sizeof K);
    CHECK(c16_menu(&K, 2) == 1);
    c16_keys_put(&K, 4, C16_T_KEY, 362, "UP", -1, C16_WAIT_COLOR);
    c16_keys_put(&K, -1, C16_T_WARN, 103, "Configure", -1, 0x00ff00);
    CHECK(c16_menu(&K, 1) == 0);                                    // Configuração
    CHECK(c16_menu(&K, 2) == 1);
    char o[16];
    CHECK(c16_key_text(&K, 4, o, sizeof o) == 0 && K.warn[0] == 0);
    CHECK(c16_menu(&K, 5) == 1 && c16_menu(&K, 6) == 1 && c16_menu(&K, 0) == 0);
}

static void test_keys_menu(void) {
    static C16_KEYS K; memset(&K, 0, sizeof K); c16_keys_menu(&K, 2);
    c16_keys_put(&K, 0, C16_T_KEY, 362, "UP", -1, 0xffffff);
    c16_keys_put(&K, -1, C16_T_WARN, 103, "Configure", -1, 0x00ff00);
    c16_keys_menu(&K, 5);                                           // Jogador 2: nada do menu anterior
    char o[16];
    CHECK(c16_key_text(&K, 0, o, sizeof o) == 0 && K.warn[0] == 0 && K.menu == 5);
    c16_keys_put(&K, 0, C16_T_KEY, 362, "NUM 8", -1, 0xffffff);
    c16_keys_menu(&K, 5);                                           // o mesmo menu não apaga
    CHECK(c16_key_text(&K, 0, o, sizeof o) == 5 && !strcmp(o, "NUM 8"));
}

static void test_key_fit(void) {
    double s = 0;
    CHECK(c16_key_fit(300, 200, &s) == 1 && fabs(s - 200.0 / 300) < 1e-6);
    CHECK(c16_key_fit(100, 200, &s) == 1 && s == 1.0);
}

static void test_hit(void) {
    C16_LAYOUT L; c16_parse(layout(0), &L);
    C16_GITEM g[32]; int n = menu_items(0, g); C16_SCREEN S; c16_match(&L, g, n, &S);
    M16_FIT f = m16_fit(2688, 1512, 2560, 1440);
    int idx = -1;
#define WX(bx) ((int)(f.ox + (bx) * f.s + 0.5))
#define WY(by) ((int)(f.oy + (by) * f.s + 0.5))
    CHECK(c16_hit(&L, &S, f, WX(1600), WY(234), &idx) == C16_ROW && idx == 0);
    CHECK(c16_hit(&L, &S, f, WX(1600), WY(234 + 10 * 95), &idx) == C16_ROW && idx == 10);
    CHECK(c16_hit(&L, &S, f, WX(670), WY(625 + 90), &idx) == C16_OPT && idx == 1);
    CHECK(c16_hit(&L, &S, f, WX(550), WY(1300), &idx) == C16_BACK);
    CHECK(c16_hit(&L, &S, f, 5, 5, &idx) == C16_NONE);
    C16_GITEM gj[32]; int nj = menu_items(1, gj); C16_SCREEN SJ; c16_match(&L, gj, nj, &SJ);
    CHECK(c16_hit(&L, &SJ, f, WX(1600), WY(234 + 10 * 95), &idx) == C16_NONE);   // joystick: vaga 10 vazia
    M16_RECT r; c16_row_rect(&L, f, 2, &r);
    CHECK(r.x0 == WX(1130) && r.x1 == WX(2290) && abs(r.y0 - WY(234 + 2 * 95 - 40)) <= 1 && abs(r.y1 - WY(234 + 2 * 95 + 40)) <= 1);
}

int main(void) {
    test_parse(); test_match_keyboard(); test_match_joystick(); test_opt_state(); test_classify_and_keys();
    test_waiting(); test_waiting_ignores_hover(); test_waiting_skips_rows_off(); test_menu_leave(); test_keys_menu(); test_key_fit(); test_hit();
    printf("%d/%d verificações ok\n", g_run - g_fail, g_run);
    return g_fail != 0;
}
