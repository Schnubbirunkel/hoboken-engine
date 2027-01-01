# python tests/launcher.py <folder with the packages>
# Every archive for RecompLauncher has recomplauncher.json at the top and a program that the file names.
import glob, json, os, sys, tarfile, zipfile
found = 0
for f in glob.glob(os.path.join(sys.argv[1], "*.zip")) + glob.glob(os.path.join(sys.argv[1], "*.tar.gz")):
    if f.endswith(".zip"): z = zipfile.ZipFile(f); names = z.namelist(); read = z.read
    else: z = tarfile.open(f); names = z.getnames(); read = lambda n: z.extractfile(n).read()
    names = [n[2:] if n.startswith("./") else n for n in names]; top = {n.split("/")[0] for n in names if n not in ("", ".")}; base = top.pop() + "/" if len(top) == 1 else ""
    d = json.loads(read(base + "recomplauncher.json")); hit = [p for p in d["start"]["program"] if any(n.rstrip("/") == base + p or n.startswith(base + p + "/") for n in names)]
    assert d["format"] == 1 and len(hit) == 1, (f, names[:20]); print("ok  ", os.path.basename(f), "starts", hit[0]); found += 1
assert found, "no archive"
