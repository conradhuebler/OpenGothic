import sys,re,subprocess,collections,glob,json
RULES=[('Musik (Instrumente als Samples)','Dm_alloc|DmSynth|DmLoader|Dm[A-Z]'),
 ('Level: Rohnetz der Welt','MeshChunkType'),('Level: gepacktes Netz für die Grafikkarte','PackedMesh'),
 ('Level: Kollision','DynamicWorld|PhysicVbo|PhysicMesh|CollisionWorld'),
 ('Level: Objekte und Karten (Dächer, Wiesen, Küste, Fenster, Karte)','Resources::loadWorld|RoofMap|MeadowMap|CoastMap|WorldMap|WindowData|FallMap|WayMatrix|WorldStream'),
 ('Animationen','Animation'),('Skripte (Daedalus-VM, Mod-Speicher)','GameScript|Mem32|loadScript|createPhoenixVm|DirectMemory'),
 ('Partikel','Pfx'),('Wiesen','Grass'),
 ('Shader und Pipelines','Shaders::|VPipeline|VCompPipeline|VShader'),
 ('Zeichenlisten der Objekte','VisualObjects|InstanceStorage|DrawClusters|DrawBuckets|DrawCommands'),
 ('Ton','Sound|ALC|alc|Context'),('Treiber und Bibliotheken','extern')]
def cat(k):
    for n,r in RULES:
        if re.search(r,k): return n
    return 'Sonstiges (große Blöcke)'
def run(d):
    f=glob.glob(d+'/heap.*')[0]
    out=subprocess.run([sys.executable,'ana.py',f,'--detail','4000'],capture_output=True,text=True).stdout
    res=collections.defaultdict(float); mi={}
    for l in out.splitlines():
        m=re.match(r'MALLINFO arena=(\d+) mmap=(\d+) inuse=(\d+) free=(\d+)',l)
        if m: mi=dict(zip(('arena','mmap','inuse','free'),[int(x)/2**20 for x in m.groups()]))
        m=re.match(r'\s*([0-9.]+) MiB n=\s*\d+ heap\s+(.*?)\s+\[',l)
        if m: res[cat(m.group(2))]+=float(m.group(1))
    tracked=sum(res.values())
    res['Kleine Blöcke unter 16 KB (nicht zugeordnet)']=mi['inuse']+mi['mmap']-tracked
    res['Frei, aber vom Programm gehalten']=mi['free']
    s=json.load(open(d+'/samples.json'))[-1]
    return res,s
runs=sys.argv[1:]
data={r:run('runs/'+r) for r in runs}
keys=sorted({k for d,_ in data.values() for k in d},key=lambda k:-max(d.get(k,0) for d,_ in data.values()))
print('| Kategorie | '+' | '.join(runs)+' |'); print('|---|'+'---|'*len(runs))
for k in keys: print(f'| {k} | '+' | '.join(f'{data[r][0].get(k,0):.0f}' for r in runs)+' |')
print('| **Summe Heap** | '+' | '.join(f'**{sum(data[r][0].values()):.0f}**' for r in runs)+' |')
for lab,key in (('Prozess gesamt (RSS)','VmRSS'),('davon eigener Speicher (anonym)','RssAnon'),('davon Dateien (Spielarchive, Programm)','RssFile'),('davon geteilt mit dem Treiber','RssShmem')):
    print(f'| {lab} | '+' | '.join(str(data[r][1][key]) for r in runs)+' |')
