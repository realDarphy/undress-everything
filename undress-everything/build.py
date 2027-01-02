"""python build.py        builds UndressEverything.asi and runs all tests, about 55 s (they run at the same time)
   python build.py -v     also prints every single check"""
import os, shutil, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.dirname(HERE))
from build_common import CXX, plugin, run, tests
os.chdir(HERE); plugin('undresseverything.cpp', 'UndressEverything.asi')
work = tempfile.mkdtemp(prefix='undress3_'); t = os.path.join(HERE, '_test.cpp')
open(t, 'w', encoding='utf8').write('#define TESTBUILD\n' + open('undresseverything.cpp', encoding='utf8').read())
try: plugin(t, os.path.join(work, 'UndressTest.asi'))
finally: os.remove(t)
run(CXX + ['-shared', 'mock.cpp', '-o', os.path.join(work, 'ViceHook.dll')]); run(CXX + ['host.cpp', '-o', os.path.join(work, 'host.exe')])
NAMES = ['rules', 'script changed', 'hook refused', 'only watch', 'switches', 'real logs', 'random outfits', 'script changed later', 'switched off', 'unknown version', 'no ini', 'loaded elsewhere', 'two copies', 'version known late', 'loaded twice', 'body armor']
INI = {4: 'OnlyWatch=1\nLog=0\n', 6: 'Log=1\nUnderwearNude=1\n', 7: 'Log=1\nUnderwearNude=1\n', 9: 'Enabled=0\n', 11: None}
def job(part):
    d = os.path.join(work, 'part%d' % part); os.mkdir(d)
    for f in ('UndressTest.asi', 'ViceHook.dll', 'host.exe'): shutil.copy(os.path.join(work, f), d)
    if part == 6: shutil.copy('replay.txt', d)
    if part == 15: shutil.copy(os.path.join(work, 'UndressTest.asi'), os.path.join(d, 'second.asi'))
    if INI.get(part, '') is not None: open(os.path.join(d, 'undresseverything.ini'), 'w').write('[UndressEverything]\n' + INI.get(part, 'Log=1\n'))
    return NAMES[part - 1], d, part
bad = tests([job(p + 1) for p in range(len(NAMES))], 80)
if bad or '-v' in sys.argv:
    for p in range(len(NAMES)): print(open(os.path.join(work, 'part%d' % (p + 1), 'out.txt')).read())
if not bad: shutil.rmtree(work, ignore_errors=True)
sys.exit(bad)
