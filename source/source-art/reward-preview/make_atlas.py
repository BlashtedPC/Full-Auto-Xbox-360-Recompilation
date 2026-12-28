from pathlib import Path
import base64, json, re, sys, xml.etree.ElementTree as ET, struct
from html import escape
lane=Path.cwd()
integration=lane.parent/'FullAuto-Beta-Integration'
art=lane.parent/'FullAuto-Prestige-Art'
manifest=json.loads((art/'manifest.json').read_text(encoding='utf-8'))['artwork']
items=[]
cols=5
for row in manifest:
    items.append((row['id'],row['name'],art/row['asset']))
for f in sorted((integration/'garage-reward-concepts').glob('*.svg')):
    items.append((f.stem,f.stem.replace('-',' ').title(),f))
streak=lane.parent/"FullAuto-PlayStreak-QA"
for row in json.loads((streak/"play-streak-original-art.json").read_text(encoding="utf-8"))["artwork"]:
    items.append((row["id"],row["name"],streak/row["asset"]))
assert len(items)==len({x[0] for x in items})
rows=(len(items)+cols-1)//cols
w,h=192,120
names=[]
cells=[]
for key,name,f in items:
    if not re.fullmatch(r'[a-z0-9-]+',key): raise ValueError(key)
    raw=f.read_bytes()
    root=ET.fromstring(raw)
    for node in root.iter():
        if node.tag.split('}')[-1] not in {'svg','title','desc','g','defs','path','rect','circle','ellipse','polygon','line','polyline','linearGradient','radialGradient','pattern','stop','text','tspan','clipPath','mask'}: raise ValueError((key,node.tag))
        if any(a.lower().startswith('on') or ('href' in a) or ('javascript:' in v.lower()) or ('url(' in v.lower() and not all(x.strip().startswith('#') for x in re.findall(r'url\(([^)]*)\)',v.lower()))) for a,v in node.attrib.items()): raise ValueError(key)
    dims=[float(s) for s in root.attrib['viewBox'].replace(',',' ').split()]
    aspect=max(.3,min(7.,dims[2]/dims[3]))
    group=('nameplates' if 'nameplate' in key or key in {'weekend-pit-pass','weekend-photo-finish','weekend-overnight-crew'} or re.fullmatch(r'prestige-\d\d|master-prestige',key) else
           'plates' if 'plate' in key else 'decals' if 'decal' in key else 'paint')
    names.append((key,name,group,aspect))
    cells.append('<div><img alt="" src="data:image/svg+xml;base64,'+base64.b64encode(raw).decode('ascii')+'"></div>')
metadata={'cols':cols,'rows':rows,'width':w*cols,'height':h*rows,'names':names}
(lane/'atlas.json').write_text(json.dumps(metadata,indent=2),encoding='utf8')
(lane/'atlas.html').write_text('<!doctype html><meta charset="utf-8"><meta http-equiv="Content-Security-Policy" content="default-src \'none\'; img-src data:; style-src \'unsafe-inline\'"><style>body{margin:0;background:#0b141e;display:grid;grid-template-columns:repeat(5,192px)}div{display:grid;place-items:center;width:192px;height:120px}img{width:184px;height:112px;object-fit:contain}</style>'+''.join(cells),encoding='utf8')
