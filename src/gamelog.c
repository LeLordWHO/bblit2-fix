// formatador das mensagens de depuração do jogo (ver gamelog.h)
#include <stdio.h>
#include <string.h>
#include "gamelog.h"

int gl_format(char *out, int cap, const char *fmt, const unsigned *args, int nargs, const char *(*str_at)(unsigned addr)) {
    if (cap <= 0) return 0;
    int n = 0, ai = 0;
#define FULL (n >= cap - 1)
#define PUT(c) do { unsigned char c_ = (unsigned char)(c); if (!FULL) out[n++] = (char)(c_ < 0x20 ? ' ' : c_); } while (0)
#define PUTS(s) do { for (const char *q_ = (s); *q_ && !FULL; q_++) PUT(*q_); } while (0)
#define ARG(v) (ai < nargs ? ((v) = args[ai++], 1) : (ai = nargs, 0))
    for (const char *p = fmt; *p && !FULL; p++) {
        if (*p != '%') { PUT(*p); continue; }
        const char *start = p++;
        unsigned w;
        while (*p == '-' || *p == '0' || *p == '+' || *p == ' ' || *p == '#') p++;
        if (*p == '*') { ARG(w); p++; } else while (*p >= '0' && *p <= '9') p++;
        int prec = -1;
        if (*p == '.') {
            p++; prec = 0;
            if (*p == '*') { if (ARG(w)) prec = (int)w; p++; }
            else while (*p >= '0' && *p <= '9') { if (prec < 100000) prec = prec * 10 + (*p - '0'); p++; }
        }
        int sz = 0;                                    // -1 h, 1 l, 2 ll/I64
        if (*p == 'h') { sz = -1; p++; if (*p == 'h') p++; }
        else if (*p == 'l') { sz = 1; p++; if (*p == 'l') { sz = 2; p++; } }
        else if (p[0] == 'I' && p[1] == '6' && p[2] == '4') { sz = 2; p += 3; }
        else if (p[0] == 'I' && p[1] == '3' && p[2] == '2') p += 3;
        char buf[64]; const char *s = NULL; unsigned v, hi;
        switch (*p) {
        case '%': PUT('%'); continue;
        case 'd': case 'i': case 'u': case 'x': case 'X':
            if (sz == 2) {
                if (ARG(v) && ARG(hi)) {
                    unsigned long long q = ((unsigned long long)hi << 32) | v;
                    if (*p == 'd' || *p == 'i') snprintf(buf, sizeof buf, "%lld", (long long)q);
                    else snprintf(buf, sizeof buf, *p == 'u' ? "%llu" : *p == 'x' ? "%llx" : "%llX", q);
                    s = buf;
                }
            } else if (ARG(v)) {
                if (sz == -1) v = (*p == 'd' || *p == 'i') ? (unsigned)(int)(short)v : (v & 0xffff);
                if (*p == 'd' || *p == 'i') snprintf(buf, sizeof buf, "%d", (int)v);
                else snprintf(buf, sizeof buf, *p == 'u' ? "%u" : *p == 'x' ? "%x" : "%X", v);
                s = buf;
            }
            break;
        case 'p': if (ARG(v)) { snprintf(buf, sizeof buf, "%08X", v); s = buf; } break;
        case 'c': case 'C': if (ARG(v)) { buf[0] = (char)v; buf[1] = 0; s = buf[0] ? buf : " "; } break;
        case 'f': case 'F': case 'e': case 'E': case 'g': case 'G':
            if (ARG(v) && ARG(hi)) {
                double d; unsigned two[2] = { v, hi }; memcpy(&d, two, 8);
                snprintf(buf, sizeof buf, "%.3f", d); s = buf;     // números enormes saem cortados no tamanho de buf
            }
            break;
        case 's': case 'S':
            if (ARG(v)) {
                const char *t = (*p == 's' && sz != 1 && str_at) ? str_at(v) : NULL;
                if (t) {
                    int lim = prec >= 0 && prec < GL_STR_MAX ? prec : GL_STR_MAX;
                    for (int k = 0; k < lim && t[k] && !FULL; k++) PUT(t[k]);
                    continue;
                }
            }
            break;
        case 0: PUTS(start); goto done;           // "%" no fim do texto
        default: for (const char *q = start; q <= p; q++) PUT(*q); continue;   // especificador desconhecido: como está
        }
        if (s) PUTS(s); else PUT('?');
    }
done:
    out[n] = 0;
    return n;
#undef ARG
#undef PUTS
#undef PUT
#undef FULL
}
