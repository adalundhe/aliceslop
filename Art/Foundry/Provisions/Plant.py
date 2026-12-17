"""Physical UV cuts for the market books. All colour and section data stay
editable in the scene as ordinary Maya nodes. X crosses a piece, Y follows it.
A leaf or scale patch is a bounded component chart. Do not repeat it as wallpaper.
"""
import math, random, uuid
from master import Graph, c, connect, utility, blend, grey

class Plant(Graph):
    # Surface output identifiers belong to the shared graph builder. Maya
    # otherwise renames one silently when two utilities request a name.
    def name(self,tag):
        if tag in {'Body','Finish','FieldSection','Impression','Casting','Cloudiness','Read','Coupon','CouponShape'}:
            raise ValueError('Reserved Maya output for '+self.n+': '+tag)
        return super().name(tag)
    def axis(self,tag,direction):
        # Explicit UV extraction. No dependency on camera or world position.
        node=c.shadingNode('ramp',asTexture=True,name=self.name(tag))
        c.setAttr(node+'.type',1 if direction=='u' else 0)
        c.setAttr(node+'.interpolation',1)
        p=utility('place2dTexture',node+'Frame')
        connect(p+'.outUV',node+'.uvCoord')
        connect(p+'.outUvFilterSize',node+'.uvFilterSize')
        for i in range(2):
            e=node+'.colorEntryList[%d]'%i
            c.setAttr(e+'.color',i,i,i,type='double3')
            c.setAttr(e+'.position',i)
        return node+'.outColorR'
    def affine(self,tag,offset,*terms):
        name=self.name(tag)
        p=blend(name,terms)
        c.setAttr(name+'.input1D[%d]'%len(terms),offset)
        return p
    def mul(self,tag,left,right):
        z=utility('multDL',self.name(tag))
        connect(left,z+'.input1');connect(right,z+'.input2')
        return z+'.output'
    def lanes(self,tag,s,count,thick,spread,high=.97,low=.025):
        """Paired material fronts, irregular spacings and asymmetric shoulders."""
        rnd=self.random
        table=[(0.,low)]
        pitch=1./count
        for j in range(count):
            centre=(j+.5+rnd.uniform(-spread,spread))*pitch
            b=thick*rnd.uniform(.69,1.22)*pitch
            b=min(b,.22*pitch)
            top=high*rnd.uniform(.7,1)
            table.extend([(centre-b,low),(centre-b*.23,top*.75),
                          (centre+b*.06,top),(centre+b*.4,top*.64),(centre+b*1.23,low)])
        table.append((1.,low))
        assert all(a[0]<b[0] for a,b in zip(table,table[1:]))
        return self.shape(tag,s,*table)
    def bounded(self,tag,field):
        # Maya ramp coordinates tile by default. Keep a finite transfer on ONE
        # side of 1, including points well outside a small scar, cup or knot.
        limit=utility('clamp',self.name(tag+'Limit'))
        c.setAttr(limit+'.minR',0.)
        c.setAttr(limit+'.maxR',.99999)
        connect(field,limit+'.inputR')
        return limit+'.outputR'
    def shape(self,tag,source,*stops):
        return super().shape(tag,self.bounded(tag,source),*stops)
    def detail(self):
        inputs=self.cut()
        if len(inputs)!=3:raise ValueError(self.n)
        return tuple(self.bounded(tag,field) for tag,field in zip(
            ('ColourInput','ReliefInput','FinishInput'),inputs))
    def cut(self):
        self.random=random.Random(uuid.UUID(self.r['uuid']).int)
        self.u=self.axis('Breadth','u')
        self.v=self.axis('Length','v')
        f=self.r['process']
        if f.startswith('growth_'):
            from Growth import cut
            return cut(self)
        if f.startswith('study_'):
            from Finish import build
            return build(self)
        if f.startswith('milk_'):
            from Dairy import draw
            return draw(self,f.split('_',1)[-1])
        if f.startswith('vane_'):
            from Vane import cut
            return cut(self)
        fn={'quilt':self.leaf,'down':self.leaf,'spent':self.leaf,'sunken':self.leaf,
            'strings':self.stem,'flute':self.stem,'threads':self.stem,'torn':self.stem}.get(f)
        if f.startswith(('valve_', 'shoal_', 'rack_')):
            from Landing import cut
            return cut(self,f)
        if not fn:
            from Skin import cut
            return cut(self,f)
        return fn(f)
    def leaf(self,f):
        r=self.r
        L,M,T=r['largeMm'],r['midMm'],r['fineMm']
        W=self.grain('Lamellae',L,1.33,levels=4)
        swell=self.grain('Intercostal',M,1.41,kind='Billow',density=.91)
        creases=self.grain('Net',M*.67,1.37,sharp=True)
        flesh=self.grain('Cells',M*.21,1.51)
        wax=self.grain('Wax',T,1.09,levels=2)
        curl=self.grain('Curl',L*.62,1.3,levels=2)
        curlAmt=r['warpFraction']
        # Bounded midrib meander, radial symmetry is split by cross-blade curl.
        bend=self.shape('Spring',self.v,(0.,.53),(.24,.65),(.62,.344),(.84,.56),(1.,.476))
        x=self.affine('Reach',.075-curlAmt*.184,(self.u,.85),(bend,curlAmt*.24),(W,curlAmt*.128))
        dist=self.shape('FromMidrib',x,(0.,.98),(.5,.002),(1.,.98))
        taper=self.shape('ButtToTip',self.v,(0.,.985),(.2,.8),(.8,.44),(1.,.06))
        width=r['veinSpan']*.425
        core=self.shape('Keel',x,(0.,.01),(.5-width,.025),(.5-width*.65,.18),
                        (.5,.985),(.5+width*.54,.57),(.5+width,.033),(1.,.01))
        mid=self.mul('Midrib',core,taper)
        # Rise in +V away from the keel with curved secondaries and cross veins.
        warping=min(.074,curlAmt*.6)
        axis=self.affine('Forks',.305-.5*warping,(self.v,.59),(dist,-r['offset']*.47),(curl,warping))
        cross=self.lanes('Secondaries',axis,round(r['runs']/.59),.121,.161)
        fall=self.shape('Taper',dist,(0.,.96),(.37,.75),(.70,.47),(.95,.042),(1.,.01))
        forks=self.mul('Branches',cross,fall)
        net=self.shape('Areoles',creases,(0.,.992),(.036,.79),(.122,.11),(.24,.04),(1.,.01))
        fine=self.mix('FineVenation',(net,.57),(flesh,.21),(wax,.22))
        vascular=self.affine('AllVeins',.005,(mid,.52),(forks,.32),(fine,.155))
        network=self.shape('Fibre',vascular,(0.,.02),(.076,.097),(.164,.42),(.35,.798),(.60,.99),(1.,.99))
        cushion=self.shape('Turgor',swell,(0.,.124),(.07,.32),(.33,.784),(.6,.941),(1.,.99))
        lower=self.mix('Mesophyll',(W,.52),(flesh,.19),(wax,.12),(cushion,.17))
        bleached=self.mix('PaleVein',(network,.47),(lower,.53))
        p=self.mix('Pulp',(lower,.69),(bleached,.31))
        height=self.mix('Lobes',(cushion,.57),(W,.21),(flesh,.16),(wax,.06))
        g=self.mix('Epidermis',(W,.39),(wax,.41),(swell,.2))
        if f=='quilt':
            section=self.layer('RaisedRib',network,height,network)
            grade=self.mix('RibsAndPocket',(p,.62),(network,.27),(mid,.11))
            gloss=self.mix('BurnishedRibs',(network,.33),(g,.67))
        elif f=='down':
            nap=self.grain('Lint',T*1.2,2.6,kind='Billow',density=.59)
            hair=self.shape('Bristles',nap,(0.,.01),(.16,.025),(.24,.285),(.38,.91),(1.,.96))
            grade=self.mix('Down',(p,.61),(bleached,.26),(hair,.13))
            section=self.mix('HairRoot',(height,.42),(network,.38),(hair,.2))
            gloss=self.affine('Velvet',.285,(g,.53),(hair,-.17),(wax,.18))
        elif f=='sunken':
            grade=self.mix('Cuticle',(p,.71),(network,.24),(mid,.05))
            trough=self.shape('Grooves',network,(0.,.76),(.17,.61),(.73,.22),(1.,.09))
            section=self.mix('Depressed',(height,.38),(trough,.54),(wax,.08))
            gloss=self.mix('WaxBridges',(g,.79),(trough,.21))
        else:
            tears=self.grain('Collapse',M*1.64,.81,kind='Billow',density=.64,levels=4)
            dark=self.shape('Bruise',tears,(0.,.01),(.08,.055),(.19,.71),(.43,.98),(1.,.98))
            dead=self.affine('Translucent',.027,(flesh,.22),(wax,.144),(network,.371))
            grade=self.layer('Litter',dead,p,dark)
            section=self.mix('Papery',(height,.26),(network,.41),(creases,.22),(wax,.11))
            gloss=self.mix('BruisedEdges',(dark,.35),(wax,.29),(W,.36))
        return grade,section,gloss
    def stem(self,f):
        r=self.r
        L,M,T=r['largeMm'],r['midMm'],r['fineMm']
        b=self.grain('Band',L*.41,4.2)
        string=self.grain('Strand',M,8.7,levels=4)
        fine=self.grain('Fibre',M*.286,10.3,levels=3,sharp=True)
        tooth=self.grain('Fray',T,2.65,kind='Billow',density=.51,levels=2)
        pith=self.grain('Pith',M*.37,1.9)
        warp=r['warpFraction']
        line=self.affine('Displacement',.12-.5*(warp+r['offset']),(self.u,.76),
                         (self.v,r['offset']),(b,warp*.81),(string,warp*.19))
        ribs=self.lanes('Bundles',line,r['runs'],r['veinSpan'],.159)
        fold=self.shape('Groove',string,(0.,.027),(.285,.121),(.38,.422),(.452,.57),(.78,.89),(1.,.95))
        blush=self.shape('Foot',self.v,(0.,.903),(.237,.71),(.59,.31),(.93,.168),(1.,.08))
        shade=self.mix('Chlorophyll',(b,.34),(fold,.21),(fine,.11),(pith,.12),(blush,.22))
        if f=='flute':
            floor=self.lanes('Trough',line,r['runs'],.219,.063,low=.112)
            h=self.mix('Channels',(ribs,.28),(floor,.36),(string,.19),(pith,.14),(tooth,.03))
            pigment=self.mix('Ribs',(shade,.62),(h,.38))
            gloss=self.mix('FluteLight',(h,.48),(string,.29),(fine,.23))
        elif f=='threads':
            h=self.mix('SubtleFibres',(ribs,.23),(string,.32),(fine,.22),(pith,.16),(tooth,.07))
            pigment=self.mix('Wrapped',(shade,.62),(string,.21),(ribs,.17))
            gloss=self.mix('Reflection',(b,.29),(pith,.31),(tooth,.23),(fine,.17))
        elif f=='strings':
            h=self.mix('StrongFibres',(ribs,.48),(string,.22),(pith,.16),(fine,.14))
            pigment=self.mix('Saturated',(fold,.31),(shade,.37),(fine,.12),(ribs,.20))
            gloss=self.mix('Film',(pith,.33),(string,.45),(tooth,.22))
        else:
            valley=self.grain('Buckling',L*.39,1.05,levels=3,sharp=True)
            tear=self.shape('Delaminate',valley,(0.,.98),(.031,.78),(.115,.145),(.19,.068),(1.,.09))
            lifted=self.affine('Strip',.041,(fold,.31),(ribs,.36),(pith,.13),(tooth,.16))
            h=self.layer('EdgeHeight',lifted,shade,tear)
            pigment=self.mix('FaintThreads',(shade,.41),(h,.29),(fine,.16),(tear,.14))
            gloss=self.mix('Gleam',(tear,.25),(fold,.35),(pith,.27),(tooth,.13))
        return pigment,h,gloss
