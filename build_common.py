"""Shared by both plugins: builds with zig (pip install ziglang) and runs the tests, all at the same time."""
import os, shutil, subprocess, sys, tempfile, time
ROOT = os.path.dirname(os.path.abspath(__file__)); SDK = os.path.join(ROOT, 'sdk')
CXX = [sys.executable, '-m', 'ziglang', 'c++', '-target', 'x86_64-windows-gnu', '-std=c++17', '-O2', '-s']
def run(cmd, **k):
    r = subprocess.run(cmd, capture_output=True, text=True, **k)
    if r.returncode: print(r.stdout[-3000:], r.stderr[-6000:]); sys.exit('FAILED: ' + ' '.join(map(str, cmd[-4:])))
def plugin(src, out):
    if os.path.exists(out): os.remove(out)          # a failed build must never leave the old file behind
    run(CXX + ['-shared', '-DNOMINMAX', '-DWIN32_LEAN_AND_MEAN', '-I', os.path.join(SDK, 'inc'), src, os.path.join(SDK, 'lib', 'ViceHook.lib'), '-o', out])
    print('built', os.path.basename(out), os.path.getsize(out))
def tests(jobs, limit=150):
    """jobs: (name, folder, part). Every folder has host.exe, ViceHook.dll (the mock) and the plugin."""
    env = dict(os.environ); pre = []
    if os.name != 'nt':                             # wine wants a clean environment
        pre = ['wine']; env = {k: os.environ[k] for k in ('HOME', 'PATH', 'WINEPREFIX') if k in os.environ}; env['WINEDEBUG'] = '-all'
    begun = time.time(); running = []
    for name, folder, part in jobs:
        out = open(os.path.join(folder, 'out.txt'), 'w')
        running.append((name, folder, subprocess.Popen(pre + [os.path.join(folder, 'host.exe'), str(part)], cwd=folder, stdout=out, stderr=subprocess.STDOUT, env=env)))
    bad = 0
    for name, folder, p in running:
        try: p.wait(max(1, limit - (time.time() - begun)))
        except subprocess.TimeoutExpired: p.kill()
        t = open(os.path.join(folder, 'out.txt'), errors='replace').read(); ok = ': 0 failed' in t and 'FAIL' not in t
        bad += not ok; print('%-22s %s' % (name, 'ok' if ok else 'FAILED, see ' + os.path.join(folder, 'out.txt')))
    print('%d tests, %d failed, %.0f s' % (len(running), bad, time.time() - begun)); return bad
