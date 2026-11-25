# Menus e ícones da "Opção 1" — design

## Intenção

O Night quer os menus e os ícones com a cara da imagem "Opção 1: remaster 2D vibrante (estilo animação moderna)", combinando com o HUD novo da A6:

- letras grossas e arredondadas com contorno escuro;
- o item escolhido em amarelo-alaranjado com brilho e os outros em azul-claro;
- uma fita atrás do título da pausa ("PAUSA JOGADOR 1");
- uma cenoura como cursor no item escolhido;
- botões A e B redondos e coloridos nas dicas de baixo;
- números do HUD (claquete, cenoura, moeda) no mesmo estilo;
- ícones 3D com pintura nova.

## O que o Night decidiu

- **Letras:** fonte nova em **todos** os menus. Caminho: **redesenhar as texturas das letras**. O mod não escreve o texto sozinho.
- **Ícones do HUD:** claquete, cenoura e moeda **continuam 3D** (girando), só com a textura nova.
- **HUD:** a barra fica com 6 partes (revisão 2 da A6, já feita).

## Como o jogo desenha o texto (pesquisa)

- Cada letra é **uma textura de 16x16**, branca com sombra escura embaixo à direita. O jogo pinta pela cor do vértice: amarelo no item escolhido, azul nos outros e branco no título.
- O despejo de texturas tem 126 letras e símbolos:
  - 0–9, A–Z e pontuação;
  - um segundo conjunto maior de H–Z;
  - letras acentuadas (Á, Â, Ã, Ç, É, Ê, Í, Ó, Ô, Õ, Ú, Ü e outras);
  - « » [ ] e setas.
- Todas já estão na lista de texturas HD do mod (`k_hd_builtin`, hoje ampliadas com xBR).
- O A–G do conjunto maior não apareceu no despejo antigo. Um despejo novo, passando pelos menus, fecha a lista.
- As dicas de botão já são texturas do mesmo jeito. O mod as redesenha como ícones do Xbox (`pad_prompts=2`).
- Os números amarelos do HUD são outras 11 texturas de 32x32 (0–9 e %), já pintadas de amarelo.

## Abordagens

1. **Redesenhar as texturas das letras (escolhida).**
   - O pacote gera cada letra numa fonte livre: Lilita One, licença OFL, baixada do repositório do Google Fonts como o modelo do ESRGAN.
   - Cada letra sai branca, com degradê de cima para baixo, contorno escuro e sombra. Fica no mesmo lugar, na mesma altura e na mesma largura da original, porque o espaçamento é o do jogo.
   - O mod carrega essas imagens no lugar do xBR, pelo mesmo caminho do pacote do HUD.
   - Vale em todos os menus sem mexer em posição.
2. **O mod escreve o texto.** Mais fiel à imagem, mas cada menu teria de ser tratado à parte. Descartada pelo Night.

## Partes

1. **Letras:** como na abordagem 1. Altura das maiúsculas e linha de base iguais às da letra original; largura limitada à da original. Assim nada encosta nem se sobrepõe.
2. **Cores do texto:**
   - O mod troca a cor do vértice das letras por um pequeno mapa: azul-escuro vira azul-claro (#7EC8F2), e o amarelo vira amarelo-alaranjado (#FFC43A).
   - O branco do título continua branco.
   - O contorno escuro da letra fica escuro em qualquer cor.
3. **Números do HUD:** as 11 texturas amarelas (0–9 e %) redesenhadas na mesma fonte, em amarelo com degradê e contorno escuro.
4. **Fita do título da pausa:**
   - O mod reconhece o texto "PAUSA JOGADOR" na função de texto do jogo (0x466ce0, já usada pelo `hud_probe`).
   - Desenha uma fita creme com pontas dobradas atrás das letras, do tamanho do texto.
5. **Cursor de cenoura:** a cenoura aparece à esquerda do item escolhido, que é a linha amarela, nos menus de lista (pausa e opções). A cor e a posição das letras dizem qual é o item.
6. **Botões A/B:** os ícones que o mod já desenha passam a ser redondos e coloridos, com brilho: A verde, B vermelho, X azul, Y amarelo. LB, RB, BACK e START viram pílulas escuras.
7. **Ícones 3D:** as texturas da claquete (listras), da cenoura (corpo e folhas) e da moeda são redesenhadas mais nítidas, no mesmo formato e na mesma disposição de UV. O modelo e o giro não mudam.

## Testes

- **Python:** cada letra gerada fica dentro da caixa da original (largura, altura e linha de base), com contorno escuro e miolo claro. Os números e os botões têm o tamanho certo e o fundo transparente.
- **C:** o mapa de cores e o reconhecimento do título como funções puras.
- **No jogo** (com teclas simuladas no teclado do DirectInput, só com debug=1, para dar para abrir a pausa pelo computador remoto):
  - tela inicial, pausa, opções e inventário;
  - capturas comparando antes e depois.

## Riscos

- **Letras faltando:** se alguma não estiver no despejo, ela fica com o xBR de antes. A mistura fica visível só naquela letra.
- **Cores:** mudar a cor do vértice afeta qualquer texto com aquela cor exata. O mapa só cobre as cores dos menus.
- **Cursor de cenoura:** depende de achar a linha amarela. Se a pausa tiver outro texto amarelo (as dicas de baixo são amarelas), a cenoura só entra quando a linha amarela estiver centralizada, entre as linhas azuis.

## Etapas

- **M1:** letras + cores + números (o que mais muda a cara).
- **M2:** fita do título + cursor de cenoura + botões A/B.
- **M3:** texturas dos ícones 3D.

Cada etapa é testada no jogo antes da próxima.
