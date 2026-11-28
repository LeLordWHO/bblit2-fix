// I largo (menus da Opção 1): avanço do I na tabela da fonte do jogo (um byte por caractere, 0x4cf370)
#ifndef GLYPH_ADV_H
#define GLYPH_ADV_H
// soma extra ao avanço de I, i, Í, í, ì, î e ï (eram 4, 4 e 6: 1 de folga contra 2 das outras letras). Confere a
// tabela antes: devolve 7 (mudou), -1 (extra fora de 1..4) ou -2 (tabela inesperada: nada muda)
int glyph_widen_i(unsigned char adv[256], int extra);
// extra pedido pelo pacote de letras (texto de hd\letras\i_largo.txt): 1..4, ou 0 se o texto não for isso
int glyph_i_extra(const char *texto);
// as letras novas do I estão de fato em uso: texturas HD e HUD HD ligadas, pasta hd e os dois I (conjuntos pequeno e
// grande) na lista HD e no pacote. Sem isso, o I do jogo continua o fino e não pode ganhar folga
int glyph_wide_i_ready(int hd_tex, int hud_hd, int hud_dir, int has_i_small, int has_i_big);
#endif
