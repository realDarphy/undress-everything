"""python build.py         builds UndressJacketFix.asi
   python build.py test    builds it and runs all 20 tests at once (about 50 s; needs tools/data, see README.md)
   python build.py quick   only the most important ones, python build.py rest   the others"""
import os, re, shutil, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.dirname(HERE))
from build_common import CXX, ROOT, plugin, run, tests
os.chdir(HERE); plugin('undressjacketfix.cpp', 'UndressJacketFix.asi')
if len(sys.argv) > 1:
    data = os.path.join(ROOT, 'tools', 'data'); files = [os.path.join(data, n) for n in ('catalogue.pso', 'lucia.bin')]
    if not all(map(os.path.exists, files)): sys.exit('tools/data is missing the two game files, see README.md')
    work = tempfile.mkdtemp(prefix='undressjacketfix_'); run(CXX + ['-shared', 'mock.cpp', '-lpsapi', '-o', os.path.join(work, 'ViceHook.dll')]); run(CXX + ['host.cpp', '-o', os.path.join(work, 'host.exe')])
    ini = open('undressjacketfix.ini').read(); one = {'CroppedDenim': '0', 'CroppedTank': '0', 'Dev': '1'}
    mine = {'CroppedDenim': '1', 'CroppedTank': '1'}  # the defaults
    # name, part of the mock, settings (None: line left out), quick
    T = [('menu, loading, again', 1, {}, 1), ('other denim lists', 2, {}, 0), ('another mod', 3, {}, 0), ('usual start', 7, {}, 1), ('list in pieces', 9, {}, 1),
         ('normal mode', 15, {'Dev': '0'}, 1), ('no Dev line', 15, {'Dev': None}, 0), ('dev mode', 16, {}, 0), ('game update', 17, mine, 1),
         ('switched off', 5, {'Enabled': '0'}, 1), ('no zones shown', 5, {'ShowZones': ''}, 0), ('cropped denim too', 5, {'CroppedDenim': '1'}, 1),
         ('CroppedTank=1', 5, {'CroppedTank': '1'}, 1), ('CroppedTank=2', 5, {'CroppedTank': '2'}, 1), ("default settings", 18, mine, 1),
         ('SecondList=0', 5, {'SecondList': '0'}, 0), ('Hide=0', 5, {'Hide': '0'}, 0), ('unknown version', 20, {}, 1), ('version known late', 21, {}, 0), ('loaded twice', 22, {}, 1)]
    jobs = []
    for name, part, sets, quick in T:
        if sys.argv[1] in ('quick', 'rest') and bool(quick) != (sys.argv[1] == 'quick'): continue
        d = os.path.join(work, re.sub(r'\W+', '_', name)); os.mkdir(d); text = ini
        for k, v in {**one, **sets}.items():
            line = '' if v is None else '%s=%s\n' % (k, v)
            text, n = re.subn(r'(?m)^%s=.*\n' % k, line, text)
            if not n: text += line
        open(os.path.join(d, 'undressjacketfix.ini'), 'w').write(text)
        for f in ('ViceHook.dll', 'host.exe'): shutil.copy(os.path.join(work, f), d)
        shutil.copy('UndressJacketFix.asi', os.path.join(d, 'undressjacketfix.asi'))
        for f, n in zip(files, 'cl'): shutil.copy(f, os.path.join(d, n))
        if part == 22: shutil.copy('UndressJacketFix.asi', os.path.join(d, 'second.asi'))
        jobs.append((name, d, part))
    bad = tests(jobs)
    if not bad: shutil.rmtree(work, ignore_errors=True)
    sys.exit(bad)
