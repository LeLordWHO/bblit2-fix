// Diagnóstico de travamento (debug=1): quando o jogo para de desenhar, o mod anota onde a thread principal está.
#ifndef DIAG_H
#define DIAG_H
#include <stdint.h>

// 1 se, com o jogo parado há stalled_s segundos, é hora de anotar (4, 8, 16, 30, 60 s e depois a cada minuto)
int diag_stall_report(int stalled_s);
// copia para out (até max) os valores da pilha que is_code diz serem endereços de código, na ordem; quantos copiou
int diag_ret_addrs(const uint32_t *stk, int n, int (*is_code)(uint32_t v, void *ctx), void *ctx, uint32_t *out, int max);
// quantas das count entradas (de stride bytes) estão em uso: bit 0 da palavra em flag_off desligado; -1 sem pool
int diag_pool_used(const uint8_t *base, int count, int stride, int flag_off);
#endif
