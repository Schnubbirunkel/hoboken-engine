# python tests/launcher.py <folder with the packages>
# Every archive for RecompLauncher has recomplauncher.json at the top and a program that the file names.
# The AppImage is unpacked and started the way the launcher does it: everything it writes must land in the launcher's data folder.
import glob, json, os, re, subprocess, sys, tarfile, tempfile, zipfile
here = os.path.dirname(os.path.abspath(__file__)); found = 0
main = open(os.path.join(here, "..", "src", "main.cpp"), encoding="utf-8").read(); known = set(re.findall(r'(?:\\n|")(\w+)=" << (?:c\.|\(c\.)', main)); assert len(known) > 8, known
def check(d, f):
    assert d["format"] == 1, f; keys = set()
    for c in d.get("config", []): keys |= set(c.get("always", {})) | set(c.get("new", {}))
    for s in d.get("settings", []): keys |= set(s.get("defaults", {})) | {k for c in s.get("choices", []) for k in c.get("set", {})} | ({s["slider"]["key"]} if "slider" in s else set())
    assert keys <= known, ("settings.ini has no", keys - known)
for f in glob.glob(os.path.join(sys.argv[1], "*.zip")) + glob.glob(os.path.join(sys.argv[1], "*.tar.gz")):
    if f.endswith(".zip"): z = zipfile.ZipFile(f); names = z.namelist(); read = z.read
    else: z = tarfile.open(f); names = z.getnames(); read = lambda n: z.extractfile(n).read()
    names = [n[2:] if n.startswith("./") else n for n in names]; top = {n.split("/")[0] for n in names if n not in ("", ".")}; base = top.pop() + "/" if len(top) == 1 else ""
    d = json.loads(read(base + "recomplauncher.json")); check(d, f); hit = [p for p in d["start"]["program"] if any(n.rstrip("/") == base + p or n.startswith(base + p + "/") for n in names)]
    assert len(hit) == 1, (f, names[:20]); print("ok  ", os.path.basename(f), "starts", hit[0]); found += 1
assert found, "no archive"
for f in glob.glob(os.path.join(sys.argv[1], "*.AppImage")):
    work = tempfile.mkdtemp(prefix="recomp library "); subprocess.check_call([os.path.abspath(f), "--appimage-extract"], cwd=work, stdout=subprocess.DEVNULL); app = os.path.join(work, "squashfs-root")
    d = json.load(open(os.path.join(app, "recomplauncher.json"), encoding="utf-8")); check(d, f); names = d["start"]["program"]
    assert os.path.basename(f) in names, ("not named in start.program", names); assert any(os.path.isfile(os.path.join(app, n)) for n in names), ("no named program inside the AppImage", names)
    data = os.path.join(app, "recompdata"); home = os.path.join(work, "home"); os.mkdir(data); os.mkdir(home); shot = os.path.join(work, "shot.bmp")
    tree = lambda: {os.path.join(r, n) for r, _, ns in os.walk(app) for n in ns if not r.startswith(data)}; before = tree()
    env = {k: v for k, v in os.environ.items() if k != "APPIMAGE" and not k.startswith("XDG_")}; env.update(HOME=home, APPDIR=app, RECOMPLAUNCHER="1", RECOMPLAUNCHER_DATA=data, RECOMPLAUNCHER_MODE="desktop", SDL_AUDIO_DRIVER="dummy")
    subprocess.check_call([os.path.join(app, "AppRun"), "--no-update", "--shot", shot, "2000"], cwd="/tmp", env=env, timeout=60)
    assert os.path.getsize(shot) and os.path.isdir(os.path.join(data, "saves")), "the data folder was not used"
    assert tree() == before, ("written beside the program", tree() - before); stray = [n for _, _, ns in os.walk(home) for n in ns if "oboken" in n or n == "settings.ini"]; assert not stray, stray
    print("ok  ", os.path.basename(f), "runs unpacked and writes only to the data folder")
