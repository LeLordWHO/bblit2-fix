// Mensagens de depuração do próprio jogo: a função de printf dele (0x40ae00) foi compilada vazia, e o mod a desvia
// para o log. O formatador lê os argumentos como palavras da pilha, sem confiar nos ponteiros: %s só é lido se
// str_at devolver o texto daquele endereço. Função pura, testada em tests/test_gamelog.c.
#ifndef GAMELOG_H
#define GAMELOG_H
// letras de um %s lidas no máximo (o mod confere que essa parte da memória pode ser lida)
#define GL_STR_MAX 512
// formata fmt com os argumentos em args (palavras de 32 bits, nargs no máximo) em out (cap bytes, sempre com o zero
// no fim). Aceita %d %i %u %x %X %p %c %s %f %e %g %E %G %% com largura, precisão (só o %.Ns a usa), "*" (consome
// um argumento) e os tamanhos h, l, ll e I64 (ll e I64 ocupam duas palavras). Argumento que falta, texto inválido
// (str_at devolve NULL) e texto largo (%ls, %S) viram "?"; especificador desconhecido sai como está, sem consumir
// argumento. Caracteres de controle viram espaço. Devolve o tamanho escrito.
int gl_format(char *out, int cap, const char *fmt, const unsigned *args, int nargs, const char *(*str_at)(unsigned addr));
#endif
