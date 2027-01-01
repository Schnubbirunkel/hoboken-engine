# python tests/update.py <packaged file: .dmg, .exe, .AppImage or .tar.gz> [<.app bundle>]
# An older copy must replace itself with the packaged file, and must refuse a file with a wrong checksum.
import glob, hashlib, http.server, io, json, os, shutil, subprocess, sys, tarfile, tempfile, threading, time
package = os.path.abspath(sys.argv[1]); data = open(package, "rb").read(); digest = hashlib.sha256(data).hexdigest(); good = [True]
class Server(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def do_GET(self):
        if self.path == "/latest":
            body = json.dumps({"tag_name": "v99.0.0", "assets": [{"name": "Hoboken-Engine-99.0.0-" + {"dmg": "Mac.dmg", "exe": "Windows.exe", "AppImage": "Linux.AppImage", "gz": "Linux.tar.gz"}[package.rsplit(".", 1)[1]],
                "digest": "sha256:" + (digest if good[0] else "0" * 64), "browser_download_url": base + "/file"}, {"name": "THIRD-PARTY.txt", "digest": "sha256:1", "browser_download_url": base + "/x"}]}, indent=1).encode()
        else: body = data
        self.send_response(200); self.send_header("Content-Length", str(len(body))); self.end_headers(); self.wfile.write(body)
server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Server); base = "http://127.0.0.1:%d" % server.server_port; threading.Thread(target=server.serve_forever, daemon=True).start()
work = tempfile.mkdtemp(prefix="hoboken update "); mac = package.endswith(".dmg")
env = dict(os.environ, HOBOKEN_UPDATE_TEST_URL=base + "/latest", NO_PROXY="127.0.0.1", no_proxy="127.0.0.1", APPIMAGE_EXTRACT_AND_RUN="1", SDL_AUDIODRIVER="dummy")
if mac:
    app = os.path.join(work, "Hoboken Engine.app"); subprocess.check_call(["ditto", sys.argv[2], app]); mark = os.path.join(app, "Contents", "Resources", "old.txt"); open(mark, "w").write("old"); program = os.path.join(app, "Contents", "MacOS", "Hoboken Engine")
    is_new = lambda: os.path.exists(program) and not os.path.exists(mark) and subprocess.call(["codesign", "--verify", "--deep", "--strict", app]) == 0
elif package.endswith(".tar.gz"):
    # APPIMAGE belongs to some other program here and must be left alone.
    tarfile.open(package).extractall(work); folder = glob.glob(os.path.join(work, "*"))[0]; program = os.path.join(folder, "hoboken-engine"); new = hashlib.sha256(open(program, "rb").read()).hexdigest(); open(program, "ab").write(b"old"); licence = os.path.join(folder, "LICENSE"); open(licence, "w").write("old")
    other = os.path.join(work, "other.AppImage"); open(other, "w").write("other"); env.update(APPIMAGE=other, APPDIR=os.path.join(work, "elsewhere"))
    is_new = lambda: hashlib.sha256(open(program, "rb").read()).hexdigest() == new and open(licence).read() != "old" and open(other).read() == "other" and sorted(os.listdir(folder)) == ["LICENSE", "THIRD-PARTY.txt", "hoboken-engine", "icon.png", "recomplauncher.json"]
else:
    program = os.path.join(work, os.path.basename(package)); open(program, "wb").write(data + b"old"); os.chmod(program, 0o755)
    is_new = lambda: hashlib.sha256(open(program, "rb").read()).hexdigest() == digest
roots = [os.path.expanduser("~/Library/Application Support"), os.path.join(os.environ.get("APPDATA", "/nowhere")), os.environ.get("XDG_DATA_HOME", os.path.expanduser("~/.local/share"))]
for f in [f for r in roots for f in glob.glob(os.path.join(r, "HobokenEngine", "updated.txt"))]: os.remove(f) # left by an earlier run
good[0] = False; code = subprocess.call([program, "--update-now"], env=env, timeout=150); assert code != 0 and not is_new(), "accepted a file with a wrong checksum"; print("ok   wrong checksum refused")
good[0] = True; code = subprocess.call([program, "--update-now"], env=env, timeout=150); assert code == 0, "update failed: %d" % code; assert is_new(), "program was not replaced"; print("ok   program replaced")
if True:
    for _ in range(150):
        if mac and subprocess.call(["pkill", "-f", "Hoboken Engine.app/Contents/MacOS"]) == 0: print("ok   new version started"); break
        if any(glob.glob(os.path.join(r, "HobokenEngine", "updated.txt")) for r in roots): print("ok   new version started"); break
        time.sleep(0.2)
    else: sys.exit("new version was not started")
shutil.rmtree(work, ignore_errors=True)
