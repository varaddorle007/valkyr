# Does gaming mode take over the settings of the old program Headroom? Works on a made-up copy (DH_OLDHR), the real one is only read, never touched. python tests/takeover.py
import os, subprocess, shutil, time, hashlib
R = os.path.abspath(os.path.join(os.path.dirname(__file__), '..')); T = os.path.join(R, 'build', 'pct'); D = os.path.join(T, 'data', 'game'); O = os.path.join(R, 'build', 'gm', 'oldhr'); real = os.path.join(os.environ['LOCALAPPDATA'], 'Programs', 'Headroom', 'data', 'settings.ini'); bad = 0
def ok(n, c, x=''):
    global bad; bad += not c; print('  ok  ' if c else '  BAD ', n, x)
def h(p): return hashlib.md5(open(p, 'rb').read()).hexdigest() if os.path.exists(p) else ''
def rd(p): return open(p, encoding='utf-16').read() if os.path.exists(p) else ''
def go(): subprocess.run([os.path.join(T, 'Valkyr.exe'), '--game', '/tray'], cwd=T, env={**os.environ, 'DH_OLDHR': O, 'DH_SECOND': '1'}, timeout=30)
before = h(real)
for p in (D, O):
    if os.path.isdir(p): shutil.rmtree(p)
os.makedirs(O + '/data'); open(O + '/Headroom.exe', 'w').write('x')
open(O + '/data/settings.ini', 'w', encoding='utf-16').write('[headroom]\noverlay=1\nalpha=45\nfpscap=120\nboost=31\nhotkey=196678\n[apps]\nchrome.exe=2\n[game:mygame.exe]\npath=C:\\Games\\mygame.exe\ngpuold=\nnvold=\nauto=1\nfpscap=90\n')
t = time.time(); go(); print('   ran and ended by itself in %.1f s' % (time.time() - t)); n, o = rd(D + '/settings.ini'), rd(O + '/data/settings.ini')
ok('settings came over', all(x in n for x in ('fpscap=120', 'alpha=45', 'boost=31', 'chrome.exe=2'))); ok('the saved game came over', '[game:mygame.exe]' in n and 'fpscap=90' in n and 'auto=1' in n)
ok('it belongs to one program only now', 'mygame' not in o); ok('the old settings stay for the old program', 'fpscap=120' in o and 'chrome.exe=2' in o)
s = n.replace('alpha=45', 'alpha=70'); open(D + '/settings.ini', 'w', encoding='utf-16').write(s); open(O + '/data/settings.ini', 'w', encoding='utf-16').write(o.replace('alpha=45', 'alpha=10')); go(); ok('it happens once only', 'alpha=70' in rd(D + '/settings.ini'))
open(O + '/data/restore.txt', 'w', encoding='utf-16').write('gamemode\t\t1\t1\n'); go(); ok('what a crash of the old one left is put back', not os.path.exists(O + '/data/restore.txt') and not os.path.exists(D + '/restore.txt'))
ok('the real Headroom was not touched', h(real) == before); print('ALL PASSED' if not bad else str(bad) + ' FAILED')
