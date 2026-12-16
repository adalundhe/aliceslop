"""Parse the original Foundry recipes. No pressure, motion or exposure here."""
import re
from pathlib import Path
TRADES={'Residues':'Fuel, light and workshop residues','Liquors':'Market, household and transport liquids','Accretion':'Market, household and transport liquids'}
def key(name):
    return ''.join(word[:1].upper()+word[1:] for word in re.findall('[A-Za-z0-9]+', name.replace("'","")))
def books(src):
    rows=[]
    if src.stem not in TRADES:raise ValueError('unrecognized book '+src.stem)
    for line in src.read_text().splitlines():
        if not line.strip() or line.startswith('#'):continue
        is_liquid=src.stem=='Liquors'
        if is_liquid:
            name,composition,carrier,process,dimensions,colours,optical=line.split('|')
            w,h,path,mid,tooth=map(float,dimensions.split())
            ior,trans,length,r0,r1,scatter,var=map(float,optical.split())
            # This chart is a coupon only. A clear, unforced interface has
            # no procedural wave displacement. R is an optical path mask.
            info=dict(carrier=carrier,condition=process,transmission=trans,referenceDepthCm=length,
                      opticalPathCm=path,scatter=scatter,contrast=var)
            large=max(1.8*mid,1.7*min(w,h))
            depth=path
            desc='Optical thickness of '+composition.lower()
            finish='Liquid interface'
            if not(0<=trans<=1 and 0<length and 0<=scatter<=1 and 0<var<=1):raise ValueError(name)
        else:
            name,composition,process,desc,dimensions,scales,tooth_limits,colours,optical=line.split('|')
            w,h,mm=map(float,dimensions.split())
            depth=mm*.1
            large,mid,tooth=map(float,scales.split())
            r0,r1=map(float,tooth_limits.split())
            ior,sss,range_mm,coat,anisotropy=map(float,optical.split())
            info=dict(subsurface=sss,subsurfaceMm=range_mm,coat=coat,anisotropy=anisotropy)
            finish=process
            if not(0<=sss<=1 and range_mm>=0 and 0<=coat<=1 and 0<=anisotropy<=1):raise ValueError(name)
        if not(0<w<=256 and 0<h<=256 and 0<depth<=max(w,h) and 0<tooth<mid<large and
               0<r0<r1<1 and 1<=ior<=2 and re.fullmatch(r'[0-9a-f]{6}( [0-9a-f]{6}){3}',colours)):
            raise ValueError('Invalid dimensions or spectrum '+name)
        row=dict(name=name,source=name,key=key(name),family=TRADES[src.stem],composition=composition,structure=desc,
                 process=process,finish=finish,liquid=is_liquid,ior=ior,widthCm=w,heightCm=h,depthCm=depth,
                 domain='opticalThickness' if is_liquid else 'surfaceHeight',
                 largeMm=large,midMm=mid,fineMm=tooth,low=r0,high=r1,tones=colours.split(),settings=info)
        if any(r['key']==row['key'] for r in rows):raise ValueError('Duplicated '+name)
        rows.append(row)
    return rows
if __name__=='__main__':
    allkeys=set()
    for title in TRADES:
        q=books(Path(__file__).with_name(title+'.material'))
        for r in q:
            if r['key'] in allkeys:raise ValueError(r['key'])
            allkeys.add(r['key'])
        print(title,len(q))
