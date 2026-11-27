# B4: remaster das texturas do cenário

Gera as versões novas das texturas do jogo, em 4x, mostra cada uma ao lado da original numa página no PC e guarda as
escolhas na receita (`receita.json`, texto). Desenho: `docs/superpowers/specs/2026-11-27-texturas-remaster-design.md`.

Nenhuma imagem do jogo vai para o repositório: as originais e as candidatas ficam em `trabalho\` e as escolhidas em
`C:\BBLIT2\bin\hd\cena\<assinatura>.bmp` (as duas pastas estão no `.gitignore`).

## No PC

Usa as IAs locais de `C:\IA` (Python com torch e diffusers, FLUX.2 klein e o anime 6B; veja `tools/ia`). Sem essa pasta, cai na venv antiga do B3 em `C:\BBLIT2\b2b`.

| Atalho | O que faz |
|---|---|
| `pc\instalar.bat` | uma vez: põe na venv o scipy, o scikit-image, o onnxruntime e o OpenCV |
| `pc\gerar.bat` | gera a Fiel e a klein do que falta (ou `--so h1,h2`) e grava os BMPs das escolhas; fecha o Steam e não roda com o jogo aberto; log em `logs\gerar_<data>.txt` |
| `pc\pagina.bat` | abre a página em `http://127.0.0.1:8765` |

Comandos (com o Python da venv): `cena.py extrair | folhas | gerar | pagina | aplicar`, com `--dump`, `--bin`,
`--trab`, `--receita`, `--so`.

## Teclas da página

`1` original · `2` Fiel · `3` klein · `4` klein + cor (escolhe e passa) · `←`/`→` anda · `R` nova semente ·
`A` semente anterior · `E` editar a descrição (Ctrl+Enter refaz) · `H` cores em hex no pedido · `P` pular ·
`Z` desfazer · `T` ver repetida 3x3.

## Ajustes

- `LISA` (`classifica.py`): desvio do RGB abaixo do qual a textura é de cor lisa e fica de fora.
- `largura` (`acabamento.juntar_emenda`): faixa da mistura das quatro passadas nas texturas que se repetem.
