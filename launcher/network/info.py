"""Rede: apenas informação honesta.

O NHNE não recria servidor do jogo, não contorna autenticação e não
intercepta tráfego. Se o jogo falar com servidores, é com os originais,
pela rede do runtime (Waydroid/ATL), como no Android.
"""
INFO = ("Rede: nenhuma recriação de servidor, nenhum contorno de autenticação. "
        "O jogo usa a rede do runtime Android, como no aparelho original.")
