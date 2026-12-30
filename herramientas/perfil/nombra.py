import json,sys,bisect,subprocess,collections,os
j=json.load(open(sys.argv[1])); NM='D:/msys64/ucrt64/bin/nm.exe'; OD='D:/msys64/ucrt64/bin/objdump.exe'
mods=sorted(j['mods']); used=collections.Counter(); bases=[m[0] for m in mods]
def mod(a):
    i=bisect.bisect(bases,a)-1
    return i if i>=0 and a<mods[i][0]+mods[i][1] else None
for p in j['pilas']:
    for a in p: used[mod(a)]+=1
tab={}
for i in used:
    if i is None or 'windows' in mods[i][2].lower(): continue
    f=mods[i][2]; ib=int([l for l in subprocess.run([OD,'-p',f],capture_output=True,text=True,errors='replace').stdout.splitlines() if l.startswith('ImageBase')][0].split()[1],16)
    o=subprocess.run([NM,'-C','--defined-only',f],capture_output=True,text=True,errors='replace').stdout
    t=sorted((int(l[:16],16)-ib,l[19:]) for l in o.splitlines() if len(l)>19 and l[17] in 'tT'); tab[i]=([x[0] for x in t],[x[1] for x in t])
def name(a):
    i=mod(a)
    if i is None: return '?'
    b=os.path.basename(mods[i][2])
    if i in tab and tab[i][0]:
        n=bisect.bisect(tab[i][0],a-mods[i][0])-1
        if n>=0: return tab[i][1][n][:110]+' ['+b+']'
    return b
N=len(j['pilas']); inc=collections.Counter(); own=collections.Counter()
for p in j['pilas']:
    ns=[name(p[0])]+[name(a-1) for a in p[1:]] if p else ['vacia']
    own[ns[0]]+=1
    for n in set(ns): inc[n]+=1
print('== incluido'); [print('%5.1f%% %s'%(100*c/N,n)) for n,c in inc.most_common(int(sys.argv[2]))]
print('== propio'); [print('%5.1f%% %s'%(100*c/N,n)) for n,c in own.most_common(25)]
