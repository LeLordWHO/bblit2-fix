"""make_pack.py para quem baixa o mod: sem PyTorch, tudo segue no onnxruntime, como antes (precisa de onnx e onnxruntime)"""
import os
import sys

import pytest

pytest.importorskip('onnxruntime')
onnx = pytest.importorskip('onnx')
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))


def _onnx_identidade(caminho):
    from onnx import helper, TensorProto
    g = helper.make_graph([helper.make_node('Identity', ['input'], ['output'])], 'id',
                          [helper.make_tensor_value_info('input', TensorProto.FLOAT, [1, 3, None, None])],
                          [helper.make_tensor_value_info('output', TensorProto.FLOAT, [1, 3, None, None])])
    m = helper.make_model(g, opset_imports=[helper.make_opsetid('', 13)])
    m.ir_version = 8
    onnx.save(m, caminho)


def test_make_pack_sem_pytorch(tmp_path, monkeypatch):
    monkeypatch.setitem(sys.modules, 'torch', None)               # import torch passa a falhar
    import esrgan_torch
    import make_pack
    monkeypatch.setattr(esrgan_torch, 'baixar_pth', lambda destino: pytest.fail('não devia baixar'))
    assert esrgan_torch.cuda_ok() is False
    assert esrgan_torch.sessao_gpu(str(tmp_path), baixar=True) is None
    _onnx_identidade(str(tmp_path / 'anime6b.onnx'))
    assert make_pack.get_session(str(tmp_path)).get_providers() == ['CPUExecutionProvider']
