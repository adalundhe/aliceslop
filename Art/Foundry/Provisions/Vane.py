"""Single rest-space component. Two views retain one silhouette, one curved
centreline and the same detached vane cuts. All distances are measured in the
card before placement. The channels do not contain moving highlights."""
import math,random,zlib
from master import c,utility,connect

def cut(g):
    r=g.r
    q=r['placementRules']
    g.random=random.Random(q['member'])
    under=q['side']=='lower'
    def grain(tag,step,aspect,levels=3):
        field=g.grain(tag,step,aspect,levels=levels)
        # Duplex registration in physical coordinates. Seed the physical
        # feather rather than either material UUID.
        seed=zlib.crc32((q['member']+tag).encode())
        c.setAttr(g.n+tag+'Matrix.offset',(seed&65535)/65536.,(seed>>16)/65536.,type='double2')
        return field
    def distance(tag,source):
        return g.shape(tag,source,(0.,1.),(.5,0.),(1.,1.))
    def linear(tag,src,*knots):
        out=g.shape(tag,src,*knots)
        c.setAttr(out.split('.',1)[0]+'.interpolation',1)
        return out
    def mul(tag,*parts):
        v=parts[0]
        for j,part in enumerate(parts[1:]):
            v=g.mul(tag+'By'+str(j),v,part)
        return v
    u,v=g.u,g.v
    root=g.shape('BasalWeb',v,(0.,1.),(.115,.99),(.39,.13),(.64,0.),(1.,0.))
    s=g.shape('Arc',v,(0.,0.),(.28,.64),(.64,1.),(.88,.576),(1.,0.))
    dx=g.affine('ShaftNormal',-q['shaftU'],(u,1.),(s,-q['bend']))
    # Profile area was fitted with straight segments. Use the exact same interpolant here.
    dist=linear('BothSides',g.affine('Around',.5,(dx,.5)),(0.,1.),(.5,0.),(1.,1.))
    sign=g.shape('InnerHalf',g.affine('InnerLimit',.5,(dx,1.)),(0.,0.),(.499,0.),(.501,1.),(1.,1.))
    tooth=grain('Barbules',r['fineMm'],.63,2)
    chain=grain('Spacing',r['midMm']*.76,2.07)
    flecks=grain('Mantle',r['largeMm'],1.153)
    heel=mul('Heel',root,chain)
    eddy=mul('Scatter',root,flecks)
    drift=r['midMm']/g.h
    ripple=g.affine('Waver',-.148*drift,(flecks,.208*drift),(tooth,.088*drift),
                     (heel,.46*drift),(eddy,-.39*drift))
    tips=[];widths=[];zones=[]
    for j,(face,way) in enumerate((('Outer',-1),('Inner',1))):
        h=linear(face+'Reach',v,*zip(q['stations'],q[face.lower()]))
        extent=q['radius'][j]
        widths.append(g.affine(face+'Width',0.,(h,extent)))
        # Angle from the shaft in the flat chart. Phase is continuous at the midrib.
        shear=g.w/math.tan(math.radians(q['anglesDeg'][j]))/g.h
        # Do not clamp away the lower barbs on wide, short plumes.
        pad=extent*shear
        x=g.affine(face+'Rows',pad/(1+pad),(v,1/(1+pad)),(dist,-shear/(1+pad)),(ripple,1.))
        zones.append(x)
        group=g.lanes(face+'Rays',x,round(r['runs']*(1+pad)),.201,.181)
        base=g.lanes(face+'Tufts',x,max(9,round(r['runs']*(1+pad)*.58)),.175,.19)
        tips.append(g.layer(face+'Comb',base,group,root))
    width=g.layer('LeadingEdge',widths[1],widths[0],sign)
    tuft=g.layer('Angles',tips[1],tips[0],sign)
    loose=mul('Separated',tuft,root)
    # Small variations in plan are attached to the same barbs as the relief.
    soft=min(.076,q['fray']*.054)
    trim=g.affine('BarbEnds',-.83*soft,(tuft,1.19*soft),(loose,1.7*soft),(tooth,.49*soft))
    border=g.affine('WebEnd',.5,(width,1.),(dist,-1.),(trim,1.))
    inside=g.shape('Web',border,(0.,0.),(.497,0.),(.503,1.),(1.,1.))
    mantle=g.shape('Border',border,(0.,0.),(.498,0.),(.534,1.),(1.,1.))
    # Each break runs up an already sheared branch from inside its own edge.
    # The tip that opens is wider than the crack at the buried end.
    for j,(station,side,loss,gap) in enumerate(q['breaks']):
        i=int(side>0)
        tag='Cleft'+chr(65+j)
        angle=g.w/math.tan(math.radians(q['anglesDeg'][i]))/g.h
        half=q['radius'][i]
        knots=q['stations']
        lengths=q[('outer','inner')[i]]
        k=next(k for k,a in enumerate(knots) if a>=station)
        extent=half*(lengths[k-1]+(lengths[k]-lengths[k-1])*(station-knots[k-1])/(knots[k]-knots[k-1]))
        along=g.affine(tag+'Cut',.5-station+extent*angle,(v,1.),(dx,-side*angle),(ripple,.81))
        cross=linear(tag+'Distance',along,(0.,.5),(.5,0.),(1.,.5))
        start=extent*(1.-loss)
        reach=g.affine(tag+'Reach',.5-start,(dx,side))
        split=g.shape(tag+'Lip',reach,(0.,0.),(.496,0.),(.50,.21),(.5+min(extent*loss,.483),1.),(1.,1.))
        rim=g.affine(tag+'Margin',.5,(cross,1.),(split,-gap))
        out=g.shape(tag+'Open',rim,(0.,0.),(.498,0.),(.50,1.),(1.,1.))
        inside=g.mul(tag+'Remain',inside,out)
    # The stem runs through the root and keeps a taper in the exposed vane.
    scale=q['shaftMm']/(2*g.w)
    shaft=linear('Pith',v,(0.,.93),(.072,1.),(.34,.754),(.71,.431),(.93,.211),(1.,0.))
    lateral=g.affine('StemDistance',.5,(dist,.41/scale),(shaft,-.41))
    reed=g.shape('Calamus',lateral,(0.,1.),(.45,1.),(.55,0.),(1.,0.))
    live=g.layer('CleftPith',reed,inside,reed)
    # Soft branches detach along the basal edges. A down plume stays loose
    # through the tip, but the stem is always solid.
    floc=g.affine('SideFeathers',.13,(tuft,.78),(chain,.42),(tooth,.31))
    comb=g.shape('Spurs',floc,(0.,0.),(.485,0.),(.612,1.),(1.,1.))
    freer=g.affine('Unzipped',min(.81,q['fray']**2),(root,min(.9,q['fray']*2.13)))
    amount=g.bounded('Unpinned',freer)
    separated=g.layer('LooseEdges',g.mul('LooseTufts',live,comb),live,amount)
    filled=g.layer('ShaftCoverage',reed,separated,reed)
    occupied=g.shape('Occupied',filled,(0.,0.),(.108,0.),(.875,1.),(1.,1.))
    # Relief and roughness are separate responses. The underside has a
    # recessed longitudinal groove down the shaft and a paler web.
    rim=g.shape('Midrib',lateral,(0.,.42 if under else .98),
        (.149,.32 if under else .95),(.338,.93 if under else .72),(.523,.135),(1.,.07))
    lip=g.mul('SpineLift',rim,shaft)
    pocket=g.affine('Pile',.046,(tuft,.213),(chain,.103),(tooth,.109),(loose,.235),(flecks,.095))
    web=g.layer('VaneHeight',g.affine('Ridge',.133,(lip,.86)),g.mul('FallingEdge',pocket,mantle),reed)
    colour=g.affine('Keratin',.27 if under else .168,(flecks,.29),(tuft,.181),(chain,.168),(tooth,.132),
        (loose,.072),(mantle,.048))
    if q['mark']:
        at,radius,strength=q['mark']
        bar=g.affine('InkLine',.5-at-.018,(v,1.),(dist,.062),(chain,.023),(tuft,.012))
        belt=g.shape('Crossing',bar,(0.,0.),(.5-radius-.007,0.),(.5-radius*.77,strength),
            (.5+radius*.81,strength),(.5+radius+.005,0.),(1.,0.))
        colour=g.layer('DarkBar',g.affine('Melanin',.047,(tuft,.135),(chain,.117),(tooth,.082)),colour,belt)
    if q['profile']=='fringe':
        white=g.shape('UnmarkedFlag',dx,(0.,1.),(.035,0.),(1.,0.))
        far=g.shape('Exposed',g.affine('OuterEdge',.5,(dx,1.)),(0.,.94),(.423,.7),(.506,0.),(1.,0.))
        colour=g.layer('Pale',g.affine('PaleEdge',.613,(tooth,.122),(tuft,.136),(chain,.086)),
                       colour,g.mul('OuterPale',white,far))
    spine=g.affine('RhachisTone',.505 if under else .39,(shaft,.19),(chain,.088),(lip,.214))
    base=g.layer('Quill',spine,colour,reed)
    finish=g.affine('WebFinish',.276 if under else .11,(root,.224),(tooth,.29),(chain,.182),
                    (loose,.166),(tuft,.146),(rim,-.091))
    if q['film']:
        film=q['film']
        start=film['visibleFrom']
        # Physical tip coverage and thickness are different properties.
        # Keep the layer off the stem and off the open spaces between branches.
        edge=g.affine('TipGrowth',-.038,(v,1.),(chain,.054),(tuft,.022))
        tip=g.shape('Cortex',edge,(0.,0.),(start-.011,0.),(start+.011,1.),(1.,1.))
        notStem=g.affine('OffShaft',1.,(reed,-1.))
        active=mul('TipFacets',occupied,notStem,tip)
        depth=g.affine('LayerNm',film['thicknessNm']-14.,(chain,17.),(tooth,11.))
        g.mul('CortexDepth',active,depth)
    return base,web,finish
