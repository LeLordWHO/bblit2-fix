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


def _chaves_tf32():
    return torch.backends.cudnn.conv.fp32_precision, torch.backends.cuda.matmul.fp32_precision


def test_tf32_volta_como_estava(modelo):
    antes = _chaves_tf32()
    esrgan_torch.SessaoTorch(str(modelo / esrgan_torch.PTH), 'cpu').run(None, {'input': _entrada(4, 4)})
    assert _chaves_tf32() == antes


def test_tf32_volta_mesmo_se_a_rede_falhar(modelo):
    s = esrgan_torch.SessaoTorch(str(modelo / esrgan_torch.PTH), 'cpu')

    def quebra(x):
        assert _chaves_tf32() == ('ieee', 'ieee')
        raise RuntimeError('falhou no meio')

    s.rede = quebra
    antes = _chaves_tf32()
    with pytest.raises(RuntimeError):
        s.run(None, {'input': _entrada(4, 4)})
    assert _chaves_tf32() == antes


def test_tf32_pela_api_nova_misturada_nao_quebra(modelo, monkeypatch):
    """com conv e rnn diferentes, ler o allow_tf32 antigo lança erro: a sessão usa as chaves novas"""
    monkeypatch.setattr(torch.backends.cudnn.conv, 'fp32_precision', 'tf32')
    monkeypatch.setattr(torch.backends.cudnn.rnn, 'fp32_precision', 'ieee')
    y = esrgan_torch.SessaoTorch(str(modelo / esrgan_torch.PTH), 'cpu').run(None, {'input': _entrada(4, 4)})[0]
    assert y.shape == (1, 3, 16, 16)
    assert torch.backends.cudnn.conv.fp32_precision == 'tf32'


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


class _Placa:
    nome = 'placa de vídeo (teste)'

    def __init__(self, erro=None, saida=None):
        self.erro, self.saida, self.chamadas = erro, saida, 0

    def run(self, _, entrada):
        self.chamadas += 1
        if self.erro:
            raise self.erro
        if self.saida is not None:
            return [self.saida]
        x = entrada['input']
        return [np.repeat(np.repeat(x, 4, axis=2), 4, axis=3)]


def test_get_session_prefere_a_placa(modelo, monkeypatch):
    pedidos = []
    placa = _Placa()

    def gpu(pasta, baixar=False, dispositivo='cuda'):
        pedidos.append((pasta, baixar))
        return placa

    monkeypatch.setattr(esrgan_torch, 'sessao_gpu', gpu)
    s = make_pack.get_session(str(modelo))
    assert pedidos == [(str(modelo), True)]
    s.run(None, {'input': _entrada(4, 4)})
    assert placa.chamadas == 1 and s.nome == 'placa de vídeo (teste)'


def test_get_session_segue_no_processador_se_a_placa_falhar_no_meio(modelo, monkeypatch, capsys):
    placa = _Placa(erro=RuntimeError('CUDA out of memory'))
    monkeypatch.setattr(esrgan_torch, 'sessao_gpu', lambda *a, **k: placa)
    s = make_pack.get_session(str(modelo))
    x = _entrada(6, 6)
    esperado = ort.InferenceSession(str(modelo / 'anime6b.onnx'), providers=['CPUExecutionProvider']).run(None, {'input': x})[0]
    assert np.array_equal(s.run(None, {'input': x})[0], esperado)
    assert np.array_equal(s.run(None, {'input': x})[0], esperado)
    assert placa.chamadas == 1 and s.nome == 'processador'
    assert capsys.readouterr().out.count('CUDA out of memory') == 1


def test_reserva_abre_o_processador_so_quando_precisa():
    abertos = []
    s = esrgan_torch.SessaoComReserva(_Placa(), lambda: abertos.append(1) or _Placa())
    s.run(None, {'input': _entrada(4, 4)})
    assert abertos == []


def test_placa_que_falha_no_aquecimento_fica_de_fora(modelo, monkeypatch, capsys):
    monkeypatch.setattr(esrgan_torch, 'cuda_ok', lambda: True)
    monkeypatch.setattr(esrgan_torch, 'SessaoTorch', lambda *a, **k: _Placa(erro=RuntimeError('no kernel image')))
    assert esrgan_torch.sessao_gpu(str(modelo), dispositivo='cpu') is None
    assert 'no kernel image' in capsys.readouterr().out
    monkeypatch.setattr(esrgan_torch, 'SessaoTorch', lambda *a, **k: _Placa(saida=np.zeros((1, 3, 8, 8), np.float32)))
    assert esrgan_torch.sessao_gpu(str(modelo), dispositivo='cpu') is None


def test_pth_corrompido_avisa_e_nao_usa_a_placa(tmp_path, monkeypatch, capsys):
    monkeypatch.setattr(esrgan_torch, 'cuda_ok', lambda: True)
    (tmp_path / esrgan_torch.PTH).write_bytes(b'lixo')
    assert esrgan_torch.sessao_gpu(str(tmp_path), dispositivo='cpu') is None
    assert 'corrompido' in capsys.readouterr().out


def test_pth_corrompido_baixa_de_novo_quando_pode(modelo, tmp_path, monkeypatch):
    monkeypatch.setattr(esrgan_torch, 'cuda_ok', lambda: True)
    (tmp_path / esrgan_torch.PTH).write_bytes(b'lixo')

    def baixar(destino):
        assert not os.path.exists(destino)
        with open(modelo / esrgan_torch.PTH, 'rb') as a, open(destino, 'wb') as b:
            b.write(a.read())

    monkeypatch.setattr(esrgan_torch, 'baixar_pth', baixar)
    assert esrgan_torch.sessao_gpu(str(tmp_path), baixar=True, dispositivo='cpu') is not None


def test_baixar_pth_so_grava_o_arquivo_inteiro(tmp_path, monkeypatch):
    import urllib.request
    destino = str(tmp_path / esrgan_torch.PTH)

    def ok(url, arq):
        assert url == esrgan_torch.MODEL_URL and not os.path.exists(destino)
        open(arq, 'wb').write(b'modelo')

    monkeypatch.setattr(urllib.request, 'urlretrieve', ok)
    esrgan_torch.baixar_pth(destino)
    assert open(destino, 'rb').read() == b'modelo' and os.listdir(tmp_path) == [esrgan_torch.PTH]

    def corta(url, arq):
        open(arq, 'wb').write(b'mod')
        raise OSError('conexão caiu')

    os.remove(destino)
    monkeypatch.setattr(urllib.request, 'urlretrieve', corta)
    with pytest.raises(OSError):
        esrgan_torch.baixar_pth(destino)
    assert os.listdir(tmp_path) == []


def test_get_session_sem_placa_usa_o_onnx_no_processador(modelo, monkeypatch):
    monkeypatch.setattr(esrgan_torch, 'sessao_gpu', lambda *a, **k: None)
    s = make_pack.get_session(str(modelo))
    assert s.get_providers() == ['CPUExecutionProvider']
    assert s.run(None, {'input': _entrada(4, 4)})[0].shape == (1, 3, 16, 16)
