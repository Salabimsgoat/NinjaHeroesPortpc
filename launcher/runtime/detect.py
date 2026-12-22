"""Detecção e lançamento via runtimes Android reais. Nunca simula o jogo."""
import shutil, subprocess

PACKAGE = "com.nextgen.nh"
# nome -> executáveis candidatos no PATH
CANDIDATES = {
    # rota primária: ATL + Digitalis (traduz ARM64 aberto, sem binder)
    "apk-starter": ["apk-starter", "ApkStarter", "apk_starter"],
    "waydroid": ["waydroid"],
    "atl": ["android-translation-layer", "atl"],
    "apklayer": ["apklayer", "apk-layer"],
}

def detect():
    found = {}
    for name, exes in CANDIDATES.items():
        for exe in exes:
            path = shutil.which(exe)
            if path:
                found[name] = path
                break
    return found  # {} = nenhum runtime

def launch(runtime_name, exe, apk_path, log=lambda m: None, size=None):
    """Tenta lançar de verdade. Retorna (ok, mensagem)."""
    if runtime_name == "apk-starter":
        cmd=[exe] + (["--size", size] if size else []) + [apk_path]
        log("executando: "+" ".join(cmd))
        r=subprocess.run(cmd)
        if r.returncode!=0:
            return False, f"apk-starter (ATL+Digitalis) saiu com código {r.returncode}. Rode 'nhne doctor' e confira o log."
        return True, "apk-starter (ATL+Digitalis) executou o APK importado."
    if runtime_name == "waydroid":
        # sessão -> instalar APK importado -> abrir o pacote
        for cmd in ([exe, "session", "start"],
                    [exe, "app", "install", apk_path],
                    [exe, "app", "launch", PACKAGE]):
            log("executando: " + " ".join(cmd))
            r = subprocess.run(cmd, capture_output=True, text=True)
            if r.returncode != 0 and "install" in cmd:
                # já instalado é aceitável em algumas versões; segue p/ launch
                log(f"install retornou {r.returncode}: {(r.stderr or r.stdout).strip()[:300]}")
                continue
            if r.returncode != 0:
                return False, f"Waydroid falhou em '{' '.join(cmd[1:3])}': {(r.stderr or r.stdout).strip()[:400]}"
        return True, "Waydroid: sessão iniciada, APK instalado e launch de com.nextgen.nh solicitado."
    if runtime_name == "atl":
        log(f"executando: {exe} {apk_path}")
        r = subprocess.run([exe, apk_path])
        if r.returncode != 0:
            return False, f"android-translation-layer saiu com código {r.returncode}."
        return True, "android-translation-layer executou o APK importado."
    if runtime_name == "apklayer":
        return False, ("apklayer detectado, mas a interface de linha de comando dele não foi "
                       "confirmada neste projeto — não vou inventar comando. Veja docs/USO.md.")
    return False, f"Runtime desconhecido: {runtime_name}"
