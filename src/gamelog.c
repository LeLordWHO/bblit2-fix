// formatador das mensagens de depuração do jogo (ver gamelog.h)
#include <stdio.h>
#include <string.h>
#include "gamelog.h"

int gl_format(char *out, int cap, const char *fmt, const unsigned *args, int nargs, const char *(*str_at)(unsigned addr)) {
    if (cap <= 0) return 0;
    int n = 0, ai = 0;
#define PUT(c) do { if (n < cap - 1) out[n++] = (char)(c); } while (0)
#define PUTS(s) do { for (const char *q_ = (s); *q_; q_++) PUT(*q_); } while (0)
    for (const char *p = fmt; *p; p++) {
        if (*p != '%') { PUT(*p); continue; }
        const char *start = p++;
        while (*p == '-' || *p == '0' || *p == '+' || *p == ' ' || *p == '#') p++;
        while (*p >= '0' && *p <= '9') p++;
        if (*p == '.') { p++; while (*p >= '0' && *p <= '9') p++; }
        while (*p == 'l' || *p == 'h') p++;
        char buf[48]; const char *s = NULL;
        switch (*p) {
        case '%': PUT('%'); continue;
        case 'd': case 'i': if (ai < nargs) { snprintf(buf, sizeof buf, "%d", (int)args[ai++]); s = buf; } break;
        case 'u': if (ai < nargs) { snprintf(buf, sizeof buf, "%u", args[ai++]); s = buf; } break;
        case 'x': if (ai < nargs) { snprintf(buf, sizeof buf, "%x", args[ai++]); s = buf; } break;
        case 'X': if (ai < nargs) { snprintf(buf, sizeof buf, "%X", args[ai++]); s = buf; } break;
        case 'c': if (ai < nargs) { buf[0] = (char)args[ai++]; buf[1] = 0; s = buf; } break;
        case 'f': case 'g': case 'e':
            if (ai + 1 < nargs) { double v; memcpy(&v, args + ai, 8); ai += 2; snprintf(buf, sizeof buf, "%.3f", v); s = buf; }
            else ai = nargs;
            break;
        case 's':
            if (ai < nargs) { const char *t = str_at ? str_at(args[ai]) : NULL; ai++; s = t ? t : "?"; }
            break;
        case 0: PUTS(start); goto done;           // "%" no fim do texto
        default: for (const char *q = start; q <= p; q++) PUT(*q); continue;   // especificador desconhecido: como está
        }
        if (s) PUTS(s); else PUT('?');
    }
done:
    out[n] = 0;
    return n;
#undef PUT
#undef PUTS
}
