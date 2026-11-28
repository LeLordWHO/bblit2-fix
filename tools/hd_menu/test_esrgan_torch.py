"""Real-ESRGAN no PyTorch (placa de vídeo) contra o ONNX do build_onnx.py (processador), com uma rede pequena e pesos
sorteados: o modelo de verdade não vem para o repositório. Precisa de torch, onnx e onnxruntime."""
import os
import subprocess
import sys

import numpy as np
import pytest

torch = pytest.importorskip('torch')
ort = pytest.importorskip('onnxruntime')
pytest.importorskip('onnx')

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, AQUI)
import esrgan_torch  # noqa: E402
import make_pack  # noqa: E402


def _pesos(f=8, g=4, blocos=2, semente=0):
    """state dict do RRDBNet com os nomes do RealESRGAN_x4plus_anime_6B.pth, em tamanho de brinquedo"""
    rng = np.random.default_rng(semente)
    sd = {}

    def conv(nome, saida, entrada):
        sd[nome + '.weight'] = torch.from_numpy((rng.standard_normal((saida, entrada, 3, 3)) * 0.1).astype(np.float32))
        sd[nome + '.bias'] = torch.from_numpy((rng.standard_normal(saida) * 0.01).astype(np.float32))

    conv('conv_first', f, 3)
    for b in range(blocos):
        for r in (1, 2, 3):
            k = 'body.%d.rdb%d.' % (b, r)
            for i in range(1, 5):
                conv(k + 'conv%d' % i, g, f + (i - 1) * g)
            conv(k + 'conv5', f, f + 4 * g)
    for nome in ('conv_body', 'conv_up1', 'conv_up2', 'conv_hr'):
        conv(nome, f, f)
    conv('conv_last', 3, f)
    return sd


@pytest.fixture(scope='module')
def modelo(tmp_path_factory):
    """pasta com o .pth (como o oficial, dentro de params_ema) e o anime6b.onnx convertido pelo build_onnx.py"""
    pasta = tmp_path_factory.mktemp('ampliadores')
    pth = pasta / esrgan_torch.PTH
    torch.save({'params_ema': _pesos()}, str(pth))
    subprocess.check_call([sys.executable, os.path.join(AQUI, 'build_onnx.py'), str(pth), str(pasta / 'anime6b.onnx')],
                          stdout=subprocess.DEVNULL)
    return pasta


def _entrada(h=13, w=17, semente=1):
    return np.random.default_rng(semente).random((1, 3, h, w), dtype=np.float32)


def test_rede_igual_ao_onnx(modelo):
    x = _entrada()
    cpu = ort.InferenceSession(str(modelo / 'anime6b.onnx'), providers=['CPUExecutionProvider'])
    esperado = cpu.run(None, {'input': x})[0]
    obtido = esrgan_torch.SessaoTorch(str(modelo / esrgan_torch.PTH), 'cpu').run(None, {'input': x})[0]
    assert obtido.shape == (1, 3, 52, 68) and obtido.dtype == np.float32
    assert np.abs(obtido - esperado).max() < 1e-4


def test_pth_sem_params_ema(modelo, tmp_path):
    pth = tmp_path / esrgan_torch.PTH
    torch.save(_pesos(), str(pth))
    x = _entrada(8, 8)
    a = esrgan_torch.SessaoTorch(str(pth), 'cpu').run(None, {'input': x})[0]
    b = esrgan_torch.SessaoTorch(str(modelo / esrgan_torch.PTH), 'cpu').run(None, {'input': x})[0]
    assert np.array_equal(a, b)


def test_tf32_volta_como_estava(modelo):
    antes = (torch.backends.cudnn.allow_tf32, torch.backends.cuda.matmul.allow_tf32)
    esrgan_torch.SessaoTorch(str(modelo / esrgan_torch.PTH), 'cpu').run(None, {'input': _entrada(4, 4)})
    assert (torch.backends.cudnn.allow_tf32, torch.backends.cuda.matmul.allow_tf32) == antes


def test_sem_cuda_nao_usa_a_placa(modelo, monkeypatch):
    monkeypatch.setattr(esrgan_torch, 'cuda_ok', lambda: False)
    assert esrgan_torch.sessao_gpu(str(modelo), dispositivo='cpu') is None


def test_sem_pth_nao_baixa_quando_nao_pedido(tmp_path, monkeypatch):
    monkeypatch.setattr(esrgan_torch, 'cuda_ok', lambda: True)
    monkeypatch.setattr(esrgan_torch, 'baixar_pth', lambda destino: pytest.fail('não devia baixar'))
    assert esrgan_torch.sessao_gpu(str(tmp_path), dispositivo='cpu') is None


def test_baixa_o_pth_quando_pedido(modelo, tmp_path, monkeypatch):
    monkeypatch.setattr(esrgan_torch, 'cuda_ok', lambda: True)
    baixados = []

    def baixar(destino):
        baixados.append(destino)
        with open(modelo / esrgan_torch.PTH, 'rb') as a, open(destino, 'wb') as b:
            b.write(a.read())

    monkeypatch.setattr(esrgan_torch, 'baixar_pth', baixar)
    s = esrgan_torch.sessao_gpu(str(tmp_path), baixar=True, dispositivo='cpu')
    assert s is not None and baixados == [str(tmp_path / esrgan_torch.PTH)]


def test_download_que_falha_cai_para_o_processador(tmp_path, monkeypatch, capsys):
    monkeypatch.setattr(esrgan_torch, 'cuda_ok', lambda: True)

    def falha(destino):
        raise OSError('sem internet')

    monkeypatch.setattr(esrgan_torch, 'baixar_pth', falha)
    assert esrgan_torch.sessao_gpu(str(tmp_path), baixar=True, dispositivo='cpu') is None
    assert 'sem internet' in capsys.readouterr().out


def test_placa_que_falha_cai_para_o_processador(modelo, monkeypatch, capsys):
    monkeypatch.setattr(esrgan_torch, 'cuda_ok', lambda: True)

    def quebra(*a, **k):
        raise RuntimeError('CUDA out of memory')

    monkeypatch.setattr(esrgan_torch, 'SessaoTorch', quebra)
    assert esrgan_torch.sessao_gpu(str(modelo), dispositivo='cpu') is None
    assert 'CUDA out of memory' in capsys.readouterr().out


def test_get_session_prefere_a_placa(modelo, monkeypatch):
    pedidos = []

    class Falsa:
        nome = 'placa de vídeo (teste)'

    def gpu(pasta, baixar=False, dispositivo='cuda'):
        pedidos.append((pasta, baixar))
        return Falsa()

    monkeypatch.setattr(esrgan_torch, 'sessao_gpu', gpu)
    assert isinstance(make_pack.get_session(str(modelo)), Falsa)
    assert pedidos == [(str(modelo), True)]


def test_get_session_sem_placa_usa_o_onnx_no_processador(modelo, monkeypatch):
    monkeypatch.setattr(esrgan_torch, 'sessao_gpu', lambda *a, **k: None)
    s = make_pack.get_session(str(modelo))
    assert s.get_providers() == ['CPUExecutionProvider']
    assert s.run(None, {'input': _entrada(4, 4)})[0].shape == (1, 3, 16, 16)
