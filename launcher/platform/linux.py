"""Detecção real do sistema Linux (sem fingir resultado)."""
import os, shutil, subprocess

def session_info():
    return {
        "session_type": os.environ.get("XDG_SESSION_TYPE") or ("wayland" if os.environ.get("WAYLAND_DISPLAY") else "x11" if os.environ.get("DISPLAY") else "desconhecido/sem display"),
        "wayland_display": os.environ.get("WAYLAND_DISPLAY", ""),
        "display": os.environ.get("DISPLAY", ""),
        "desktop": os.environ.get("XDG_CURRENT_DESKTOP", ""),
    }

def binder_info():
    paths = ["/dev/binder", "/dev/binderfs", "/dev/hwbinder", "/dev/vndbinder"]
    found = [p for p in paths if os.path.exists(p)]
    return {"presente": bool(found), "caminhos": found}

def gpu_info():
    """GPU/OpenGL via glxinfo se houver; senão lspci; senão 'não detectado'."""
    info = {"gpu": None, "opengl": None, "fonte": None}
    glx = shutil.which("glxinfo")
    if glx:
        try:
            out = subprocess.run([glx, "-B"], capture_output=True, text=True, timeout=10).stdout
            for line in out.splitlines():
                if "OpenGL renderer" in line: info["gpu"] = line.split(":", 1)[1].strip()
                if "OpenGL version" in line: info["opengl"] = line.split(":", 1)[1].strip()
            if info["gpu"]: info["fonte"] = "glxinfo -B"; return info
        except Exception:
            pass
    lspci = shutil.which("lspci")
    if lspci:
        try:
            out = subprocess.run([lspci], capture_output=True, text=True, timeout=10).stdout
            for line in out.splitlines():
                if any(k in line for k in ("VGA", "3D controller", "Display controller")):
                    info["gpu"] = line.strip(); info["fonte"] = "lspci"; return info
        except Exception:
            pass
    info["gpu"] = "não detectada (sem glxinfo/lspci ou sem display)"
    return info

def hd3000_profile(gpu_text):
    """Perfil p/ Intel HD Graphics 3000: OpenGL, nunca Vulkan."""
    t = (gpu_text or "").lower()
    legacy = any(k in t for k in ("hd graphics 3000", "hd graphics 2000", "sandybridge", "gen6"))
    return {"intel_legada_detectada": legacy,
            "renderizador": "OpenGL (sem Vulkan)" if legacy else "OpenGL (padrão seguro p/ hardware antigo)",
            "vulkan": "desativado/não exigido"}
