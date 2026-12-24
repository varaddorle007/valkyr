"""Checks the ready-made shortcuts (phone/assets/keys.txt) and, with "icons", takes missing pictures from Android Studio's own copy of the Material icons."""
import re, sys, zipfile, os
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); LIB = os.path.join(R, 'phone', 'assets', 'keys.txt'); RES = os.path.join(R, 'phone', 'res', 'drawable')
JAR = r'C:\Program Files\Android\Android Studio\plugins\android\lib\android.jar'
KEYS = set('ctrl shift alt win enter esc tab space backspace delete insert home end pageup pagedown up down left right plus minus comma period slash semicolon quote backslash grave [ ] numdot numdiv nummul numplus numminus'.split()) | {'num%d' % i for i in range(10)} | {'f%d' % i for i in range(1, 25)} | set('abcdefghijklmnopqrstuvwxyz0123456789')
apps, bad, icons, cur, sec = {}, [], set(), None, None
for n, l in enumerate(open(LIB, encoding='utf8'), 1):
    l = l.strip()
    if not l or l.startswith('//'): continue
    if l[0] == '=':
        f = [x.strip() for x in l[1:].split('|')]; f += [''] * (7 - len(f)); cur = f[0]
        if cur in apps: bad.append((n, 'twice ' + cur))
        apps[cur] = {'name': f[1], 'exe': [x.strip() for x in f[2].split(',') if x.strip()], 'pat': f[3], 'base': f[6], 'sec': {}}
        if not re.fullmatch(r'\d', f[4]): bad.append((n, 'colour ' + f[4]))
        if f[6] and f[6] not in apps: bad.append((n, 'base ' + f[6]))
        for e in apps[cur]['exe']:
            if e != e.lower() or not e.endswith('.exe'): bad.append((n, 'exe ' + e))
    elif l[0] == '#': sec = l[1:].strip(); apps[cur]['sec'][sec] = []
    else:
        for it in l.split(';'):
            m = re.fullmatch(r'\s*([^=]+)=([^:]*):([a-z0-9_]+)(?:@(\S+))?\s*', it)
            if not m: bad.append((n, 'item ' + it)); continue
            name, combo, icon, cmd = m.groups(); icons.add(icon); apps[cur]['sec'][sec].append((name, combo, icon, cmd))
            for c in combo.split(' '):
                ks = c.split('+') if c else []
                for k in ks:
                    if k not in KEYS: bad.append((n, f'key {k!r} in {it}'))
            if len(name) > 16: bad.append((n, 'long name ' + name))
for a, d in apps.items():
    for s, i in d['sec'].items():
        nm = [x[0] for x in i]
        for x in set(nm):
            if nm.count(x) > 1: bad.append((0, f'{a}/{s}: {x} twice'))
have = {f[2:-4] for f in os.listdir(RES) if f.startswith('i_')}; miss = sorted(icons - have)
if 'icons' in sys.argv and miss:
    z = zipfile.ZipFile(JAR); names = set(z.namelist())
    for i in miss:
        p = f'images/material/icons/materialicons/{i}/baseline_{i}_24.xml'
        if p not in names: bad.append((0, 'no picture ' + i)); continue
        x = z.read(p).decode(); x = re.sub(r'\s*android:tint="[^"]*"', '', x); x = re.sub(r'\s*android:autoMirrored="[^"]*"', '', x); x = re.sub(r'android:fillColor="[^"]*"', 'android:fillColor="#FFFFFFFF"', x)
        open(os.path.join(RES, f'i_{i}.xml'), 'w', encoding='utf8', newline='\n').write(x)
    have = {f[2:-4] for f in os.listdir(RES) if f.startswith('i_')}; miss = sorted(icons - have)
for b in bad: print('BAD', *b)
print(len(apps), 'programs,', sum(len(i) for d in apps.values() for i in d['sec'].values()), 'shortcuts,', len(icons), 'pictures,', len(miss), 'missing', miss[:60])
sys.exit(1 if bad or miss else 0)
