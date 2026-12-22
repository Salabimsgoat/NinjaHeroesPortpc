"""Mapeamento teclado/mouse -> toque. Coordenadas relativas 0.0-1.0 da tela.

Isto é a configuração persistida; a injeção real de toque depende do runtime
(Waydroid/ATL) expor entrada — o launcher não finge injetar o que não injeta.
"""
DEFAULT_MAPPING = {
    "clique_mouse": "toque",
    "teclas": {
        "w": {"x": 0.50, "y": 0.35, "acao": "toque"}, "a": {"x": 0.35, "y": 0.50, "acao": "toque"},
        "s": {"x": 0.50, "y": 0.65, "acao": "toque"}, "d": {"x": 0.65, "y": 0.50, "acao": "toque"},
        "Up": {"x": 0.50, "y": 0.35, "acao": "toque"}, "Left": {"x": 0.35, "y": 0.50, "acao": "toque"},
        "Down": {"x": 0.50, "y": 0.65, "acao": "toque"}, "Right": {"x": 0.65, "y": 0.50, "acao": "toque"},
        "Return": {"x": 0.50, "y": 0.50, "acao": "toque"},
        "Escape": {"x": 0.05, "y": 0.05, "acao": "voltar"},
        "space": {"x": 0.85, "y": 0.85, "acao": "toque"},
    },
}

def validate_mapping(m):
    if not isinstance(m, dict) or not isinstance(m.get("teclas"), dict):
        raise ValueError("mapeamento precisa ser objeto com 'teclas' (objeto)")
    for key, bind in m["teclas"].items():
        if not isinstance(bind, dict):
            raise ValueError(f"tecla {key!r}: vínculo deve ser objeto {{x, y, acao}}")
        for axis in ("x", "y"):
            v = bind.get(axis)
            if not isinstance(v, (int, float)) or not 0.0 <= float(v) <= 1.0:
                raise ValueError(f"tecla {key!r}: {axis} deve ser número entre 0 e 1")
    return m
