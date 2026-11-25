# Menus da Opção 1 — M1: letras, cores e números — plano

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** letras dos menus na fonte Lilita One (contorno escuro, degradê), item escolhido amarelo-alaranjado e os outros azul-claro, números amarelos do HUD no mesmo estilo.

**Architecture:**
- O mod exporta a imagem original de cada textura da lista HD que não é do HUD (letras e símbolos) para `bin\hd\letras\fonte`. Com `[hud] style=1`, ele carrega `bin\hd\letras\<hash>.bmp` (4x) no lugar do xBR e marca a textura como letra.
- Nos desenhos de letra, a cor do vértice passa por `menu_color` antes do desenho.
- O gerador (`tools/hd_menu/letras.py`) desenha cada letra, numa caixa de tamanho igual ao da original, a partir da tabela hash → caractere. Os números do HUD vão para `hd\hud\medalhao` (pelo caminho que já existe).
- Para testar a pausa pelo computador remoto, com debug=1, as teclas que o Windows vê (Esc, Enter, setas) entram no teclado do DirectInput.

**Tech Stack:** C11 (mingw), Python 3 (numpy, Pillow com FreeType), fonte Lilita One (OFL, baixada do repositório google/fonts para a pasta cache, como o modelo do ESRGAN).

**Spec:** `docs/superpowers/specs/2026-11-25-menus-opcao1-design.md`

## Global Constraints

- Nenhuma imagem do jogo nem letra gerada vai para o GitHub; só a tabela de hashes e o código.
- A fonte não vai para o repositório: o `make_pack.py` baixa para `cache`, com o `OFL.txt` ao lado.
- Jogabilidade igual: a injeção de teclas só existe com debug=1.
- Sem o pacote de letras, tudo fica como hoje (xBR).

## Review Focus

1. **Letra sem arquivo no pacote:** fica no xBR, sem marcar como letra, então sem mudar a cor.
2. **Cores que não são as do menu:** a cor do vértice passa igual.
3. **Letra larga demais na fonte nova (M, W):** fica estreitada até a largura da original, sem invadir a vizinha.
4. **Contexto recriado ou letra reenviada:** a marca de letra acompanha o nome da textura (como `hud_mark_tex`).
5. **Teclas injetadas:** só com debug=1. Não pode ficar tecla presa quando o Windows solta.

---

### Task 1: contas puras (cor do menu e teclas)
- `void menu_color(float c[4])` em `src/hud_math.c`: azul do menu (b > 0,5, r < 0,35, g < 0,45) → (0,494, 0,784, 0,949); amarelo (r > 0,8, g > 0,6, b < 0,35) → (1,0, 0,77, 0,23); o resto igual; o alfa nunca muda.
- `void kbd_merge(unsigned char k[256], int (*down)(int vk))` em `src/hud_math.c`: ESC (0x01) ← VK_ESCAPE (0x1B), ENTER (0x1C) ← VK_RETURN (0x0D), setas (0xC8 0xD0 0xCB 0xCD) ← VK_UP/DOWN/LEFT/RIGHT (0x26 0x28 0x25 0x27). Liga o bit 0x80 quando a tecla está apertada e não desliga o que já estava ligado.
- **Testes (`tests/test_hud_math.c`):**
  - `test_menu_color`: azul (0,0,0,8) e amarelo (1, 0,85, 0) mudam; branco e vermelho não mudam; o alfa fica igual.
  - `test_kbd_merge`: `down` falso para tudo não muda nada; Esc e seta para cima ligam 0x01 e 0xC8; uma tecla já ligada continua.

### Task 2: o mod carrega as letras novas
- **Exportar:** `hd_replace`, para hash da lista HD (`hd_has`) que não é do HUD, exporta a original para `hd\letras\fonte\<hash>.bmp` (uma vez, como `hud_export`, com o `.txt` do hash de cor).
- **Carregar:** com style=1, carrega `hd\letras\<hash>.bmp` se tiver 4x o tamanho; sobe ela e marca o nome com `HUD_GLYPH` (novo tipo em `hud_math.h`). Sem o arquivo, fica o xBR e o tipo de antes.
- **Captura:** `h_Begin` guarda os desenhos com `pr_kind == HUD_GLYPH` (proj 1, quads ou triângulos, flag `SH_DO_GLYPH`). No `h_End`, aplica `menu_color` à cor de cada vértice guardado antes do desenho.
- **Log com debug=1:** as 12 primeiras cores diferentes de letra, antes e depois.
- **Injeção de teclas:** `h_DID_GetDeviceState` chama `kbd_merge` com `GetAsyncKeyState` quando debug=1 e a janela do jogo está na frente. Isso vale também sem o xinput.
- **Verificação:** build sem avisos e testes passando.

### Task 3: gerador das letras e dos números
- **`tools/hd_menu/letras.py`:**
  - `CHARS = {hash: caractere}`: 126 entradas, montadas do despejo; as setas verdes ficam de fora.
  - `glyph_box(src)`: caixa da tinta branca da original (sem a sombra) e linha de base.
  - `render_glyph(ch, box, size)`: 4x, branco com degradê, contorno escuro (#1E1A2A, 3 px em 4x), sombra embaixo à direita.
  - `digits_texture(ch)`: números do HUD 32x32 → 128x128, amarelo com degradê e contorno.
  - `build_letras_pack(bin_dir, cache, log)`.
- **Fonte:** `get_font(cache)` baixa a `LilitaOne-Regular.ttf` e o `OFL.txt` do google/fonts.
- **`make_pack.py`:** chama `build_letras_pack` depois dos medalhões.
- **Testes (`test_letras.py`, com letras sintéticas):**
  - a letra gerada cabe na caixa da original (largura ±1 texel, base ±1 texel);
  - o contorno é escuro e o miolo claro;
  - o fundo é transparente;
  - o M estreitado não passa da largura;
  - os números têm 128x128.

### Task 4: teste no jogo
- **Pacote:** gerado aqui, a partir do despejo, e enviado ao PC junto com a DLL.
- **Telas:** tela inicial, opções e, pela injeção de teclas, a pausa. Capturas de antes e depois.
- **Log:** as cores das letras, para acertar o mapa, se precisar.
- **No fim:** a revisão final (Fable).
