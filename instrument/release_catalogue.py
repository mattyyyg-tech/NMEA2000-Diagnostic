# Build rollback catalogue from exact, verified immutable release binaries.
import hashlib,json,re,shutil,sys
from pathlib import Path
dest=Path(sys.argv[1])
current=json.loads((dest/'manifest.json').read_text())
version=current['version']
assert re.fullmatch(r'0\.\d+',version)
known={
 '0.13':'4e13826a150d49a9e1e16399285352d2040493cd1560b648de359e67f5c700ca',
 '0.14':'3b73b7f17e084632d7109594386e02f718c05c118829f3431db0292c5c0e7506',
 '0.15':'733073c15ab01d77d95fdcbb4dfbdec015dc526c8ed8629a26f7bbbc88e1f75b',
 '0.16':'cc338fb2335f893710930892845e8c5e8d9ed91a0ae3d873e425544e76e3ecd1',
}
descriptions={
 '0.26':'PSRAM working buffers, on-demand AIS details, SD polar archives and expanded memory diagnostics.',
 '0.25':'Three-second hold of last valid depth on numerical dashboard; invalid samples do not extend hold.',
 '0.24':'Foreground steering markers, true-wind and waypoint diagnostics, full-size speed with performance percentage below.',
 '0.23':'Four-quadrant numerical dashboard with compact polar percentage beside speed; clean compass and single moving waypoint VMG marker.',
 '0.22':'Selectable automatic ORC no-go or adjustable manual 25–60 degree sector, with persistent settings.',
 '0.21':'Automatic ORC no-go sectors, two-tack steering markers, polar performance diagnostics and persistent gateway defaults.',
 '0.20':'All seven ORC reference polar curves, actual versus target speed percentage and GPS estimate fallback.',
 '0.13':'Compass, weather, guided calibration and Wi-Fi gateway.',
 '0.14':'Original compass layout and independent apparent wind decoding.',
 '0.15':'AIS vessel list, live details and CPA/TCPA.',
 '0.16':'Automatic north-up / heading-up compass and active waypoint marker.',
 '0.17':'Stable stationary true wind, larger wind numbers, maximum-size wind roses and restored wind arrows.',
 '0.18':'Uninterrupted compass rose, adaptive transparent wind digits and removal of the attitude page.',
}
# For future releases, preserve verified hashes from existing catalogue.
index=dest/'releases.json'
if index.exists():
    for r in json.loads(index.read_text())['releases']:
        known[r['version']]=r['sha256']
        descriptions[r['version']]=r['description']
release=json.loads((dest/'release.json').read_text())
assert release['version']==version
known[version]=release['sha256']
# Save current manifest under immutable version name.
(dest/('manifest-v'+version.replace('.','')+'.json')).write_text(json.dumps(current,indent=2)+'\n')
entries=[]
for v in sorted(known,key=lambda v:tuple(map(int,v.split('.'))),reverse=True)[:5]:
    manifest='manifest-v'+v.replace('.','')+'.json'
    m=json.loads((dest/manifest).read_text())
    assert m['version']==v and len(m['builds'])==1 and m['builds'][0]['chipFamily']=='ESP32-S3'
    assert len(m['builds'][0]['parts'])==1
    p=m['builds'][0]['parts'][0]
    sha=known[v];name='instrument-v'+v+'-'+sha[:12]+'.bin'
    assert p['offset']==0 and p['path']==name
    b=(dest/name).read_bytes()
    assert 0x100000<len(b)<16*1024*1024 and b[0]==0xe9 and b[0x8000:0x8002]==bytes.fromhex('aa50') and b[0x100000]==0xe9
    assert hashlib.sha256(b).hexdigest()==sha,(v,'checksum mismatch')
    check='SHA256-v'+v.replace('.','')+'.txt'
    (dest/check).write_text(sha+'  '+name+'\n')
    entries.append(dict(version=v,description=descriptions.get(v,'See build history.'),manifest=manifest,binary=name,sha256=sha,size=len(b),checksum=check))
assert len(entries)==5 and entries[0]['version']==version
index.write_text(json.dumps(dict(latest=version,releases=entries),indent=2)+'\n')
shutil.copyfile(Path(__file__).with_name('installer-v017.html'),dest/'index.html')
print('Verified release catalogue:',', '.join(x['version'] for x in entries))
