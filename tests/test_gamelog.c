// testes do formatador das mensagens de depuração do próprio jogo (src/gamelog.c)
#include <stdio.h>
#include <string.h>
#include "../src/gamelog.h"

static int g_run, g_fail;
#define CHECK(c) do { g_run++; if (!(c)) { g_fail++; printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

// endereços de mentira: 0x1000 tem texto, o resto não
static const char *str_ok(unsigned a) { return a == 0x1000 ? "ok" : NULL; }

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

int main(void) {
    test_ints(); test_strings(); test_double(); test_limits();
    printf("%d/%d verificações ok\n", g_run - g_fail, g_run);
    return g_fail != 0;
}
