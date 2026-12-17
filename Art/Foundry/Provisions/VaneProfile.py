"""One authored opening on both sides of a structure.

The target area of each web fixes the width. Longitudinal width profiles,
notch, markings and local bends are independently authored. P10 is measured
on the published reference, never fitted to a pixel or transcribed as a mesh.
"""
from pathlib import Path
import math,json
def unique(pairs):
    d={}
    for key,val in pairs:
        if key in d:raise ValueError('Duplicate '+key)
        d[key]=val
    return d

def require(ok,why):
    if not ok: raise ValueError(why)
def real(x,a,b):
    return type(x) in (int,float) and math.isfinite(x) and a<=x<=b

def resolve(row,root):
    name=row['key']
    data=json.loads((Path(root)/'Remiges.json').read_text(),object_pairs_hook=unique,parse_constant=lambda n:None)
    require(set(data)=={'schema','stations','outlines','members'} and data['schema']==1,'Remiges')
    knots=data['stations']
    require(knots[0]==0 and knots[-1]==1 and all(real(x,0.,1.) for x in knots)
        and all(a+.009<b for a,b in zip(knots,knots[1:])),'Axial stations')
    found=[(k,s) for k,s in data['members'].items() if name in s['surfaces']]
    require(len(found)==1,'Member key '+name)
    key,r=found[0]
    require(set(r)=={'surfaces','tract','model','axialCm','widthCm','outerCm2','innerCm2','reference','mark','bent','fray','shaftMm','anglesDeg','film','breaks'},key)
    require(set(r['surfaces'].values()) in ({'upper'},{'upper','lower'}) and len(r['surfaces'])==len(set(r['surfaces'].values())),name+' faces')
    require(r['tract'] in ('Primary','Secondary','Tail','Scapular','Covert','Contour','Nape','Down'),name+' tract')
    h,w=r['axialCm'],r['widthCm']
    require(real(h,.35,25) and real(w,.2,5) and h==row['heightCm'] and w==row['widthCm'],'section '+name)
    outline=data['outlines'][r['model']]
    radii=[]
    for role in ('outer','inner'):
        side=outline[role]
        require(len(side)==len(knots) and all(real(x,0.,1.) for x in side) and max(side)==1. and side[0]==side[-1]==0.,name+role)
        # Compensate on every host. The plate area must round identically
        # in Maya, the registry and the cooker, including older hosts.
        integral=math.fsum((b-a)*(p+q)*.5 for a,b,p,q in zip(knots,knots[1:],side,side[1:]))
        area=r[role+'Cm2']
        require(real(area,.008,w*h),'area '+name)
        radii.append(area/(integral*w*h))
    spare=1-sum(radii)
    require(spare>.035,'Uncontained '+name+' margins '+str(radii))
    centre=radii[0]+spare*.5
    require(real(r['bent'],-.46*spare,.46*spare) and real(r['fray'],0.,1.) and
            real(r['shaftMm'],.04,w*2.35),'spine '+name)
    need=r['anglesDeg']
    require(len(need)==2 and all(real(v,12,84) for v in need),'web angles '+name)
    for station,side,depth,gap in r['breaks']:
        require(real(station,.12,.94) and side in (-1,1) and real(depth,.02,.86) and real(gap,.001,.042),'split '+name)
    mark=r['mark']
    if mark:
        require(len(mark)==3 and real(mark[0],.1,.96) and real(mark[1],.01,.32) and real(mark[2],.01,1.),'band '+name)
    film=r['film']
    if film:
        require(r['tract']=='Nape' and set(film)=={'thicknessNm','ior','underIor','source','visibleFrom'} and
            real(film['thicknessNm'],450.,500.) and real(film['ior'],1.,2.5) and real(film['underIor'],1.,2.5)
            and real(film['visibleFrom'],.25,.85) and 'umin.ac.jp' in film['source'],'film '+name)
    require(r['reference'] in ('Table 1','Table 2','authored'),'evidence '+key)
    return dict(member=key,side=r['surfaces'][name],tract=r['tract'],profile=r['model'],stations=knots,
            outer=outline['outer'],inner=outline['inner'],radius=radii,shaftU=centre,
            bend=r['bent'],fray=r['fray'],shaftMm=r['shaftMm'],anglesDeg=need,breaks=r['breaks'],
            outerCm2=r['outerCm2'],innerCm2=r['innerCm2'],areaBasis=r['reference'],
            mark=mark,film=film or None,paired=[k for k in r['surfaces'] if k!=name])
