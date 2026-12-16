"""Measure SIGN3 stock directly from a recovered plate in Placards/open.json.
The raw coordinates and mount are always in the original (+Z reader) basis.
Reverse writing channels are in the back reader's mirrored X basis.
"""
from math import hypot
from smith import cross,sub
from check import require


def section(v,faces,z,turn):
    """Recover the exact planar face boundary and both X-monotone chains.
    A vertical step has two entries at its X. Retain path order there."""
    links = {}
    for face in faces:
        if any(abs(v[i][2]-z)>.00012 for i in face):
            continue
        for i,j in zip(face,face[1:]+face[:1]):
            if (j,i) in links:
                del links[j,i]
            else:
                links[i,j] = 1
    successor = dict(links.keys())
    require(links and len(successor)==len(links),'Missing or doubled writing edge')
    def uv(i):
        return (turn*v[i][0],v[i][1])
    # On the reverse, flip X to preserve counterclockwise inscription order.
    i = start = min(successor,key=uv)
    allpoints = []
    for _ in links:
        allpoints.append(uv(i))
        i = successor[i]
        if i==start:
            break
    require(i==start and len(allpoints)==len(links),'Unregistered extra aperture')
    paths = [[],[]]
    for a,b in zip(allpoints,allpoints[1:]+allpoints[:1]):
        if abs(b[0]-a[0])<.00001:
            continue
        curve = paths[int(a[0]>b[0])]
        if curve:
            require(abs(curve[-1][0]-a[0])<.00001,'Non-monotone plate')
        if not curve or curve[-1]!=a:
            curve.append(a)
        curve.append(b)
    paths[1].reverse()
    require(all(len(p)>1 and p[0][0]<p[-1][0] for p in paths),'Missing chain')
    return allpoints,paths


def box(part):
    return [[op(p[i] for p in part['vertices']) for i in range(3)] for op in (min,max)]


def stud(peg,hardware,z,turn):
    x,y,r = peg[:3]
    head = []
    for q in hardware:
        if q['role']!='fitting':
            continue
        pts = [(u,v,(t-z)*turn) for u,v,t in q['vertices'] if (t-z)*turn>.0001]
        if pts and max(hypot(u-x,v-y) for u,v,_ in pts)<=2.17*r:
            head.append((q,pts))
    require(head,'Missing fastener at '+str(peg))
    stock = {q['finish'] for q,pts in head}
    require(len(stock)==1,'Composite pin needs explicit metal')
    material = stock.pop()
    code = {'Forged':1,'Lampblack':1,'Bronze':2,'Brass':2,'Oak':0}.get(material)
    require(code is not None,'Unknown stud material '+material)
    radius = max(hypot(u-x,v-y) for _,pts in head for u,v,t in pts)
    depth = max(t for _,pts in head for u,v,t in pts)
    return dict(x=turn*x,y=y,radius=radius,metal=code,depth=depth,
                material=material,parts=[q['name'] for q,_ in head])


def shed(board):
    """Highest large receivers for owner-side canopy/coverage intersection.
    No spill from a flat bracket or vertical board is booked as roof area.
    Coordinates are actual local geometry, always in the front frame."""
    t = {'hood':[],'carriers':[],'straps':[]}
    for p in board['parts']:
        name = p['name']
        if p['role']=='strap':
            t['straps'].append(dict(part=name,box=box(p)))
        if p['role']=='bracket':
            t['carriers'].append(dict(part=name,box=box(p)))
        if p['role']!='hood':
            continue
        v = p['vertices']
        tops = []
        for i,f in enumerate(p['faces']):
            if len(f)!=4:
                continue
            pts = [v[j] for j in f]
            a,b,c = pts[:3]
            n = cross(sub(b,a),sub(c,a))
            if n[1]>.0001:
                tops.append((n[1],i,pts))
        require(tops,'No sky-facing weather table')
        area,i,points = max(tops)
        low = sorted(points,key=lambda p:(p[1],p[0]))[:2]
        high = sorted(points,key=lambda p:(p[1],p[0]))[2:]
        span = sub(low[1],low[0])
        uphill = sub(high[0],low[0])
        lip = sorted([q for q in v if abs(q[1]-min(p[1] for p in v))<.0001])
        require(len(lip)==2 and uphill[1]>.001 and span[0]>1.,'Invalid folded return')
        t['hood'].append(dict(part=name,face=i,top=low[0],span=span,uphill=uphill,
                              lip=lip,grossM2=area*.0001))
    if board['reverse']:
        # Only the uppermost blank's bevel and edge can receive overhead rain
        # without another plank above it. The straps and carrier overlap it.
        p = max((p for p in board['parts'] if p['role']=='blank'),key=lambda p:box(p)[1][1])
        t['head'] = dict(part=p['name'],box=box(p))
    return t


def register(plate,reverse=False):
    require(not reverse or plate['reverse'],'Single reading face')
    turn,z = (-1.,-plate['depth']) if reverse else (1.,0.)
    blanks = {p['name']:p for p in plate['parts'] if p['role']=='blank'}
    hardware = [p for p in plate['parts'] if p['role']!='blank']
    charts,contacts = [],[]
    for ch in plate['charts']:
        q = blanks[ch['name']]
        line,paths = section(q['vertices'],q['faces'],z,turn)
        xs,ys = zip(*line)
        h = [stud(peg,hardware,z,turn) for peg in ch['pegs']]
        contacts.extend((s['x'],s['y'],s['radius'],s['metal']) for s in h)
        contacts.extend((turn*u,v,r,0) for u,v,r in ch['nailHoles'])
        # An eased edge appears at its measured ordinate on each face. Loss
        # on the painted face cannot propagate through to the reverse.
        charts.append(dict(ch,bounds=[min(xs),min(ys),max(xs),max(ys)],
                           seam=paths,profile=line,fasteners=h,
                           cuts=[] if reverse else ch['cuts'],patches=[] if reverse else ch['patches'],
                           pegs=[(p['x'],p['y'],p['radius']) for p in h],
                           nailHoles=[(turn*u,v,r) for u,v,r in ch['nailHoles']]))
    # These volumes are for registration and diagnostics. Do not export as
    # urban collision proxies or treat every box as a weather receiver.
    fittings = [dict(name=p['name'],finish=p['finish'],role=p['role'],bounds=box(p))
                for p in hardware]
    return dict(charts=charts,contacts=contacts,fittings=fittings,water=shed(plate))


def encode(plate,line,pts,reverse=False):
    """Replace the charts-to-contacts block with bearing.encode(plate,line,pts)."""
    data = register(plate,reverse)
    line(len(data['charts']))
    for ch in data['charts']:
        line(*ch['bounds'],int(ch['seed'])&0xffffffff,int(abs(ch['axis'][1])>.7),
             int(ch['cut']=='quartered'))
        for chain in ch['seam']:
            pts(chain)
    line(len(data['contacts']))
    for point in data['contacts']:
        line(*point)


if __name__=='__main__':
    from pathlib import Path
    import json
    import sys
    if len(sys.argv)>1:
        records = json.loads(Path(sys.argv[1]).read_text())
    else:
        from placard import make,catalogue
        records = [make(k) for k in catalogue()]
    for plate in records:
        front = register(plate)
        if plate['reverse']:
            back = register(plate,True)
            require(len(front['contacts'])==len(back['contacts']),'Paired through pins')
        print(plate['key'],len(front['charts']),'blanks',len(front['contacts']),'fixings',
              round(sum(c['grossM2'] for c in front['water']['hood']),5),'gross hood m2')
    # Isolate metal assignment from nominal peg shape. An identical fitting
    # cast in bronze must not produce ferrous traces in the letterpress.
    from placard import make
    trial = make('TeaBoard')
    first = register(trial)['charts'][0]['fasteners'][0]
    require(first['metal']==1 and first['material']=='Forged','Unbound iron')
    for p in trial['parts']:
        if p['name'] in first['parts']:
            p['finish'] = 'Bronze'
    second = register(trial)['charts'][0]['fasteners'][0]
    require(second['metal']==2 and second['radius']==first['radius'],'False iron')
    trial['parts'] = [p for p in trial['parts'] if p['name'] not in first['parts']]
    try:
        register(trial)
    except ValueError as exc:
        if not str(exc).startswith('Missing fastener'):
            raise
    else:
        raise ValueError('Missing head accepted')
    print('Forged to bronze changed metal only, removed head rejected')
