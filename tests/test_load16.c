// Testes da tela de carregar em 16:9 (rodam no Linux): bash build.sh
#include <stdio.h>
#include <string.h>
#include "../src/load16.h"

static int g_fail, g_run;
#define CHECK(c) do { g_run++; if (!(c)) { g_fail++; printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static const char *LAYOUT =
    "; tela de carregar 16:9\r\n[fundo]\r\nw=2688\r\nh=1512\r\n[painel]\r\nret=590,244,1980,1090\r\n"
    "[linhas]\r\nx=744\r\nfim=1764\r\ny=396\r\npasso=92\r\nn=7\r\nletra=44\r\nfaixa=684,350\r\ncenoura=1792,326\r\n"
    "[titulo]\r\npos=639,107\r\n[setas]\r\ncima=1996,240\r\nbaixo=1996,1022\r\n"
    "[botao0]\r\nnome=Voltar\r\nicone=444,1176\r\nbrilho=340,1072\r\nrotulo=420,1349\r\nrotulo_hl=420,1349\r\narea=440,1176,676,1464\r\n"
    "[botao1]\r\nnome=Suprimir\r\nicone=1244,1160\r\nbrilho=1140,1056\r\nrotulo=1170,1353\r\nrotulo_hl=1170,1353\r\n"
    "area=1196,1160,1496,1472\r\nrotulo_off=1170,1353\r\n"
    "[botao2]\r\nnome=Carregar\r\nicone=1900,1128\r\nbrilho=1796,1024\r\nrotulo=1843,1361\r\nrotulo_hl=1843,1361\r\n"
    "area=1864,1128,2176,1484\r\n";

static void test_parse_reference_layout(void) {
    L16_LAYOUT L;
    CHECK(l16_parse(LAYOUT, &L) == 1);
    CHECK(L.w == 2688 && L.h == 1512);
    CHECK(L.panel.x0 == 590 && L.panel.y0 == 244 && L.panel.x1 == 1980 && L.panel.y1 == 1090);
    CHECK(L.row_x == 744 && L.row_end == 1764 && L.row_y == 396 && L.row_pitch == 92 && L.row_n == 7 && L.row_cap == 44);
    CHECK(L.bar_x == 684 && L.bar_y == 350 && L.carrot_x == 1792 && L.carrot_y == 326);
    CHECK(L.title_x == 639 && L.title_y == 107 && L.up_x == 1996 && L.up_y == 240 && L.down_x == 1996 && L.down_y == 1022);
    CHECK(!strcmp(L.b[0].name, "Voltar") && !strcmp(L.b[1].name, "Suprimir") && !strcmp(L.b[2].name, "Carregar"));
    CHECK(L.b[0].icon_x == 444 && L.b[0].icon_y == 1176 && L.b[0].area.x1 == 676 && L.b[0].area.y1 == 1464);
    CHECK(L.b[1].off_x == 1170 && L.b[1].off_y == 1353 && L.b[2].hl_x == 1843);
    char cut[sizeof "[fundo]\nw=10\n"]; memcpy(cut, "[fundo]\nw=10\n", sizeof cut);
    CHECK(l16_parse(cut, &L) == 0);                  // sem as outras seções: inválido
}

static L16_LAYOUT ref(void) { L16_LAYOUT L; l16_parse(LAYOUT, &L); return L; }

static void test_match_rejects_other_menus(void) {
    L16_LAYOUT L = ref(); int map[3], list = -1, arr[2];
    L16_GITEM load[] = {   // como o jogo monta a tela (log de 26/11)
        { 0, 0, 440, "Suprimir" }, { 3, 0, 20, "Selecione o jogo salvo e clique em Carr" }, { 4, 1, 355, "Carregar" },
        { 4, 1, 375, "Voltar" }, { 7, 1, 96, "xxx" }, { 4, 1, 48, "xxx" }, { 4, 1, 332, "xxx" } };
    CHECK(l16_match(&L, load, 7, map, &list, arr) == 1);
    CHECK(map[0] == 3 && map[1] == 0 && map[2] == 2 && list == 4 && arr[0] == 5 && arr[1] == 6);
    L16_GITEM swapped[7]; memcpy(swapped, load, sizeof load); swapped[5] = load[6]; swapped[6] = load[5];
    CHECK(l16_match(&L, swapped, 7, map, &list, arr) == 1 && arr[0] == 6 && arr[1] == 5);   // a de cima pelo y
    L16_GITEM main_menu[] = { { 4, 1, 177, "1 jogador" }, { 4, 1, 323, "2 jogadores" }, { 4, 1, 366, "Configuração" },
                              { 4, 1, 377, "Carregar Jogo" }, { 4, 1, 337, "Sair" } };
    CHECK(l16_match(&L, main_menu, 5, map, &list, arr) == 0);
    L16_GITEM no_load[7]; memcpy(no_load, load, sizeof load); no_load[2].name = "Salvar";
    CHECK(l16_match(&L, no_load, 7, map, &list, arr) == 0);
    L16_GITEM extra[8]; memcpy(extra, load, sizeof load); extra[7] = (L16_GITEM){ 1, 1, 200, "Opção" };
    CHECK(l16_match(&L, extra, 8, map, &list, arr) == 0);
    L16_GITEM three[8]; memcpy(three, load, sizeof load); three[7] = (L16_GITEM){ 4, 1, 200, "xxx" };
    CHECK(l16_match(&L, three, 8, map, &list, arr) == 0);
    L16_GITEM hidden_list[7]; memcpy(hidden_list, load, sizeof load); hidden_list[4].visible = 0;
    CHECK(l16_match(&L, hidden_list, 7, map, &list, arr) == 0);
}

static void test_hit_matches_drawn_rects_at_several_sizes(void) {
    L16_LAYOUT L = ref();
    static const int sz[][2] = { { 2560, 1440 }, { 1920, 1080 }, { 3840, 2160 }, { 3440, 1440 }, { 1280, 1024 } };
    for (int k = 0; k < 5; k++) {
        M16_FIT f = m16_fit(L.w, L.h, sz[k][0], sz[k][1]); int idx = -1;
        for (int r = 0; r < L.row_n; r++) {
            M16_RECT rc; l16_row_rect(&L, f, r, &rc);
            CHECK(rc.x1 > rc.x0 && rc.y1 > rc.y0);
            CHECK(l16_hit(&L, f, 100, 76, (rc.x0 + rc.x1) / 2, (rc.y0 + rc.y1) / 2, &idx) == L16_ROW && idx == r);
        }
        for (int b = 0; b < L16_BUTTONS; b++) {
            int x = f.ox + (int)((L.b[b].area.x0 + L.b[b].area.x1) / 2 * f.s), y = f.oy + (int)((L.b[b].area.y0 + L.b[b].area.y1) / 2 * f.s);
            CHECK(l16_hit(&L, f, 100, 76, x, y, &idx) == L16_BUTTON && idx == b);
        }
        CHECK(l16_hit(&L, f, 100, 76, f.ox + (int)((L.up_x + 50) * f.s), f.oy + (int)((L.up_y + 38) * f.s), &idx) == L16_UP);
        CHECK(l16_hit(&L, f, 100, 76, f.ox + (int)((L.down_x + 50) * f.s), f.oy + (int)((L.down_y + 38) * f.s), &idx) == L16_DOWN);
        CHECK(l16_hit(&L, f, 100, 76, f.ox + 2, f.oy + 2, &idx) == L16_NONE);
    }
}

static void test_rows_follow_top_and_count(void) {   // 12 jogos, 7 linhas: a lista rola e o jogo reescreve tudo
    L16_ROWSET s; memset(&s, 0, sizeof s);
    char t[16];
    for (int r = 0; r < 7; r++) { snprintf(t, sizeof t, "jogo %d", 3 + r); l16_rows_set(&s, 3, 12, r, t, -1); }
    l16_rows_view(&s, 3, 12, 7);
    CHECK(s.has[0] && s.has[6] && !strcmp(s.text[2], "jogo 5"));
    l16_rows_view(&s, 5, 12, 7);                     // rolou e o jogo ainda não reescreveu
    int any = 0; for (int r = 0; r < L16_ROWS; r++) any |= s.has[r];
    CHECK(!any);
    l16_rows_set(&s, 5, 12, 0, "jogo 5", -1);
    CHECK(s.has[0] && !s.has[1] && s.top == 5);
    l16_rows_set(&s, 5, 12, 1, "jogo 6 com um nome maior", 6);   // n limita o texto
    CHECK(!strcmp(s.text[1], "jogo 6"));
}

static void test_rows_trim_after_delete(void) {      // Suprimir: a lista encolhe; a linha que sobrou some
    L16_ROWSET s; memset(&s, 0, sizeof s);
    l16_rows_set(&s, 0, 2, 0, "granwich, 0%", -1);
    l16_rows_set(&s, 0, 2, 1, "granwich, 0%", -1);
    l16_rows_view(&s, 0, 1, 7);
    CHECK(!s.has[1]);
    l16_rows_set(&s, 0, 1, 0, "granwich, 0%", -1);
    l16_rows_set(&s, 0, 1, 3, "lixo", -1);        // além do fim da lista (o jogo só apaga a linha)
    l16_rows_view(&s, 0, 1, 7);
    CHECK(s.has[0] && !s.has[3]);
}

static void test_row_text_scale_fits_width(void) {
    CHECK(l16_text_scale(1200, 1000) > 0.8333 && l16_text_scale(1200, 1000) < 0.8334);
    CHECK(l16_text_scale(800, 1000) == 1.0 && l16_text_scale(1000, 1000) == 1.0 && l16_text_scale(0, 1000) == 1.0);
}

static void test_scroll_at_the_edges(void) {        // controle: passar da linha de cima ou de baixo rola a lista
    CHECK(l16_scroll_dir(3, 3, 10, 12, -1) == -1);   // na de cima, com mais em cima: seta de cima
    CHECK(l16_scroll_dir(0, 0, 10, 12, -1) == 0);    // já no começo
    CHECK(l16_scroll_dir(12, 3, 10, 14, 1) == 1);    // na de baixo (3 + 10 - 1), com mais embaixo: seta de baixo
    CHECK(l16_scroll_dir(11, 2, 10, 12, 1) == 0);    // na última da lista
    CHECK(l16_scroll_dir(5, 3, 10, 14, 1) == 0 && l16_scroll_dir(5, 3, 10, 14, -1) == 0);   // no meio: só anda
    CHECK(l16_scroll_dir(4, 3, 10, 14, 0) == 0);
}

static void test_pct(void) {
    const char *row = "granwich, 11/25/26, 09:57:06, 0%";
    CHECK(l16_split_pct(row) == (int)strlen(row) - 2);
    CHECK(l16_split_pct("a, 100%") == 3 && l16_split_pct("sem porcentagem") == -1 && l16_split_pct("a, b") == -1);
}

int main(void) {
    test_parse_reference_layout(); test_match_rejects_other_menus(); test_hit_matches_drawn_rects_at_several_sizes();
    test_rows_follow_top_and_count(); test_rows_trim_after_delete(); test_row_text_scale_fits_width();
    test_scroll_at_the_edges(); test_pct();
    printf("%d/%d verificações ok\n", g_run - g_fail, g_run);
    return g_fail != 0;
}
