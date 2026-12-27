import sys,re,subprocess,collections,os,glob
RULES=[('Wiesen','Grass::'),('Ferne Lande','Backdrop|drawDistantLands'),('Partikel','Pfx'),
 ('Indirektes Licht (GI)','Ddgi|Gi|Probes|Surfel'),('Bloom','drawBloom'),
 ('Schatten','Rtsm|Shadow|Vsm|Swrt'),('Himmel, Wolken, Nebel','Cloud|Fog|Sky|Renderer::Renderer|drawSunRays|Epipolar|drawLowFog'),
 ('Raytracing-Strukturen (BLAS/TLAS)','RtScene|buf:as'),
 ('Texturen','implLoadTexture|loadTexture|NormalMaps'),
 ('Bildpuffer (G-Buffer, Tiefe, SMAA, SSAO)','resetViewport|drawSMAA|prepareSSAO|drawUnderwater|Tonemapping|usesZBuffer|usesAttachment|usesImage2d|HiZ|drawDof|Reflections'),
 ('Karten der Welt (Dächer, Küste)','setRoof|CoastMap|RoofMap|SceneGlobals'),
 ('Weltgeometrie und Objekte','Landscape|StaticMesh|ProtoMesh|MegaPool|InstanceStorage|DrawClusters|DrawCommands|DrawBuckets|WorldView|AnimMesh|VisualObjects')]
def cat(c,k):
    if c=='buf:as:dev:L' and 'Landscape' in k: return 'Raytracing-Strukturen (BLAS/TLAS)'
    for n,r in RULES:
        if re.search(r,k) or re.search(r,c): return n
    return 'Sonstiges'
def run(d):
    f=glob.glob(d+'/vram.*')[0]
    out=subprocess.run([sys.executable,'ana.py',f,'--detail','400'],capture_output=True,text=True).stdout
    res=collections.defaultdict(float); tot={}; tracked=collections.defaultdict(float)
    for l in out.splitlines():
        m=re.match(r'TOTAL (\S+) bytes=(\d+)',l)
        if m: tot[m.group(1)]=int(m.group(2))/2**20
        m=re.match(r'\s*([0-9.]+) MiB n=\s*\d+ (\S+)\s+(.*?)\s+\[',l)
        if m:
            c=m.group(2); 
            if ':upload' in c or ':readback' in c: continue
            res[cat(c,m.group(3))]+=float(m.group(1)); tracked[c]+=float(m.group(1))
    for c,v in tot.items():
        if ':upload' in c or ':readback' in c: continue
        rest=v-tracked.get(c,0)
        if rest>0.5:
            res['Texturen' if c.startswith('tex') else ('Raytracing-Strukturen (BLAS/TLAS)' if ':as:' in c else 'Weltgeometrie und Objekte')]+=rest
    return res
runs=sys.argv[1:]
data={r:run('runs/'+r) for r in runs}
keys=sorted({k for d in data.values() for k in d},key=lambda k:-max(d.get(k,0) for d in data.values()))
print('| Kategorie | '+' | '.join(runs)+' |'); print('|---|'+'---|'*len(runs))
for k in keys: print(f'| {k} | '+' | '.join(f'{data[r].get(k,0):.0f}' for r in runs)+' |')
print('| **Summe** | '+' | '.join(f'**{sum(data[r].values()):.0f}**' for r in runs)+' |')
