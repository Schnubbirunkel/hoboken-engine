# python tests/run.py <path of cloud-test>
import os, subprocess, sys, time
here = os.path.dirname(os.path.abspath(__file__))
server = subprocess.Popen([sys.executable, os.path.join(here, "mockdrive.py"), "18765"]); time.sleep(2)
env = dict(os.environ, HOBOKEN_CLOUD_TEST_URL="http://127.0.0.1:18765", NO_PROXY="127.0.0.1", no_proxy="127.0.0.1")
try: code = subprocess.run([sys.argv[1]], env=env, timeout=240).returncode
finally: server.kill()
sys.exit(code)
