"""Perfil de áudio: volume 0-100 validado (aplicado pelo runtime quando suportado)."""

def parse_volume(value):
    v = int(str(value).strip())
    if not 0 <= v <= 100:
        raise ValueError("volume deve ser um inteiro de 0 a 100")
    return v
