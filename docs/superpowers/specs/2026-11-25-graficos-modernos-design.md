# 0.16: API gráfica e efeitos modernos

> **Descartado em 26/11/2026, por decisão do Night.** O jogo já tem a luz desenhada na arte (texturas pintadas e cor por
> vértice), e efeitos de iluminação podem quebrar partes dela (como o rosto da Vovó). O foco passa para texturas em alta
> resolução. Da G0 ficaram só as correções de estabilidade (erro do OpenGL a cada quadro desde a 0.10, saída do
> pós-processamento com a janela ligada, "1% pior" e erros do OpenGL no log com `debug=1`), que entraram na 0.15. O
> passe da cena, as chaves dos efeitos e o rascunho da neblina ficaram nas tags `backup-0.16-g0` e `backup-g1-neblina`.

Pedido do Night (25/11, 21:28): avaliar a troca do DirectDraw/Direct3D 7 por Direct3D 11 ou Vulkan (tradução ou gancho
direto no pipeline) e planejar, em etapas testáveis, fog EXP2 com a cor do horizonte, Depth of Field leve, SSAO, rim
light, luzes pontuais, tone mapping fílmico com gama linear, bloom seletivo, SMAA/FXAA e contorno cel-shading, cada um
com chave própria no `bblit2fix.ini`. Primeiro diagnóstico e plano, depois implementação.
Da 0.16 em diante a referência é o PC do Night (RTX 3080, 2560x1440); a 0.15 fica como a versão para qualquer PC.

## Diagnóstico

### O que o jogo usa

- **Não há DirectDraw nem Direct3D 7 no jogo.** O `bblit2.exe` não importa `ddraw.dll` e não contém esse nome. O 3D é
  OpenGL 1.1: o jogo carrega um `opengl32.dll` ("Default OpenGL Driver"), o da 3dfx ("3dfx Standalone OpenGL Driver")
  ou o SGI por software, e busca a tabela inteira de funções do GL 1.1 por `GetProcAddress`. "Direct3D" só aparece numa
  comparação com o `GL_RENDERER` (0x42ccb3), ao lado de "Real3D", "Savage3" e "Savage4" (ajustes por placa). O
  `force_opengl` do mod devolve o driver padrão quando o jogo cai para outro depois de um travamento.
- **Herança do PlayStation**: os vértices são transformados na CPU e mandados em modo imediato (`glBegin`/`glVertex3f`,
  `glTexCoord4f` com q para a perspectiva). A projeção é `glOrtho(-1280,1280,-720,720,0,65536)` (na janela 2560x1440):
  x e y já são de tela e a profundidade é a distância de vista, linear, de 0 a 65536.
- **Desenho de cada quadro** (medido nos `fps_probe_*.bin`): a função 0x424050 esvazia a tabela de ordenação em três
  grupos, cada um com um `glBegin(GL_TRIANGLES)` por textura: sem textura (0x42412b), opaco sem blend e sem alpha test
  (0x42427c) e transparente com blend e alpha test (0x424944: vegetação, sprites, sombras redondas). Depois vem um
  `glClear(GL_DEPTH_BUFFER_BIT)` e o HUD pela mesma função, com z entre 0 e −1. O jogo nunca liga `GL_FOG`. O blend é
  sempre `(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA)` (0x422909, 0x424a0f e o par de 0x63a1d8/0x63a1dc em 0x4242f4): não há
  desenho aditivo para revelar fogo ou brilho.
- **Distâncias**: o céu/fundo é cortado em 0x7D00 (32 000) e o domo chega a ~30 000 de distância; o cenário fica até
  ~16 000–22 400 nas medições (o corte é multiplicado por `draw_distance`, até 0x7FFF).
- Menus do início: GDI. Vídeos: AVI.

### O que o mod já faz por cima

Intercepta todas as funções GL (IAT e `GetProcAddress`) e desenha num FBO com MSAA e supersampling. Grava cada comando
do quadro (`glrec`: 60+ fps interpolados, pré-passe do contorno) e copia a profundidade e a cor da cena antes do HUD
(`toon_snap`, no `glClear` de profundidade). Tem shaders GLSL 1.10 para contorno, volume, sombras de contato (AO em
tela), sol, luz rebatida, bloom, nitidez CAS, contraste, saturação e vinheta. No PC do Night: 139 fps em 2560x1440 com
interno x2 e MSAA 4x.

## Decisão sobre a API

| Caminho | Destrava | Custo e risco |
|---|---|---|
| A. Tradução pronta (Mesa GLon12 = GL→D3D12; Zink = GL→Vulkan) no lugar do `opengl32` | Apresentação DXGI sem reescrever desenho | DLL grande de terceiros, 32 bits, comportamento com FBO/GLSL do mod e bugs de driver fora do nosso controle |
| A'. Tradução própria GL 1.1→D3D11 | Controle total | Reescrever o estado fixo do GL 1.1 e os efeitos do mod em HLSL; nenhum efeito novo por si |
| B. Gancho direto + backend D3D11/Vulkan | O mesmo de A' (o gravador já captura vértices, texturas e estado) | O mesmo de A', mais menus GDI e AVI |
| **C. Jogo em OpenGL, apresentação por D3D11/DXGI** (`WGL_NV_DX_interop2`) | Flip model (latência, VRR em janela sem borda, Alt+Tab), Auto HDR (só DX11/DX12), RTX HDR (DX9–12/Vulkan, não OpenGL) e saída HDR10/scRGB do tone mapping | Interop com bugs em alguns drivers: volta automática para a apresentação GL |

**Escolhido: C**, como última etapa (G7). Profundidade, shaders e render targets modernos já existem no caminho GL
(RTX 3080: GL 4.6), então a reescrita (A'/B) não destrava nenhum efeito pedido e arrisca tudo o que já funciona.
Atalho sem código para NVIDIA: Painel NVIDIA → "Método de apresentação Vulkan/OpenGL" → "Preferir em camadas no DXGI
Swapchain".

## Efeitos: existentes e novos

| Pedido | Situação | Etapa |
|---|---|---|
| SSAO (contato no chão) | Existe: `[toon] contact_shadows`, `contact_radius` | conferir os pés na G8 |
| Rim light | Existe: `[toon] rim` | — |
| Contorno cel-shading | Existe: `[toon] outline`, `outline_width`, `outline_strength` | — |
| Fog EXP2 + cor do horizonte | Novo | G1 |
| Tone mapping fílmico + gama linear | Novo (só a cena, HUD intacto) | G2 |
| Bloom seletivo | Hoje: limiar na imagem inteira, inclusive HUD | G3 |
| Luzes pontuais | Novo | G4 |
| Depth of Field leve | Novo | G5 |
| FXAA/SMAA (+ alpha-to-coverage) | Hoje: MSAA 4x + SSAA 2x | G6 |
| Apresentação D3D11/DXGI | Novo | G7 |

Decisão do Night (25/11, 22:01): seguir pelo caminho C com os efeitos em GLSL, sem a reescrita A'/B; prioridade para
estabilidade, entrega por etapas e baixo risco de regressão. Cada etapa é apresentada antes de a próxima começar, e
cada recurso tem a sua chave no `bblit2fix.ini`.

## Regras de todas as etapas

- Jogabilidade igual à 0.13/0.14; só imagem.
- Cada efeito com chave própria; 0 = imagem idêntica à atual (conferida por diferença de pixels em captura).
- Conta pura em `src/fx.c` com testes em `tests/test_fx.c` antes do código GL.
- Funciona com qualquer `fps` (os quadros interpolados passam pelos mesmos ganchos) e com a tela dividida.
- HUD, menus, legendas e textos nunca recebem fog, tone mapping, desfoque ou bloom da cena.
- Captura liga/desliga e fps medidos no PC do Night; revisor Fable por etapa; commit local; push só com o OK do Night.

## G0: base limpa (feita)

Objetivo: validar a captura da cena e a apresentação sem mudar a imagem, antes de qualquer efeito visual.

- **Backup**: no PC do Night, `C:\BBLIT2\bin\backup_0.15\` com o DLL da 0.15 (commit b0cc952) e o ini dele; no git, a
  tag `backup-0.15-pre-g0`. O protótipo do fog ficou no branch `g1-fog-rascunho`, fora da 0.16 até ser aprovado.
- **Chaves**: todas as chaves dos efeitos da 0.16 existem no ini, desligadas (`[atmosphere] fog, fog_distance,
  fog_color, dof, dof_range`; `[postfx] tonemap, exposure, bloom_mode, aa`; `[toon] point_lights, point_radius`;
  `[video] alpha_to_coverage, present`; `[debug] scene_stage`). Os efeitos que já existem ganharam no comentário o nome
  usado pelo Night: SSAO (`contact_shadows`), Rim Light (`rim`), Toon Outline (`outline`), Bloom (`bloom`). O log
  registra ao abrir uma linha com todos os efeitos e outra com os da 0.16.
- **Passe da cena antes do HUD**: no `glClear` de profundidade que começa o HUD (um por tela na tela dividida), a cena é
  processada por um shader GLSL e desenhada de volta só na viewport atual, sem tocar na profundidade. Com MSAA a cópia é
  amostra por amostra (textura multisample + `gl_SampleID`, GLSL 1.50 com sample shading); sem MSAA, cópia em
  `FX_FULL`. Sem GLSL 1.50 o passe cai no caminho resolvido e o log avisa que é aproximado. Na G0 o shader é uma cópia e
  o passe só roda forçado (`[debug] scene_stage=1` ou Ctrl+Shift+F11 com `debug=1`). Os efeitos de cena (G2, G3, G5)
  vão usá-lo.
- **Medição**: o log de fps ganhou o "1% pior" (fps médio do 1% de quadros mais lentos), e com `debug=1` uma checagem
  de erros do OpenGL por segundo e a saída de depuração do driver (KHR_debug), com o trecho do mod em que o erro saiu.

Validação no PC do Night (2560x1440, interno x2, MSAA 4x, 144 Hz):

- Identidade, com o jogo pausado (passe desligado, forçado e desligado de novo): a primeira versão do passe resolvia o
  MSAA e mudava 0,45% dos pixels nas bordas (até 119 níveis), porque o contorno e a luz trabalham por amostra depois.
  Com a cópia por amostra, a cena sai igual: 4 pixels com diferença de 1 nível, contra 0 na base; o resto das diferenças
  é o HUD que continua animando na pausa (cenoura e moeda girando).
- Custo do passe forçado: 1,5 a 3% de fps (143,9 → 139,5–142); "1% pior" na mesma faixa (68–82 com e sem).
- Revisão independente (Fable) da G0: nada muda com os valores padrão. Corrigido antes de a G2 ligar o passe:
  contexto GL apagado e recriado com o mesmo valor (programas velhos), cópia multisample recusada tentada de novo a cada
  quadro, número de amostras lido do ini em vez do FBO, os ~236 MB da cópia nunca liberados (agora só existem com o passe
  ligado), saída do `fx_run` deixando outro framebuffer ligado na troca (volta à janela, como antes). Também: estado de
  dither, logic op, alpha-to-coverage e multisample fixado no passe, cópia só da viewport atual, paradas acima de 1 s
  fora do "1% pior" (contadas à parte). Revalidado: zero erros de GL; na cena, 7 pixels com diferença de até 3 níveis
  (contra 0 na base), invisível.
- A ser conferido na G2: o passe roda em todo `glClear` só de profundidade; no jogo normal há um por quadro (antes do
  HUD), mas na tela dividida a ordem não foi medida.
- **Erro antigo achado e corrigido**: `GL_INVALID_OPERATION` em todo quadro desde a 0.10. O `fx_run` salvava o estado
  (`glPushAttrib`) no framebuffer interno e restaurava (`glPopAttrib`) já na janela, levando para ela o draw buffer
  `COLOR_ATTACHMENT0`. A imagem saía certa porque a restauração falhava sem efeito. Agora o `fx_run` volta ao
  framebuffer de entrada antes de restaurar; a execução de validação terminou sem nenhum erro do OpenGL.
- Observação (já existia na 0.15, conferida com o DLL do backup): com outra janela maximizada cobrindo o jogo inteiro,
  o jogo para de desenhar até voltar a aparecer, mesmo com `background=1`. Volta normal ao clicar nele.

## G1: fog EXP2 com a cor do horizonte (proposta, aguarda aprovação)

### Como

Fog do próprio OpenGL (`GL_FOG`, `GL_EXP2`, `GL_FOG_HINT = GL_NICEST`), ligado só durante o 3D:

- liga no `glClear` que começa a cena (cor + profundidade) e desliga no `glClear` só de profundidade que começa o HUD;
- o fator vem da profundidade de cada fragmento (distância de vista, linear pelo `glOrtho`), então vegetação, sprites e
  sombras transparentes recebem o fog na distância deles, sem depender de profundidade gravada;
- o céu não recebe fog: uma textura é céu quando, no quadro anterior, algum vértice dela passou de 28 000 de distância
  (o domo fica em ~30 000; o cenário, no máximo ~22 400). Com uma textura de céu ligada (`glBindTexture`), o fog é
  desligado;
- passes do mod (pré-passe, contorno, luz, pós-processamento, HUD, menus) com o fog desligado.

Densidade: `fog` (0–100) é a força na distância de referência `D = corte do cenário × fog_distance / 100`. O corte é o
maior `b` do `h_SetCut` (já multiplicado por `draw_distance`); sem ele, 20 000. `densidade = sqrt(−ln(1 − fog/100)) / D`
(fog limitado a 95%).

Cor (`fog_color=auto`): no `toon_snap` (cena antes do HUD), um passe de 64×1 percorre cada coluna da cópia da cena
e pega a cor do pixel mais baixo entre os que estão a pelo menos 98% da maior profundidade da coluna. Ao ar livre é o
céu logo acima do horizonte; num lugar fechado, a parede mais distante. Esses 64 pixels voltam à CPU por PBO (lidos um
quadro depois, sem esperar a placa). A média vai para a cor do fog suavizada no tempo (constante de 0,75 s), então a
cor acompanha a fase e a direção da câmera sem piscar. `fog_color=R,G,B` fixa a cor.

### Chaves

`[atmosphere]`: `fog` (0–100, força na distância de referência), `fog_distance` (25–400, % do corte do cenário),
`fog_color` (`auto` ou `R,G,B`).

### Aceite

- `fog=0`: nunca liga `GL_FOG`, imagem idêntica.
- Ligado: o cenário distante clareia em direção ao horizonte, com o céu intacto e sem fog no HUD, nos menus da pausa e
  nos ícones.
- Transparentes com o mesmo fog do opaco atrás deles na mesma distância; sem salto entre os quadros reais e os
  interpolados.
- Tela dividida: as duas metades com fog e cor própria aceitável (a cor é uma só por quadro).
- fps: queda de até 2% no PC do Night.

## G2 a G7 (desenho resumido; cada uma ganha a sua seção antes de começar)

- **G2 Tone mapping**: no `toon_snap`, a cena é resolvida, levada para linear, passa por uma curva fílmica com o
  meio-tom neutro (cinza médio e pele inalterados) e volta para sRGB antes do HUD. Alvo RGBA16F quando a luz passar de 1
  (luzes pontuais, bloom). Chaves `[postfx] tonemap`, `exposure`.
- **G3 Bloom seletivo**: máscara de emissivos no pré-passe (lista de assinaturas de textura em `hd\emissivos.txt` +
  heurística de cor: textura clara e saturada nas cores de fogo e brilho), só da cena; o HUD sai do bloom.
  `[postfx] bloom_mode` (0 = limiar atual, 1 = seletivo).
- **G4 Luzes pontuais**: emissores da G3 viram até 16 luzes por quadro (centro na tela + distância), somadas no passe de
  luz que já existe (normal da profundidade, atenuação pelo raio). `[toon] point_lights`, `point_radius`.
- **G5 DoF leve**: foco na distância do personagem (máscara de objetos do pré-passe, perto do centro baixo da tela),
  só o fundo desfoca, meia resolução. `[atmosphere] dof`, `dof_range`.
- **G6 AA**: alpha-to-coverage nos desenhos com alpha test (bordas de vegetação com MSAA) e FXAA no passe final;
  SMAA 1x como opção. `[video] alpha_to_coverage`, `[postfx] aa`.
- **G7 Apresentação D3D11/DXGI**: textura compartilhada por `WGL_NV_DX_interop2`, swap chain flip model, volta para GL
  se algo falhar. `[video] present=gl|dxgi`. Depois, saída HDR10/scRGB a partir do tone mapping.
- **G8**: revisão geral, README, CHANGELOG, conferência das sombras de contato nos pés.

## Fora do escopo

- Reescrever o desenho do jogo em D3D11/Vulkan (A'/B).
- Sombras projetadas, reflexos, ray tracing.
- Trocar a arte do jogo.
