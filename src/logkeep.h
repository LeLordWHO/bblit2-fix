// Logs de sessões anteriores (bin\logs): nome e quais apagar. Sem Win32, para testar no Linux.
#ifndef LOGKEEP_H
#define LOGKEEP_H
#include <stddef.h>

// nome do log guardado: bblit2fix_AAAAMMDD_HHMMSS.log (hora em que a sessão terminou)
void lk_name(char *out, size_t n, int y, int mo, int d, int h, int mi, int s);
// dos nomes dados, os de log guardado que passam dos `keep` mais novos; índices em out (espaço para n), do mais velho
// ao mais novo; devolve quantos. Nomes de outro formato ficam de fora.
int lk_old(const char *const *names, int n, int keep, int *out);

#endif
