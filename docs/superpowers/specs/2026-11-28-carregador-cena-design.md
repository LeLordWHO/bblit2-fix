# B6: carregador das texturas do cenário (desenho curto)

Aprovado pelo Night em 28/11 ("Pode", 10:51), com a tecla de comparação escolhida por ele.

## Para que

O Night escolheu, na página do B4, a versão de cada textura do cenário. São 634 BMPs em 4x em
`bin\hd\cena\<assinatura>.bmp`. O B6 faz o jogo usar esses BMPs, para ele ver o remaster jogando e julgar cada escolha
no lugar. A jogabilidade não muda.

## Objetivos

- Quando o jogo envia uma textura que tem BMP em `hd\cena`, vai o BMP no lugar dela, em todas as fases.
- **Ctrl+F12** alterna na hora entre as texturas novas e as originais, no mesmo lugar e ângulo. Uma travadinha de menos
  de um segundo na troca é aceitável (o Night aceitou).
- Chave `hd_scene` em `[video]` do `bblit2fix.ini`, ligada por padrão. Sem a pasta `hd\cena`, nada muda.

## Fora do B6

- Consertar emendas que aparecerem no jogo: depois, se o Night notar.
- Escolher ou trocar texturas de dentro do jogo: a escolha continua na página (com o jogo fechado).
- Tirar as originais dos arquivos do jogo para outros jogadores: é o B9.

## Antiobjetivos

- Textura errada ou faltando em alguma fase: a falha de qualquer BMP (ausente, inválido, tamanho errado) deixa a
  original, nunca um buraco.
- Mexer no que já funciona: as letras dos menus, o HUD e os ícones do controle seguem as regras de hoje e têm
  prioridade (as assinaturas delas já ficaram fora do B4).

## Abordagens

1. **Trocar no envio e reenviar na tecla (a escolhida).** O mod troca a textura quando o jogo a envia, guarda a original
   (1x, pequena) e, no Ctrl+F12, reenvia todas: a nova relida do disco ou a original da memória. Usa o mesmo caminho do
   HUD e das letras.
2. **Duas versões na placa, trocando qual o jogo usa.** Troca instantânea, mas o jogo mexe nas texturas depois de
   criá-las (pedaços, parâmetros, apagar); manter duas cópias em sintonia tem muito risco. Descartada.
3. **Sem tecla, só a chave no ini.** Mais simples, mas o Night teria de reabrir o jogo para comparar. Ele escolheu a
   tecla.

## Como fica

- **Índice:** ao abrir o jogo (com `hd_scene=1`), o mod lista os nomes `*.bmp` de `hd\cena` (16 dígitos hex) e guarda
  as assinaturas, sem ler os arquivos. Nome fora do padrão é ignorado.
- **No envio (`hd_replace`):** depois dos ícones, do HUD e das letras. Se a assinatura está no índice, lê o BMP de 32
  bits, confere que tem 4x o tamanho da original e envia como o HUD faz (borda espalhada, mipmaps). Sem arquivo,
  inválido ou fora do tamanho: fica a original, e o log avisa uma vez por assinatura.
- **Tabela por nome de textura:** para cada textura trocada, a assinatura, o tamanho, o formato e a cópia 1x da
  original. Sai da tabela quando o jogo reenvia ou apaga aquela textura. Não tem limite fixo. O limite de 512 das
  marcas HD de hoje também sobe para não cortar o cenário.
- **Ctrl+F12:** inverte o estado; no próximo quadro, no contexto do jogo, reenvia cada textura da tabela no estado novo
  e refaz os mipmaps. Texturas enviadas depois seguem o estado atual (desligado: vai a original, mas entra na tabela
  para a próxima troca). O log conta quantas foram trocadas e o tempo gasto. Com Ctrl apertado, o F12 não captura.
- **Pedaços:** um pedaço enviado por cima de uma textura nova continua indo em 4x pelo caminho de hoje (xBR); o log
  avisa, para ver se acontece no cenário.

## Restrições

- Nenhuma imagem do jogo no repositório.
- Commits no nome do Night e só locais; nada no PC dele enquanto ele joga; saves e `config.pc` conferidos depois dos
  testes.
- Revisão por outro Claude ao fim.

## Teste

- Automáticos nas partes de cálculo: ler o nome do arquivo como assinatura, o índice (achar e não achar), a conferência
  de 4x e a tabela por nome (pôr, tirar, reenvio).
- No PC: capturas antes e depois do Ctrl+F12 em Granwich, na asteca e numa terceira fase; o log sem avisos de tamanho;
  saves e `config.pc` iguais.

## Fica para quem constrói

Os nomes das funções, onde cada parte mora (arquivo novo para a parte pura, como os outros módulos), o formato do log e
como guardar a tabela.
