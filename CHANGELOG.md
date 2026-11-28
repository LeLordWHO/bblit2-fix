# Histórico de versões

## 0.15 (em preparação)
- **Última versão pensada para rodar em qualquer PC.** Da 0.16 em diante, as novidades podem exigir mais da máquina e recursos modernos da placa de vídeo (referência: RTX 3080). Em PC mais fraco, use a 0.15.
- **Correção**: o pós-processamento gerava um erro do OpenGL (`GL_INVALID_OPERATION`) em todo quadro desde a 0.10, ao restaurar o estado já na janela. A imagem não mudava, mas o driver registrava o erro a cada quadro.
- **Logs das sessões anteriores**: ao abrir o jogo, o log da sessão anterior vai para `bin\logs\bblit2fix_AAAAMMDD_HHMMSS.log` (hora em que ela terminou) em vez de ser apagado; ficam os 30 mais novos (`[fix] keep_logs`, 0 = como antes).
- Diagnóstico (`debug=1`): erros do OpenGL no log com o texto do driver e o trecho do mod em que apareceram; "1% pior" no log de fps (paradas acima de 1 s, como carregamentos, ficam fora da conta).
- **I mais largo nos menus**: o jogo reservava para o I 4 de avanço (o N tem 12, o E 10), com 1 de folga para a letra seguinte, contra 2 das outras; a letra nova tinha de caber nesse espaço e o I saía fino e espremido ("CONTINUAR", "IDIOMA"). Com as letras novas, o I, o i, o Í e o í ganham 2 de avanço na tabela da fonte do jogo, e o I passa a ter 1 texel a mais de letra, com o contorno e a sombra das outras e a mesma folga. O `make_pack.py` grava `hd\letras\i_largo.txt`, e o mod só alarga o avanço com esse arquivo (letras antigas ficam como eram). As palavras com I ficam um pouco mais largas; o jogo centraliza o texto pela mesma tabela.
- **O I dos menus**: nos menus do jogo, o I e os acentuados (Í, Ì, Î, Ï) ficam com o miolo da largura das pernas do N, o contorno das outras letras em cima e embaixo (dos lados, 0,3 texel: o I só tem a coluna dele) e sombra escura; a sombra a meio-tom quase sumia na meia coluna que sobra e o I parecia fino. Nas telas do início e da Configuração, a Lilita One vai em negrito quando precisa ser estreitada mais de 3% para caber, e as letras finas (i, l, 1) não somem.
- **Letras dos menus sem cortes**: cada letra nova cabe na caixa da original; o I e o Í ganharam corpo claro (em 1080p viravam um traço escuro). Nas telas do início e da Configuração, o texto na Lilita One fica na mesma altura da fonte original, então o jogo não apaga mais o topo das letras ao redesenhar a linha de cima (o "Q" da câmera em Controles).
- **Rosto da Vovó e do Piu-Piu**: com o Brilho alto no menu Vídeo do jogo, a peça dos olhos saía clara e a cabeça escura. O jogo aplicava o ajuste do menu Vídeo só nas paletas das texturas, antes da luz (a pele da peça dos olhos passava de 255 e virava creme), e a cor por vértice ficava sem ajuste. Agora as paletas ficam com as cores originais e a mesma conta vai em cada pixel da cena 3D, depois da luz, quando o jogo limpa a profundidade antes do HUD (`[video] color_adjust_scene=1`; 0 volta ao original). Com o menu Vídeo no padrão nada muda; sem FBO ou sem GLSL, fica como no jogo. A conta vai uma vez por quadro, também na pausa (a claquete da pausa é desenhada como 3D depois da cena e não leva a cena a um segundo ajuste), e em dois jogadores vale para as duas metades da tela. Enquanto ele está em uso, a qualidade automática não desliga a imagem interna (sem ela o menu Vídeo ficaria sem efeito).
- **Letras dos menus revisadas**: o Ç fica na mesma linha das outras maiúsculas, com a cedilha embaixo (antes ficava mais alto e parecia maior, em OPÇÕES e CONFIGURAÇÃO; o jogo desenha a textura dele num quadro de 18 linhas das letras, não de 16, medido nas capturas); Í, Ì, Î e Ï com a haste da largura do I; o Õ do conjunto grande do tamanho do O; a cauda do Q, o ¿ e o ¡ não são mais cortados embaixo; a barra (/) com a espessura das letras; ponto, dois-pontos, apóstrofo e as setas ► ◄ das dicas no mesmo estilo das letras (antes ficavam no estilo antigo, sem contorno).
- **Cenoura dos menus**: só aparece em listas de pé (não nas perguntas SIM / NÃO / CANCELAR) e não é desenhada se fosse encostar em letras de outra linha.
- **Lista de jogos salvos**: cada linha cabe na altura dela (antes o jogo apagava a parte de baixo da linha de cima ao escrever a seguinte, inclusive com a fonte original).
- **Luz rebatida** (`[toon] bounce_light=40`): perto de uma superfície colorida, o que está em volta pega um pouco da cor dela (grama nos pés, madeira no chão ao lado). Usa a cor da cena do próprio quadro (antes do HUD), em meia resolução. Uma superfície não tinge outra da mesma cor: nas dobras do terreno, a grama rebatida na própria grama marcava as emendas dos polígonos com riscos verdes que andavam com a câmera.
- **Correção: emendas no chão** (grama da primeira fase). O terreno é feito de triângulos grandes com dobras rasas, e o jogo pinta tudo liso; as sombras de contato marcavam cada dobra com uma linha escura. Agora dobras de até uns 45° (as do Reino Babuíno chegam a 40°) não escurecem, e o canto entre chão e parede e a sombra sob os personagens continuam com a força de antes.
- **Texturas do cenário remasterizadas (B6)**: quando o jogo carrega uma textura que tem BMP em `bin\hd\cena\<assinatura>.bmp` (4x, BMP de 32 bits, escolhido na página do B4), vai o BMP no lugar dela. BMP ausente, inválido ou fora de 4x deixa a original e o log avisa uma vez. Letras, HUD e ícones do controle seguem como antes. Chave `[video] hd_scene=1`. O limite de texturas em HD acompanhadas subiu de 512 para 8192.
- **Correção: linhas pretas no chão perto das bordas da tela** (aparecem e somem ao girar a câmera). O jogo grava a distância de cada ponto em linha reta pela tela, o que só fica certo em triângulos pequenos; nos triângulos grandes do chão que chegam bem perto da câmera, a superfície que as sombras de contato enxergam dobrava na aresta e virava uma linha escura. Com as sombras de contato ligadas, o pré-passe do mod agora grava a distância certa (1/D em linha reta); desligadas, ele fica como antes, e o traço do contorno não muda (com a distância certa, o chão atrás dos pés chega mais perto e o traço da parte de baixo dos personagens diminui em cima de triângulos grandes). Com a distância certa, as dobras côncavas do fundo do cenário (o céu de Granwich, a ~20000) passariam a escurecer, então as sombras de contato somem aos poucos entre 10000 e 16000 de distância. As sombras de contato passam a vir desligadas (`[toon] contact_shadows=0`; 60 = como antes, com a correção).
- Diagnóstico (`debug=1`): o F12 grava também `capturas\cena.bin`, os comandos de desenho do quadro, para medir de onde vem um defeito na imagem.
- Diagnóstico (`debug=1`): Shift+F11 mostra também só a luz rebatida; Ctrl+F11 alterna a rebatida entre o valor do ini, desligada e o dobro.
- **Menu principal em 16:9 (opcional)**: com a pasta `bin\hd\menu16x9` gerada pelo `tools/hd_menu/menu16x9.py` a partir de uma imagem ilustrada, a tela inicial ocupa a tela toda, com rótulos refeitos em alta resolução. O item sob o mouse ou o controle fica realçado: rótulo amarelo (sem halo em volta, como na arte), brilho no ícone e ícone um pouco maior. Por dentro o jogo não muda, porque o mod só traduz o mouse e o controle para os itens dele. A imagem nova só entra quando os cinco itens do pacote são os únicos clicáveis visíveis do menu (qualquer outra tela usa o desenho normal), e é ampliada com suavização em monitores acima de 2730x1536 (4K). O fundo não tem mais o retângulo em volta de cada rótulo e do ícone que vinha marcado na imagem: o script troca só as letras antigas, o contorno, a sombra e o brilho, e o resultado é sempre o mesmo para a mesma imagem (o polar do OpenCV deixava lixo fora da imagem). Quem já gerou a pasta roda o script de novo.
- **Configuração em 16:9 (opcional)**: com a pasta `bin\hd\config16x9` gerada pelo `tools/hd_menu/config16x9.py` a partir de uma imagem ilustrada, a tela de Configuração do início (Controles, Vídeo, Som e Voltar) ocupa a tela toda, com título, ícones e nomes da imagem em alta resolução e o item sob o mouse ou o controle realçado como no menu principal. O mod passou a aceitar vários pacotes desse tipo: cada um vale quando os itens dele são os únicos clicáveis visíveis da tela. As telas de dentro Controles e Vídeo continuam como estão; a de Som tem pacote próprio.
- **Som em 16:9 (opcional)**: com a pasta `bin\hd\som16x9` gerada pelo `tools/hd_menu/som16x9.py` a partir de uma imagem ilustrada, a tela de Som da Configuração ocupa a tela toda, com título, corneta, painel e as barras da imagem em alta resolução. Cada barra mostra o volume que o jogo guarda (Música e Efeitos Sonoros), com o puxador na ponta; o "–" e o "+" sob o mouse ou o controle acendem um pouco maiores e acendem também o puxador da barra deles; o Voltar se realça como no menu principal. Como no jogo, o volume muda pelo "–" e pelo "+" (a barra só mostra o valor). Por dentro o jogo não muda: o mod só lê o volume, desenha e traduz o mouse e o controle.
- **Controles em 16:9 (opcional)**: com a pasta `bin\hd\controles16x9` gerada pelo `tools/hd_menu/controles16x9.py` a partir de uma imagem ilustrada, as três telas de Controles (Jogador 1 e Jogador 2 no teclado, e o joystick) ocupam a tela toda: título, joystick, o painel em degrau e o Voltar da imagem, com rótulos, opções e nomes das ações em alta resolução. As teclas são as que o jogo usa, escritas pelo mod; as caixinhas seguem a tela atual (o Joystick do Jogador 2 fica apagado, como no jogo). A linha sob o mouse ganha uma faixa clara; enquanto o jogo espera a tecla nova, a linha fica dourada e o aviso do jogo aparece embaixo do painel. No joystick, as 9 linhas começam no topo. O controle anda pelas caixinhas e pelo Voltar, como antes (as linhas ficam de fora: o A seria gravado como a tecla nova). Por dentro o jogo não muda: quem troca e guarda as teclas continua sendo ele.
- **Tela de carregar jogo em 16:9 (opcional)**: com a pasta `bin\hd\carregar16x9` gerada pelo `tools/hd_menu/carregar16x9.py` a partir de uma imagem ilustrada, a tela de carregar ocupa a tela toda: título, painel de vidro, setas e os botões Voltar, Suprimir e Carregar da imagem, em alta resolução. A lista é a do jogo, com as 10 linhas que ele mostra, escrita em Lilita One no painel; o jogo escolhido (lido do próprio item da lista) fica em dourado, com a faixa e a cenoura, a linha sob o mouse ou o controle ganha uma faixa clara e o Suprimir só acende com um jogo escolhido. No controle, cima e baixo andam pelas linhas e, na primeira ou na última linha visível, rolam a lista (as setas saem do caminho do controle, mas acendem e crescem sob o mouse); A escolhe o jogo e leva ao Carregar. O botão sob o mouse ou o controle fica realçado. Por dentro o jogo não muda: o mod só traduz o mouse e o controle para os itens dele, e sem a pasta (em outra tela, ou se a lista do jogo tiver mais linhas que o pacote) fica o desenho normal. Quem já gerou a pasta roda o script de novo (o pacote anterior tinha 7 linhas).
- Diagnóstico (`debug=1`): as mensagens de depuração do próprio jogo, que vinham desligadas de fábrica, vão para o log (por exemplo `Nombre de textures loadees`, `L'entete du son n'est pas de type AIFF`), junto com os contadores de texturas e de efeitos sonoros da fase.
- **Fase sem som e com texturas brancas**: não é limite do jogo nem do mod, é arquivo da fase danificado na cópia do disco (setores ilegíveis viram zeros). O `tools/disco/verificar_disco.py` aponta os arquivos; o jogo lê a pasta `BZE` ao lado da `bin` antes do disco, então basta pôr lá uma cópia íntegra da fase (ver o README).
- **Correção: auréola clara em volta do HUD na pausa** (medalhões, relógio, barras de vida, moedas). A luz rebatida e as sombras de contato são aplicadas no fim do quadro, já com o HUD por cima, e o HUD era recortado pela profundidade dele: o retângulo inteiro de cada figura, com a sombra suave junto, ficava sem a luz que o cenário em volta recebia. Agora o mod marca no alfa da imagem o quanto o HUD cobre cada pixel e aplica a luz na proporção do cenário que aparece. O bloom também passou a sair só da cena (antes do HUD), sem brilho em volta dos ícones claros.
- **Removido o que foi descartado**: a luz do sol no volume (`[toon] sun_light`); o andar analógico da 0.13.1 (`[pad] analog_joystick`, `right_stick_partner` e as chaves `analog_*`); o controle anda pelas teclas de direção, como no jogo original. E o `[hud] style`: o visual novo (medalhões, letras, fita, cenoura e botões) é o único; sem o pacote da pasta `medalhao`, o HUD fica nas silhuetas HD. E as ferramentas dos estudos que já terminaram, só do `debug=1`: a medição do F5 (`fps_probe_N.bin`) e a sonda do pool, o `[debug] hud_probe` com o F10, o `icons_debug.bin`, a luz de frente do Ctrl+F2 e o F6/F7 do alcance por tipo de objeto (os objetos de lógica continuam com o alcance original). O F12, o F2/F3, o F8, o F9, o F11 e o Ctrl+F3 continuam.

## 0.14
- **Movimento suave a 60, 120, 144 fps ou na taxa do monitor** (`[video] fps`, padrão 0 = taxa do monitor, de 60 a 240; 31 a 360 = valor fixo; 30 = original). A lógica do jogo continua a 30 por segundo; o mod grava o desenho de cada tick e mostra quadros intermediários com cenário, câmera, personagens, objetos, sombras e efeitos 2D em posições interpoladas. A imagem fica 1 tick (~33 ms) atrás do jogo, como no [BBLIT Remaster](https://github.com/InLineR495/BBLIT-Remaster), de onde vêm a ideia e a regra de salto (`fps_jump`). Cortes de câmera, teletransportes e a tela dividida não são interpolados.
- **Correção**: com o "Brilho" do menu Vídeo acima do meio, cores claras das texturas "davam a volta" e viravam manchas escuras; agora ficam no máximo.
- **Diagnóstico** (`debug=1`): F2 pinta o que não está sendo interpolado, F3 volta aos 30 do jogo para comparar, F5 grava uma medição do desenho.
- **Problemas conhecidos**: ao girar a câmera rápido, um objeto que entra pela borda pode dar um pulinho de 1 tick; no rosto da Vovó e do Piu-Piu, a peça dos olhos sai mais clara que a cabeça (do próprio jogo).

## 0.13.1
- **Andar analógico como no PS1** (`[pad] analog_joystick=1`): inclinar pouco anda devagar, inclinar tudo corre, em qualquer direção. O mod oferece ao jogo um joystick do DirectInput que lê o controle XInput (o Windows 10/11 quase nunca lista um para o controle Xbox) e acerta o limite em que o jogo passa a correr, que era bem menor para a direita e para baixo.
- **O amigo no analógico direito**, como no PS1 (`[pad] right_stick_partner=1`; a câmera fica no LT/RT).
- **Brilho por gama** (`[postfx] brightness`, 100 = original): acima de 100 clareia os tons médios sem manchar as cores, abaixo escurece.
- Tudo desligado por padrão. Contribuição de [LeLordWHO](https://github.com/LeLordWHO) (PR #1), testada com controle Xbox no Windows 11.

## 0.13
- **HUD da fase em HD (opcional)**: o mod salva as texturas do HUD em `bin\hd\hud\fonte` e usa a versão 4× de `bin\hd\hud` gerada pelo `tools/hd_menu/make_pack.py`. As silhuetas do Pernalonga e do Taz são retraçadas em curvas (sem serrilhado, mantendo olhos, dedos e pernas); números, espelho, medalhas e setas passam pelo Real-ESRGAN; os degradês das barras são ampliados. Sem o pacote, continua o xBR (`hud_hd`).
- **Sombra suave** atrás das silhuetas e dos ícones do HUD, para destacá-los do cenário (`[hud] shadow=45`; 0 desliga).
- O `make_pack.py` gera também a folha `hud_comparacao.png` (original × HD) e passa a precisar do `opencv-python` e do `scikit-image`.
- Se o Brilho do menu Vídeo mudar, o mod exporta as texturas do HUD de novo e avisa no log para rodar o script outra vez.
- As barras de vida continuam com a animação do próprio jogo (ele já desce e sobe a barra aos poucos).

## 0.12.2
- **Correção**: com o controle conectado, as dicas não mostravam Ⓐ Ⓑ Ⓧ Ⓨ ("PARA AJUDA." sem o botão). O mod usava caracteres que não existem na fonte do jogo; agora usa os do PlayStation que existem (`0xac`–`0xaf`).
- **Ícones do controle redondos**, todos do mesmo tamanho e na altura das letras (o jogo desenha cada tipo de ícone num quadro de proporção diferente).
- **B volta ao menu anterior** nos menus da pausa, e a dica mostra Ⓑ. O View continua funcionando.
- **Seta do mouse some** enquanto o controle navega nos menus do início e volta quando o mouse se mexe.
- **Menus "nome ... valor" centralizados** (Opções > Som etc.), que em português ficavam deslocados para a esquerda (`center_menus`).
- **Correção**: com `object_distance` alto, o Piu-Piu deixava de aparecer onde o Pernalonga estava. Gatilhos e pontos invisíveis (objetos de lógica, sem modelo) voltam ao alcance original.
- **Problema conhecido**: possivelmente o Piu-Piu ainda pode desaparecer e reaparecer (bug conhecido).
- **Diagnóstico** (`debug=1`): F9 em 4 passos (alcance e LOD separados), F6/F7 para o alcance por tipo de objeto e cópia pequena da captura em `capturas\ultima.bmp`; `[debug] hud_probe` registra como o jogo desenha o HUD e os textos (preparação da 0.13).

## 0.12.1
- **Correção**: com o pacote HD dos menus instalado e `hd_textures=0`, o jogo fechava ao entrar na fase. O contador de imagens HD dos menus tinha o mesmo nome da lista de texturas HD e somava nela. A compilação agora avisa declarações repetidas (`-Wredundant-decls`).
- **F12 tira uma captura** da imagem do jogo na resolução da janela, sem perdas, em `bin\capturas\` (BMP), já com antisserrilhado e efeitos. Só com o jogo em foco.
- **Diagnóstico**: se o jogo fechar com erro, o log mostra o módulo, o deslocamento, os registradores e os endereços da pilha.
- README: link para o teaser no YouTube.

## 0.12
- **Menus em 16:9 de verdade**: as telas 2D (inicial, configuração, carregar e aberturas) ocupam a tela inteira sem esticar. Cada fundo do jogo é medido assim que o jogo carrega a imagem e vira uma tela 16:9 pronta (os anéis continuam até as bordas; nas aberturas, a cor lisa do fundo). Ao trocar de menu, a tela inteira aparece de uma vez, sem as laterais preenchendo depois (`menu_fill=3`, novo padrão).
- **Pacote HD dos menus (opcional)**: `tools/hd_menu/make_pack.py` gera a pasta `bin\hd` com os ícones, logos e fundos dos menus ampliados 4× pelo Real-ESRGAN (anime 6B, via onnxruntime) a partir dos arquivos do jogo. A tela inicial pode ficar no azul escuro da tela de configuração (recolorindo também o fundo desenhado nos ícones dela). O mod mistura cada ícone ao fundo pronto e mede o perfil dos anéis na própria imagem HD (`menu_hd=1`).
- Nomes dos ícones que se encostavam em português ("Carregar Jogo" e "Configuração") são desenhados um pouco mais estreitos, no mesmo lugar.
- Compilação com SSE2.

## 0.11
- **Controle nos menus do início**: tela inicial, Carregar jogo e Configuração funcionam com o controle (antes só com o mouse). Direcional ou analógico pula de item em item, A/Start confirma, B volta; ao escolher um jogo salvo, o foco vai para "Carregar" (`menu_navigation`).

## 0.10
- **Letras e HUD em HD**: fonte, números, ícones e desenhos da pausa redesenhados em 4× com xBR, gerados na hora a partir das texturas do jogo (`hd_textures`).
- **Botões do Xbox nas dicas**: com o controle conectado, o jogo mostra Ⓐ Ⓑ Ⓧ Ⓨ, LB, RB, BACK e Menu no lugar das teclas; ao desconectar, as teclas voltam na hora (`button_prompts`).
- **Menus 2D em tela cheia**: laterais com fundo desfocado (`menu_fill`) e textos na resolução do monitor (`hires_menu`).
- **Correção**: as telas Vídeo e Controles do menu mostravam só um item.
- **Correção**: com o "Brilho" do menu Vídeo diferente de quando a lista foi feita, a fonte HD e os ícones do controle não apareciam (as texturas eram reconhecidas pelas cores). Agora são reconhecidas pelo desenho, com qualquer ajuste de cor.
- **Correção**: texturas de personagens podiam herdar a marca HD de uma textura antiga com o mesmo número (o jogo reaproveita os números). Agora as marcas são esquecidas quando a textura é apagada ou reenviada, e cada atualização parcial confere o tamanho real.
- Texturas de efeitos e cenário que tinham entrado na lista HD por engano foram tiradas (só fonte e HUD).
- **Diagnóstico**: com `debug=1`, F8 finge controle desconectado/conectado; `debug=2` registra cada textura; `dump_textures` grava a assinatura usada pela lista.

## 0.9
- **LOD dos modelos**: personagens e objetos mantêm o modelo detalhado até 4× mais longe antes de trocar pelo simplificado (`lod_distance`).
- **Pós-processamento opcional** (`[postfx]`): bloom, nitidez adaptativa (CAS), saturação, contraste e vinheta, em shaders GLSL aplicados à imagem interna.
- **HUD alinhado no widescreen**: os ícones 3D (cenoura, moeda de ouro) voltam para junto dos contadores, no 4:3 central.
- **Compatibilidade**:
  - Antisserrilhado e efeitos tentam configurações mais leves se a placa recusar (memória, limites, falta de shaders).
  - Monitores 4K ficam sem supersampling.
  - Os objetos de vídeo são liberados ao trocar de configuração.
  - Mipmaps e anisotropia só são usados se a placa suportar.
- **`config.pc` ajustado em memória** logo depois que o jogo o lê: a resolução certa já vale na primeira execução, e o renderizador volta para OpenGL se o jogo tiver caído para Direct3D/software (`force_opengl`).
- **Pasta portátil**: o jogo passa a usar a pasta de onde está rodando (`config.pc` e saves na própria `bin`), mesmo que o registro aponte para outra instalação.
- **Diagnóstico**: com `debug=1`, F9 alterna entre as distâncias originais e as do mod, e F11 liga e desliga os efeitos.

## 0.8
- **Itens e personagens aparecem de mais longe**: o alcance de ativação dos objetos é multiplicado (`object_distance`, padrão 200%).
- **Widescreen sem objetos sumindo nas laterais**: os três testes de frustum da lista de visão foram corrigidos para a tela larga.
- **Reconhecimento estrito do executável** (CRC32 do `bblit2.exe` brasileiro). Em outras versões, o mod se desliga sozinho.
- **Funciona sem o jogo instalado**: se a chave do registro não existir, a DLL responde com a pasta do jogo.
- **Qualidade automática** (`auto_quality`): se o PC não segurar 30 fps durante o jogo, o antisserrilhado é reduzido.
- Monitores 5:4 ficam em 4:3, com faixas em cima e embaixo.

## 0.7 e anteriores
- Proxy `dinput.dll`: correções em memória, nenhum arquivo do jogo alterado.
- Tela cheia na resolução do monitor, sem trocar o modo de vídeo e sem exigir área de trabalho em 16 bits.
- Widescreen Hor+, com menus 2D em 4:3 ampliados e mouse mapeado.
- Antisserrilhado por FBO (MSAA 4× + supersampling 2×), mipmaps e filtro anisotrópico 16×.
- Distância de visão até 4×, com buffers do motor 4× maiores.
- Controle XInput somado ao teclado do jogo, com câmera no analógico direito e inversão configurável.
- Idioma e falas em português detectados pelo CD.
- Jogo continua rodando sem foco (Alt+Tab e outro monitor).
