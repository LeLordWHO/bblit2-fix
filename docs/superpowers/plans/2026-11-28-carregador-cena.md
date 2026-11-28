# B6: carregador das texturas do cenário — plano

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** o jogo usa os BMPs 4x de `bin\hd\cena\<assinatura>.bmp` no lugar das texturas originais, e Ctrl+F12 alterna
na hora entre as novas e as originais.

**Architecture:** uma parte pura nova (`src/cena.c`: nome do arquivo → assinatura, índice ordenado, conferência de 4x,
tabela por nome de textura com a cópia 1x da original) testada no Linux; a integração em `src/bbfix.c` segue o caminho
do HUD e das letras em `hd_replace` e a troca por tecla imita `icons_sync` (no thread do GL, depois do quadro).

**Tech Stack:** C11, OpenGL 1.x (proxy `dinput.dll` i686 com MinGW), testes com gcc no Linux (`build.sh`).

**Spec:** `docs/superpowers/specs/2026-11-28-carregador-cena-design.md`

## Global Constraints

- Chave `hd_scene` em `[video]` do `bblit2fix.ini`, ligada por padrão (`1`); sem a pasta `hd\cena`, nada muda.
- Tecla **Ctrl+F12** alterna novas ↔ originais; com Ctrl apertado, o F12 não captura.
- O BMP só vale com exatamente 4x a largura e 4x a altura da original (BMP de 32 bits, `bmp32_parse`); senão fica a
  original e o log avisa uma vez por assinatura.
- Letras, HUD e ícones do controle têm prioridade e não mudam.
- Nenhuma imagem do jogo no repositório; commits no nome do Night (`Alessandro Dzindzik
  <73620711+alexdzindzik@users.noreply.github.com>`), só locais, com as linhas `Co-Authored-By` e `Claude-Session`.
- Nada no PC do Night enquanto ele joga; saves e `config.pc` conferidos depois dos testes no PC.
- Comentários, logs e textos em PT-BR.

## Review Focus

1. Nome de textura reaproveitado (o jogo reenvia ou apaga uma textura trocada): a entrada sai da tabela e a marca HD
   some, sem 4x velho nem original velha na próxima troca.
2. Pedaço enviado (glTexSubImage2D) numa textura da tabela: a cópia 1x da original recebe o pedaço, para a troca não
   desfazer a animação.
3. Contexto do GL recriado (`hd_reset`): a tabela esvazia; Ctrl+F12 não reenvia nomes de outro contexto.
4. Textura enviada com as novas desligadas: vai a original, mas entra na tabela e troca no próximo Ctrl+F12.
5. BMP ausente, corrompido ou fora do tamanho no Ctrl+F12 (o Night refez a escolha com o jogo aberto): fica a
   original daquela textura, as outras trocam.

Os itens 1, 2 e 5 têm teste na parte pura (Task 1); 3 e 4 são conferidos na leitura do código (Task 2/3) e no jogo
(Task 4).

---

### Task 1: parte pura `cena.c`

**Files:**
- Create: `src/cena.h`, `src/cena.c`, `tests/test_cena.c`
- Modify: `build.sh` (teste `test_cena` antes da DLL; `src/cena.c` na lista da DLL)

**Interfaces:**
- Produces:
  - `int cena_sig_from_name(const char *name, unsigned long long *sig);` — 1 se `name` é exatamente 16 dígitos hex
    (maiúsculas ou minúsculas) + `.bmp` (extensão sem diferença de caixa) e a assinatura não é 0.
  - `typedef struct { unsigned long long *v; int n, cap; } CENA_IDX;`
    `int cena_idx_add(CENA_IDX *x, unsigned long long sig);` (0 se faltou memória)
    `void cena_idx_sort(CENA_IDX *x);` (ordena e tira repetidas)
    `int cena_idx_has(const CENA_IDX *x, unsigned long long sig);` (busca binária; só depois do sort)
    `void cena_idx_free(CENA_IDX *x);`
  - `int cena_size_ok(int w, int h, int W, int H);` — `w > 0 && h > 0 && W == 4*w && H == 4*h`.
  - `typedef struct { unsigned name; unsigned long long sig; int w, h, ifmt; uint32_t *orig; } CENA_TEX;`
    `typedef struct { CENA_TEX *e; int n, cap; } CENA_TAB;`
    `CENA_TEX *cena_tab_put(CENA_TAB *t, unsigned name, unsigned long long sig, int w, int h, int ifmt, const uint32_t *orig);`
    — copia `orig` (w*h pixels); se o nome já existe, troca a entrada (libera a cópia velha); NULL se faltou memória
    (a tabela fica sem aquele nome).
    `CENA_TEX *cena_tab_get(CENA_TAB *t, unsigned name);`
    `int cena_tab_drop(CENA_TAB *t, unsigned name);` (1 se tirou)
    `int cena_tab_patch(CENA_TEX *e, int x, int y, int w, int h, const uint32_t *px);` — copia o pedaço para `orig`
    (linhas contíguas de `w` pixels); 0 e nada muda se o pedaço sai da textura.
    `void cena_tab_free(CENA_TAB *t);`

- [ ] **Step 1: escrever `tests/test_cena.c`** no estilo dos outros testes (`CHECK`, contagem no fim, `"%d/%d verificações ok"`):
  - `test_sig_from_name`: `"0046662713ca5455.bmp"` → 1 e `0x0046662713ca5455ULL`; `"0046662713CA5455.BMP"` → 1;
    `"fonte"`, `"0046662713ca545.bmp"`, `"0046662713ca54551.bmp"`, `"0046662713ca5455.png"`,
    `"0046662713ca5455.bmp.bak"`, `"zz46662713ca5455.bmp"`, `"0000000000000000.bmp"` → 0.
  - `test_idx`: adiciona `5, 1, 9, 5`, ordena: `n == 3`, `has(1) && has(5) && has(9)`, `!has(4) && !has(10) && !has(0)`;
    índice vazio: `!has(1)`.
  - `test_size_ok`: `(32,32,128,128)` 1; `(32,16,128,64)` 1; `(32,32,128,64)` 0; `(32,32,64,64)` 0; `(0,0,0,0)` 0.
  - `test_tab`: `put(7, …, 2x2, {1,2,3,4})` e `put(9, …)` → `n == 2`; mudar o buffer de origem depois do `put` não muda
    `get(7)->orig`; `put(7, …, {5,6,7,8})` → `n == 2` e `get(7)->orig[0] == 5`; `drop(7)` → 1, `get(7) == NULL`;
    `drop(7)` de novo → 0; `free` deixa `n == 0`.
  - `test_patch` (Review Focus 2): textura 4x2 zerada; `patch(e, 1, 1, 2, 1, {10, 11})` → `orig[5] == 10 && orig[6] == 11`,
    o resto 0; `patch(e, 3, 1, 2, 1, …)` → 0 e nada muda; `patch(e, -1, 0, 1, 1, …)` → 0.
- [ ] **Step 2: rodar e ver falhar:** `gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_cena tests/test_cena.c src/cena.c && build/test_cena`
  Expected: falha de compilação/ligação (funções que não existem).
- [ ] **Step 3: implementar `src/cena.h` e `src/cena.c`** com as assinaturas acima (`qsort` + passe de repetidas no
  sort; busca binária; `realloc` dobrando a capacidade a partir de 64).
- [ ] **Step 4: rodar de novo.** Expected: `N/N verificações ok`.
- [ ] **Step 5: `build.sh`:** `test_cena` junto dos outros testes e `src/cena.c` na DLL; `./build.sh` passa.
- [ ] **Step 6: commit** `B6: parte pura do carregador (assinatura pelo nome, índice, 4x, tabela por nome)`.

### Task 2: trocar no envio

**Files:**
- Modify: `src/bbfix.c` (cfg/ini, carga do índice, `hd_replace`, `tex_hooks_on`, os lugares que chamam `swap_forget`,
  `h_DeleteTextures`, `hd_reset`, limite das marcas HD), `dist/bblit2fix.ini`, `CHANGELOG.md`

**Interfaces:**
- Consumes: tudo da Task 1.
- Produces (para a Task 3): `static CENA_IDX g_cena_idx; static CENA_TAB g_cena_tab; static int g_cena_on;` (1 = novas),
  `static DWORD *cena_read(unsigned long long sig, int w, int h);` (BMP 4x pronto para enviar, com `tex_dilate`; NULL se
  ausente, inválido ou fora do tamanho, com aviso no log uma vez por assinatura).

- [ ] **Step 1: ini.** `cfg.hd_scene = ini_int("video", "hd_scene", 1)` (campo novo no `cfg`; cuidado com o
  inicializador posicional) e a linha no `dist/bblit2fix.ini` logo depois de `hd_textures`, com comentário de uma linha
  (`; texturas do cenário remasterizadas de hd\cena (B6); Ctrl+F12 alterna com as originais: 1 = ligado, 0 = desligado`).
  `g_cena_on = cfg.hd_scene`.
- [ ] **Step 2: índice.** Ao abrir (junto de `hd_load_list`), com `hd_scene`: `FindFirstFileA("<g_dir>\hd\cena\*.bmp")`,
  `cena_sig_from_name` em cada nome, `cena_idx_add`, `cena_idx_sort`; log `cenario: %d texturas em hd\cena`.
  `tex_hooks_on()` passa a valer também com `cfg.hd_scene && g_cena_idx.n`.
- [ ] **Step 3: `cena_read`** com `file_read` + `bmp32_parse` + `cena_size_ok` + `tex_dilate`; aviso `cenario: <caminho>
  invalido ou fora do tamanho (%dx%d, esperado %dx%d, BMP 32 bits)` uma vez por assinatura (guarde as já avisadas num
  segundo `CENA_IDX`, ordenado a cada inclusão).
- [ ] **Step 4: em `hd_replace`,** depois do bloco do HUD e antes de `if (!hd_has(hs)) return 0;`: se `cfg.hd_scene`,
  `!hd_has(hs)`, `hud_kind(hs) == HUD_NONE` e `cena_idx_has(&g_cena_idx, hs)`:
  - `cena_tab_put(&g_cena_tab, name, hs, w, h, ifmt, rgba)`;
  - com `g_cena_on`: `cena_read`; se veio, `upload_rgba` 4x, `hd_mark(name, 1)`, retorna 1; se não, retorna 0 (vai a
    original, e a entrada fica na tabela);
  - sem `g_cena_on`: retorna 0 (Review Focus 4).
  Log das primeiras 4 trocas e um contador (`cenario: %016llx do pacote (%d texturas)`).
- [ ] **Step 5: nomes.** Em todo lugar que chama `swap_forget(name)` (início de `tex_upload_hd`, o envio inteiro de
  `tex_sub_hd`, `hd_forget_bound`, `h_DeleteTextures`), chamar também `cena_tab_drop(&g_cena_tab, name)` (Review Focus 1);
  as condições de entrada desses lugares (`g_hd_names_n || g_swap_n || …`) passam a contar também `g_cena_tab.n`.
  `hd_reset` chama `cena_tab_free` (Review Focus 3).
- [ ] **Step 6: pedaços.** Em `tex_sub_hd`, para um pedaço (`!full`) de nome que está na tabela, `cena_tab_patch` com o
  RGBA do pedaço, esteja a textura em HD ou não (Review Focus 2); log uma vez `cenario: pedaco %d,%d %dx%d na textura %d`.
  Nome fora de HD e fora da tabela continua saindo cedo como hoje.
- [ ] **Step 7: limite.** `g_hd_names` passa de 512 para 8192 entradas (a declaração e o teste em `hd_mark`).
- [ ] **Step 8: `./build.sh`.** Expected: todos os testes `ok`, DLL compilada sem avisos novos.
- [ ] **Step 9: CHANGELOG** (seção nova no topo da "próxima"): o carregador, a chave e o que acontece com BMP inválido.
  Commit `B6: texturas do cenário de hd\cena no lugar das originais`.

### Task 3: Ctrl+F12

**Files:**
- Modify: `src/bbfix.c` (tecla, `shot_check`, função de troca chamada onde `icons_sync` é chamada), `CHANGELOG.md`

**Interfaces:**
- Consumes: `g_cena_on`, `g_cena_tab`, `cena_read`, `upload_rgba`, `gen_mips`, `hd_mark`, `g_hd_rc` (Task 2).
- Produces: `static void cena_sync(void);` e `static int g_cena_want;` (estado pedido pela tecla).

- [ ] **Step 1: tecla.** No mesmo lugar das outras teclas (F2/F3/F11), Ctrl+F12 com o jogo em foco: `g_cena_want = !g_cena_want`
  (começa igual a `g_cena_on`); só com `cfg.hd_scene`. `shot_check` ignora o F12 quando o Ctrl está apertado (o F12
  sozinho continua capturando).
- [ ] **Step 2: `cena_sync`**, chamada logo depois de `icons_sync`: se `g_cena_want != g_cena_on` e o contexto atual é
  `g_hd_rc` (ou não há nenhuma textura na tabela), guarda o `GL_TEXTURE_BINDING_2D`, e para cada entrada: liga o nome;
  para novas, `cena_read` → `upload_rgba` 4x + `hd_mark(name, 1)` (falhou: fica como está); para originais,
  `upload_rgba(orig, w, h)` + `hd_mark(name, 0)`; `gen_mips`. Restaura a ligação, `g_cena_on = g_cena_want`, log
  `Ctrl+F12: cenario com as texturas %s (%d trocadas, %d sem BMP, %.0f ms)` (`novas`/`originais`). Review Focus 5:
  `cena_read` NULL numa entrada só pula aquela.
- [ ] **Step 3: `./build.sh`.** Expected: todos `ok`.
- [ ] **Step 4: CHANGELOG** (Ctrl+F12; F12 com Ctrl não captura). Commit `B6: Ctrl+F12 alterna o cenário entre as
  texturas novas e as originais`.

### Task 4: no jogo

- [ ] **Step 1:** com o jogo fechado e o Night fora dele, backup de `dinput.dll`, `config.pc` e saves; instalar a DLL e
  conferir o md5.
- [ ] **Step 2:** Granwich (save `granwich 27/11 15:41`), a asteca (`asteca 26/11 21:04`) e uma terceira fase: em cada
  uma, F12, Ctrl+F12, F12. Expected: as duas capturas diferem só nas texturas do cenário; o log tem `cenario: N
  texturas em hd\cena`, as trocas e o Ctrl+F12 com `0 sem BMP` e nenhum aviso de tamanho.
- [ ] **Step 3:** voltar ao menu e sair; saves iguais ao md5 de antes e `config.pc` igual ao backup.
- [ ] **Step 4:** revisão do ramo por outro Claude (Fable), uma passada de correções com teste que falha antes, e o
  resultado para o Night com as capturas lado a lado.
