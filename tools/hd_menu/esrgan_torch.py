"""Real-ESRGAN anime 6B (RRDBNet) no PyTorch, para ampliar na placa de vídeo (CUDA).

É o mesmo modelo do anime6b.onnx (o build_onnx.py converte o mesmo .pth), com a mesma interface da sessão do
onnxruntime: run(None, {'input': x}) -> [y], x (1, 3, h, w) e y (1, 3, 4h, 4w) em float32, 0..1. Quem chama
(make_pack.get_session e o ampliar.py da pasta C:\\IA) pede sessao_gpu() e, quando ela devolve None (sem PyTorch com
CUDA, sem o .pth ou se a placa falhar), segue com o ONNX no processador, como antes. A sessão da placa vai dentro de
uma SessaoComReserva: se ela falhar no meio (falta de memória, driver), o bloco é refeito no processador.
O PyTorch só é importado quando usado: o make_pack.py continua rodando sem ele.
"""
import contextlib
import os

PTH = 'RealESRGAN_x4plus_anime_6B.pth'
MODEL_URL = 'https://github.com/xinntao/Real-ESRGAN/releases/download/v0.2.2.4/' + PTH


def cuda_ok():
    try:
        import torch
        return torch.cuda.is_available()
    except Exception:                                            # noqa: BLE001 — sem PyTorch: fica no processador
        return False


class ModeloRuim(Exception):
    """o .pth não abriu (download cortado, arquivo corrompido)"""


def baixar_pth(destino):
    """baixa num .parcial e só então troca de nome: um download cortado nunca vira um .pth incompleto"""
    import urllib.request
    print('baixando o modelo do Real-ESRGAN...', flush=True)
    tmp = destino + '.parcial'
    try:
        urllib.request.urlretrieve(MODEL_URL, tmp)
        os.replace(tmp, destino)
    except BaseException:
        with contextlib.suppress(OSError):
            os.remove(tmp)
        raise


@contextlib.contextmanager
def _float32_cheio(torch):
    """contas em float32 de verdade (sem TF32 nas placas RTX), para o resultado ficar igual ao do ONNX no processador.
    As chaves voltam como estavam, porque o FLUX.2 klein roda no mesmo processo do gerador do B4. Usa as chaves novas
    (fp32_precision) quando existem: com elas misturadas, só ler o allow_tf32 antigo já lança erro."""
    conv = getattr(torch.backends.cudnn, 'conv', None)
    if hasattr(conv, 'fp32_precision') and hasattr(torch.backends.cuda.matmul, 'fp32_precision'):
        chaves, valor = [(conv, 'fp32_precision'), (torch.backends.cuda.matmul, 'fp32_precision')], 'ieee'
    else:
        chaves, valor = [(torch.backends.cudnn, 'allow_tf32'), (torch.backends.cuda.matmul, 'allow_tf32')], False
    antes = [getattr(o, a) for o, a in chaves]
    for o, a in chaves:
        setattr(o, a, valor)
    try:
        yield
    finally:
        for (o, a), v in zip(chaves, antes):
            setattr(o, a, v)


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
        try:
            sd = torch.load(pth, map_location='cpu', weights_only=True)
            rede = montar(sd.get('params_ema', sd.get('params', sd)))
        except Exception as ex:                                  # noqa: BLE001
            raise ModeloRuim('%s: %s' % (os.path.basename(pth), ex)) from ex
        self.disp = torch.device(dispositivo)
        self.rede = rede.to(self.disp)
        self.nome = ('placa de vídeo (%s)' % torch.cuda.get_device_name(self.disp) if self.disp.type == 'cuda'
                     else 'PyTorch no processador')

    def run(self, _saidas, entradas):
        import numpy as np
        import torch
        with _float32_cheio(torch), torch.inference_mode():
            x = torch.from_numpy(np.ascontiguousarray(entradas['input'], dtype=np.float32)).to(self.disp)
            return [self.rede(x).float().cpu().numpy()]


def _liberar_placa():
    with contextlib.suppress(Exception):
        import torch
        torch.cuda.empty_cache()


class SessaoComReserva:
    """a sessão da placa com o processador de reserva: se a placa falhar no meio, avisa uma vez, abre o ONNX no
    processador (só então) e refaz o bloco nele; dali em diante, tudo segue no processador"""

    def __init__(self, placa, abrir_cpu):
        self.placa, self.abrir_cpu, self.cpu = placa, abrir_cpu, None

    @property
    def nome(self):
        return 'processador' if self.cpu is not None else self.placa.nome

    def run(self, saidas, entradas):
        if self.cpu is None:
            try:
                return self.placa.run(saidas, entradas)
            except Exception as ex:                              # noqa: BLE001 — falta de memória, driver etc.
                print('ampliador: a placa de vídeo falhou no meio (%s); seguindo no processador' % ex, flush=True)
                self.placa = None
                _liberar_placa()
                self.cpu = self.abrir_cpu()
        return self.cpu.run(saidas, entradas)


def sessao_gpu(pasta, baixar=False, dispositivo='cuda'):
    """SessaoTorch na placa de vídeo com o .pth de `pasta`, já aquecida com um bloco pequeno (a primeira conta de
    verdade é que mostra placa ou driver sem suporte), ou None: quem chama usa o ONNX no processador.
    baixar: busca o .pth no GitHub do Real-ESRGAN se ele faltar ou estiver corrompido (o make_pack.py já baixava)."""
    import numpy as np
    if not cuda_ok():
        return None
    pth = os.path.join(pasta, PTH)
    for tentativa in (1, 2):
        if not os.path.exists(pth):
            if not baixar:
                return None
            try:
                baixar_pth(pth)
            except Exception as ex:                              # noqa: BLE001 — sem internet: fica no processador
                print('ampliador: não deu para baixar o modelo (%s); usando o processador' % ex, flush=True)
                return None
        try:
            s = SessaoTorch(pth, dispositivo)
            y = s.run(None, {'input': np.zeros((1, 3, 8, 8), np.float32)})[0]
            if y.shape != (1, 3, 32, 32):
                raise RuntimeError('saída com tamanho errado %s' % (y.shape,))
            return s
        except ModeloRuim as ex:
            if not baixar or tentativa == 2:
                print('ampliador: o modelo da placa está corrompido (%s); apague o arquivo e rode o montar_ia.bat '
                      'de novo. Usando o processador' % ex, flush=True)
                return None
            print('ampliador: o modelo da placa está corrompido (%s); baixando de novo' % ex, flush=True)
            os.remove(pth)
        except Exception as ex:                                  # noqa: BLE001 — placa sem memória, driver etc.
            print('ampliador: a placa de vídeo falhou (%s); usando o processador' % ex, flush=True)
            _liberar_placa()
            return None
    return None
