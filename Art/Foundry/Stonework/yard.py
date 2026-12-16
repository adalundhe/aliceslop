"""Maya 2027 material workbench. The editable scenes, including their connected
Maya textures, are the export authority. No file textures or baked image inputs.
"""
import argparse
import json
import os
from pathlib import Path
import sys
import zlib

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, os.environ.get('ORRA_COURSES', str(HERE.parent/'Courses')))
from stocks import BOOKS, cards
import sections
from courses import c, api, np, utility, pigment, blend, linear, connect, sampling, read
from maya import standalone


def clamp(name, field):
    limit = utility('clamp',name)
    connect(field,limit+'.inputR')
    c.setAttr(limit+'.minR',.0001)
    c.setAttr(limit+'.maxR',.9999)
    return limit+'.outputR'


class Chart:
    """Scalar operations with explicit placement, scale and editable named plugs."""
    def __init__(self, r):
        self.n = 'Stone'+r['key']
        self.kind = r['method']
        self.finish = r['finish']
        s = r['profile']
        self.w, self.h = s['widthCm']*10, s['heightCm']*10
        self.pitch, self.grit, self.tooth = s['spacingMm'], s['inclusionMm'], s['toothMm']
        self.seed = r['uid']

    def cycles(self, pitch, vertical=True):
        return max(1, round((self.h if vertical else self.w)/pitch))

    def mix(self, label, *terms):
        return blend(self.n+label,terms)

    def product(self, label, a, b):
        node = utility('multiplyDivide',self.n+label)
        connect(a,node+'.input1X')
        connect(b,node+'.input2X')
        return node+'.outputX'

    def curve(self, label, source, *points):
        return pigment(self.n+label,clamp(self.n+label+'Range',source),
                       [(x,(y,)*3) for x,y in points])+'R'

    def invert(self, label, source):
        node = utility('reverse',self.n+label)
        connect(source,node+'.inputX')
        return node+'.outputX'

    def choose(self, label, top, lower, mask):
        node = utility('blendColors',self.n+label)
        for side, data in [('color1R',top),('color2R',lower),('blender',mask)]:
            if isinstance(data,str):
                connect(data,node+'.'+side)
            else:
                c.setAttr(node+'.'+side,data)
        return node+'.outputR'

    def texture(self, label, kind, repeat, offset=(0.,0.), drift=None):
        node = c.shadingNode(kind,asTexture=True,name=self.n+label)
        place = utility('place2dTexture',self.n+label+'Scale')
        c.setAttr(place+'.repeatUV',*repeat,type='double2')
        c.setAttr(place+'.offset',*offset,type='double2')
        if drift:
            signal, scale = drift
            # Keep the displacement periodic. The amplitude is in repeats.
            shift = utility('multDL',self.n+label+'Swell')
            connect(signal,shift+'.input1')
            c.setAttr(shift+'.input2',scale)
            connect(shift+'.output',place+'.offsetV')
        connect(place+'.outUV',node+'.uvCoord')
        connect(place+'.outUvFilterSize',node+'.uvFilterSize')
        return node

    def grain(self, label, pitch, stretch=1., layers=2, cells=0., ridged=False):
        # Integer frequencies and integer repeat counts, even at close scale.
        # Stretch > 1 elongates a feature along U.
        ux = self.cycles(pitch*max(1.,stretch),False)
        vy = self.cycles(pitch*max(1.,1./stretch))
        # Billow cells have unpaired boundaries. Opposed placements keep
        # the cross section continuous, with independent axes per layer.
        unit = 2 if cells else 1
        freq = max(1,min(ux//unit,vy//unit,113))
        reps = (unit*max(1,round(ux/freq/unit)),unit*max(1,round(vy/freq/unit)))
        digest = zlib.crc32((self.seed+label).encode())
        offset = ((digest & 65535)/65536., (digest>>16)/65536.)
        node = self.texture(label,'noise',reps,offset)
        for attr,value in [('noiseType',1 if cells else 0),('frequency',freq),
                           ('frequencyRatio',2.),('depthMax',layers),('inflection',ridged),
                           ('ratio',.47),('amplitude',1.)]:
            c.setAttr(node+'.'+attr,value)
        if cells:
            c.setAttr(node+'Scale.mirrorU',True)
            c.setAttr(node+'Scale.mirrorV',True)
            for attr,value in [('density',cells),('randomness',.91),('spottyness',.28),
                               ('sizeRand',.58),('falloff',1)]:
                c.setAttr(node+'.'+attr,value)
        return node+'.outColorR'

    def band(self, label, direction, repeats, points, drift=None, offset=(0.,0.)):
        node = self.texture(label,'ramp',repeats,offset,drift)
        c.setAttr(node+'.type',direction)
        c.setAttr(node+'.interpolation',2)
        # Circular and box ramp zero lies at the centre, unlike our edge
        # sections which are laid out from the outer edge towards the centre.
        if direction in (4,5):
            points = [(1.-p,v) for p,v in reversed(points)]
        for i,(p,v) in enumerate(points):
            entry = node+'.colorEntryList[%d]'%i
            c.setAttr(entry+'.position',p)
            c.setAttr(entry+'.color',v,v,v,type='double3')
        return node+'.outColorR'

    def edge(self, label, repeats=(1,1), width=.026):
        return self.band(label,5,repeats,[(0.,.03),(width*.37,.06),(width,.84),
                                             (width*1.7,.97),(.5,.97),(1.,.97)])

    def join(self, label, repeats, width, drift=None, axis=0):
        p = [(0.,.02),(width*.61,.06),(width,.72),(width*1.9,.96),
             (1-width*1.9,.96),(1-width,.72),(1-width*.61,.06),(1.,.02)]
        return self.band(label,axis,(repeats,1) if axis else (1,repeats),p,drift)


def stone(g):
    k, p, s = g.kind, g.pitch, g.grit
    tide = g.grain('Sediment',p*1.3,2.6,4)
    silt = g.grain('Groundmass',s,1.22,3)
    if k == 'mould':
        bodies = g.grain('ShellCast',p,1.82,1,.64)
        pocket = g.curve('Gastropod',bodies,(0.,.99),(.09,.9),(.17,.56),(.29,.07),(.97,.025))
        lip = g.curve('Lip',bodies,(0.,.03),(.08,.73),(.135,.24),(.25,.02))
        ooids = g.grain('Ooids',s,1.,1,.89)
        return (g.mix('Cream',(tide,.38),(silt,.2),(pocket,.31),(lip,.11)),
                g.mix('Mould',(pocket,.70),(lip,.08),(ooids,.14),(silt,.08)), ooids)
    if k == 'cleave':
        bed = g.band('Split',0,(1,g.cycles(p)),[(0.,.31),(.06,.75),(.35,.72),(.71,.62),(.8,.26),(1.,.31)],(tide,1.18))
        steps = g.grain('Lamina',s*1.8,8.,2,0.,True)
        mica = g.grain('Flakes',s,2.1,1,.49)
        return (g.mix('Purple',(tide,.47),(mica,.15),(silt,.21),(bed,.17)),
                g.mix('Shale',(bed,.54),(steps,.31),(mica,.15)), steps)
    return sections.quarries(g,tide,silt)


def bind(g):
    k, p, s = g.kind, g.pitch, g.grit
    lime = g.grain('Matrix',p,1.27,4)
    sand = g.grain('Sand',s,1.,2,.82)
    if k == 'scrim':
        end = g.join('Stretched',g.cycles(p,False),.136,axis=1)
        pick = g.join('Loose',g.cycles(p*.89),.14,(lime,.18))
        web = g.product('Canvas',end,pick)
        rise = g.grain('Roving',s,3.1,2,.93)
        buried = g.choose('Back',.57,web,lime)
        return (g.mix('Hessian',(buried,.37),(lime,.48),(sand,.15)),
                g.mix('Facing',(buried,.48),(rise,.24),(sand,.28)), rise)
    if k == 'chips':
        cross = g.grain('Fracture',p*.72,1.,2,0.,True)
        chip = g.curve('CutFace',cross,(0.,.01),(.17,.06),(.225,.94),(.36,.98))
        marble = g.grain('Fossil',s,.84,3)
        mix = g.choose('ScatterChips',marble,lime,chip)
        flush = g.choose('Flush',.73,sand,chip)
        return (g.mix('Ochre',(mix,.51),(chip,.38),(sand,.11)),
                g.mix('Lap',(flush,.52),(sand,.25),(lime,.23)),chip)
    return sections.plaster(g,lime,sand)


def fire(g):
    k, p, s = g.kind, g.pitch, g.grit
    body = g.grain('Bisque',p*.26,1.68,4)
    salt = g.grain('Flux',s,1.,1,.84)
    if k == 'inlay':
        foot = g.edge('Arris',width=.023)
        rim = g.band('Fillets',5,(1,1),[(0.,0.),(.066,0.),(.077,1.),(.086,1.),(.1,0.),
                                          (.134,0.),(.15,1.),(.163,.02),(1.,.02)])
        bud = g.band('Petal',4,(2,2),[(0.,.02),(.28,.01),(.318,.97),(.74,.98),(.78,.05),(1.,.05)])
        plate = g.band('Roundel',4,(1,1),[(0.,.0),(.17,.01),(.196,.93),(.91,.94),(.93,.04),(1.,.04)])
        cut = g.product('Foil',bud,plate)
        clays = g.choose('PipeClay',.97,cut,rim)
        return (g.mix('Intarsia',(clays,.57),(foot,.15),(body,.2),(salt,.08)),
                g.mix('Press',(foot,.64),(clays,.07),(body,.21),(salt,.08)),salt)
    if k == 'peel':
        rings = g.band('Wheel',0,(1,g.cycles(p)),[(0.,.16),(.34,.74),(.61,.82),(.9,.39),(1.,.16)],(body,.11))
        pools = g.grain('BrownSlip',p*2.1,1.62,4)
        pin = g.curve('Shoulder',salt,(0.,.22),(.1,.49),(.59,.86),(.94,.39))
        return (g.mix('Dip',(pools,.59),(body,.18),(pin,.15),(rings,.08)),
                g.mix('OrangePeel',(pin,.5),(body,.16),(rings,.34)),pin)
    return sections.kiln(g,body,salt)


def timber(g):
    k, p, s = g.kind, g.pitch, g.grit
    run = g.grain('Deflection',g.h*.24,3.2,3)
    annual = s if k in ('pay','cooper','bead','lap','basket','peg','bamboo','wattle','char') else min(p,5.8)
    late = sections.growth(g,annual,run)
    fibre = g.grain('Tracheid',g.tooth*2.4,16.,3)
    if k == 'quarter':
        pore = g.grain('Vessels',s,6.,2,.91)
        pits = g.product('Spring',pore,late)
        plane = g.grain('Medulla',p*.51,.15,1,.57)
        fleck = g.curve('Ray',plane,(0.,.01),(.19,.08),(.31,.86),(.97,.92))
        return (g.mix('Radial',(late,.38),(fibre,.18),(fleck,.23),(run,.21)),
                g.mix('Plane',(g.invert('Pit',pits),.43),(fibre,.27),(fleck,.14),(late,.16)), fleck)
    if k == 'pay':
        seam = g.join('Caulking',g.cycles(p),.021)
        tow = g.grain('Oakum',s/2.,12.,3,.68)
        board = g.mix('Deck',(late,.26),(run,.46),(fibre,.28))
        return (g.choose('Pitch',board,.054,seam),
                g.mix('Seams',(seam,.68),(fibre,.13),(tow,.09),(late,.10)),seam)
    return sections.joinery(g,run,late,fibre)


def ground(g):
    k, p, s = g.kind, g.pitch, g.grit
    field = g.grain('Carrier',p,1.31,4)
    crumb = g.grain('Particles',s,1.,1,.83)
    if k == 'frond':
        baby = g.grain('Offsets',s*.71,1.32,1,.73)
        raft = g.curve('Disk',crumb,(0.,.0),(.08,.08),(.155,.91),(.56,.97),(.97,.81))
        colony = g.curve('Colony',field,(.14,.02),(.27,.15),(.52,.98),(.86,.99))
        fronds = g.choose('Young',.84,raft,baby)
        mat = g.product('Cover',fronds,colony)
        return (g.mix('Duckweed',(mat,.59),(field,.21),(baby,.2)),
                g.mix('Overlap',(mat,.68),(field,.17),(crumb,.15)),raft)
    if k == 'bloom':
        front = g.curve('Front',field,(0.,.02),(.31,.09),(.38,.84),(.47,.37),(.61,.16),(.68,.98),(.91,.93))
        needles = g.grain('Crystal',s*.18,.27,2,.72)
        agglomerate = g.product('Frost',front,needles)
        return (g.mix('Deposit',(front,.66),(crumb,.17),(agglomerate,.17)),
                g.mix('Crust',(front,.57),(agglomerate,.23),(crumb,.20)),needles)
    return sections.deposits(g,field,crumb)


METHODS = dict(Quarry=stone, Binder=bind, Kiln=fire, Joiner=timber, Ground=ground)


def surface(r):
    g = Chart(r)
    n = g.n
    colour, section, glaze = METHODS[r['family']](g)
    # Microscopic work follows the operation. The finish breaks at the exposed
    # grain. Keep the contact profile independent of the pigment transfer.
    glossy = g.finish in ('wax','honed','polish','glaze','oil','varnish','pitch','film')
    if r['family'] == 'Joiner':
        cuts = g.grain('LateFibre',g.tooth,11.,3,0.,True)
        gates = g.grain('FibreEnds',g.tooth*1.6,4.7,1,.76)
    elif r['family'] == 'Kiln':
        cuts = g.grain('FirePores',g.tooth,1.21,2,.74)
        gates = g.grain('SlipDrag',g.tooth*1.3,3.7,2,0.,True)
    elif r['family'] == 'Quarry':
        cuts = g.grain('Crystallite',g.tooth,1.08,2,.83)
        gates = g.grain('Dress',g.tooth*1.53,6.2 if g.finish in ('sawn','tooled') else 1.8,2,0.,True)
    elif r['family'] == 'Binder':
        cuts = g.grain('Float',g.tooth,5.1,3,0.,True)
        gates = g.grain('Occlusion',g.tooth*1.24,1.,1,.64)
    else:
        cuts = g.grain('Fines',g.tooth,1.06,2,.78)
        gates = g.grain('Filament',g.tooth*1.43,.46 if g.kind=='bloom' else 2.9,2,0.,True)
    grain = g.choose('Exposure',gates,cuts,glaze)
    optical = g.mix('Body',(colour,.87),(grain,.085),(gates,.045))
    detail = min(.22,max(.025,.46*g.tooth/r['profile']['reliefMm']))
    height = g.mix('Relief',(section,1.-detail),(grain,detail))
    contact = g.mix('Contact',(glaze,.36),(section,.31),(cuts,.18),(gates,.15))
    low, high = r['profile']['roughMin'], r['profile']['roughMax']
    rough = g.curve('Scatter',contact,(.045,high),(.38,high*.61+low*.39),(.79,low))
    look = pigment(n+'Pigment',clamp(n+'LinearRange',optical),
                   list(zip((.048,.282,.531,.81),map(linear,r['palette'].split()))))
    strike = utility('bump2d',n+'Strike')
    connect(height,strike+'.bumpValue')
    c.setAttr(strike+'.bumpDepth',r['profile']['reliefMm']/10.)
    mat = c.shadingNode('aiStandardSurface',asShader=True,name=n)
    if mat != n:
        raise ValueError('Maya name collision '+mat)
    c.setAttr(mat+'.base',1.)
    c.setAttr(mat+'.specularIOR',1.49 if r['family']=='Joiner' else 1.52)
    c.setAttr(mat+'.specularAnisotropy',.33 if r['family']=='Joiner' else .04)
    if glossy:
        c.setAttr(mat+'.coat',.43 if g.finish=='glaze' else .19)
        connect(rough,mat+'.coatRoughness')
    connect(look,mat+'.baseColor')
    connect(rough,mat+'.specularRoughness')
    connect(strike+'.outNormal',mat+'.normalCamera')
    group = c.sets(renderable=True,noSurfaceShader=True,empty=True,name=n+'SG')
    connect(mat+'.outColor',group+'.surfaceShader')
    reader = utility('multiplyDivide',n+'Reading')
    connect(height,reader+'.input1X')
    connect(rough,reader+'.input1Y')
    c.setAttr(reader+'.input1Z',1.)
    c.setAttr(reader+'.input2',1.,1.,1.,type='double3')
    for label, value in r['profile'].items():
        c.addAttr(mat,longName=label,attributeType='double',defaultValue=value,min=0.)
    c.addAttr(mat,longName='maker',dataType='string')
    c.setAttr(mat+'.maker',json.dumps(r,sort_keys=True),type='string')
    return group


def author(index, r):
    n = 'Stone'+r['key']
    group = surface(r)
    # One actual UV square covering a chart of the stated physical dimensions.
    sample = c.polyPlane(name=n+'Bench',w=r['profile']['widthCm'],h=r['profile']['heightCm'],
                         sx=12,sy=12,ch=True)[0]
    c.move((index%6)*84.,0.,(index//6)*84.,sample,absolute=True)
    c.sets(sample,forceElement=group)


def verify(r):
    n = 'Stone'+r['key']
    if c.nodeType(n)!='aiStandardSurface' or json.loads(c.getAttr(n+'.maker'))!=r:
        raise ValueError('Stale material or sheet '+n)
    for a,b in [('Pigment.outColor','.baseColor'),('Scatter.outColorR','.specularRoughness'),
                ('Strike.outNormal','.normalCamera'),('Relief.output1D','Strike.bumpValue'),
                ('Relief.output1D','Reading.input1X'),('Scatter.outColorR','Reading.input1Y'),
                ('.outColor','SG.surfaceShader'),('LinearRange.outputR','Pigment.vCoord'),
                ('ScatterRange.outputR','Scatter.vCoord'),('Exposure.outputR','Relief1.input1')]:
        if not c.isConnected(n+a,n+b):
            raise ValueError('Broken shading link '+n+a+' -> '+n+b)
    if c.getAttr(n+'.coat')>0 and not c.isConnected(n+'Scatter.outColorR',n+'.coatRoughness'):
        raise ValueError('Missing finish '+n)
    attrs = {a:float(c.getAttr(n+'.'+a)) for a in (*r['profile'],'specularIOR','specularAnisotropy','coat')}
    attrs['depthCm'] = float(c.getAttr(n+'Strike.bumpDepth'))
    if abs(attrs['depthCm']*10-r['profile']['reliefMm'])>.0001 or any(
            abs(attrs[a]-b)>.0001 for a,b in r['profile'].items()):
        raise ValueError('Wrong profile '+n)
    sl = api.MSelectionList()
    sl.add(n+'BenchShape')
    mesh = api.MFnMesh(sl.getDagPath(0))
    groups, faces = mesh.getConnectedShaders(0)
    if len(groups)!=1 or api.MFnDependencyNode(groups[0]).name()!=n+'SG' or any(i!=0 for i in faces):
        raise ValueError('Lost assignment '+n)
    box = c.exactWorldBoundingBox(n+'Bench')
    if mesh.numVertices!=169 or not mesh.numUVs() or abs(box[3]-box[0]-attrs['widthCm'])>.001 or \
            abs(box[5]-box[2]-attrs['heightCm'])>.001:
        raise ValueError('Wrong chart '+n)
    attrs.update(material=n,colourPlug=n+'Pigment.outColor',detailPlug=n+'Reading.output',
                 shape=n+'BenchShape',sg=n+'SG')
    return attrs


def run(work, title, action, pilot):
    rows = cards(title,pilot)
    path = work/(title+'.ma')
    c.file(new=True,force=True)
    c.currentUnit(linear='cm')
    if action=='model':
        for i,r in enumerate(rows):
            author(i,r)
        c.file(rename=str(path))
        c.file(save=True,type='mayaAscii',force=True)
        c.file(new=True,force=True)
    c.file(str(path),open=True,force=True,prompt=False)
    if len(c.ls('Stone*',type='aiStandardSurface'))!=len(rows):
        raise ValueError('Scene count differs from sheet '+title)
    grid = sampling(128)
    table = []
    for r in rows:
        meta = verify(r)
        rgb = read(meta['colourPlug'],grid,128)
        sig = read(meta['detailPlug'],grid,128)
        ranges = [float(np.ptp(a)) for a in (rgb[:,:,0],sig[:,:,0],sig[:,:,1])]
        if min(ranges)<.001 or np.max(np.abs(sig[:,:,2]-1.))>.0001:
            raise ValueError('Unreadable surface '+r['key']+str(ranges))
        np.savez(work/(r['key']+'.npz'),colour=rgb,parameters=sig,
                 depth=meta['depthCm'],size=[meta['widthCm'],meta['heightCm']])
        table.append(dict(r,maya=meta))
        print('Stone',r['key'],[round(v,5) for v in ranges],flush=True)
    (work/(title+'.json')).write_text(json.dumps(table,ensure_ascii=False,indent=1)+'\n')
    # Last operation is deliberately destructive in memory. Never save this test.
    n = table[0]['maya']['material']
    c.disconnectAttr(n+'Relief.output1D',n+'Strike.bumpValue')
    try:
        verify(rows[0])
    except ValueError as error:
        if str(error)!='Broken shading link '+n+'Relief.output1D -> '+n+'Strike.bumpValue':
            raise
    else:
        raise AssertionError('Unplugged bump accepted '+title)
    verify(rows[-1])
    c.file(new=True,force=True)
    print(title,len(rows),'reopened, removed height rejected and second chart intact',flush=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('work',type=Path)
    parser.add_argument('action',choices=['model','open'])
    parser.add_argument('books',nargs='*')
    parser.add_argument('--pilot',action='store_true')
    args = parser.parse_args()
    work = args.work.resolve()
    work.mkdir(parents=True,exist_ok=True)
    c.loadPlugin('xgenToolkit',quiet=True)
    c.loadPlugin('mtoa',quiet=True)
    if not str(c.about(version=True)).startswith('2027'):
        raise RuntimeError('Use Maya 2027')
    print('Maya',c.about(version=True),'MtoA',c.pluginInfo('mtoa',q=True,version=True),flush=True)
    for title in args.books or BOOKS:
        run(work,title,args.action,args.pilot)


if __name__ == '__main__':
    try:
        main()
    finally:
        standalone.uninitialize()
