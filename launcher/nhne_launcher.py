#!/usr/bin/env python3
"""Ninja Heroes New Era — Community Preservation Project (launcher/importador).

Importa o APK do próprio usuário (com.nextgen.nh), valida, guarda em
~/.local/share/nhne/ e tenta lançar via runtime Android real detectado
(Waydroid / android-translation-layer). Nunca embute APK/assets do jogo,
nunca simula o jogo. Python 3 stdlib apenas.
"""
import argparse, hashlib, importlib.util, json, os, shutil, signal, struct
import subprocess, sys, time, zipfile
from datetime import datetime
from pathlib import Path

EXPECTED_PACKAGE = "com.nextgen.nh"
EXPECTED_VERSION = "1.1.1"
BASE = Path(__file__).resolve().parent

def _load(name, rel):
    spec = importlib.util.spec_from_file_location(name, BASE / rel)
    mod = importlib.util.module_from_spec(spec); spec.loader.exec_module(mod); return mod

plat = _load("nhne_platform_linux", "platform/linux.py")
runtime = _load("nhne_runtime", "runtime/detect.py")
render = _load("nhne_render", "render/profile.py")
audio = _load("nhne_audio", "audio/profile.py")
inp = _load("nhne_input", "input/mapping.py")
net = _load("nhne_network", "network/info.py")

# ---------- caminhos / config / log ----------
def nhne_home():
    env = os.environ.get("NHNE_HOME")
    if env: return Path(env).expanduser()
    xdg = os.environ.get("XDG_DATA_HOME")
    return (Path(xdg).expanduser() if xdg else Path.home() / ".local/share") / "nhne"

DEFAULT_CONFIG = {
    "janela": {"modo": "janela", "resolucao": "1366x768", "limite_fps": 60},
    "audio": {"volume": 80},
    "entrada": inp.DEFAULT_MAPPING,
    "runtime_preferido": "auto",
}

def config_path(): return nhne_home() / "config.json"
def import_path(): return nhne_home() / "imported" / "import.json"

def load_config():
    p = config_path()
    if p.exists():
        try:
            data = json.loads(p.read_text(encoding="utf-8"))
            merged = json.loads(json.dumps(DEFAULT_CONFIG))
            for k, v in data.items():
                if isinstance(v, dict) and isinstance(merged.get(k), dict): merged[k].update(v)
                else: merged[k] = v
            return merged
        except Exception as e:
            log(f"config ilegível ({e}); usando padrões")
    return json.loads(json.dumps(DEFAULT_CONFIG))

def save_config(cfg):
    p = config_path(); p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(json.dumps(cfg, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")

def log(msg):
    line = f"[{datetime.now().isoformat(timespec='seconds')}] {msg}"
    try:
        d = nhne_home() / "logs"; d.mkdir(parents=True, exist_ok=True)
        with open(d / f"launcher-{datetime.now():%Y%m%d}.log", "a", encoding="utf-8") as f:
            f.write(line + "\n")
    except Exception:
        pass
    print(msg)

# ---------- single-instance ----------
_lock = None
def acquire_lock():
    global _lock
    d = nhne_home(); d.mkdir(parents=True, exist_ok=True)
    lock = d / "launcher.lock"
    if lock.exists():
        try:
            pid = int(lock.read_text().strip())
            os.kill(pid, 0)
            print(f"NHNE já está aberto (PID {pid}). Feche a outra janela primeiro.", file=sys.stderr)
            return False
        except (ValueError, ProcessLookupError, PermissionError):
            pass  # lock velho/morto: assume
    lock.write_text(str(os.getpid()))
    _lock = lock
    return True

def release_lock():
    if _lock and _lock.exists():
        try:
            if _lock.read_text().strip() == str(os.getpid()): _lock.unlink()
        except Exception: pass

def _sigterm(signum, frame):
    log("SIGTERM recebido; encerrando limpo."); release_lock(); sys.exit(0)

# ---------- parser AXML mínimo (string pool + atributos do <manifest>) ----------
def _read_string_pool(data, off):
    # ResChunk_header(8) + ResStringPool_header: stringCount, styleCount, flags, stringsStart, stylesStart
    _, header_size, _ = struct.unpack_from("<HHI", data, off)
    count, _styles, flags, strings_start, _ = struct.unpack_from("<IIIII", data, off + 8)
    utf8 = bool(flags & 0x100)
    offsets = [struct.unpack_from("<I", data, off + header_size + 4 * i)[0] for i in range(count)]
    strings = []
    for o in offsets:
        p = off + strings_start + o
        try:
            if utf8:
                # u8len (1-2 bytes), utf8len (1-2 bytes), bytes, NUL
                def _len(p):
                    b = data[p]
                    return ((b & 0x7F) << 8 | data[p + 1], p + 2) if b & 0x80 else (b, p + 1)
                _, p = _len(p); n, p = _len(p)
                strings.append(data[p:p + n].decode("utf-8", "replace"))
            else:
                n = struct.unpack_from("<H", data, p)[0]; p += 2
                if n & 0x8000:
                    n = ((n & 0x7FFF) << 16) | struct.unpack_from("<H", data, p)[0]; p += 2
                strings.append(data[p:p + 2 * n].decode("utf-16-le", "replace"))
        except Exception:
            strings.append("")
    return strings

def parse_axml(data):
    """Retorna dict com package/versionName/versionCode (o que der) ou {}."""
    if len(data) < 8 or struct.unpack_from("<H", data, 0)[0] != 0x0003:
        return {}
    strings, result = [], {}
    off = struct.unpack_from("<H", data, 2)[0]  # headerSize do arquivo
    while off + 8 <= len(data):
        ctype, header_size, size = struct.unpack_from("<HHI", data, off)
        if size < 8: break
        if ctype == 0x0001:  # string pool
            strings = _read_string_pool(data, off)
        elif ctype == 0x0102 and strings:  # start element
            # ResXMLTree_node(16) + attrExt: ns, name, attributeStart, attributeSize, attributeCount...
            name_idx = struct.unpack_from("<I", data, off + 20)[0]
            el = strings[name_idx] if name_idx < len(strings) else ""
            attr_start, attr_size, attr_count = struct.unpack_from("<HHH", data, off + 24)
            attrs = {}
            for i in range(attr_count):
                a = off + 16 + attr_start + i * attr_size
                if a + 20 > len(data): break
                _ns, aname, raw = struct.unpack_from("<III", data, a)
                _vsize, _zero, vtype, vdata = struct.unpack_from("<HBBI", data, a + 12)
                key = strings[aname] if aname < len(strings) else str(aname)
                if raw != 0xFFFFFFFF and raw < len(strings): val = strings[raw]
                elif vtype == 0x03 and vdata < len(strings): val = strings[vdata]  # string
                elif vtype in (0x10, 0x11): val = vdata  # int
                elif vtype == 0x12: val = bool(vdata)
                else: val = vdata
                attrs[key] = val
            if el == "manifest":
                result.update({k: attrs[k] for k in ("package", "versionName", "versionCode") if k in attrs})
            elif el == "uses-sdk":
                result.update({k: attrs[k] for k in ("minSdkVersion", "targetSdkVersion") if k in attrs})
        off += size
    return result

def manifest_strings_fallback(data):
    """Último recurso: procura o pacote nas strings do manifest binário."""
    for enc in ("utf-16-le", "utf-8"):
        try:
            if EXPECTED_PACKAGE.encode(enc) in data:
                return {"package": EXPECTED_PACKAGE, "_metodo": f"strings ({enc})"}
        except Exception: pass
    return {}

# ---------- importação ----------
class ImportErrorNHNE(Exception): pass

def validate_apk(path):
    p = Path(path).expanduser()
    if not p.is_file(): raise ImportErrorNHNE(f"arquivo não encontrado: {p}")
    if not zipfile.is_zipfile(p): raise ImportErrorNHNE(f"não é um ZIP/APK válido: {p}")
    with zipfile.ZipFile(p) as z:
        names = z.namelist()
        if "AndroidManifest.xml" not in names:
            raise ImportErrorNHNE("AndroidManifest.xml não encontrado — não parece um APK.")
        manifest = z.read("AndroidManifest.xml")
        abis = sorted({n.split("/")[1] for n in names if n.startswith("lib/") and len(n.split("/")) > 2})
        has_dex = any(n.endswith(".dex") for n in names)
    info = parse_axml(manifest)
    metodo = "parser AXML"
    if not info.get("package"):
        info = manifest_strings_fallback(manifest); metodo = info.pop("_metodo", "strings")
    pkg = info.get("package")
    if pkg != EXPECTED_PACKAGE:
        raise ImportErrorNHNE(f"pacote errado: {pkg!r} (esperado {EXPECTED_PACKAGE!r}). Importação recusada.")
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""): h.update(chunk)
    return {"pacote": pkg, "versionName": info.get("versionName"), "versionCode": info.get("versionCode"),
            "minSdkVersion": info.get("minSdkVersion"), "targetSdkVersion": info.get("targetSdkVersion"),
            "abis": abis, "tem_dex": has_dex, "sha256": h.hexdigest(), "tamanho_bytes": p.stat().st_size,
            "metodo_validacao": metodo, "arquivo_origem": str(p)}

def do_import(path):
    info = validate_apk(path)
    dest_dir = nhne_home() / "imported"; dest_dir.mkdir(parents=True, exist_ok=True)
    dest = dest_dir / f"{EXPECTED_PACKAGE}.apk"
    shutil.copyfile(Path(path).expanduser(), dest)
    record = {**info, "arquivo_importado": str(dest), "importado_em": datetime.now().isoformat(timespec="seconds")}
    import_path().write_text(json.dumps(record, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    log(f"APK importado: {info['pacote']} versão {info.get('versionName')} (code {info.get('versionCode')}), "
        f"ABIs {info['abis'] or 'nenhuma (só dex?)'}, sha256 {info['sha256'][:16]}…, {info['tamanho_bytes']} bytes.")
    if info.get("versionName") and str(info["versionName"]) != EXPECTED_VERSION:
        log(f"AVISO: versão {info['versionName']} difere da esperada {EXPECTED_VERSION}; importado mesmo assim.")
    return record

def pick_file_gui():
    for exe, args in (("zenity", ["--file-selection", "--title=Selecione seu APK do Ninja Heroes New Era"]),
                      ("kdialog", ["--getopenfilename", str(Path.home()), "*.apk"])):
        if shutil.which(exe):
            r = subprocess.run([exe, *args], capture_output=True, text=True)
            return r.stdout.strip() or None
    try:
        import tkinter as tk
        from tkinter import filedialog
        root = tk.Tk(); root.withdraw()
        chosen = filedialog.askopenfilename(title="Selecione seu APK", filetypes=[("APK", "*.apk"), ("Todos", "*")])
        root.destroy(); return chosen or None
    except Exception:
        return None

# ---------- comandos ----------
CREDITS = """Ninja Heroes New Era — Community Preservation Project
Jogo original: Ninja Heroes New Era, de Kageherostudio. Todos os direitos
do jogo, arte, nomes e marcas pertencem aos respectivos detentores.
Este launcher é uma iniciativa comunitária de preservação, sem afiliação
oficial com a Kageherostudio, e não reivindica nenhuma propriedade
intelectual do jogo. Nenhum APK ou asset proprietário é distribuído aqui:
você importa o seu próprio arquivo. Sem recriação de servidor e sem
contorno de autenticação."""

def cmd_import(args):
    path = args.apk or pick_file_gui()
    if not path:
        print("Nenhum APK informado/selecionado. Uso: nhne import caminho/do/seu.apk", file=sys.stderr); return 2
    try:
        do_import(path); return 0
    except ImportErrorNHNE as e:
        print(f"Erro de importação: {e}", file=sys.stderr); log(f"importação recusada: {e}"); return 1

def cmd_play(args):
    rec_file = import_path()
    if not rec_file.exists():
        print("Nenhum APK importado ainda. Rode primeiro: nhne import caminho/do/seu.apk", file=sys.stderr); return 1
    rec = json.loads(rec_file.read_text(encoding="utf-8"))
    apk = rec["arquivo_importado"]
    if not Path(apk).exists():
        print(f"APK importado sumiu ({apk}). Importe de novo.", file=sys.stderr); return 1
    cfg = load_config()
    log(f"play: resolução {cfg['janela']['resolucao']}, FPS {cfg['janela']['limite_fps'] or 'sem limite'}, "
        f"volume {cfg['audio']['volume']} (aplicados conforme suporte do runtime).")
    found = runtime.detect()
    if not found:
        print("Nenhum runtime Android detectado (apk-starter / waydroid / android-translation-layer / apklayer).\n"
              "O NHNE não simula o jogo. Rota primária: APK Starter (ATL+Digitalis, traduz ARM64,\n"
              "sem binder) — https://github.com/Jimbambuli/apk-starter/releases ; plano B: Waydroid\n"
              "(precisa de binder + tradução ARM instalada por você). Rode 'nhne doctor'\n"
              "para conferir. Depois: nhne play", file=sys.stderr)
        log("play abortado: nenhum runtime detectado."); return 1
    pref = cfg.get("runtime_preferido", "auto")
    name = pref if pref in found else next(iter(found))
    ok, msg = runtime.launch(name, found[name], apk, log=log, size=cfg["janela"]["resolucao"])
    print(msg, file=sys.stdout if ok else sys.stderr)
    return 0 if ok else 1

def cmd_config(args):
    cfg = load_config()
    if args.action == "list":
        print(json.dumps(cfg, ensure_ascii=False, indent=2)); return 0
    if not args.key:
        print("Uso: nhne config get|set CHAVE [VALOR]  (ex.: janela.resolucao)", file=sys.stderr); return 2
    parts = args.key.split(".")
    if args.action == "get":
        cur = cfg
        for p in parts:
            if not isinstance(cur, dict) or p not in cur:
                print(f"chave não encontrada: {args.key}", file=sys.stderr); return 1
            cur = cur[p]
        print(json.dumps(cur, ensure_ascii=False) if isinstance(cur, (dict, list)) else cur); return 0
    # set, com validação por chave conhecida
    if args.value is None:
        print("Uso: nhne config set CHAVE VALOR", file=sys.stderr); return 2
    value = args.value
    try:
        if args.key == "janela.resolucao":
            w, h = render.parse_resolution(value); value = f"{w}x{h}"
        elif args.key == "janela.limite_fps": value = render.parse_fps(value)
        elif args.key == "janela.modo":
            if value not in ("janela", "tela-cheia"): raise ValueError("modo deve ser 'janela' ou 'tela-cheia'")
        elif args.key == "audio.volume": value = audio.parse_volume(value)
        elif args.key == "entrada":
            value = inp.validate_mapping(json.loads(value))
        elif args.key == "runtime_preferido":
            if value not in ("auto", "apk-starter", "waydroid", "atl", "apklayer"):
                raise ValueError("runtime_preferido: auto|apk-starter|waydroid|atl|apklayer")
    except (ValueError, json.JSONDecodeError) as e:
        print(f"valor inválido p/ {args.key}: {e}", file=sys.stderr); return 1
    cur = cfg
    for p in parts[:-1]:
        cur = cur.setdefault(p, {})
    cur[parts[-1]] = value
    save_config(cfg); log(f"config {args.key} = {value!r}"); return 0

def cmd_doctor(args):
    sess, binder, gpu = plat.session_info(), plat.binder_info(), plat.gpu_info()
    found = runtime.detect()
    print("== NHNE doctor ==")
    print(f"Python: {sys.version.split()[0]} | NHNE_HOME: {nhne_home()}")
    print(f"Sessão: {sess['session_type']} (WAYLAND_DISPLAY={sess['wayland_display'] or '-'} DISPLAY={sess['display'] or '-'} desktop={sess['desktop'] or '-'})")
    print(f"GPU: {gpu['gpu']} | OpenGL: {gpu['opengl'] or 'não detectado'} | fonte: {gpu['fonte'] or '-'}")
    prof = plat.hd3000_profile(gpu["gpu"])
    print(f"Perfil gráfico: {prof['renderizador']}; Vulkan: {prof['vulkan']}")
    print(f"Binder: {'presente ' + str(binder['caminhos']) if binder['presente'] else 'AUSENTE (/dev/binder*) — Waydroid não roda sem isso'}")
    print(f"Runtimes: {found if found else 'NENHUM (apk-starter/waydroid/atl/apklayer fora do PATH)'}")
    print(f"Seletor de arquivo: zenity={bool(shutil.which('zenity'))} kdialog={bool(shutil.which('kdialog'))} tkinter={'ok' if _tk_ok() else 'indisponível'}")
    rec = import_path()
    print(f"APK importado: {rec.read_text(encoding='utf-8').strip() if rec.exists() else 'nenhum ainda'}")
    print(net.INFO)
    return 0

def _tk_ok():
    try:
        import tkinter; return True
    except Exception: return False

def cmd_gui(args):
    if not (os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY")) or not _tk_ok():
        print("Sem display/tkinter p/ GUI. Use a CLI: nhne import|play|config|doctor|credits", file=sys.stderr); return 1
    import tkinter as tk
    from tkinter import messagebox
    root = tk.Tk(); root.title("Ninja Heroes New Era — Preservação"); root.geometry("520x420")
    status = tk.Label(root, text="Importe seu APK (com.nextgen.nh) e jogue via runtime real.", wraplength=480)
    status.pack(pady=12)
    def act(fn, label):
        def run():
            try: status.config(text=label + ": ok")
            except Exception as e: messagebox.showerror("NHNE", str(e))
            fn()
        return run
    tk.Button(root, text="Importar APK…", command=lambda: cmd_import(argparse.Namespace(apk=None))).pack(fill="x", padx=40, pady=4)
    tk.Button(root, text="Jogar", command=lambda: cmd_play(argparse.Namespace())).pack(fill="x", padx=40, pady=4)
    tk.Button(root, text="Diagnóstico (doctor)", command=lambda: cmd_doctor(argparse.Namespace())).pack(fill="x", padx=40, pady=4)
    tk.Button(root, text="Créditos", command=lambda: messagebox.showinfo("Créditos", CREDITS)).pack(fill="x", padx=40, pady=4)
    log("GUI aberta."); root.mainloop(); return 0

def main(argv=None):
    signal.signal(signal.SIGTERM, _sigterm)
    ap = argparse.ArgumentParser(prog="nhne", description="Ninja Heroes New Era — launcher de preservação (importa seu APK, sem embutir o jogo).")
    sub = ap.add_subparsers(dest="cmd")
    p = sub.add_parser("import", help="validar e importar seu APK"); p.add_argument("apk", nargs="?")
    sub.add_parser("play", help="lançar via runtime Android detectado")
    p = sub.add_parser("config", help="get/set/list configurações")
    p.add_argument("action", choices=["get", "set", "list"]); p.add_argument("key", nargs="?"); p.add_argument("value", nargs="?")
    sub.add_parser("doctor", help="diagnóstico do sistema/runtime")
    sub.add_parser("credits", help="créditos e aviso legal")
    sub.add_parser("gui", help="janela gráfica (tkinter)")
    args = ap.parse_args(argv)
    if not acquire_lock(): return 1
    try:
        if args.cmd == "import": return cmd_import(args)
        if args.cmd == "play": return cmd_play(args)
        if args.cmd == "config": return cmd_config(args)
        if args.cmd == "doctor": return cmd_doctor(args)
        if args.cmd == "credits": print(CREDITS); return 0
        if args.cmd == "gui" or args.cmd is None:
            if args.cmd is None and not (os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY")):
                ap.print_help(); return 0
            return cmd_gui(args)
        ap.print_help(); return 2
    finally:
        release_lock()

if __name__ == "__main__":
    sys.exit(main())
