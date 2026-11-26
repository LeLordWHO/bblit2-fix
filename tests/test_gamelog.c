// testes do formatador das mensagens de depuração do próprio jogo (src/gamelog.c)
#include <stdio.h>
#include <string.h>
#include "../src/gamelog.h"

static int g_run, g_fail;
#define CHECK(c) do { g_run++; if (!(c)) { g_fail++; printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

#include <stdlib.h>
// endereços de mentira: 0x1000 tem texto, 0x2000 tem 600 letras sem o zero no fim, o resto não
static char *g_long;
static const char *str_ok(unsigned a) { return a == 0x1000 ? "ok" : a == 0x2000 ? g_long : NULL; }

static void test_ints(void) {
    char o[128]; unsigned a[] = { (unsigned)-5, 1023, 0xbeef };
    gl_format(o, sizeof o, "Last Texture id to high : giLastTextureID = %i", a + 1, 1, str_ok);
    CHECK(!strcmp(o, "Last Texture id to high : giLastTextureID = 1023"));
    gl_format(o, sizeof o, "%X", a + 2, 1, str_ok);
    CHECK(!strcmp(o, "BEEF"));
    gl_format(o, sizeof o, "%d|%u|%x", a, 3, str_ok);
    CHECK(!strcmp(o, "-5|1023|beef"));
    gl_format(o, sizeof o, "%5d|%-3i|%08x|%ld", a, 3, str_ok);   // largura e "l" são aceitos (largura ignorada)
    CHECK(!strcmp(o, "-5|1023|beef|?"));
}
static void test_strings(void) {
    char o[64]; unsigned a[2] = { 0x1000, 0x1234 };
    gl_format(o, sizeof o, "[%s] [%s]", a, 2, str_ok);
    CHECK(!strcmp(o, "[ok] [?]"));                         // ponteiro ruim não é lido
    gl_format(o, sizeof o, "100%% %c", (unsigned[]){ 'A' }, 1, str_ok);
    CHECK(!strcmp(o, "100% A"));
}
static void test_double(void) {
    char o[64]; double v = 2.5; unsigned a[3]; memcpy(a, &v, 8); a[2] = 7;
    gl_format(o, sizeof o, "%f e %d", a, 3, str_ok);
    CHECK(!strcmp(o, "2.500 e 7"));
}
static void test_limits(void) {
    char o[8]; unsigned a[] = { 123456 };
    int n = gl_format(o, sizeof o, "abc %d xyz", a, 1, str_ok);
    CHECK(n == 7 && !strcmp(o, "abc 123"));                // cortado no tamanho, sempre com o zero no fim
    char p[32];
    gl_format(p, sizeof p, "%d %d %d", a, 1, str_ok);       // faltam argumentos: não lê além do que há
    CHECK(!strcmp(p, "123456 ? ?"));
    gl_format(p, sizeof p, "fim %", a, 1, str_ok);
    CHECK(!strcmp(p, "fim %"));
    gl_format(p, sizeof p, "%q", a, 1, str_ok);
    CHECK(!strcmp(p, "%q"));
}

static void test_long_string(void) {
    // o texto de um %s é lido no máximo até GL_STR_MAX letras (o mod só confere essa parte) e para quando a saída enche
    g_long = malloc(600); memset(g_long, 'a', 600);         // sem zero no fim: compilado com -fsanitize=address
    char o[1024]; unsigned a[] = { 0x2000 };
    int n = gl_format(o, sizeof o, "%s", a, 1, str_ok);
    CHECK(n == GL_STR_MAX && (int)strlen(o) == GL_STR_MAX);
    char p[16];
    n = gl_format(p, sizeof p, "[%s]", a, 1, str_ok);
    CHECK(n == 15 && p[0] == '[' && p[14] == 'a');
    gl_format(p, sizeof p, "%.1s|%.8s", (unsigned[]){ 0x1000, 0x1000 }, 2, str_ok);
    CHECK(!strcmp(p, "o|ok"));                             // a precisão limita as letras lidas
    free(g_long);
}
static void test_more_specs(void) {
    char o[64];
    gl_format(o, sizeof o, "%p|%s", (unsigned[]){ 0xbeef, 0x1000 }, 2, str_ok);
    CHECK(!strcmp(o, "0000BEEF|ok"));                       // %p consome o argumento dele (antes os seguintes se deslocavam)
    gl_format(o, sizeof o, "%*d|%d", (unsigned[]){ 5, 42, 7 }, 3, str_ok);
    CHECK(!strcmp(o, "42|7"));                              // a largura por argumento também é consumida
    gl_format(o, sizeof o, "%lld|%d", (unsigned[]){ 0, 1, 9 }, 3, str_ok);
    CHECK(!strcmp(o, "4294967296|9"));                      // ll ocupa duas palavras
    gl_format(o, sizeof o, "%I64u|%d", (unsigned[]){ 5, 0, 9 }, 3, str_ok);
    CHECK(!strcmp(o, "5|9"));                               // o I64 do MSVC também
    gl_format(o, sizeof o, "%hd|%hu", (unsigned[]){ 0x1ffff, 0x1ffff }, 2, str_ok);
    CHECK(!strcmp(o, "-1|65535"));
    double v = 1.5; unsigned d[3]; memcpy(d, &v, 8); d[2] = 3;
    gl_format(o, sizeof o, "%G %d", d, 3, str_ok);
    CHECK(!strcmp(o, "1.500 3"));                           // %E e %G como %e e %g: duas palavras
    gl_format(o, sizeof o, "%ls|%d", (unsigned[]){ 0x1000, 4 }, 2, str_ok);
    CHECK(!strcmp(o, "?|4"));                               // texto largo não é lido, mas o argumento é consumido
}
static void test_control_chars(void) {
    char o[32];
    gl_format(o, sizeof o, "a\tb%c\n", (unsigned[]){ 0 }, 1, str_ok);
    CHECK(!strcmp(o, "a b  "));                             // caracteres de controle viram espaço (a linha do log fica inteira)
}

int main(void) {
    test_ints(); test_strings(); test_double(); test_limits(); test_long_string(); test_more_specs(); test_control_chars();
    printf("%d/%d verificações ok\n", g_run - g_fail, g_run);
    return g_fail != 0;
}
