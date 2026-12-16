"""Build board-local positive-Z metal copy without changing registered boards.
Requires Signwriter on sys.path. All measurements are cm, including clear gaps.
"""
from collections import Counter
from math import hypot,cos,sin,pi,isfinite
from hashlib import sha256
from struct import pack,unpack
import json
from signwork import Face, polyline
from boundaries import loops,area
from relief import groups,blocks,check_mesh,inside,distance,line_distance,orient

def _bounds(v):
    x,y=zip(*v)
    return min(x),min(y),max(x),max(y)

def _extent(info,point):
    a,b,d,e=info
    x,y=point
    return min(x-a,d-x,y-b,e-y)

def _clearance(p,links):
    x,y=p
    if sum((a[1]>y)!=(b[1]>y) and x<a[0]+(y-a[1])*(b[0]-a[0])/(b[1]-a[1])
           for a,b in links)%2==0:return -1.
    return min(line_distance(p,a,b) for a,b in links)

def lands(board):
    """Reconstruct the top polygons. Triangulation diagonals are not seams.
    This follows the actual chipped edge and mortise easing of each blank."""
    charts={c['name']:c for c in board['charts']}
    patches={}
    for part in board['parts']:
        if part['role']!='blank':continue
        name=part['name']
        if name not in charts or name in patches or part['finish']!=board['surface']:
            raise ValueError('Unregistered support '+name)
        vertices=part['vertices']
        if abs(min(p[2] for p in vertices)+board['depth'])>.0002:
            raise ValueError('Unexpected board gauge')
        counts=Counter()
        for face in part['faces']:
            if not all(abs(vertices[i][2])<.00001 for i in face):continue
            if area([tuple(vertices[i][:2]) for i in face])<=0:raise ValueError('Inverted board land '+name)
            counts.update(tuple(sorted(e)) for e in polyline(face))
        border=[pair for pair,n in counts.items() if n==1]
        degree=Counter(i for e in border for i in e)
        if not border or max(counts.values())>2 or any(d!=2 for d in degree.values()):
            raise ValueError('Incomplete writing surface '+name)
        links=[(tuple(vertices[i][:2]),tuple(vertices[j][:2]))for i,j in border]
        chart=charts[name]
        patches[name]=(links,tuple(chart['pegs'])+tuple(chart.get('nailHoles',())))
    if not patches or set(patches)!=set(charts):raise ValueError('Missing registered blank')
    return patches

def contact(p,land):
    links,holes=land
    room=_clearance(p,links)
    for x,y,r in holes:room=min(room,hypot(p[0]-x,p[1]-y)-r)
    return room

def _interference(board,front,depth):
    obstacles=[]
    for part in board['parts']:
        if part['role']=='blank':continue
        vertices=part['vertices']
        for f in part['faces']:
            pts=[vertices[i] for i in f]
            if min(z for x,y,z in pts)>front or max(z for x,y,z in pts)<-depth:continue
            xy=[(x,y) for x,y,z in pts]
            obstacles.append((_bounds(xy),xy,part['name']))
    return obstacles

def _cross(a,b,p,q):
    if max(a[0],b[0])<min(p[0],q[0]) or min(a[0],b[0])>max(p[0],q[0]):return False
    if max(a[1],b[1])<min(p[1],q[1]) or min(a[1],b[1])>max(p[1],q[1]):return False
    return orient(a,b,p)*orient(a,b,q)<=0 and orient(p,q,a)*orient(p,q,b)<=0

def _frame_check(group,window,fixtures):
    edges=[e for ring in group for e in polyline(ring)]
    l,b,r,t=_bounds(group[0])
    if min(l-window[0],b-window[1],window[2]-r,window[3]-t)<-.0001:
        raise ValueError('Relief outside the registered clear face')
    for (x,y,u,v),poly,name in fixtures:
        if u<l or x>r or v<b or y>t:continue
        if (any(_clearance(p,edges)>=0 for p in poly) or any(inside(p,poly) for p in group[0])
                or any(_cross(a,q,c,d)for a,q in edges for c,d in polyline(poly))):
            raise ValueError('Metal touches existing fitting '+name)
    return edges,(l,b,r,t)

def _stations(edges,bounds,patches):
    # Propose centres from chords of the *filled* outline. This resolves
    # opposing walls of a B or 8 without anchoring through a counter.
    result=[]
    for axis in (0,1):
        low=bounds[axis];high=bounds[axis+2]
        for row in range(17):
            f=low+(high-low)*(row+.5)/17
            other=1-axis
            pairs=sorted(a[other]+(f-a[axis])*(b[other]-a[other])/(b[axis]-a[axis])
                for a,b in edges if (a[axis]>f)!=(b[axis]>f))
            for a,b in zip(pairs[::2],pairs[1::2]):
                if b-a<.025:continue
                v=(a+b)*.5
                p=(v,f) if axis else (f,v)
                radius=_clearance(p,edges)
                if radius<.01:continue
                for name,land in patches.items():
                    blank=contact(p,land)
                    if blank<.024:continue
                    result.append((p,name,blank,radius))
    return result

def _select(options,span,required,desired):
    # Each fixing has a broad head inside the metal, a smaller shoulder
    # against the wood and a peg penetrating only the forward solid zone.
    candidates=[]
    for p,name,board,letter in options:
        r=min(desired,(board-.082)/1.52,(letter-.044)/1.52)
        if r>=.057:
            candidates.append(dict(xy=p,land=name,shaftRadius=r,shoulderRadius=1.48*r,
                                   boardClearance=board,letterClearance=letter))
    if not candidates:return []
    def quality(a):
        return (.42+.58*a['shaftRadius']/desired)*(.86+.14*min(1.,a['letterClearance']/(desired*3)))
    centre=tuple(sum(k['xy'][j] for k in candidates)/len(candidates) for j in (0,1))
    first=max(candidates,key=lambda a:quality(a)*(1+(.9 if required>1 else -.9)*distance(a['xy'],centre)/span))
    chosen=[first]
    for i in range(required-1):
        def space(a):return min(distance(a['xy'],b['xy']) for b in chosen)
        best=max(candidates,key=lambda a:space(a)*quality(a))
        if space(best)<max(3.2*desired,span*(.35 if i==0 else .18)):break
        chosen.append(best)
    return chosen

def _fixing(mount,length,gap,thick,small):
    x,y=mount['xy'];r=mount['shaftRadius'];head=mount['shoulderRadius']
    # The underside enters the blank and the upper shoulder enters the
    # metal. Neither end is a coplanar z=0 disk. The small square lug
    # resists rotation. Stand-off fittings use two or more shouldered pins.
    peak=gap+min(.065,.24*thick)
    if small:
        section=[(-length,.78*r),(-length*.75,r),(-.022,r),(gap*.54,head),(peak,head)]
        sides=4
    else:
        section=[(-length,.72*r),(-length*.72,r),(-.026,r),(.014,head),
                 (.046,head),(.058,r*1.06),(gap-.062,r*1.06),(gap-.031,head),(peak,head)]
        sides=8
    if any(a[0]>=b[0] for a,b in zip(section,section[1:])):raise ValueError('Impossible fixing profile')
    phase=pi/sides
    points=[(x+u*cos(phase+2*pi*i/sides),y+u*sin(phase+2*pi*i/sides),z)
            for z,u in section for i in range(sides)]
    polys=[]
    for j in range(len(section)-1):
        for k in range(sides):
            a=j*sides+k;b=j*sides+(k+1)%sides
            polys.append((a,b,b+sides,a+sides))
    top=len(points)-sides
    for i in range(1,sides-1):
        polys.extend(((0,i+1,i),(top,top+i,top+i+1)))
    check_mesh(points,polys,0)
    return points,polys

def _part(name,role,finish,mesh):
    v,f=mesh
    return dict(name=name,role=role,finish=finish,vertices=v,faces=f)

def _cap_diagonals(v,faces):
    # Very short serifs can leave a nearly collinear triangle under an
    # otherwise good cap. Keep all the cutter's points. Flip an interior
    # diagonal only if both replacement faces retain orientation at Maya
    # mesh precision and in the original drawing.
    rounded=[unpack('ff',pack('ff',x,y)) for x,y,z in v]
    # Guard the altitude as well as doubled area. A long, slender face
    # can keep its winding on one side of a board and invert on the other.
    guard=max(1.e-6,max(max(abs(x),abs(y)) for x,y,z in v)*2.**-22)
    output=list(faces)
    caps=[i for i,f in enumerate(faces)
          if len(f)==3 and v[f[0]][2]==v[f[1]][2]==v[f[2]][2]]
    def strength(f,sign):
        i,j,k=f
        longest=max(distance(v[a],v[b]) for a,b in polyline(f))
        return min(sign*orient(q[i],q[j],q[k]) for q in (v,rounded))-max(1.e-7,longest*guard)
    # A row of nearly collinear ears can fail as a group. Peel the first
    # repairable pair and revisit its neighbours until the whole chain
    # has a stable diagonal. Every flip removes at least one bad triangle.
    signs={i:1 if orient(*(v[a] for a in output[i]))>0 else -1 for i in caps}
    weak={i for i in caps if strength(output[i],signs[i])<=0}
    while weak:
        before=len(weak)
        for i in sorted(weak):
            if i not in weak:continue
            f=output[i]
            sign=signs[i]
            choices=[]
            for j in caps:
                if j==i or signs[j]!=sign:continue
                g=output[j]
                if len(set(f).intersection(g))!=2:continue
                a=next(k for k in range(3) if f[k] not in g)
                b,c,d=f[a],f[(a+1)%3],f[a-1]
                e=next(k for k in g if k not in f)
                left=(b,c,e)
                right=(b,e,d)
                room=min(strength(left,sign),strength(right,sign))
                if room>0:choices.append((room,j,left,right))
            if choices:
                _,j,output[i],output[j]=max(choices)
                weak.remove(i)
                weak.discard(j)
        if len(weak)==before:raise ValueError('No stable diagonal in metal counter')
    return output

def make(plate,face,medium='cut',depth=.60,bevel=.045,gap=None):
    """Return a separate metal assembly. All coordinates are local. The
    support and its saved registration are read-only. Use once at authoring."""
    if medium not in ('cast','cut') or medium not in plate['inscription'] or plate['transparent']:
        raise ValueError('Unsupported raised lettering for this board')
    if not (isfinite(depth+bevel) and 0<bevel<depth*.56 and .08<=depth<=2.5):
        raise ValueError('Relief depth and bevel in cm')
    if gap is not None and not (0<=gap<=1. and isfinite(gap)):
        raise ValueError('Stand-off in cm')
    wood=plate['surface'].endswith('Oil')
    if not wood and (plate['surface'] not in ('BlackCasting','Brass') or medium!='cast' or gap):
        raise ValueError('This metal backing only takes integral casting')
    surface=lands(plate)
    hardware=_interference(plate,depth+(gap if gap is not None else .54),.31*plate['depth'])
    basis=loops(face)
    parts=[];seats=[]
    for number,group in enumerate(groups(basis)):
        edges,box=_frame_check(group,plate['clear'],hardware)
        width=box[2]-box[0];height=box[3]-box[1]
        reach=max(width,height)
        positions=_stations(edges,box,surface)
        if not positions:raise ValueError('No real bearing face for raised copy')
        compact=reach<8.
        pin=min(.184,max(.079,.057+reach*.0067))
        anchors=[]
        if not wood:
            kind='integral'
        elif reach<1.7 or gap==0:
            kind='flush'
        else:
            count=1 if reach<4.5 else 2 if reach<28. else 3
            anchors=_select(positions,reach,count,pin)
            if len(anchors)<min(2,count):
                if gap or reach>6.:raise ValueError('Insufficient wall for mechanical supports')
                anchors=[]
            kind='lug' if anchors and (compact or gap is not None and gap<.16) else 'stud' if anchors else 'flush'
        if gap and not anchors:raise ValueError('A free-standing dot cannot carry this gap')
        foot=min(depth*.12,plate['depth']*.06,.029)
        if kind in ('integral','flush'):
            z=-foot
            body=depth+foot
        else:
            z=gap if gap is not None else (.042 if compact else min(.49,.124+reach*.012))
            body=depth
        # Choose the actual timber face, even for a point bedded directly
        # in a prepared seat. A small point cannot float above an open seam.
        bearing=max(positions,key=lambda a:min(a[2],a[3]))
        if kind=='flush' and min(bearing[2:])<.045:raise ValueError('Flush seat over a split')
        label='Piece%04d'%number
        local=Face()
        local.paths=[(j!=0,ring) for j,ring in enumerate(group)]
        vertices,faces,_=next(blocks(local,body,bevel))
        shifted=[(x,y,t+z)for x,y,t in vertices]
        faces=_cap_diagonals(shifted,faces)
        check_mesh(shifted,faces,len(group)-1)
        finish=plate['surface'] if kind=='integral' else ('Bronze' if medium=='cast' else 'Brass')
        parts.append(_part(label,'metalLetter',finish,(shifted,faces)))
        for i,a in enumerate(anchors):
            length=min(.29*plate['depth'],max(.52,a['shaftRadius']*7.4))
            fitting=label+'Leg'+str(i)
            a.update(embed=length,part=fitting)
            mesh=_fixing(a,length,z,depth,kind=='lug')
            parts.append(_part(fitting,'letterFixing','Bronze',mesh))
        seats.append(dict(letter=label,kind=kind,backZ=z,frontZ=z+body,land=bearing[1],
                          witness=bearing[0],anchors=anchors,holes=len(group)-1))
    if not parts:raise ValueError('Empty inscription')
    identity=[plate['key'],plate['seed'],plate['size'],plate['surface'],medium,depth,bevel,gap,face.paths]
    key=sha256(json.dumps(identity,separators=(',',':')).encode()).hexdigest()
    return dict(board=plate.get('id',plate['key']),key=key,medium=medium,parts=parts,seats=seats,
                depth=depth,bevel=bevel,extent=[min(s['backZ'] for s in seats),max(s['frontZ'] for s in seats)])


def verify(plate,face,assembly):
    """Check the *emitted* mesh independently against the letter and blank."""
    if assembly['board']!=plate.get('id',plate['key']):raise ValueError('Wrong owner')
    patches=lands(plate)
    bodies={item['name']:item for item in assembly['parts']}
    source=groups(loops(face))
    seats=assembly['seats']
    if len(source)!=len(seats) or len(bodies)!=len(assembly['parts']):raise ValueError('Lost letter')
    for rings,s in zip(source,seats):
        letter=bodies.pop(s['letter'])
        vertices=letter['vertices']
        check_mesh(vertices,letter['faces'],len(rings)-1)
        outline=[point for ring in rings for point in ring]
        if len(vertices)!=3*len(outline) or len(rings)-1!=s['holes']:raise ValueError('Lost counter')
        for (x,y,z),(a,b) in zip(vertices,outline):
            if max(abs(x-a),abs(y-b),abs(z-s['backZ']))>.0001:raise ValueError('Wrong letter seat')
        if abs(max(v[2] for v in vertices)-s['frontZ'])>.0001:raise ValueError('Face level')
        links=[e for ring in rings for e in polyline(ring)]
        if min(contact(s['witness'],patches[s['land']]),_clearance(s['witness'],links))<=0:
            raise ValueError('Invalid face witness')
        if bool(s['anchors'])!=(s['backZ']>0):raise ValueError('Floating copy')
        if s['kind']=='stud' and len(s['anchors'])<2:raise ValueError('No opposing support')
        for m in s['anchors']:
            piece=bodies.pop(m['part'])
            check_mesh(piece['vertices'],piece['faces'],0)
            x,y=m['xy'];q=piece['vertices']
            rad=max(hypot(a-x,b-y)for a,b,z in q)
            if min(contact((x,y),patches[m['land']]),_clearance((x,y),links))<=rad+.03:
                raise ValueError('Anchor misses stroke or crosses unsupported edge')
            start=min(z for a,b,z in q);end=max(z for a,b,z in q)
            if (not (-.31*plate['depth']<start<0<s['backZ']<end<s['frontZ']-assembly['bevel'])
                    or abs(start+m['embed'])>.0001 or abs(rad-m['shoulderRadius'])>.0001):
                raise ValueError('Broken shoulder engagement')
    if bodies:raise ValueError('Orphan fixing')
    return len(seats)

