# Projeto A, etapa A5: sombras de contato — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking. Neste projeto: superpowers:executing-plans, com um revisor independente (Fable) no fim.

**Goal:** cantos, junções e bases do cenário e dos objetos levemente mais escuros (oclusão de ambiente em tela), sem cobrir HUD e menus e sem halo em volta dos personagens.

**Architecture:**
- **Dados:** a profundidade do pré-passe do contorno (alvo da imagem interna, cenário e objetos) já existe. A A5 passa a fazer o pré-passe também quando só as sombras de contato estão ligadas.
- **Cálculo:** um passe em meia resolução da janela (1280x720 no PC do Night). Para cada pixel:
  - reconstrói o ponto no espaço de vista a partir da viewport, do `glOrtho` e de K;
  - tira a normal da profundidade dos vizinhos;
  - soma 12 amostras num disco de raio R (unidades do mundo, convertido em pixels pela distância).
- **Regra da amostra:** cada amostra conta pelo quanto está do lado da normal, com queda até R. Amostra mais longe que R não conta. Assim um plano não escurece a si mesmo, a quina côncava escurece, a quina convexa não, e o fundo atrás de um personagem não ganha halo.
- **Acabamento e composição:**
  - desfoque em 2 passes (horizontal e vertical) que respeita a profundidade;
  - composição no FBO do jogo, multiplicando: só escurece;
  - mesmas regras do traço: teste de profundidade com a profundidade do pré-passe e a cópia da cena. HUD, menus, sprites e efeitos na frente ficam por cima.
- **Ordem:** a composição das sombras vem antes do traço.

**Tech Stack:** C (MinGW, i686), OpenGL 1.x + GLSL 1.10 pelos ganchos existentes, testes em C (`build.sh`), glslangValidator para os shaders.

**Spec:** `docs/superpowers/specs/2026-11-25-personagens-luz-design.md` (seções "Pré-passe", "Composição sem cobrir HUD e menus", "Sombras de contato")

## Global Constraints

- **Jogabilidade:** como na 0.14; nada muda na lógica.
- **Repositório e commits:**
  - nenhum arquivo do jogo no repositório;
  - commits locais no ramo `a-personagens`, no nome do Alessandro Dzindzik, terminando com `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>` e `Claude-Session: https://claude.ai/code/session_017WG9EhaQRXcRyXr2UJcmuH`;
  - push só quando o Night pedir.
- **Onde vale:** cenário e objetos. O céu (sem profundidade no pré-passe) fica de fora. HUD, menus, sprites com z = 0 e efeitos transparentes ficam por cima, como no traço.
- **Só escurecer:** fator de cor = `1 − força·oclusão`, entre 0 e 1. Nunca clareia.
- **Opções no `bblit2fix.ini`, `[toon]`:**
  - `contact_shadows` (padrão 40, de 0 a 100; 0 desliga);
  - `contact_radius` (padrão 60, de 10 a 400 unidades do mundo). É chave nova, fora do design: serve para o Night ajustar na A6.
  - F11 (`debug=1`) desliga junto com os outros efeitos.
- **Diagnóstico:** Shift+F11 ganha um quarto modo, "sombras de contato" (só o fator, em cinza).
- **Mensagens do log:** sem acento, como o resto.

## Review Focus

1. **Fundo atrás de um personagem:** sem halo escuro. Amostra mais longe que R não conta (`test_ao_halo`).
2. **Chão plano e rampa:** não escurecem a si mesmos (`test_ao_flat`, `test_ao_slope`).
3. **Céu e borda da viewport:** céu sem sombra; na tela dividida, amostra da outra viewport não conta (`test_ao_sky`, `test_ao_viewport`).
4. **HUD, pausa e menus:** nada de sombra por cima. Mesmas regras de profundidade do traço; o roteiro do Night confere na pausa.
5. **Contorno desligado e sombras ligadas:** o pré-passe e o FBO continuam funcionando (`toon_pre_on`). O roteiro confere com `outline=0`.

---

### Task 1: conta da oclusão (`toon.c`)

**Files:**
- Modify: `src/toon.h`, `src/toon.c`, `tests/test_toon.c`, `src/glnames.h` (GLN_TOON_N de 3 para 5)

**Interfaces:**
- Produces:
  - `typedef struct { float vx, vy, vw, vh, l, r, b, t, K, zfar; } TOON_CAM;`
    - viewport em pixels do alvo, `glOrtho` (esquerda, direita, baixo, cima), K, distância do plano de longe do `glOrtho`.
  - `void toon_cam_view(const TOON_CAM *c, float fx, float fy, float depth01, float out[3]);`
    - (fx, fy) é o centro do pixel no alvo;
    - `D = depth01·zfar`, `sx = l + (fx − vx)/vw·(r − l)`, `sy = b + (fy − vy)/vh·(t − b)`;
    - `out = (sx·D/K, sy·D/K, −D)`.
  - `float toon_ao_radius_px(const TOON_CAM *c, float R, float D);`
    - raio em pixels do alvo = `R·K/D · vw/(r − l)`, cortado entre 1,5 e 48.
  - `float toon_ao_ref(const float *depth01, int w, int h, int x, int y, const TOON_CAM *c, float R, int rot);`
    - referência do shader: oclusão de 0 a 1 no pixel (x, y) de uma grade de profundidades `depth01` (1 = céu), com a câmera `c` na mesma grade.
    - **Regra:**
      - céu (`depth01 ≥ 0,9999`): 0;
      - normal: produto vetorial das diferenças para os vizinhos da direita/esquerda e de cima/baixo, escolhendo em cada eixo o lado com menor diferença de profundidade; orientada para a câmera;
      - 12 amostras numa espiral (3 voltas, raio `(i + 0,5)/12` do raio em pixels), ângulo inicial `rot·π/8` (rot de 0 a 15);
      - amostra fora da viewport ou no céu não conta;
      - `v = Q − P`; se `|v| > R`, não conta;
      - termo = `max(0, dot(v/|v|, n) − 0,1)·(1 − (|v|/R)²)`;
      - oclusão = `min(1, 1,5·2·soma/12)`.
- Consumes: nada de outras tasks.

- [ ] **Step 1: Testes que falham** em `tests/test_toon.c` (grade de 64x64, câmera com viewport = grade, ortho de −32 a 32, K = 640, zfar = 65536: um pixel vale 1,56 unidade a D = 1000):
  - `test_cam_view`:
    - o centro da viewport com D = 1000 vai para (0, 0, −1000);
    - o canto direito (fx = 64) com D = 1000 vai para x = 32·1000/640 = 50;
    - viewport deslocada (vx = 64) desloca o mesmo ponto.
  - `test_ao_radius`:
    - R = 60, D = 1000 → 60·640/1000·(64/64) = 38,4 px;
    - D = 2000 → metade (19,2 px);
    - muito longe (D = 40000) → 1,5; muito perto (D = 500) → 48.
  - `test_ao_flat`: chão de frente (profundidade igual em toda a grade) → oclusão < 0,02 no meio.
  - `test_ao_slope`: rampa (D cresce com y) → oclusão < 0,02.
  - `test_ao_corner`:
    - quina côncava (metade de cima a D = 1000; metade de baixo como chão vindo para a câmera, D = 1000 − 4·(32 − y)) → oclusão > 0,15 no pixel logo abaixo da quina;
    - a convexa (sinal trocado) → < 0,02.
  - `test_ao_halo`: personagem na frente (bloco a D = 400 no meio da grade) e fundo a D = 3000 → no fundo colado ao bloco, oclusão < 0,02.
  - `test_ao_sky`: pixel com `depth01 = 1` → 0; quina com céu em volta → as amostras do céu não contam e o resultado fica entre 0 e 1.
  - `test_ao_viewport`: viewport da metade esquerda e parede só na metade direita → o pixel colado à divisa, do lado esquerdo, fica < 0,02.
  - `test_gl_names` passa com `GLN_TOON_N = 5`.

- [ ] **Step 2: Rodar e ver falhar**

  Run: `./build.sh > /tmp/b.log 2>&1; grep -E "FALHOU|error|verificações ok" /tmp/b.log | tail -5`
  Expected: erro de compilação (`TOON_CAM`, `toon_cam_view`, `toon_ao_radius_px`, `toon_ao_ref` não existem)

- [ ] **Step 3: Implementar** as três funções pela regra acima.

- [ ] **Step 4: Rodar e ver passar**

  Run: `./build.sh > /tmp/b.log 2>&1; grep -E "FALHOU|warning|error|verificações ok" /tmp/b.log`
  Expected: todos os testes ok, sem avisos

- [ ] **Step 5: Commit** — `git commit -m "Sombras de contato: conta da oclusao (modulo puro)"`

### Task 2: passes no OpenGL

**Files:**
- Modify: `src/bbfix.c`, `dist/bblit2fix.ini`

**Interfaces:**
- Consumes: Task 1; `toon_setup`, `toon_frame`, `toon_snap`, `fbo_setup`, `fx_quad`, `fx_shader`, `toon_program`, `g_toon_view`, `g_fx_bypass`, `TOON_TEX_DEP`, `TOON_TEX_SCN`.
- Produces:
  - `cfg.toon_contact` e `cfg.toon_contact_r`;
  - `static int toon_pre_on(void)` = contorno ou sombras de contato. Ela troca `toon_ink_on` onde o assunto é o pré-passe: FBO, `toon_snap`, `toon_setup`, profundidade da sombra do HUD. O traço em si continua só com `cfg.toon_outline`.
  - texturas `TOON_TEX_AO0`/`TOON_TEX_AO1` (`GLN_TOON_BASE + 3`, `+ 4`), RGBA8 em meia resolução da janela, cada uma com seu FBO;
  - shaders `toon_fs_ao`, `toon_fs_blur`, `toon_fs_aocomp`.

- [ ] **Step 1: ini e chave**
  - `[toon] contact_shadows=40` e `contact_radius=60`, com comentários curtos, depois de `rim`; leitura com limites.
  - `toon_on()` passa a incluir o contato.
  - A escada do `fbo_setup` termina zerando contorno e contato.
  - Uma falha do `toon_setup` desliga os dois e registra no log.

- [ ] **Step 2: shaders** (GLSL 1.10, validados com glslangValidator):
  - **`toon_fs_ao`:** a regra de `toon_ao_ref`, em coordenadas de textura. Recebe a profundidade do pré-passe, `px` (tamanho do pixel do alvo de meia resolução), K, zfar, R, as viewports (até 4, em uv) e os `glOrtho` de cada uma. O `rot` sai de `mod(gl_FragCoord.xy, 4)`. Grava a oclusão em `.r`.
  - **`toon_fs_blur`:** 9 amostras na direção `dir`, com peso gaussiano (σ = 2,5 pixels) vezes o peso de profundidade `max(0, 1 − |Dq − Dp|/(0,05·Dp))`. O céu fica fora.
  - **`toon_fs_aocomp`:** no FBO do jogo, na imagem interna. Descarta o céu e o pixel em que a cópia da cena está mais perto que o pré-passe, como no traço. Saída `vec4(vec3(1 − força·oclusão), 1)`, com mistura `GL_ZERO, GL_SRC_COLOR`. `gl_FragDepth = profundidade do pré-passe − 30/65536`, com `GL_LEQUAL`. No modo de diagnóstico 3: só o fator, sem mistura.

- [ ] **Step 3: `toon_frame`**
  - Sai só quando não há triângulo 3D nenhum (menus, vídeos).
  - O traço continua exigindo objeto.
  - No laço do pré-passe, cada viewport guardada leva também o `glOrtho` dos triângulos dela (sem `glOrtho`: viewport sem sombra).
  - **Depois do pré-passe e antes do traço:**
    - oclusão no AO0 (viewport da meia resolução);
    - desfoque horizontal para o AO1;
    - desfoque vertical de volta para o AO0;
    - composição no FBO do jogo.
  - **Debug:** a linha do log a cada 300 quadros ganha o tempo das sombras e o raio em pixels numa distância típica, a mediana do D dos objetos coletados. Isso calibra `contact_radius`.

- [ ] **Step 4: Compilar e testar**

  Run: `./build.sh > /tmp/b.log 2>&1; grep -E "FALHOU|warning|error|verificações ok" /tmp/b.log; for s in ao blur aocomp; do glslangValidator /tmp/a5_$s.frag; done`
  Expected: todos os testes ok, sem avisos; os 3 shaders válidos (extraídos do fonte para `/tmp/a5_*.frag`)

- [ ] **Step 5: Commit** — `git commit -m "Sombras de contato: oclusao em meia resolucao, desfoque e composicao"`

### Task 3: entrega e roteiro

- [ ] **Step 1: Instalar** a DLL em `C:\BBLIT2\bin`, pelo padrão de sempre, e conferir o md5. No ini do Night entram `contact_shadows=40` e `contact_radius=60`.
- [ ] **Step 2: Roteiro para o Night**
  1. Mesmas cenas: F11 compara sem e com. Shift+F11 até "sombras de contato" mostra só o efeito. Fotos com F12.
  2. Pé do personagem no chão, encontro do chão com paredes e caixotes: um escuro suave nos cantos.
  3. Personagem na frente de uma parede distante: sem halo escuro em volta.
  4. Pausa e HUD: nada de sombra por cima.
  5. `contact_radius` 30 e 120, e dizer o que achou.
  6. `outline=0`: as sombras continuam. Depois voltar para 1.
- [ ] **Step 3: Revisão final** com um revisor independente no Fable e uma rodada única de correções.
