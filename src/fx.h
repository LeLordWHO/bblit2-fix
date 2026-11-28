// Medição dos quadros para o log de fps ("1% pior"). Puro: sem OpenGL nem Windows, testado em tests/test_fx.c.
#ifndef FX_H
#define FX_H

// tempos de quadro em ms -> fps médio e "1% pior" (fps médio do 1% de quadros mais lentos, ao menos um quadro).
// Intervalos acima de FX_STALL_MS (carregamento, jogo coberto por outra janela) não entram na conta: são contados em
// stalls, à parte
#define FX_STALL_MS 1000.0f
void fx_frame_stats(const float *ms, int n, float *fps_avg, float *fps_low1, int *stalls);

#endif
