import json,re,sys,glob,os,statistics as st
rows=[]
for d in sorted(glob.glob('runs/*'),key=os.path.getmtime):
    n=os.path.basename(d)
    try: s=json.load(open(d+'/samples.json'))[-1]
    except Exception: continue
    lg=open(d+'/log.txt',errors='replace').read() if os.path.exists(d+'/log.txt') else ''
    gpu=[float(x) for x in re.findall(r'GPU marker intervals average ms=([0-9.]+)',lg)][1:]
    cpu=re.findall(r'simulation=([0-9.]+) record/acquire=([0-9.]+) submit=([0-9.]+)',lg)[1:]
    fps=[int(x) for x in re.findall(r'Status: fps=(\d+)',lg)][1:]
    pg={}
    for f in glob.glob(d+'/vram.*'):
        for t,b in re.findall(r'PAGES type=(\d+) bytes=(\d+)',open(f).read()): pg[t]=int(b)//2**20
    live=0
    for f in glob.glob(d+'/vram.*'):
        for c,b in re.findall(r'TOTAL (\S+) bytes=(\d+)',open(f).read()):
            if c.startswith(('tex','img')) or ':dev:' in c: live+=int(b)
    mem=re.findall(r'Memory after load or save: process MB=(\d+)(?:.*before handing back free memory: process MB=(\d+))?',lg)
    path=re.search(r'rayQuery=(\d).*shadows=(\d)',lg)
    print(f"{n:22s} smi={s.get('vram')} vram_pages={pg.get('1')} live={live//2**20} hostpages={sum(v for k,v in pg.items() if k!='1')} rss={s.get('VmRSS')} anon={s.get('RssAnon')} file={s.get('RssFile')} shm={s.get('RssShmem')} gpu_ms={st.median(gpu) if gpu else 0:.2f} cpu_ms={st.median([sum(map(float,c)) for c in cpu]) if cpu else 0:.2f} fps={st.median(fps) if fps else None} afterload={mem[-1] if mem else None} rq/sh={path.groups() if path else None}")
