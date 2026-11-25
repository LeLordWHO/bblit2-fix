# Projeto A, etapa A3: contorno — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking. Neste projeto: superpowers:executing-plans (o Night não quer agentes paralelos).

**Goal:** traço de desenho animado em volta de todos os objetos do jogo (peças de malha), sem traço no cenário, nas coisas transparentes ou por cima de HUD e menus, com qualquer `fps`.

**Architecture:**
- **Origem gravada:** a gravação do 60 fps passa a guardar a origem de cada vértice e fica ligada também com `fps=30` quando o contorno está ligado.
- **Fim de cada quadro mostrado:** um módulo puro (`toon.c`) tira da lista de comandos os triângulos 3D com a marca "objeto". O mod os redesenha num alvo próprio, na resolução interna, gerando máscara e profundidade.
- **Traço:** um shader de borda desenha o traço no FBO do jogo com teste de profundidade, então tudo o que o jogo desenhou mais perto (HUD, menus, sprites) cobre o traço.

**Tech Stack:** C (MinGW, i686), OpenGL 1.x + GLSL 1.10 pelos ponteiros já carregados em `fx_load`, testes em C (`build.sh`).

**Spec:** `docs/superpowers/specs/2026-11-25-personagens-luz-design.md`

## Global Constraints

- Jogabilidade como na 0.13/0.14: nada muda na lógica do jogo; a lógica continua a 30 Hz.
- Nenhum arquivo do jogo no repositório.
- Commits locais no ramo `a-personagens`, no nome do Alessandro Dzindzik, terminando com `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>` e `Claude-Session: https://claude.ai/code/session_017WG9EhaQRXcRyXr2UJcmuH`. Push só quando o Night pedir.
- O que conta como objeto são as peças marcadas pelas chamadas `0x469b16`, `0x463f62` e `0x469ad5`. A `0x464721` (sombras redondas) fica fora, assim como o cenário (`0x405470`) e os sprites.
- O traço nunca sai por cima de HUD, menus, textos ou ícones, e nunca em coisas transparentes.
- Cor do traço `(0.10, 0.07, 0.05)`. Espessura em pixels da tela: padrão 2, de 1 a 6. Força de 0 a 100, padrão 85.
- `bblit2fix.ini`, seção `[toon]`: `outline` (padrão 1), `outline_width` (padrão 2), `outline_strength` (padrão 85).
- Funciona com `fps=30` e com `fps>30`. Sem FBO ou sem GLSL, o contorno desliga e isso fica registrado no log.
- Teclas de diagnóstico só com `debug=1`.
- Mensagens do log sem acento, como o resto do log.

## Review Focus

1. **Cachoeira e efeitos transparentes** (textura com alfa intermediário e cor de vértice opaca): não podem ganhar traço. Quem descarta é o shader do pré-passe; o roteiro do Night confere na cachoeira do A1.
2. **HUD e pausa por cima de um objeto:** o traço some onde o HUD está, pelo teste de profundidade. O roteiro do Night confere.
3. **Tela dividida (duas viewports no mesmo quadro):** cada triângulo usa a viewport e a projeção ativas quando foi gravado. O teste fica na Task 1 (`test_collect_viewports`).
4. **Objeto cortado pela borda da tela ou atrás da câmera** (z > 0): nada de traço na borda da tela. O pré-passe usa a mesma projeção e o mesmo recorte do jogo; o roteiro do Night confere ao girar a câmera.
5. **FBO recriado** (Alt+Tab, mudança de janela, `auto_quality`): os alvos do contorno são recriados junto. O passo do `fbo_setup`/`fbo_free` está na Task 3, e o roteiro testa Alt+Tab.

---

### Task 1: módulo puro do contorno (`toon.c`)

**Files:**
- Create: `src/toon.h`, `src/toon.c`, `tests/test_toon.c`
- Modify: `build.sh` (novo teste `test_toon` e `src/toon.c` na DLL, como `coloradj`)

**Interfaces:**
- Consumes: `GR_CMD` de `src/glrec.h`. Vértice: `d[0..2]` = x, y, z, `d[3]` = w e `d[4]` = classe da origem (gravada pela Task 2).
- Produces:
  - `enum { TOON_CLS_NONE, TOON_CLS_BLOCK, TOON_CLS_MESH1, TOON_CLS_MESH2, TOON_CLS_MESH3, TOON_CLS_MESH4, TOON_CLS_SPRITE, TOON_CLS_N };` (`MESH1` = `0x464721`, `MESH2` = `0x469b16`, `MESH3` = `0x463f62`, `MESH4` = `0x469ad5`)
  - `int toon_is_object(int cls);` 1 para `MESH2..MESH4`.
  - `#define TOON_FAR 65536.0f`, `#define TOON_SOLID_ALPHA 0.9f`, `#define TOON_REL_JUMP 0.06f`, `#define TOON_ABS_JUMP 30.0f`
  - `typedef struct { float p[3][3]; float tc[3][3]; unsigned tex; unsigned char obj, cut; int vp, ortho; } TOON_TRI;`
    - `tc`: (s, t, q) do vértice.
    - `tex`: 0 quando `GL_TEXTURE_2D` está desligado.
    - `cut`: 1 com o teste de alfa ligado.
    - `vp` e `ortho`: índice do último `GR_VIEWPORT` e do último `GR_ORTHO` antes do triângulo, ou -1.
  - `typedef struct { void (*pos)(void *u, int vi, float p[3]); void (*tc)(void *u, int ti, float z, double t[4]); void *u; } TOON_SRC;`
    - `pos` e `tc` podem ser NULL; nesse caso valem os valores gravados.
    - `vi` e `ti` são índices de comando.
  - `int toon_collect(const GR_CMD *cmd, int n, const TOON_SRC *src, TOON_TRI *out, int cap);` devolve quantos triângulos escreveu.
  - `int toon_radius(int width_px, int S);` devolve `clamp(width_px, 1, 6) * S`.
  - `int toon_edge_ref(const unsigned char *mask, const float *dist, int w, int h, int x, int y, int r);` é a referência da regra do shader, com as mesmas amostras.

- [ ] **Step 1: Commit do que já existe**

  Antes de mudar qualquer coisa, a medição A1 (que já está em `src/bbfix.c`) e o spec vão num commit próprio:

  ```bash
  git add src/bbfix.c docs/superpowers/specs/2026-11-25-personagens-luz-design.md docs/superpowers/plans/2026-11-25-personagens-luz-a3-contorno.md
  git commit -m "Projeto A: medicao A1 (F2 pinta a origem de cada vertice), design e plano da A3"
  ```

- [ ] **Step 2: Escrever os testes que falham** em `tests/test_toon.c`, no estilo de `tests/test_coloradj.c` (contador de verificações, `main` imprime `N/N verificações ok`).
  - `test_collect_classes`:
    - `BEGIN(GL_TRIANGLES)` + 3 vértices `BLOCK` → 1 triângulo com `obj` 0;
    - 3 vértices `MESH2` → `obj` 1;
    - triângulo com um vértice `MESH1` → descartado;
    - triângulo com um vértice `SPRITE` ou com z == 0 → descartado;
    - `BEGIN` com outro modo (`GL_QUADS`) → nada.
  - `test_collect_blend`:
    - com `ENABLE GL_BLEND` e `COLOR` com alfa 0.5 antes dos vértices → descartado;
    - com alfa 1.0 e `ENABLE GL_ALPHA_TEST` → mantido, com `cut` 1.
  - `test_collect_state`:
    - `ENABLE GL_TEXTURE_2D` + `BIND(GL_TEXTURE_2D, 7)` → `tex` 7;
    - `DISABLE GL_TEXTURE_2D` → `tex` 0;
    - `TEXCOORD (2,4,0,2)` antes do vértice → `tc` = (2, 4, 2);
    - com `src->pos` devolvendo (1,2,-3) → `p` = (1,2,-3).
  - `test_collect_viewports`: `VIEWPORT` (índice 0), `ORTHO` (índice 1), triângulo, `VIEWPORT` (índice 7), triângulo → `vp` 0 e 7, `ortho` 1 nos dois.
  - `test_collect_cap`: 2 triângulos com `cap` 1 → devolve 1.
  - `test_edge` (máscara e distância numa grade 9x9, `r` = 2):
    - objeto a 1000 com cenário a 3000 ao lado → borda;
    - pixel no meio do objeto → sem borda;
    - pixel de cenário ao lado do objeto → sem borda, porque o traço fica só do lado do objeto;
    - objeto a 1000 com objeto a 1100 ao lado (salto de 10%) → borda;
    - objeto a 1000 com objeto a 1010 → sem borda;
    - objeto ao lado de vazio (`TOON_FAR`) → borda;
    - objeto a 1000 com cenário a 900 (cenário na frente) → sem borda.
  - `test_radius`: `toon_radius(2, 2)` == 4; `toon_radius(9, 1)` == 6; `toon_radius(0, 2)` == 2.

- [ ] **Step 3: Rodar e ver falhar**

  Run: `./build.sh > /tmp/b.log 2>&1; tail -5 /tmp/b.log`
  Expected: erro de compilação de `test_toon` (`toon.h` não existe)

- [ ] **Step 4: Implementar `toon.c`/`toon.h` com as interfaces acima**

  O `toon_collect` acompanha o estado (`BIND`, `ENABLE`/`DISABLE` de `GL_BLEND` 0x0BE2, `GL_ALPHA_TEST` 0x0BC0 e `GL_TEXTURE_2D` 0x0DE1, último `COLOR` alfa, último `TEXCOORD`, `VIEWPORT`, `ORTHO`) e junta os vértices de 3 em 3 dentro de `BEGIN(4)`/`END`. Quando há `src->tc`, ele é chamado com o índice do último `TEXCOORD` e o z do vértice.

  Regra do `toon_edge_ref`, a mesma que o shader da Task 3 usa:
  - O pixel (x, y) é borda se `mask` é objeto e algum vizinho, entre as 16 amostras, é mais distante: cenário ou vazio com distância > `dc + TOON_ABS_JUMP`, ou objeto com distância > `dc + max(TOON_REL_JUMP * dc, TOON_ABS_JUMP)`.
  - As 16 amostras são 8 direções (passo de 45°) em 2 anéis, de raio `r` e `r/2` arredondado (mínimo 1).
  - Vizinho fora da grade = vazio (`TOON_FAR`, máscara 0).

- [ ] **Step 5: Rodar e ver passar**

  Run: `./build.sh > /tmp/b.log 2>&1; grep -E "verifica|erro|error" /tmp/b.log`
  Expected: `test_toon` com todas as verificações ok e os outros testes como antes

- [ ] **Step 6: Commit**

  ```bash
  git add src/toon.h src/toon.c tests/test_toon.c build.sh
  git commit -m "Contorno: modulo puro (triangulos da lista de comandos e regra da borda)"
  ```

### Task 2: gravação com a origem de cada vértice, também com fps=30

**Files:**
- Modify: `src/bbfix.c`
  - `cfg` e leitura do ini;
  - `rec_init`, `install_pacer`, `ip_active` e `h_GetProcAddress`;
  - `rec_vtx` e as marcas `g_tag_cls`/`mesh_site`, trocando `CLS_*` por `TOON_CLS_*`.
- Modify: `dist/bblit2fix.ini` (seção `[toon]`)

**Interfaces:**
- Consumes: `TOON_CLS_*`, `toon_is_object` (Task 1).
- Produces:
  - `cfg.toon_outline`, `cfg.toon_width`, `cfg.toon_strength` (ini `[toon] outline`, `outline_width`, `outline_strength`);
  - `static int toon_on(void)` (por enquanto `cfg.toon_outline != 0`);
  - `static int g_extra_on` (1 quando `cfg.fps > 30`);
  - vértices gravados com a classe em `d[4]`.

- [ ] **Step 1: Ligar a gravação sem os quadros extras**
  - `rec_init` aloca os instantâneos quando `cfg.fps > 30 || toon_on()`.
  - `g_extra_on = cfg.fps > 30`. Com `fps=30` e o contorno ligado, o log diz `contorno: gravando o desenho de cada quadro (fps=30, sem quadros extras)`.
  - `install_pacer` só com `g_extra_on`.
  - `ip_active` exige `g_extra_on`.
  - Em `h_GetProcAddress`, as condições `cfg.fps > 30` dos ganchos de gravação e da sonda passam a ser `g_rec_on`.

- [ ] **Step 2: Gravar a classe**
  - `rec_vtx` grava a classe em `d[4]`, com `nd` 5: `g_tag_cls[slot]` quando a posição foi marcada neste quadro, senão `TOON_CLS_NONE`.
  - O enum `CLS_*` da medição A1 dá lugar a `TOON_CLS_*`, com a mesma ordem.
  - A pintura do F2 continua funcionando.

- [ ] **Step 3: Opções no ini**
  - Em `dist/bblit2fix.ini`, nova seção `[toon]` depois de `[postfx]`, com as três chaves e comentários curtos no estilo do arquivo:
    - `outline=1`: 1 = traço de desenho animado em volta dos personagens e objetos, 0 = sem traço;
    - `outline_width=2`: espessura em pixels da tela, de 1 a 6;
    - `outline_strength=85`: 0 a 100.
  - Leitura com `ini_int("toon", ...)` e limites aplicados na leitura.

- [ ] **Step 4: Compilar e testar**

  Run: `./build.sh > /tmp/b.log 2>&1; grep -E "verifica|warning|error" /tmp/b.log`
  Expected: todos os testes ok, sem avisos novos

- [ ] **Step 5: Commit**

  ```bash
  git add src/bbfix.c dist/bblit2fix.ini
  git commit -m "Contorno: gravacao com a origem de cada vertice, tambem com fps=30"
  ```

### Task 3: pré-passe, borda e composição

**Files:**
- Modify: `src/bbfix.c`
  - nova seção "contorno" depois do pós-processamento;
  - `fbo_setup`/`fbo_free`;
  - `h_wglSwapBuffers`, `h_SwapBuffersGdi` e `present_extra`;
  - `debug_keys`.

**Interfaces:**
- Consumes: `toon_collect`, `TOON_SRC`, `toon_radius`, constantes (Task 1); `cfg.toon_*`, `toon_on`, classes gravadas (Task 2); `fx_load`, `fx_shader`, `fx_quad`, `x_*` do FBO, `g_fbo`, `g_fbo_w/h`, `g_S`, `ip_point`, `ip_texcoord`, `g_ip_a`, `replay_cmd`, `g_show`.
- Produces:
  - `static int toon_setup(HGLRC rc, int w, int h);`
  - `static void toon_free(void);`
  - `static void toon_frame(int interp);`
  - `static int g_toon_bypass, g_toon_view;` (diagnóstico)
  - `static int g_toon_interp;` (1 quando o último quadro extra saiu de `replay_ip`)

- [ ] **Step 1: Alvos e programas (`toon_setup`/`toon_free`)**
  - **Quando:** `toon_setup` roda no fim do `fbo_setup` que deu certo, com o tamanho interno (`g_fbo_w` x `g_fbo_h`). `fbo_free` chama `toon_free`.
  - **Alvo:**
    - FBO próprio com textura de cor RGBA8 (nome `0x7B1B0200`) e textura de profundidade `GL_DEPTH_COMPONENT24` (nome `0x7B1B0201`);
    - filtro `GL_NEAREST` e `CLAMP_TO_EDGE`.
  - **Programas:**
    - pré-passe: vértice com `ftransform()` que repassa `gl_MultiTexCoord0`; fragmento que descarta quando `cut` está ligado e `texture2DProj(tex, vec3(s, t, q)).a < TOON_SOLID_ALPHA`, e devolve `vec4(obj, 0, 0, 1)`;
    - borda: o vértice `fx_vs` do pós-processamento e o fragmento com a mesma regra do `toon_edge_ref`, lendo a máscara (unidade 0) e a profundidade (unidade 1, distância = profundidade × `TOON_FAR`).
  - **Saída da borda:**
    - `vec4(0.10, 0.07, 0.05, strength)` com `gl_FragDepth` = profundidade do centro − 1e-6; descarta o que não é borda;
    - `view` 1 mostra a máscara em vermelho a 50%;
    - `view` 2 mostra a profundidade em cinza.
  - **Falha:** sem `fx_load`, sem FBO ou com o FBO incompleto, desliga o contorno com `contorno: desligado (...)` no log. Quando dá certo, o log diz `contorno: alvo WxH, espessura N px (raio R)`.

- [ ] **Step 2: `toon_frame(int interp)`**
  - **Quando sai sem fazer nada:**
    - com `!toon_on()`, `!g_toon_ok`, `g_toon_bypass` ou `g_fx_bypass`;
    - com `g_show` vazio, `g_show.overflow` ou `!g_rec_ok`.
  - **Coleta:** `toon_collect` sobre `g_show`, num buffer estático de 40 000 triângulos. Com `interp`, os callbacks usam `ip_point` para vértices com `g_ip_a[i] >= 0` e `ip_texcoord` para as coordenadas de textura.
  - **Estado:** guarda tudo antes (`glPushAttrib(GL_ALL_ATTRIB_BITS)`, as duas matrizes, a textura e o FBO ligados, o programa) e devolve tudo no fim.
  - **Passe 1, no alvo do contorno:**
    - limpa a cor (0) e a profundidade (1);
    - `GL_DEPTH_TEST` com `GL_LEQUAL` e escrita;
    - sem mistura, sem teste de alfa fixo, sem scissor.
  - **Viewport e projeção:** quando `vp` ou `ortho` mudam, aplica com `g_replaying = 1`:
    - `replay_cmd(&g_show.cmd[vp])`;
    - na projeção, `glLoadIdentity` seguido de `replay_cmd(&g_show.cmd[ortho])`;
    - `GL_MODELVIEW` com identidade.
  - **Desenho:** triângulos agrupados por textura e `cut`, com `glBegin(GL_TRIANGLES)`, `glTexCoord3f(s, t, q)` e `glVertex3fv`.
  - **Passe 2, no `g_fbo`:**
    - viewport cheia e matrizes identidade;
    - `GL_DEPTH_TEST` `GL_LEQUAL` sem escrita;
    - mistura `SRC_ALPHA`, `ONE_MINUS_SRC_ALPHA`;
    - programa de borda com `px` = 1/tamanho, `r` = `toon_radius(cfg.toon_width, g_S)`, `strength` e `view`, e `fx_quad()`.
  - **Chamadas:**
    - `toon_frame(0)` antes do `fbo_present()` em `h_wglSwapBuffers` e `h_SwapBuffersGdi`, quando o quadro do jogo é mostrado (não pulado);
    - em `present_extra`, `toon_frame(g_toon_interp)`, onde `g_toon_interp` é 1 logo depois de `replay_ip` e 0 depois da repetição sem interpolação.
  - **Sombra do HUD do mod:** `hud_on_quad` hoje desenha sem teste e sem escrita de profundidade. Com o contorno ligado, ela passa a desenhar com `GL_DEPTH_TEST`, `glDepthFunc(GL_ALWAYS)` e escrita de profundidade. Assim a área da sombra fica com profundidade 0, como o ícone, e o traço não passa por cima dela.
  - **Medição de tempo:** com `debug=1`, a cada 300 quadros o log mostra `contorno: Nms por quadro (cpu), T triangulos, O de objetos`.

- [ ] **Step 3: Teclas (`debug=1`)**
  - F11 também passa a desligar o contorno junto com os efeitos de imagem (`g_toon_bypass = g_fx_bypass`), para comparar antes e depois.
  - Shift+F11 troca `g_toon_view`: 0 normal, 1 máscara, 2 profundidade. O log diz `Shift+F11: contorno mostrando ...`.

- [ ] **Step 4: Compilar e testar**

  Run: `./build.sh > /tmp/b.log 2>&1; grep -E "verifica|warning|error" /tmp/b.log`
  Expected: todos os testes ok, sem avisos novos

- [ ] **Step 5: Commit**

  ```bash
  git add src/bbfix.c
  git commit -m "Contorno: pre-passe com mascara e profundidade, borda e composicao sob o HUD"
  ```

### Task 4: entrega no PC do Night e roteiro de teste

**Files:**
- Nenhum arquivo do repositório; copia `build/dinput.dll` e `dist/bblit2fix.ini`, preservando o ini do Night.

- [ ] **Step 1: Instalar**
  - Copia `build/dinput.dll` para `C:\BBLIT2\bin`, usando o padrão de sempre: outputs, espera, `device_commit_files` com `expectedMtimeMs` e nova cópia para conferir o md5.
  - No ini do Night só acrescenta a seção `[toon]`; o resto fica como está (`fps=144`, `debug=1`).

  Expected: md5 no PC igual ao de `build/dinput.dll`

- [ ] **Step 2: Roteiro para o Night**
  1. Mesmas cenas do A1: comparar com F11 (sem e com), fotos com F12.
  2. HUD (com a sombra dele) e pausa por cima de um personagem: nada de traço sobre eles.
  3. Cachoeira e efeitos: sem traço.
  4. Girar a câmera rápido a 144 Hz: o traço acompanha sem tremer, e não aparece traço na borda da tela.
  5. Shift+F11 uma vez (máscara) com foto, depois volta.
  6. Alt+Tab e voltar.
  7. Trocar no ini para `fps=30`, abrir de novo e conferir o traço; depois voltar para `fps=144`.

  Expected: fotos e log analisados; os ajustes de limite (`TOON_REL_JUMP`, `TOON_ABS_JUMP`, espessura) entram como correção nesta mesma etapa
