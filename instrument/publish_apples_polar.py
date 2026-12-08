"""Generate website polar chart and CSV from the exact firmware ORC table."""
import csv, html, math, re, sys
from pathlib import Path
source=Path(__file__).with_name('apples_polar.h').read_text()
out=Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
block=source.split('constexpr double rows[7][21]=',1)[1].split(';',1)[0]
rows=[list(map(float,m.split(','))) for m in re.findall(r'\{([^{}]+)\}',block)]
assert len(rows)==7 and all(len(row)==21 for row in rows)
assert [r[0] for r in rows]==[6,8,10,12,14,16,20]
points=[]
for row in rows:
    w=row[0]
    pairs=list(zip(row[1::2],row[2::2]))
    assert all(0<a<=180 and 0<v<12 for a,v in pairs)
    assert all(a<b for (a,_),(b,_) in zip(pairs,pairs[1:]))
    points.extend((w,a,v) for a,v in pairs)
assert len(points)==70
with (out/'apples-polar.csv').open('w',newline='') as f:
    writer=csv.writer(f)
    writer.writerow(['true_wind_kn','true_wind_angle_deg','target_stw_kn'])
    writer.writerows(points)
colors=['#8bb5ff','#00d7f0','#45e58e','#e7ed52','#ffad46','#ff737b','#d9a0ff']
def xy(a,v):
    rad=math.radians(a)
    return (300+v*20*math.sin(rad),300-v*20*math.cos(rad))
svg=['<svg viewBox="0 0 600 600" width="100%" role="img" aria-label="Seven ORC reference polar curves on port and starboard tacks">']
for a in range(0,360,30):
    x,y=xy(a,12)
    svg.append(f'<path d="M300 300 L{x:.2f} {y:.2f}" stroke="#344b5c"/>')
    x,y=xy(a,13)
    svg.append(f'<text x="{x:.2f}" y="{y:.2f}" text-anchor="middle" dominant-baseline="central" fill="#dbe5ec" font-size="12">{min(a,360-a)}°</text>')
for v in (2,4,6,8,10,12):
    svg.append(f'<circle cx="300" cy="300" r="{v*20}" fill="none" stroke="#344b5c"/>')
    svg.append(f'<text x="306" y="{300-v*20+12}" fill="#b9cbd7" font-size="11">{v} kn</text>')
for row,color in zip(rows,colors):
    for side in (-1,1):
        pts=' '.join(f'{x:.2f},{y:.2f}' for x,y in (xy(side*a,v) for a,v in zip(row[1::2],row[2::2])))
        svg.append(f'<polyline points="{pts}" fill="none" stroke="{color}" stroke-width="2.5" stroke-linejoin="round"/>')
svg.append('</svg>')
legend=' '.join(f'<span style="color:{c}">● {r[0]:g} kn</span>' for r,c in zip(rows,colors))
table=''.join(f'<tr><td>{w:g}</td><td>{a:g}</td><td>{v:g}</td></tr>' for w,a,v in points)
page='''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>She's Apples II — ORC reference polar</title><style>
body{background:#101d2a;color:#eef6ff;font:16px/1.5 system-ui;max-width:780px;margin:24px auto;padding:16px}a{color:#8edaff}svg{background:#071722;border-radius:12px}span{display:inline-block;margin:4px 8px}table{border-collapse:collapse;width:100%;font-variant-numeric:tabular-nums}th,td{padding:6px 10px;border-bottom:1px solid #344b5c;text-align:right}th{color:#8edaff}h1{line-height:1.15}
</style><a href="index.html">Back to installer</a><h1>She's Apples II — AUS 4527</h1>
<p>ORC VPP reference: seven true-wind speeds, 6–20 knots, predicted boat speed through water. This is the same data embedded in the small-screen firmware and Android companion app. The plotted curves are mirrored for both tacks and connect only supplied points. No extrapolation or sail-specific claims.</p>
<p><a href="https://offwind.org/orc/5b0f27c6-bc7b-44e9-8f39-e1517d953b99">Source reference recorded in project</a> · <a href="apples-polar.csv" download>Download CSV</a></p>
''' + ''.join(svg) + '<p>'+legend+'''</p><p>Performance = actual boat speed ÷ target speed × 100. GPS-based results are estimates and can be affected by current.</p>
<h2>Reference data (70 points)</h2><table><thead><tr><th>TWS (kn)</th><th>TWA (°)</th><th>Target STW (kn)</th></tr></thead><tbody>'''+table+'</tbody></table></html>'
(out/'apples-polar.html').write_text(page,encoding='utf-8')
print('Generated reference chart and CSV: 70 points, seven wind speeds.')
