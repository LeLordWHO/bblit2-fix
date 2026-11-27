"""Redesenha uma imagem com o FLUX.2 klein 4B, na placa de vídeo: mantém a composição da imagem e segue a descrição.

Uso: redesenhar.bat imagem.png "descrição em inglês" [semente]
     (ou arraste a imagem em cima do redesenhar.bat; ele pergunta a descrição)
Grava <nome>_klein_<semente>.png ao lado. A mesma imagem, descrição e semente dão sempre o mesmo resultado; sem
semente, uma é sorteada e mostrada. O maior lado sai com 1024 pixels. O modelo fica em %HF_HOME%
(C:\\IA\\modelos\\huggingface) e o primeiro uso de cada vez carrega uns 16 GB: feche jogos e a Steam antes.
"""
import os
import random
import sys
from PIL import Image

MODELO = 'black-forest-labs/FLUX.2-klein-4B'


def tamanho(w, h, lado=1024):
    """(largura, altura) com o maior lado = lado e os dois múltiplos de 16 (o modelo trabalha em blocos de 16)"""
    k = lado / max(w, h)
    return tuple(max(16, int(round(v * k / 16)) * 16) for v in (w, h))


def saida(caminho, semente):
    return '%s_klein_%d.png' % (os.path.splitext(caminho)[0], semente)


def abrir_pipe():
    import torch
    from diffusers import Flux2KleinPipeline
    pipe = Flux2KleinPipeline.from_pretrained(MODELO, torch_dtype=torch.bfloat16)
    pipe.enable_model_cpu_offload()                          # cabe nos 12 GB da RTX 3080
    return pipe


def gerador_torch(semente):
    import torch
    return torch.Generator('cuda').manual_seed(int(semente))


def main(argv, pipe=None, gerador=None):
    if len(argv) < 2 or not argv[1].strip():
        print(__doc__)
        print('Uso: redesenhar.bat imagem.png "descrição" [semente]')
        return 2
    caminho, descricao = argv[0], argv[1].strip()
    semente = int(argv[2]) if len(argv) > 2 else random.randint(0, 2 ** 31 - 1)
    with Image.open(caminho) as im:
        ref = im.convert('RGB')
    w, h = tamanho(*ref.size)
    if pipe is None:
        print('carregando o FLUX.2 klein (da primeira vez demora)...', flush=True)
        pipe = abrir_pipe()
    gerador = gerador or gerador_torch
    r = pipe(image=ref.resize((w, h), Image.LANCZOS), prompt=descricao, height=h, width=w,
             guidance_scale=1.0, num_inference_steps=4, generator=gerador(semente)).images[0]
    r.save(saida(caminho, semente))
    print('ok   %s -> %s (semente %d)' % (caminho, saida(caminho, semente), semente))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
