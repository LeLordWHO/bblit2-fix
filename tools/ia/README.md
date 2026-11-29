# Pasta das IAs locais (`C:\IA`)

As IAs que as ferramentas do remaster usam ficam numa pasta própria, fora do jogo: `C:\IA`. Aqui no repositório
fica só o que monta essa pasta e os atalhos; modelos e bibliotecas nunca vêm para cá.

- `montar_ia.bat`: monta `C:\IA` uma vez (move os modelos de `C:\BBLIT2\b2b`, recria o Python com as mesmas
  bibliotecas, copia as ferramentas e o `LEIA-ME.txt`) e confere tudo no fim (`montar_ia.txt` ao lado dele).
- `caminhos.bat`: vai para `C:\IA`; os outros `.bat` o chamam para achar o Python (`PY`), o uv (`UV`), os modelos do
  Hugging Face (`HF_HOME`) e os ampliadores (`IA_AMPLIADORES`).
- `LEIA-ME.txt`: vai para `C:\IA`; explica cada IA e como usar.
- `ferramentas/`: `ampliar` (Real-ESRGAN anime 6B), `redesenhar` (FLUX.2 klein 4B) e `testar`. O `ampliar` roda na placa
  de vídeo com o `esrgan_torch.py` (vem de `tools/hd_menu`; o `montar_ia.bat` o copia e baixa o `.pth` do modelo) e,
  sem ela, no processador com o `anime6b.onnx`.

Testes: `cd tools/ia && python3 -m pytest -q` (com modelos falsos).
