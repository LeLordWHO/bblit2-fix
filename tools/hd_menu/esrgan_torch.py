"""Real-ESRGAN anime 6B (RRDBNet) no PyTorch, para ampliar na placa de vídeo (CUDA).

É o mesmo modelo do anime6b.onnx (o build_onnx.py converte o mesmo .pth), com a mesma interface da sessão do
onnxruntime: run(None, {'input': x}) -> [y], x (1, 3, h, w) e y (1, 3, 4h, 4w) em float32, 0..1. Quem chama
(make_pack.get_session e o ampliar.py da pasta C:\\IA) pede sessao_gpu() e, quando ela devolve None (sem PyTorch com
CUDA, sem o .pth ou se a placa falhar), segue com o ONNX no processador, como antes.
O PyTorch só é importado quando usado: o make_pack.py continua rodando sem ele.
"""
import os

PTH = 'RealESRGAN_x4plus_anime_6B.pth'
MODEL_URL = 'https://github.com/xinntao/Real-ESRGAN/releases/download/v0.2.2.4/' + PTH


def cuda_ok():
    try:
        import torch
        return torch.cuda.is_available()
    except Exception:                                            # noqa: BLE001 — sem PyTorch: fica no processador
        return False


def baixar_pth(destino):
    import urllib.request
    print('baixando o modelo do Real-ESRGAN...', flush=True)
    tmp = destino + '.parcial'
    urllib.request.urlretrieve(MODEL_URL, tmp)
    os.replace(tmp, destino)


def montar(sd):
    """state dict do RRDBNet -> rede (tamanhos tirados dos próprios pesos, como no build_onnx.py)"""
    import torch
    from torch import nn
    from torch.nn import functional as F

    def c(a, b):
        return nn.Conv2d(a, b, 3, 1, 1)

    def lr(x):
        return F.leaky_relu(x, 0.2)

    class RDB(nn.Module):
        def __init__(self, f, g):
            super().__init__()
            self.conv1, self.conv2, self.conv3 = c(f, g), c(f + g, g), c(f + 2 * g, g)
            self.conv4, self.conv5 = c(f + 3 * g, g), c(f + 4 * g, f)

        def forward(self, x):
            x1 = lr(self.conv1(x))
            x2 = lr(self.conv2(torch.cat((x, x1), 1)))
            x3 = lr(self.conv3(torch.cat((x, x1, x2), 1)))
            x4 = lr(self.conv4(torch.cat((x, x1, x2, x3), 1)))
            return self.conv5(torch.cat((x, x1, x2, x3, x4), 1)) * 0.2 + x

    class RRDB(nn.Module):
        def __init__(self, f, g):
            super().__init__()
            self.rdb1, self.rdb2, self.rdb3 = RDB(f, g), RDB(f, g), RDB(f, g)

        def forward(self, x):
            return self.rdb3(self.rdb2(self.rdb1(x))) * 0.2 + x

    class RRDBNet(nn.Module):
        def __init__(self, f, g, blocos, ent, sai):
            super().__init__()
            self.conv_first = c(ent, f)
            self.body = nn.Sequential(*[RRDB(f, g) for _ in range(blocos)])
            self.conv_body, self.conv_up1, self.conv_up2, self.conv_hr = c(f, f), c(f, f), c(f, f), c(f, f)
            self.conv_last = c(f, sai)

        def forward(self, x):
            f = self.conv_first(x)
            f = f + self.conv_body(self.body(f))
            f = lr(self.conv_up1(F.interpolate(f, scale_factor=2, mode='nearest')))
            f = lr(self.conv_up2(F.interpolate(f, scale_factor=2, mode='nearest')))
            return self.conv_last(lr(self.conv_hr(f)))

    w = sd['conv_first.weight']
    blocos = 1 + max(int(k.split('.')[1]) for k in sd if k.startswith('body.'))
    rede = RRDBNet(w.shape[0], sd['body.0.rdb1.conv1.weight'].shape[0], blocos, w.shape[1],
                   sd['conv_last.weight'].shape[0])
    rede.load_state_dict({k: v.float() for k, v in sd.items()}, strict=True)
    return rede.eval()


class SessaoTorch:
    """faz o papel da onnxruntime.InferenceSession do anime6b.onnx, rodando no PyTorch"""

    def __init__(self, pth, dispositivo='cuda'):
        import torch
        sd = torch.load(pth, map_location='cpu', weights_only=True)
        sd = sd.get('params_ema', sd.get('params', sd))
        self.disp = torch.device(dispositivo)
        self.rede = montar(sd).to(self.disp)
        self.nome = ('placa de vídeo (%s)' % torch.cuda.get_device_name(self.disp) if self.disp.type == 'cuda'
                     else 'PyTorch no processador')

    def run(self, _saidas, entradas):
        import numpy as np
        import torch
        # contas em float32 de verdade (sem TF32 nas placas RTX): o resultado fica igual ao do ONNX no processador.
        # As chaves voltam como estavam, porque o FLUX.2 klein roda no mesmo processo do gerador do B4.
        antes = torch.backends.cudnn.allow_tf32, torch.backends.cuda.matmul.allow_tf32
        torch.backends.cudnn.allow_tf32 = torch.backends.cuda.matmul.allow_tf32 = False
        try:
            with torch.inference_mode():
                x = torch.from_numpy(np.ascontiguousarray(entradas['input'], dtype=np.float32)).to(self.disp)
                return [self.rede(x).float().cpu().numpy()]
        finally:
            torch.backends.cudnn.allow_tf32, torch.backends.cuda.matmul.allow_tf32 = antes


def sessao_gpu(pasta, baixar=False, dispositivo='cuda'):
    """SessaoTorch na placa de vídeo com o .pth de `pasta`, ou None (quem chama usa o ONNX no processador).
    baixar: busca o .pth no GitHub do Real-ESRGAN se ele não estiver lá (o make_pack.py já fazia isso)."""
    if not cuda_ok():
        return None
    pth = os.path.join(pasta, PTH)
    if not os.path.exists(pth):
        if not baixar:
            return None
        try:
            baixar_pth(pth)
        except Exception as ex:                                  # noqa: BLE001 — sem internet: fica no processador
            print('ampliador: não deu para baixar o modelo (%s); usando o processador' % ex, flush=True)
            return None
    try:
        return SessaoTorch(pth, dispositivo)
    except Exception as ex:                                      # noqa: BLE001 — placa sem memória, driver etc.
        print('ampliador: a placa de vídeo falhou (%s); usando o processador' % ex, flush=True)
        return None
