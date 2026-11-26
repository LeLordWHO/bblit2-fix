// Mensagens de depuração do próprio jogo: a função de printf dele (0x40ae00) foi compilada vazia, e o mod a desvia
// para o log. O formatador lê os argumentos como palavras da pilha, sem confiar nos ponteiros: %s só é lido se
// str_at devolver o texto daquele endereço. Função pura, testada em tests/test_gamelog.c.
#ifndef GAMELOG_H
#define GAMELOG_H
// formata fmt com os argumentos em args (palavras de 32 bits, nargs no máximo) em out (cap bytes, sempre com o zero
// no fim). Aceita %d %i %u %x %X %c %s %f %% (com largura, "-", "0" e "l", que são ignorados); argumento que falta ou
// texto inválido (str_at devolve NULL) vira "?". Devolve o tamanho escrito.
int gl_format(char *out, int cap, const char *fmt, const unsigned *args, int nargs, const char *(*str_at)(unsigned addr));
#endif
