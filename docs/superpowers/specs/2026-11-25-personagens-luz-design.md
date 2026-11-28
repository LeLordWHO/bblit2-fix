# Projeto A: personagens e luz (contorno, volume e sombras de contato)

Design aprovado em: (aguardando o Night)
Etapas no quadro "Próximos passos do BBLIT2 Fix": A3 contorno, A4 volume, A5 sombras de contato, A6 testes e v0.15.

## Intenção

O jogo continua com a mesma cara, só fica mais rico. Os personagens e os objetos ganham o traço de desenho animado, que os separa do fundo pintado. Também ganham volume (sombreado suave e brilho na borda), e os cantos do cenário e a base dos objetos ganham sombras de contato. Nada pode quebrar o cenário nem sair com a cor errada; cada efeito é regulável e desligável.

O Night gosta do jogo como ele é. O objetivo é um acabamento moderno sobre a arte original, não uma arte nova.

## Objetivos

- **Contorno** em todos os objetos: personagens, inimigos, coadjuvantes, caixas, itens, plantas e plataformas, que são tudo o que o jogo desenha como peça de malha. O cenário fica sem traço, como o fundo pintado dos desenhos animados.
- **Volume** nos mesmos objetos: lado oposto à luz um pouco mais escuro e um brilho na borda.
- **Sombras de contato** no cenário e nos objetos: cantos, junções e bases levemente mais escuros.
- **Opções no `bblit2fix.ini`**: força de cada efeito e desligamento, sem reiniciar nada além do jogo.
- **Funciona com qualquer `fps`**, inclusive `fps=30`, e com os quadros interpolados do 60 fps, sem tremer entre um quadro e outro.

## Fora do escopo

- Modelos 3D novos, luzes novas nas fases ou sombras projetadas de verdade.
- Traço no cenário ou em coisas transparentes (cachoeira, efeitos, brilhos).
- Exceções por personagem.
- Texturas (isso é o Projeto B).

## O que não pode acontecer (anti-objetivos)

- Traço ou sombra por cima do HUD, de menus, de textos ou dos ícones do controle.
- Linhas em cada junta dos personagens, por exemplo nos ombros e cotovelos.
- Efeito que pisca, treme ou se atrasa visivelmente em relação ao personagem.
- Mudança na jogabilidade ou na lógica do jogo, que continua como na 0.13/0.14.
- Cores erradas, inclusive com o "Brilho" do menu Vídeo.
- Queda de quadros perceptível. A referência é a RTX 3080 Ti do Night a 144 Hz com MSAA 4× e supersampling 2×; o `auto_quality` continua valendo.

## O que a medição A1 e o código do jogo mostraram

- **O 3D sai num único despejo por textura** (`0x4241f6..0x4242e7`). Primeiro vem a passada opaca, sem mistura nem teste de alfa, cujo `glBegin` volta em `0x42427c`. Depois vem a passada com transparência, que volta em `0x424944`. O jogo desenha só triângulos (`GL_TRIANGLES`), com `glVertex3fv` apontando para o pool.
- **Profundidade:** o teste de profundidade é ligado uma vez na inicialização (`0x4228da`, `GL_LEQUAL`) e nunca desligado. O descarte de faces fica desligado (`0x422977`). A projeção é `glOrtho(-W/2, W/2, -H/2, H/2, 0, 65536)`, e o z de cada vértice é a distância de vista, negativa e linear. Os sprites e o HUD saem com z = 0, ou seja, profundidade 0, na frente de tudo.
- **Origem de cada ponto:** todo vértice 3D tem marca de origem, sem nenhum sem marca nas fotos do A1.
  - O cenário vem dos blocos (`0x405470`).
  - Os objetos vêm das peças de malha pela chamada `0x469b16`: cerca de 100 peças por quadro, entre personagens, NPCs, caixas, cenouras, arbustos, plataformas e a cachoeira.
  - Um grupo pequeno vem por `0x464721`: 4 a 7 peças com 12 a 26 vértices por quadro, provavelmente as sombras redondas.
  - `0x463f62` e `0x469ad5` não apareceram nas cenas medidas.
- **Pontos compartilhados:** cerca de 80% dos pontos do pool são usados por dois ou mais triângulos. As arestas compartilhadas aparecem em sentidos opostos em cerca de 80% dos casos, então as peças formam superfícies e dá para calcular normais suaves. Os outros 20% têm o sentido trocado, por isso as normais precisam ser orientadas para a câmera.
- **Framebuffer do mod:** RGBA8 com MSAA, profundidade de 24 bits e stencil de 8. Já existem shaders para o pós-processamento, e a gravação de cada tick (60 fps) já dá a lista completa de comandos do quadro, com a origem de cada vértice.

## Abordagens (escolhidas pelo Claude, o Night delegou a técnica)

| Efeito | Escolhida | Descartada e por quê |
|---|---|---|
| Contorno | Traço em tela, a partir de uma máscara "é objeto" e da profundidade do quadro | Casca invertida: traço em cada junta das peças e espessura que muda com a distância |
| Volume | Luz por vértice, mudando a cor que o jogo manda, com normais suaves das peças | Luz por pixel com shader: obrigaria a refazer textura, neblina e transparência do jogo |
| Sombras de contato | Oclusão de ambiente em tela, em meia resolução, a partir da profundidade | Sombras pintadas por fase: trabalho manual, fora de questão |

## Como funciona

### Pré-passe (base do contorno e das sombras de contato)

No fim de cada quadro que vai para a tela, seja o do jogo ou um interpolado, o mod redesenha num alvo próprio, sem MSAA, os triângulos 3D daquele quadro, nas posições exatamente desenhadas. O alvo usa a resolução de saída ou a interna, conforme o custo e o acerto nas bordas medidos na A3. Dois dados saem desse redesenho:

- **Máscara:** marca se cada pixel é objeto (peça de malha, exceto `0x464721`) ou cenário.
- **Profundidade:** a distância de vista de cada pixel.

Ficam de fora os triângulos da passada com transparência que usam mistura de cores, como a cachoeira e os efeitos, e os de z = 0. Os recortes com teste de alfa, como folhas de arbusto, entram com o teste de alfa da própria textura.

A lista vem da gravação do 60 fps. Com qualquer efeito do Projeto A ligado, a gravação fica ativa mesmo com `fps=30`.

### Contorno

Um passe de borda lê a máscara e a profundidade. Um pixel de objeto vira traço quando um vizinho, dentro da espessura escolhida:

- é cenário mais distante, o que dá o contorno externo; ou
- é objeto com um salto de profundidade relativo acima de um limite, o que dá a linha interna, como a do braço na frente do corpo.

Junções sem salto de profundidade, como ombros e cotovelos, não geram traço. A cor é um quase preto quente, com bordas suavizadas.

### Composição sem cobrir HUD e menus

O traço e as sombras de contato são compostos no framebuffer do jogo com o teste de profundidade ligado, usando a profundidade do pré-passe. Onde o jogo desenhou algo mais perto (HUD, menus e sprites com z = 0, efeitos transparentes), o efeito não aparece.

O que o próprio mod desenha por cima precisa vir depois da composição, ou escrever profundidade: o HUD HD com sombra, os ícones do controle e as letras dos menus em alta resolução. O construtor confere a ordem.

### Volume

- **Normais por ponto** (revisto na A4): as faces de cada peça são postas no mesmo sentido pelas arestas comuns (corrige os ~20% de arestas com o sentido trocado) e somadas por ponto com peso de área, no espaço de vista (X·D, Y·D, z). Cada canto de triângulo recebe essa média do lado da sua face que a câmera vê. Orientar cada triângulo para a câmera antes da soma, como estava aqui, apagava o brilho justamente no contorno: as faces de trás viradas anulam o lado da normal.
- **Cor** (revisto depois do primeiro teste do Night): antes de ir para o OpenGL, a cor do vértice é multiplicada por um sombreado suave, com a luz fixa em relação à câmera, de cima e da esquerda, uns 45°. Ela ganha um brilho na borda só do lado da sombra, onde a normal fica de lado para a câmera. A primeira luz, quase de frente, deixava tudo o que se vê do lado claro: na medição, a cor média ficou ×1,06 com 40/30 e o efeito não aparecia.
- **Quadros interpolados:** as normais vêm dos triângulos do instantâneo, ligadas às mesmas chaves da interpolação.
- **Quadro do próprio jogo** (decidido na A4): quando é mostrado (fps=30, tela dividida), sai de novo pela repetição do instantâneo no fim do quadro, com as normais do próprio quadro; sem atraso.
- **Pontos sem normal:** objeto que acabou de aparecer fica com a cor original até ter normal, e nunca fica preto.

### Sombras de contato

- **Cálculo:** oclusão de ambiente em tela, em meia resolução, a partir da profundidade do pré-passe. O raio é dado em unidades do mundo, convertido pela distância de cada pixel.
- **Acabamento:** um desfoque que respeita as bordas, e só escurecimento, nunca clareamento.
- **Onde vale:** no cenário e nos objetos. O céu, onde não há profundidade, fica de fora.

## Configuração (`bblit2fix.ini`, seção nova `[toon]`)

| Chave | Padrão proposto | Faixa |
|---|---|---|
| `outline` | 1 | 0 desliga, 1 liga |
| `outline_width` | 2 | 1 a 6 pixels na tela |
| `outline_strength` | 85 | 0 a 100, opacidade do traço |
| `volume` | 60 | 0 a 100, força do sombreado |
| `rim` | 30 | 0 a 100, força do brilho na borda |
| `contact_shadows` | 60 | 0 a 100, força das sombras de contato |
| `contact_radius` | 120 | 10 a 400, tamanho das sombras de contato em unidades do jogo (chave criada na A5) |

Os padrões são proposta do Claude e serão ajustados pelo Night na A6.

Com `debug=1`, uma tecla de diagnóstico mostra a máscara, a profundidade e o resultado de cada efeito separado. A tecla fica a cargo do construtor, entre as que estão livres.

## Etapas

Cada etapa termina com uma build no PC do Night e um roteiro curto de teste.

1. **A3 Contorno:**
   - gravação ativa também com `fps=30` quando o Projeto A está ligado;
   - pré-passe e passe de borda;
   - composição com teste de profundidade;
   - opções `outline*` e diagnóstico;
   - testes automáticos da regra de borda: função pura sobre pequenas grades de máscara e profundidade.
2. **A4 Volume:**
   - normais orientadas para a câmera;
   - sombreado e brilho;
   - opções `volume` e `rim`;
   - medição do atraso no quadro do jogo;
   - testes automáticos das normais (triângulos para normais por ponto) e da conta da cor.
3. **A5 Sombras de contato:**
   - oclusão em meia resolução, desfoque e composição;
   - opção `contact_shadows`;
   - testes automáticos da conversão de profundidade e do raio por distância.
4. **A6 Testes do Night e v0.15:**
   - fases variadas;
   - casos especiais: pausa, FMV, carregamento, tornado do Taz, tela dividida, Alt+Tab e `fps=30`;
   - ajuste dos padrões;
   - README e CHANGELOG.

## Como verificar

- **Quebra do cenário:** em cada etapa, fotos com F12 nas mesmas cenas do A1, com o efeito ligado e desligado.
- **HUD e menus:** com o HUD na tela e na pausa, nada de traço ou sombra por cima.
- **Movimento:** a 144 Hz, girando a câmera e com o Taz em tornado, sem tremor nem atraso do traço.
- **Desempenho:** o log registra o tempo dos passes novos e quantos quadros o `auto_quality` precisou ajustar.

## Riscos conhecidos

- **Profundidade dos efeitos transparentes:** se o jogo escrever profundidade nos efeitos transparentes, o traço atrás deles some. Isso é aceitável, mas precisa ser conferido.
- **Recortes com teste de alfa:** o teste de alfa no pré-passe exige ligar a textura e o teste de alfa por lote, como faz o jogo.
- **Ordem das camadas do mod:** a ordem entre a composição e as camadas que o próprio mod desenha (HUD HD, ícones, letras) precisa ser verificada.
- **Tela dividida:** um pré-passe por viewport.

## Deixado para o construtor

- A tecla de diagnóstico.
- O formato e a resolução dos alvos do pré-passe (de saída ou interna).
- O limite do salto de profundidade e o tamanho do raio das sombras, partindo de valores medidos nas cenas do A1.
- A organização do código (módulo `toon.c` com as funções puras testáveis, como `coloradj.c`).
- Se a gravação com `fps=30` exige ajustes no caminho do 60 fps.
