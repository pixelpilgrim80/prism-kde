from pathlib import Path
import hashlib, json, os, struct, subprocess, sys, zlib
root = Path(__file__).resolve().parents[4]
report = Path(sys.argv[1]).resolve()
build = report / 'build'
fixtures = report / 'fixtures'
fixtures.mkdir(exist_ok=True)
outputs = report / 'outputs'
outputs.mkdir(exist_ok=True)
seed = build / 'seed/prism-seed-5.x'
legacy = build / 'bridge/seed'
engine = build / 'engine-input-check'
env = os.environ | {'TMPDIR': str(build/'scratch')}

def png(path, width, height, pixel):
    def chunk(tag, data):
        return struct.pack('>I', len(data))+tag+data+struct.pack('>I', zlib.crc32(tag+data))
    raw = b''.join(b'\0'+b''.join(bytes(pixel(x,y)) for x in range(width)) for y in range(height))
    path.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR', struct.pack('>IIBBBBB',width,height,8,6,0,0,0))+
                     chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b''))

png(fixtures/'uniform.png',64,64,lambda x,y:(66,133,244,255))
hues=[(240,28,44,255),(24,166,68,255),(29,81,224,255),(254,185,20,255)]
png(fixtures/'multicolor.png',128,128,lambda x,y:hues[(x//64)+2*(y//64)])
png(fixtures/'alpha.png',128,128,lambda x,y:hues[(x//64)+2*(y//64)][:3]+((0,100,180,255)[(x//64)+2*(y//64)],))
png(fixtures/'transparent.png',32,32,lambda x,y:(190,30,190,0))
png(fixtures/'oversize.png',16385,1,lambda x,y:(0,0,0,255))
png(fixtures/'downsample.png',640,480,lambda x,y:hues[(x//320)+2*(y//240)])
(fixtures/'truncated.png').write_bytes((fixtures/'alpha.png').read_bytes()[:-12])
(fixtures/'empty.png').write_bytes(b'')

def call(*args, **kw):
    return subprocess.run(args,capture_output=True,env=env,**kw)

assert b'--image' in call(seed,'--help',check=True).stdout
for name in ('uniform.png','multicolor.png','alpha.png','transparent.png','downsample.png','sample.jpg'):
    image = fixtures/name if name.endswith('.png') else root/'work/dev/wallpaper/fixtures'/name
    argv=(seed,'--image',image)
    raw=call(*argv,check=True).stdout
    assert raw==call(*argv,check=True).stdout
    payload=json.loads(raw)
    candidates=payload['candidates']
    best=payload['selected_seed']
    assert best==candidates[0] and payload['sha256']==hashlib.sha256(image.read_bytes()).hexdigest()
    bridge=json.loads(call(legacy,image,check=True).stdout)
    assert bridge['sha256']==payload['sha256'] and bridge['seed']==best['argb'][2:].lower()
    assert bridge['used_fallback']==payload['used_fallback']
    assert all(c['position']==i and c['argb_uint32']==int(c['argb'],16) and c['argb_uint32']>>24==255
               for i,c in enumerate(candidates,1))
    pos=len(candidates)
    out=outputs/(image.stem+'.json')
    call(*argv,'--select',str(pos),'--output',out,check=True)
    chosen=json.loads(out.read_bytes())['selected_seed']
    assert chosen==candidates[-1]
    result=call(engine,chosen['argb'][2:],check=True).stdout.decode().strip()
    print(name,payload['sha256'],'candidates',len(candidates),'fallback',bridge['used_fallback'],
          'first',best['argb'],'selected',chosen['argb'],'Engine R4',result)
assert len(json.loads((outputs/'multicolor.json').read_bytes())['candidates'])>1
for name in ('oversize.png','truncated.png','empty.png','nonexistent.png'):
    p=call(seed,'--image',fixtures/name)
    assert p.returncode==1 and not p.stdout
    print(name, p.stderr.decode().strip())
image=fixtures/'uniform.png'
digest=hashlib.sha256(image.read_bytes()).hexdigest()
assert call(seed,'--image',image,'--select','999').returncode==1
assert call(seed,'--image',image,'--output',image).returncode==1
assert hashlib.sha256(image.read_bytes()).hexdigest()==digest
print('Indice fuori intervallo e sovrascrittura immagine respinti.')
