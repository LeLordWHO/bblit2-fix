# Projeto A, etapa A4: volume — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking. Neste projeto: superpowers:executing-plans, com um revisor independente (Fable) no fim.

**Goal:** sombreado suave e brilho na borda nos objetos (peças de malha), calculados pelo mod a partir do formato das peças, sem mexer no cenário e sem atraso em relação ao desenho.

**Architecture:**
- **Normais:** antes de cada quadro mostrado, um módulo puro (`toon.c`) calcula a normal de cada ponto de objeto do instantâneo `g_show`, nas posições daquele quadro (interpoladas ou não). A normal é a média das normais dos triângulos que compartilham o ponto do pool, orientadas para a câmera.
- **Cor:** na repetição do instantâneo, a cor de cada vértice de objeto é trocada pela cor sombreada.
- **Quadro do jogo:** quando o volume está ligado, o quadro do próprio jogo também sai pela repetição, no fim do quadro, antes do contorno.
- **Decisão sobre o atraso:** o design deixava duas saídas para o quadro do jogo: as normais do tick anterior ou esta repetição. Escolhi a repetição. Ela não tem atraso, a 144 Hz já é o que acontece com todos os quadros, e com 30 fps custa um desenho a mais por quadro.

**Tech Stack:** C (MinGW, i686), OpenGL 1.x pelos ganchos existentes, testes em C (`build.sh`).

**Spec:** `docs/superpowers/specs/2026-11-25-personagens-luz-design.md` (seção "Volume")

## Global Constraints

- **Jogabilidade:** como na 0.14; nada muda na lógica, que continua a 30 Hz.
- **Repositório e commits:**
  - nenhum arquivo do jogo no repositório;
  - commits locais no ramo `a-personagens`, no nome do Alessandro Dzindzik, terminando com `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>` e `Claude-Session: https://claude.ai/code/session_017WG9EhaQRXcRyXr2UJcmuH`;
  - push só quando o Night pedir.
- **Onde vale:** volume só em objetos (`toon_is_object`); cenário, sprites, sombras redondas (`MESH1`) e o que vem depois do `glClear` só da profundidade (lista do HUD) ficam como o jogo manda.
- **Luz e espaço de vista:**
  - luz fixa em relação à câmera, de cima e um pouco da esquerda: `L = normalize(-0.35, 0.55, 0.75)`;
  - espaço de vista: x para a direita, y para cima, z para a câmera, com a câmera na origem olhando para −z;
  - ponto de vista: `(X·D/K, Y·D/K, z)`, com `D = ip_div(z)` e `K = [0x639eb4]`.
- **Fórmula da cor** (as contas da Task 1 são a referência):
  - `meio = 0.5 + 0.5·dot(n, L)`;
  - `s = 1 − volume·0.7·(1 − meio)`;
  - `borda = rim·(1 − clamp(dot(n, v), 0, 1))³`, com v = direção do ponto para a câmera;
  - `cor = c·s + (1 − c·s)·borda·0.5`, cortada entre 0 e 1.
- **Opções no `bblit2fix.ini`, `[toon]`:**
  - `volume` (padrão 40, de 0 a 100) e `rim` (padrão 30, de 0 a 100);
  - com os dois em 0, nada muda;
  - F11 (`debug=1`) desliga o volume junto com os efeitos e o contorno.
- **Mensagens do log:** sem acento, como o resto.

## Review Focus

1. **Objeto que acabou de aparecer** (ponto sem triângulo vizinho no quadro): fica com a cor original, nunca preta. O teste fica na Task 1 (`test_normals_lonely`).
2. **Ponto atrás da câmera ou com z = 0:** fica sem normal e sem sombreado (`test_normals_behind`).
3. **Menus, vídeos e telas sem objeto com `fps=30`:** sem repetição extra (a repetição do quadro do jogo só roda quando há vértice de objeto sombreado). O roteiro do Night confere o menu inicial com `fps=30`.
4. **Tela dividida:** as normais não dependem da viewport (espaço de vista), então os dois jogadores ficam iguais. O roteiro confere se der.
5. **Objetos do HUD (ícones 3D da cenoura e da moeda):** ficam sem volume, porque a coleta para no `glClear` só da profundidade (`test_normals_hud`).

---

### Task 1: normais e cor sombreada (`toon.c`)

**Files:**
- Modify: `src/toon.h`, `src/toon.c`, `tests/test_toon.c`, `build.sh` (o teste do contorno passa a ligar também `src/interp.c`)

**Interfaces:**
- Consumes: `GR_CMD` (vértice: `d[0..2]`, `d[4]` classe, `u[0]` ponteiro do pool), `TOON_SRC`, `toon_is_object`, `ip_div` de `interp.h`.
- Produces:
  - `void toon_view(float X, float Y, float z, float K, float out[3]);` devolve `(X·D/K, Y·D/K, z)`.
  - `typedef struct { unsigned *key; float *acc; int cap; } TOON_NMAP;` é o espaço de trabalho do chamador: `key[cap]`, `acc[cap*3]`, com `cap` potência de 2.
  - `int toon_normals(const GR_CMD *cmd, int n, const TOON_SRC *src, float K, float (*nrm)[3], TOON_NMAP *m);`
    - preenche `nrm[i]` (normal unitária) para cada `GR_VERTEX` de objeto dentro de triângulos e zera o resto;
    - devolve quantos vértices ganharam normal;
    - mesmas regras de coleta de `toon_collect`: só `GL_TRIANGLES`, para no `glClear` só da profundidade, triângulo com z == 0 ou atrás da câmera (`z > -2`) fica fora.
  - `void toon_shade(const float c[3], const float n[3], const float v[3], float volume, float rim, float out[3]);`
    - `volume` e `rim` de 0 a 1;
    - `v` = direção unitária do ponto para a câmera.

- [ ] **Step 1: Testes que falham** em `tests/test_toon.c`:
  - `test_view`: `toon_view(10, 20, -100, 50, o)` → `o` = (10·100/50, 20·100/50, −100) = (20, 40, −100).
  - `test_shade`:
    - com `n = L`, `v = n` e `rim` 0.3 → saída == entrada (sem sombra, sem borda);
    - com `n = −L`, `volume` 1, `rim` 0 → saída = entrada·0.3;
    - com `volume` 0 e `rim` 0 → identidade para qualquer `n`;
    - `n` perpendicular a `v` com `rim` 1 → cor mais clara que a entrada, sem passar de 1.
  - `test_normals_facing`: um triângulo de objeto de frente para a câmera (pontos com o mesmo z, sentido anti-horário na tela) → as 3 normais ≈ (0, 0, 1). O mesmo triângulo com o sentido trocado → também ≈ (0, 0, 1), porque a normal é orientada para a câmera.
  - `test_normals_shared`: dois triângulos com uma aresta comum (mesmos ponteiros `u[0]`), um de frente e outro inclinado → nos pontos comuns, a normal é a média normalizada.
  - `test_normals_lonely`: vértice de cenário ou fora de triângulo → `nrm` zerada.
  - `test_normals_behind`: triângulo com z = 0 ou z = −1 → fora.
  - `test_normals_hud`: triângulo depois de `GR_CLEAR 0x0100` → fora.
  - `test_normals_src`: com `src->pos`, as posições vêm do callback.

- [ ] **Step 2: Rodar e ver falhar**

  Run: `./build.sh > /tmp/b.log 2>&1; grep -E "FALHOU|error|verificações ok" /tmp/b.log | tail -5`
  Expected: erro de compilação (`toon_view`, `toon_normals`, `toon_shade` não existem)

- [ ] **Step 3: Implementar**
  - `toon_normals`:
    - primeira passada: para cada triângulo de objeto, a normal da face (produto vetorial no espaço de vista), invertida se `dot(face, −p_centro) < 0`, somada com peso de área (sem normalizar) no mapa pelo ponteiro `u[0]` de cada vértice;
    - segunda passada: cada vértice de objeto recebe o acumulado normalizado do seu ponteiro;
    - mapa de endereçamento aberto em `TOON_NMAP`, zerado no começo; se lotar, os vértices que não couberem ficam sem normal.
  - `toon_shade`: a fórmula das Global Constraints.

- [ ] **Step 4: Rodar e ver passar**

  Run: `./build.sh > /tmp/b.log 2>&1; grep -E "FALHOU|warning|error|verificações ok" /tmp/b.log`
  Expected: todos os testes ok, sem avisos

- [ ] **Step 5: Commit** — `git commit -m "Volume: normais das pecas e cor sombreada (modulo puro)"`

### Task 2: volume no desenho

**Files:**
- Modify: `src/bbfix.c`, `dist/bblit2fix.ini`

**Interfaces:**
- Consumes: Task 1; `g_show`, `replay_cmd`, `replay_ip`, `ip_point`, `ip_texcoord`, `g_ip_a`, `bbfix_pacer` (os dois ramos), `h_wglSwapBuffers` e `h_SwapBuffersGdi`, `toon_frame`, `g_fx_bypass`.
- Produces:
  - `cfg.toon_volume`, `cfg.toon_rim` (ini `[toon] volume`, `rim`, de 0 a 100);
  - `toon_on()` liga também com volume ou rim;
  - `static int toon_vol_on(void)`;
  - `static int toon_shade_prepare(int interp)`, que devolve quantas cores foram sombreadas;
  - `static float (*g_toon_col)[3]; static unsigned char *g_toon_colok;`, por índice de comando de `g_show`.

- [ ] **Step 1: ini e chave**
  - `[toon] volume=40` e `rim=30`, com comentários curtos no estilo do arquivo, depois de `outline_strength`. Leitura com limites de 0 a 100.
  - `toon_on()` = contorno ou volume ou rim.
  - `toon_vol_on()` = (volume ou rim) e `!g_fx_bypass` e gravação ligada.
  - Os buffers são alocados em `rec_init` quando `toon_vol_on` vale, com `REC_CAP` entradas.

- [ ] **Step 2: `toon_shade_prepare(int interp)`**
  - Calcula as normais de `g_show` com `toon_normals`. Com `interp`, as posições vêm de `ip_point` para `g_ip_a[i] >= 0`. `K` vem de `[0x639eb4]`, e `TOON_NMAP` é estático com cap 65536.
  - Para cada `GR_COLOR` seguido (antes do próximo `GR_COLOR`) por um `GR_VERTEX` com normal, grava em `g_toon_col` a cor sombreada:
    - `v = normalize(−p)`, com `p` = posição de vista do vértice no quadro;
    - `volume` e `rim` divididos por 100;
    - `g_toon_colok[i] = 1`.
  - As outras cores ficam com `g_toon_colok` 0.
  - Devolve quantas cores foram sombreadas.

- [ ] **Step 3: Aplicar na repetição**
  - Em `replay_cmd`: `GR_COLOR` de `g_show` (índice dentro de `g_show`) com `g_toon_colok` sai como `h_Color4f` da cor sombreada, mantendo o alfa gravado.
  - Chamadas de `toon_shade_prepare`:
    - antes de `gr_replay` em `replay_ip`, com 1;
    - antes da repetição sem interpolação em `bbfix_pacer`, com 0.
  - Quadro do jogo mostrado (`h_wglSwapBuffers` e `h_SwapBuffersGdi`, quando não pulado): com `toon_vol_on()`, `g_rec_ok` e `toon_shade_prepare(0) > 0`, repete `g_show` com `g_replaying = 1` antes de `toon_frame(0)`. Com zero cores sombreadas (menus, vídeos), não repete nada.
  - Com o volume desligado, `g_toon_colok` fica zerado e nada muda.

- [ ] **Step 4: Compilar e testar**

  Run: `./build.sh > /tmp/b.log 2>&1; grep -E "FALHOU|warning|error|verificações ok" /tmp/b.log`
  Expected: todos os testes ok, sem avisos

- [ ] **Step 5: Commit** — `git commit -m "Volume: sombreado e brilho na borda dos objetos, sem atraso"`

### Task 3: entrega e roteiro

- [ ] **Step 1: Instalar** a DLL em `C:\BBLIT2\bin`, pelo padrão de sempre, e conferir o md5. No ini do Night entram só `volume=40` e `rim=30`.
- [ ] **Step 2: Roteiro para o Night**
  1. Mesmas cenas de sempre: F11 compara sem e com (efeitos, contorno e volume). Fotos com F12.
  2. Girar a câmera em volta do Pernalonga: a luz fica fixa em relação à tela, sem piscar.
  3. Taz em tornado e personagens correndo: sem manchas nem pontos pretos.
  4. Ajustar `volume` e `rim` no ini, por exemplo 0 e 70, e dizer o que achou.
  5. `fps=30`: abrir, entrar numa fase, conferir o volume e o menu inicial. Depois voltar para 144.
- [ ] **Step 3: Revisão final** com um revisor independente no Fable e uma rodada única de correções.
