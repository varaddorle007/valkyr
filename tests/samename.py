# Types with the same name in two files of the PC program: the linker may mix them up. Prints nothing when all is well. python tests/samename.py
import re,glob,collections
d=collections.defaultdict(list)
for f in sorted(glob.glob('pc/src/*.cpp')+glob.glob('pc/src/*.h')+glob.glob('pc/src/game/*.cpp')+glob.glob('pc/src/game/*.h')):
    if f.endswith(('dhlight.cpp','dhscreen.cpp')): continue
    s=open(f,encoding='utf8').read()
    depth=0; anon=[]; i=0; ns=[]
    # walk braces, remember namespaces / functions
    tok=re.compile(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|//[^\n]*|/\*.*?\*/|\bnamespace\s*(\w*)\s*\{|\b(?:struct|class|union|enum(?:\s+class)?)\s+(\w+)\s*(?:final\s*)?(?::[^;{(]*)?\{|\{|\}',re.S)
    st=[]
    for m in tok.finditer(s):
        t=m.group(0)
        if t[0] in '"\'/': continue
        if t=='}':
            if st: st.pop()
            continue
        if t.startswith('namespace'): st.append(('ns',m.group(1))); continue
        if m.group(2):
            path=[x for x in st]
            if not any(k=='{' for k,_ in path) and not any(k=='ns' and n=='' for k,n in path): d['::'.join([n for _,n in path]+[m.group(2)])].append(f+':'+str(s.count('\n',0,m.start())+1))
            st.append(('st',m.group(2))); continue
        st.append(('{',''))
for k,v in d.items():
    if len(v)>1: print(k,v)
