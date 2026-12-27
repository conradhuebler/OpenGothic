#!/usr/bin/env python3
# usage: run.py name mod size [key=val ...] [--args "-rt 0"] [--secs 60] [--heap] [--bin path] [--slot n] [--photo file]
import os,sys,subprocess,time,shutil,re,json
from pathlib import Path
H=Path.home(); ROOT=Path(__file__).resolve().parent
G=H/'Games/gog/gothic-ii/drive_c/GOG Games/Gothic 2 Gold'
SP=H/'Games/gog/gothic-ii/drive_c/users/conrad/AppData/Roaming/Clockwork Origins/Spine/mods'
PATCH=sum([['-overlay',str(SP/n)] for n in ('330','361','357')],[])
MODS={'gold':(PATCH,[],H/'Games/opengothic/gothic-2-gold'),
      'odyssee':(PATCH+['-overlay',str(SP/'9')],['-game:ODYSSEE.ini'],H/'Games/opengothic/odyssee'),
      'freiberg':(['-overlay',str(H/'Games/opengothic/mods/freiberg')],['-game:Freiberg.ini'],H/'Games/opengothic/freiberg')}
def ini_set(text,sec,key,val):
    lines=text.split('\n'); cur=None; out=[]; done=False; secseen=False
    for l in lines:
        s=l.strip()
        if s.startswith('['):
            if cur==sec and not done: out.append(f'{key}={val}'); done=True
            cur=s[1:-1]; secseen|=cur==sec
        elif cur==sec and s.split('=')[0]==key:
            if done: continue
            l=f'{key}={val}'; done=True
        out.append(l)
    if not done:
        if not secseen: out.append(f'[{sec}]')
        out.append(f'{key}={val}')
    return '\n'.join(out)
def others(own=None):
    r=[]
    for p in Path('/proc').iterdir():
        if not p.name.isdigit() or (own and int(p.name)==own): continue
        try: c=(p/'cmdline').read_bytes().split(b'\0')
        except Exception: continue
        exe=os.path.basename(c[0]) if c else b''
        if b'Gothic2Notr' in exe or (b'-g' in c and any(b'Gothic 2 Gold' in x or b'-game:' in x for x in c)): r.append(p.name)
    return r
a=sys.argv[1:]; name,mod,size=a[:3]; a=a[3:]
opt={'args':'','secs':'60','bin':str(ROOT/'Gothic2Notr-lowend-meas'),'slot':'1','photo':'','save':'','wait':'1800','dumps':'','env':'','inifile':''}
flags=set(); sets={}
i=0
while i<len(a):
    if a[i] in('--heap','--vsync','--nosave'): flags.add(a[i])
    elif a[i].startswith('--'): opt[a[i][2:]]=a[i+1]; i+=1
    else:
        k,v=a[i].split('=',1); sec,key=k.split('.') if '.' in k else ('PATCHES',k); sets[(sec,key)]=v
    i+=1
PRE={'drawDistance':(100,300,500),'clouds3d':(0,0,1),'sunRays':(0,100,100),'lowClouds':(0,100,100),'groundFog':(0,100,100),'steam':(0,100,100),
     'ENGINE.giMethod':(0,0,3),'ENGINE.zCloudShadowScale':(0,1,1),'bloom':(0,1,1),'sharpen':(0,1,1),'heatHaze':(0,100,100),'ENGINE.bumpMapping':(0,1,1),
     'normalMaps':(0,1,1),'stainedGlass':(0,100,100)}
if 'preset' in opt:
    lv={'low':0,'medium':1,'high':2}[opt['preset']]
    for k,v in PRE.items():
        sec,key=k.split('.') if '.' in k else ('PATCHES',k); sets.setdefault((sec,key),str(v[lv]))
out=ROOT/'runs'/name
if out.exists(): shutil.rmtree(out)
out.mkdir(parents=True)
over,game,home=MODS[mod]
text=(Path(opt['inifile']) if opt['inifile'] else home/'Gothic.ini').read_text(errors='surrogateescape')
sets={('PATCHES','autosave'):0,**sets}
for (s,k),v in sets.items(): text=ini_set(text,s,k,v)
(out/'Gothic.ini').write_text(text,errors='surrogateescape')
cmd=[opt['bin'],'-g',str(G),*over,*game,'-window','-devmode']
if '--nosave' not in flags:
    src=Path(opt['save']) if opt['save'] else home/f"save_slot_{opt['slot']}.sav"
    shutil.copy(src,out/'save_slot_1.sav'); cmd+=['-save','1']
cmd+=opt['args'].split()
env=dict(os.environ,OG_TEST_WINDOW='1',ALSOFT_DRIVERS='null',OG_PERF_SIZE=size,OG_MEM_LOG=str(out/'vram'))
if '--vsync' not in flags: env['OG_PERF_NOVSYNC']='1'
if '--heap' in flags: env['LD_PRELOAD']=str(ROOT/'memtrack.so'); env['OG_HEAP_LOG']=str(out/'heap')
for kv in opt['env'].split():
    k,v=kv.split('=',1); env[k]=v
if opt['photo']: env['OG_PHOTO']=opt['photo']; env['OG_PHOTO_OUT']=str(out)
t0=time.time()
while others():
    if time.time()-t0>float(opt['wait']): sys.exit('ABORT: game running: '+str(others()))
    time.sleep(5)
time.sleep(1)
if others(): sys.exit('ABORT: game started')
log=open(out/'console.log','wb')
p=subprocess.Popen(cmd,cwd=out,env=env,stdout=log,stderr=subprocess.STDOUT)
secs=float(opt['secs']); t0=time.time(); samples=[]
dumps=[float(x) for x in opt['dumps'].split(',') if x] or [secs-4]
def smi():
    q=subprocess.run(['nvidia-smi','--query-compute-apps=pid,used_memory','--format=csv,noheader,nounits'],capture_output=True,text=True).stdout
    for l in q.splitlines():
        f=l.split(',')
        if int(f[0])==p.pid: return int(f[1])
def rss():
    try:
        s=Path(f'/proc/{p.pid}/status').read_text()
        return {k:int(re.search(k+r':\s+(\d+)',s).group(1))//1024 for k in ('VmRSS','RssAnon','RssFile','RssShmem')}
    except Exception: return None
aborted=False
while p.poll() is None and time.time()-t0<secs:
    time.sleep(1)
    if others(p.pid): aborted=True; break
    t=time.time()-t0
    samples.append(dict(t=round(t,1),vram=smi(),**(rss() or {})))
    if dumps and t>=dumps[0]:
        lab=f'{int(dumps[0])}'; dumps.pop(0)
        for f in ('vram','heap'):
            if f=='heap' and '--heap' not in flags: continue
            (out/(f+'.req')).write_text(lab+'\n')
        for _ in range(100):
            if not (out/'vram.req').exists() and not (out/'heap.req').exists(): break
            time.sleep(0.2)
rc=p.poll()
if rc is None:
    p.terminate()
    try: p.wait(10)
    except Exception: p.kill(); p.wait()
log.close()
for f in out.glob('save_*.sav'): f.unlink()
(out/'samples.json').write_text(json.dumps(samples))
last=samples[-1] if samples else {}
print(name,'ABORTED(other game)' if aborted else '', 'rc',rc,'last',last,'peak vram',max([s['vram'] or 0 for s in samples],default=0))
lg=(out/'log.txt').read_text(errors='replace') if (out/'log.txt').exists() else ''
for l in lg.splitlines():
    if l.startswith(('Status:','Frame timings: GPU','Frame timings: slowest','Render path','Loading save','Memory after','Hardware:','Textures:','Shadow map')) or 'rror' in l[:40]: print('  ',l[:230])
