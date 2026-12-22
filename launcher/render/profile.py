"""Perfil de vídeo: presets de resolução e limite de FPS (HD 3000 friendly)."""
PRESETS = {
    "854x480": (854, 480), "1024x576": (1024, 576), "1280x720": (1280, 720),
    "1366x768": (1366, 768), "1600x900": (1600, 900), "1920x1080": (1920, 1080),
}
FPS_OPTIONS = (30, 60, 0)  # 0 = sem limite

def parse_resolution(value):
    """'1366x768' ou preset -> (largura, altura) validado."""
    v = str(value).strip().lower()
    if v in PRESETS:
        return PRESETS[v]
    if "x" in v:
        w, h = v.split("x", 1)
        w, h = int(w), int(h)
        if 320 <= w <= 7680 and 240 <= h <= 4320:
            return w, h
    raise ValueError(f"resolução inválida: {value!r} (use ex. 1366x768; presets: {', '.join(PRESETS)})")

def parse_fps(value):
    v = str(value).strip().lower()
    if v in ("0", "sem limite", "ilimitado", "unlimited"):
        return 0
    fps = int(v)
    if fps not in (30, 60):
        raise ValueError("limite de FPS deve ser 30, 60 ou 0 (sem limite)")
    return fps
