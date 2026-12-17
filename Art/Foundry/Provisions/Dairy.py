"""Material-local formation on the appliance, impression, cut and weathered face.
The two mating roles are evaluated in the same surface frame. A second chart
never implies a second copy of matter, liquid or the tool. No baked light."""
import math,random,zlib
from master import c,utility,connect

def draw(g,method):
    item=g.r
    rule=item.get('trade',{})
    source=rule.get('source')
    x,y=g.u,g.v
    count=item['runs']
    rough=item['warpFraction']
    bias=item['offset']
    large,mid,fine=(item[k] for k in ('largeMm','midMm','fineMm'))
    def noise(tag,mm,ratio=1.,p=3,kind='Perlin Noise',shared=''):
        out=g.grain(tag,mm,ratio,levels=p,kind=kind)
        if shared:
            # Registration changes with the component, never the colourway.
            seed=zlib.crc32((shared+'/'+tag).encode('utf-8'))
            c.setAttr(g.n+tag+'Matrix.offset',(seed&65535)/65536.,(seed>>16)/65536.,type='double2')
        return out
    def curve(tag,v,*pts):
        if len(pts)<3 or not all(0<=i<j<=1 for (i,_),(j,_) in zip(pts,pts[1:])):raise ValueError(tag)
        return g.shape(tag,v,*pts)
    def higher(tag,a,b):
        z=utility('condition',g.name(tag))
        c.setAttr(z+'.operation',2)
        for plug,key in ((a,'firstTerm'),(b,'secondTerm'),(a,'colorIfTrueR'),(b,'colorIfFalseR')):
            connect(plug,z+'.'+key)
        return z+'.outColorR'
    def below(tag,v):return g.affine(tag,1.,(v,-1.))
    def norm(tag,dx,dy):
        xx=g.mul(tag+'XX',dx,dx)
        yy=g.mul(tag+'YY',dy,dy)
        return g.affine(tag+'Square',0.,(xx,1.),(yy,1.))
    def oval(tag,a,b,u0,v0,ru,rv):
        rx=g.affine(tag+'X',-.5*u0/ru,(a,.5/ru))
        ry=g.affine(tag+'Y',-.5*v0/rv,(b,.5/rv))
        return norm(tag,rx,ry)
    def pressed(tag,f):
        return curve(tag,f,(0.,1.),(.088,.972),(.224,.576),(.26,.079),(.283,0.),(1.,0.))
    def mark(tag,d,length,feather=.18):
        side=length*.5
        return curve(tag,d,(0.,0.),(.5-side,0.),(.5-side*(1.-feather),.84),(.5,1.),
                     (.5+side*(1.-feather),.92),(.5+side,0.),(1.,0.))
    def vein(tag,a,b,q,cut=False):
        # A strip ends in space. Project to its two axes before tapering ends.
        u0,v0,u1,v1,w=q
        du,dv=u1-u0,v1-v0
        L=math.hypot(du,dv)
        xx=du/(L*L); yy=dv/(L*L)
        r=g.affine(tag+'Along',-xx*u0-yy*v0,(a,xx),(b,yy))
        t=g.affine(tag+'Across',.5+(dv*u0-du*v0)*.22/(L*w),(a,-.22*dv/(L*w)),(b,.22*du/(L*w)))
        shoulder=[(0.,0.),(.076,.91),(.53,.82),(.967,.23),(1.,0.)] if cut else [(0.,0.),(.21,.44),(.45,.91),(.68,1.),(.89,.41),(1.,0.)]
        edge=curve(tag+'Taper',r,*shoulder)
        dist=curve(tag+'Cross',t,(0.,0.),(.28,0.),(.36,.676),(.496,.985),(.667,.603),(.72,0.),(1.,0.))
        return g.mul(tag+'Raised',dist,edge)
    def pattern(tag,layers):
        # Each branch is sampled once. A chain of condition nodes reads
        # both its earlier mask and the selected value for every new leaf.
        if not layers:raise ValueError('Need at least one carve')
        z=utility('max',g.name(tag+'Union'))
        for i,driver in enumerate(layers):
            connect(driver,z+'.input[%d]'%i)
        return z+'.output'
    bulk=noise('Weather',large,1.382,4)
    flow=noise('Coagulate',mid,1.121,4)
    dust=noise('DryTooth',fine,1.211,2)
    lump=noise('BodyGrain',mid,.87,3,'Billow')
    cut=noise('HardChip',fine*2.53,.76,2,'Billow')
    dark=curve('Pore',flow,(0.,.96),(.284,.896),(.366,.118),(.432,.019),(1.,0.))
    dry=g.mix('DryPocket',(dust,.217),(flow,.268),(cut,.158),(bulk,.14),(lump,.217))
    if method in ('shell','rub','scaling','white'):
        # Neither rubbing nor loss manufactures a new pattern of brown spots.
        common=source['sharedGrain'] if method!='white' else item['uuid']
        clouds=noise('DepositedPigment',large,.97,4,shared=common)
        t=noise('LocalDye',mid,1.64,3,'Billow',common)
        dot=noise('PinPore',fine*1.8,.93,2,'Billow',common)
        skin=noise('Stipple',fine,1.,2,shared=common)
        defect=curve('Canal',dot,(0.,0.),(.437,.013),(.67,.71),(.819,.995),(1.,1.))
        density=g.affine('Mottle',-.39,(t,.53),(clouds,.994))
        spots=curve('Spots',density,(0.,.03),(.219,.09),(.54,.6),(.69,.961),(1.,1.))
        shade=g.affine('Brown',.44,(clouds,.233),(skin,.184),(spots,-.448),(defect,-.235))
        z=g.affine('BloomHeight',.269,(skin,.325),(t,.244),(defect,-.38))
        roughness=g.affine('EggFinish',.269,(t,.208),(defect,.482),(skin,.325))
        if method not in ('shell','white'):
            broken=method=='scaling'
            dims=source['breach' if broken else 'scar']
            field=oval('Load',x,y,*dims)
            margin=g.affine('LostEdge',-.143,(field,1.),(flow,.146),(bulk,.122),(cut,.062))
            exposure=pressed('Scuff',margin)
            lip=curve('Rim',margin,(0.,0.),(.104,.02),(.211,.724),(.249,.985),(.282,.125),(.356,0.),(1.,0.))
            shade=g.affine('Flour',0.,(shade,1.),(exposure,.268 if broken else .046),(lip,.083))
            z=g.affine('Loss',.579 if broken else .303,(z,.415 if broken else .662),(exposure,-.646 if broken else -.194),(lip,.065))
            roughness=g.affine('Abrasion',0.,(roughness,.868),(exposure,.367),(lip,.145))
        return shade,z,roughness
    if method=='cleft':
        # The physical exposed mineral section is 410 micrometres high. Do
        # not add the membrane or the overlying yolk to its thickness.
        layers=source['layerDepthUm'];total=sum(layers)
        shoulder=layers[0]/total;bound=(layers[0]+layers[1])/total
        lamina=curve('GrowthFront',y,(0.,.318),(shoulder-.037,.55),(shoulder+.064,.78),
                     (bound-.012,.68),(bound,.41),(bound+.008,.242),(1.,.12))
        ridge=noise('Crystal',fine*1.73,4.78,3)
        return g.mix('Lime',(lamina,.69),(dry,.31)),g.mix('Column',(ridge,.597),(lump,.265),(bulk,.138)),g.mix('Salt',(bulk,.24),(ridge,.34),(dark,.42))
    if method in ('reed','wood','cast','relief','die'):
        worker=source['id']=='worker'
        shared='paddle' if worker else 'stamp'
        wood=method in ('reed','wood','die')
        tool=method in ('reed','die')
        grain=noise('Timber',.638,23.,4,shared=shared)
        longitudinal=noise('Medulla',2.11,5.2,3,shared=shared)
        if method=='wood':
            return g.mix('GrainFace',(grain,.527),(longitudinal,.289),(dry,.184)),g.mix('Planed',(dry,.63),(grain,.37)),g.mix('Seasoned',(longitudinal,.67),(dust,.33))
        # Both mating curves share the wood profile. Perturb the finished
        # material inside the casting without re-randomizing the tool.
        x1=g.affine('PlateX',-.0047,(x,1.),(grain,.0042),(longitudinal,.0052))
        y1=g.affine('PlateY',-.00311,(y,1.),(longitudinal,.00622))
        if worker:
            pull=g.affine('Sway',-.5*source['slope'],(x1,1.),(y,source['slope']))
            shoulders=[(0.,.045)]
            for j,centre in enumerate(source['teeth']):
                pitch=source['edgePitchFraction']
                shoulders.extend([(centre-pitch,.032),(centre-.64*pitch,.63),
                                  (centre+.049*pitch,.91),(centre+.58*pitch,.664),(centre+1.16*pitch,.032)])
            shoulders.append((1.,.045))
            design=curve('Reeds',pull,*shoulders)
        else:
            uc,vc=source['centre']
            field=oval('Turning',x1,y1,uc,vc,.5,.5)
            ring=[]
            for j,r in enumerate(source['ring']):
                f=r*r; span=.0054 if j==1 else .00268
                ring.extend([(f-span,0.),(f,.957),(f+span,.019)])
            rim=curve('TurningRibs',field,(0.,0.),*ring,(1.,0.))
            parts=[rim,vein('Stem',x1,y1,source['bough'],True)]
            for j,p in enumerate(source['leaves']):
                label='Leaf'+chr(65+j)
                leaf=vein(label,x1,y1,p)
                rib=vein(label+'Rib',x1,y1,list(p[:4])+[p[-1]*.109],True)
                parts.append(g.affine(label+'Vessel',0.,(leaf,1.),(rib,-.641)))
            design=pattern('Sprig',parts)
        flake=pressed('Dent',oval('Fault',x1,y1,*source['scar']))
        wear=below('MarginLoss',g.affine('ScarFraction',0.,(flake,.231)))
        witness=g.mul('ToolRegistration',design,wear)
        a,b,s,e=source['pressure']
        contact=curve('Load',y,(0.,a),(s,.884),(.56,.99),(e,.919),(1.,b))
        received=g.mul('Strike',witness,contact)
        if worker:
            height=witness if tool else below('Imprint',received)
        else:
            height=below('Carving',witness) if tool else received
        # A carved seal receives the opposite sign to a raised paddle.
        return (g.mix('WorkingField',(grain,.471),(longitudinal,.272),(dry,.13),(height,.127)) if wood
                else g.mix('Worked',(bulk,.49),(height,.163),(dry,.347)),
                g.mix('Pressure',(height,.79),(grain if wood else flow,.109),(dust,.101)),
                g.affine('Release',.137,(grain if wood else bulk,.116),(dry,.568),(height,.117),(contact,-.123)))
    if method=='ray':
        # An exposed wedge lies in vessel coordinates. Veins fork inside curd
        # cracks. Never add a grid of holes or a band over the outer rind.
        start=source['origin']; marks=[]
        fit=g.affine('RindFace',-.091,(x,1.),(bulk,.137),(flow,.034),(cut,.019))
        axial=g.affine('Fissure',-.042,(y,1.),(flow,.069),(dry,.015))
        for j,(target,end,span) in enumerate(zip(source['heading'],source['reach'],source['spread'])):
            if j>=count:break
            name='Ray'+chr(65+j)
            head=start[0]+(target-start[0])*.365
            lo=.055+.056*g.random.random()
            marks.append(vein(name,fit,axial,[head,lo,target,end,span],True))
            a=g.random.uniform(.22,.54)
            sign=-1 if j%2==0 else 1
            joint=[head+(target-head)*a,lo+(end-lo)*a]
            branch=joint+[joint[0]+sign*g.random.uniform(.044,.108),joint[1]+g.random.uniform(.082,.244),span*.676]
            marks.append(vein(name+'Fork',fit,axial,branch,True))
        stress=pattern('Fracture',marks)
        rim=g.shape('VeinRadius',stress,(0.,.01),(.19,.28),(.36,.89),(.72,.974),(1.,1.))
        grooved=g.affine('Inclusion',-.073,(rim,.685),(lump,.34),(bulk,.146),(dust,.143))
        blue=curve('ColouredBody',grooved,(0.,0.),(.31,.02),(.57,.33),(.721,.794),(.844,.992),(1.,1.))
        return (g.affine('CreamBase',.48,(dry,.347),(flow,.122),(blue,-.633)),
                g.affine('Flake',.394,(dry,.247),(flow,.39*rough),(stress,-.248),(dark,-.131)),
                g.affine('Veined',.124,(lump,.478),(dust,.178),(blue,.257)))
    tilt=g.affine('Along',-.5*bias-.058*rough,(y,1.),(x,bias),(bulk,.092*rough),(flow,.024*rough))
    field=g.affine('Rake',.5*bias-.041*rough,(x,1.),(y,-bias),(flow,.082*rough))
    w=g.lanes('Bands',tilt,count,.173,.17)
    tracks=g.lanes('Flutes',field,max(5,round(.78*count)),.146,.19)
    peel=curve('Scale',flow,(0.,.076),(.281,.128),(.401,.525),(.5,.841),(.584,.672),(.715,.824),(1.,.957))
    if method in ('bead','flake','crust','skin','bark'):
        creased=method in ('bark','crust')
        face=curve('Clumps',lump,(0.,.015),(.144,.089),(.273,.663),(.634,.853),(.824,.978),(1.,1.))
        upper=g.mix('Whorls',(w,.31),(bulk,.192),(face,.27),(flow,.228))
        corners=g.affine('Clots',.158,(face,.37),(peel,.39),(cut,.11),(dark,-.147))
        base=g.affine('Pale',.233,(dry,.45),(face,.271),(peel,.14),(dark,-.115))
        edge=g.affine('Crackle',-.073,(dark,.432),(w,.323),(dust,.23),(tracks,.235),(lump,.246))
        if creased:
            if method=='bark':
                return (g.affine('Ripe',.178,(upper,.46),(cut,.16),(dark,-.269),(bulk,.273)),
                    g.affine('RindFold',.16,(upper,.721),(w,.217),(tracks,-.172),(dark,-.112)),edge)
            breaks=curve('Broken',upper,(0.,.109),(.24,.163),(.353,.372),(.425,.746),(.62,.882),(1.,.973))
            return (g.affine('Dry',.065,(dry,.47),(breaks,.53),(dark,.112)),g.mix('Turf',(breaks,.58),(corners,.42)),g.mix('Scald',(edge,.292),(upper,.201),(breaks,.49)))
        if method=='skin':
            v=g.affine('OuterEdge',.5-bias-.19,(y,1.),(flow,.17),(bulk,.206))
            border=curve('Intact',v,(0.,1.),(.473,.971),(.501,.619),(.539,.06),(1.,0.))
            return (g.affine('Inner',.563,(dry,.281),(lump,.175),(border,-.458)),g.layer('Rind',upper,corners,border),g.layer('Rim',edge,dry,border))
        if method=='flake':
            breakage=curve('Burr',peel,(0.,.572),(.364,.611),(.515,.117),(.68,.696),(.82,.948),(1.,1.))
            return g.mix('Bare',(base,.637),(breakage,.363)),g.mix('Wedge',(corners,.481),(breakage,.519)),g.mix('DryChips',(edge,.446),(breakage,.554))
        return base,corners,g.mix('Beading',(face,.52),(lump,.247),(dust,.233))
    if method in ('press','net','cord'):
        # A surviving textile impression, or crossing internal fibres. The
        # cloth used in making an imprint is not part of the finished food.
        if method=='press':
            mm,other=source['pitch']
            ends=max(2,round(g.w/mm))
            picks=max(2,round(g.h/other))
            u=g.lanes('Ends',field,ends,.206,.12)
            v=g.lanes('Picks',tilt,picks,.192,.142)
            a,b,lo,hi=source['pressure']
            load=curve('ContactBand',x,(0.,a),(lo,.849),(.473,1.),(hi,.673),(1.,b))
            tooth=higher('Tow',u,v)
            recess=g.mul('Negative',load,tooth)
            return (g.affine('ClothTone',.392,(dry,.419),(load,.099),(recess,-.258)),
                g.affine('Press',.374,(bulk,.263),(dry,.263),(recess,-.483),(w,.169)),
                g.affine('Nap',.296,(flow,.341),(dust,.191),(recess,-.244)))
        if method=='cord':
            twist=g.affine('Turning',.43,(field,.373),(y,-.45),(bulk,.07))
            cords=g.lanes('Bundles',twist,15,.219,.133)
            return g.mix('Tension',(cords,.426),(flow,.257),(bulk,.317)),g.mix('Twist',(cords,.58),(w,.193),(tracks,.227)),g.mix('Hand',(cords,.226),(dry,.52),(lump,.254))
        between=higher('Fibres',w,tracks)
        return (g.mix('Wires',(between,.421),(dry,.379),(dust,.2)),g.mix('Tissue',(between,.452),(bulk,.461),(dust,.087)),g.mix('Felt',(tracks,.341),(dark,.218),(dry,.441)))
    if method=='line':
        drift=g.affine('Lines',.5-bias-.118,(y,1.),(bulk,.186),(flow,.061))
        stain=mark('Ring',drift,.229,.67)
        dryEdge=g.affine('Meniscus',0.,(stain,.812),(w,.241),(lump,.23),(dark,-.27))
        return g.mix('Tide',(dryEdge,.584),(dust,.267),(flow,.149)),g.mix('Solids',(dryEdge,.657),(cut,.343)),g.mix('Sour',(dryEdge,.461),(lump,.365),(tracks,.174))
    if method in ('fold','plane','drag','reaped'):
        comb=method in ('drag','reaped')
        chip=g.mul('ToolEdge',w,lump)
        if comb:
            coarse=.747 if method=='reaped' else .327
            return (g.affine('DryEdge',.226,(bulk,.352),(flow,.24),(w,.314),(cut,-.152)),
                g.affine('Strokes',.467,(bulk,.24),(peel,.185),(chip,.632),(w,-coarse),(dust,.062)),
                g.mix('Parallel',(chip,.341),(w,.326),(dry,.333)))
        if method=='fold':
            rim=curve('Folds',w,(0.,.047),(.135,.233),(.22,.612),(.38,.927),(.78,.992),(1.,.85))
            return (g.mix('Sheet',(dry,.542),(rim,.218),(bulk,.24)),g.mix('Layered',(rim,.417),(peel,.411),(dust,.172)),g.mix('Underlip',(rim,.345),(lump,.42),(bulk,.235)))
        return (g.mix('Flat',(bulk,.375),(flow,.368),(dust,.161),(chip,.096)),g.mix('Cover',(bulk,.393),(peel,.179),(dry,.31),(w,.118)),g.mix('Polish',(flow,.392),(tracks,.225),(dry,.383)))
    raise ValueError('Unknown dairy finish '+method)
