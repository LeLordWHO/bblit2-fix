"""Os modelos atrás de uma interface: o real (ESRGAN na placa, ou na CPU sem ela, e FLUX.2 klein na placa) só roda
no PC do Night; os testes usam o falso."""
import os, sys
import numpy as np
from PIL import Image

PAD = 8


class Gerador:
    def fiel(self, rgb, wrap):
        """rgb [h, w, 3] uint8 -> [4h, 4w, 3] uint8 (Real-ESRGAN anime 6B)"""
        raise NotImplementedError

    def klein(self, ref, pedido, semente, tam):
        """ref: Image RGB; tam: (largura, altura) -> Image RGB nesse tamanho"""
        raise NotImplementedError


class GeradorReal(Gerador):
    def __init__(self, cache_onnx, hf_home=None):
        self.cache, self.hf_home, self._sess, self._pipe = cache_onnx, hf_home, None, None

    def fiel(self, rgb, wrap):
        if self._sess is None:
            sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'hd_menu'))
            import make_pack
            os.makedirs(self.cache, exist_ok=True)
            self._sess = make_pack.get_session(self.cache)
        a = np.pad(rgb.astype(np.float32) / 255.0, ((PAD, PAD), (PAD, PAD), (0, 0)), mode='wrap' if wrap else 'reflect')
        y = self._sess.run(None, {'input': a.transpose(2, 0, 1)[None]})[0][0].transpose(1, 2, 0)
        y = y[PAD * 4:-PAD * 4, PAD * 4:-PAD * 4]
        return (np.clip(y, 0, 1) * 255 + .5).astype(np.uint8)

    def klein(self, ref, pedido, semente, tam):
        import torch
        if self._pipe is None:
            if self.hf_home:
                os.environ['HF_HOME'] = self.hf_home
            from diffusers import Flux2KleinPipeline
            self._pipe = Flux2KleinPipeline.from_pretrained('black-forest-labs/FLUX.2-klein-4B', torch_dtype=torch.bfloat16)
            self._pipe.enable_model_cpu_offload()
            self._pipe.set_progress_bar_config(disable=True)
        g = torch.Generator('cuda').manual_seed(int(semente))
        w, h = tam
        return self._pipe(image=ref.convert('RGB').resize((w, h), Image.LANCZOS), prompt=pedido, height=h, width=w,
                          guidance_scale=1.0, num_inference_steps=4, generator=g).images[0]


class GeradorFalso(Gerador):
    def __init__(self):
        self.chamadas = {'fiel': 0, 'klein': 0}
        self.pedidos = []

    def fiel(self, rgb, wrap):
        self.chamadas['fiel'] += 1
        return np.repeat(np.repeat(rgb, 4, axis=0), 4, axis=1)

    def klein(self, ref, pedido, semente, tam):
        self.chamadas['klein'] += 1
        self.pedidos.append((pedido, semente, tuple(tam)))
        a = np.asarray(ref.convert('RGB').resize(tam, Image.BILINEAR)).astype(int)
        r = np.random.default_rng(semente).integers(-6, 7, a.shape)
        return Image.fromarray(np.clip(a + r, 0, 255).astype(np.uint8))
