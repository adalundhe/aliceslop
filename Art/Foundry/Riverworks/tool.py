"""Exercise the complete tissue stack as its artist would after reopening Maya."""
import maya.standalone
maya.standalone.initialize(name='python')
from pathlib import Path
import json,sys,math
from maya import cmds as c
from maya.api import OpenMaya as om
import rig,measure

def inspect(stations):
    import ngSkinTools2.api as ng
    audit=[]
    points=[]
    for name in stations:
        dial=name+'.waterLoad'
        for distance in rig.LEVELS:
            transform=name+distance
            shapes=c.listRelatives(transform,shapes=True,noIntermediate=True,fullPath=True)
            assert len(shapes)==1
            shape=shapes[0]
            assert len(ng.init_layers(transform).list())==4
            reads=[]
            for state in [0.,.25,.5,.75,1.,0.]:
                c.setAttr(dial,state)
                fn=rig.mesh(shape)
                xyz=[tuple(p[k] for k in range(3)) for p in fn.getPoints(om.MSpace.kObject)]
                points.extend(xyz)
                triangles=[[xyz[k] for k in fn.getPolygonVertices(f)] for f in range(fn.numPolygons)]
                values=measure.measure(triangles)
                if not reads:
                    dry=values
                    home=xyz
                else:
                    assert abs(values['displacedCm3']/dry['displacedCm3']-1.)<.12
                reads.append((values,max(math.dist(p,q) for p,q in zip(xyz,home))))
            print('Live tissue',transform,'dry',dry,'peakCm',max(r for row,r in reads),
                  'volume ratio',reads[-2][0]['displacedCm3']/dry['displacedCm3'],flush=True)
            assert reads[0]==reads[-1] and reads[-2][1]>.08
            audit.append(reads)
    return audit,points

def move_bench(stations):
    # Compare world positions after translation and twist to an
    # independent transform of the original stock-local points.
    worst=0.
    count=0
    for name in stations:
        saved=c.xform(name,q=True,ws=True,matrix=True)
        try:
            for state in (0.,.5,1.):
                c.setAttr(name+'.waterLoad',state)
                for distance in rig.LEVELS:
                    shape=c.listRelatives(name+distance,shapes=True,noIntermediate=True,fullPath=True)[0]
                    fn=rig.mesh(shape)
                    c.xform(name,ws=True,matrix=om.MMatrix())
                    zero=fn.getPoints(om.MSpace.kObject)
                    for m in (saved,(0,1,0,0,-1,0,0,0,0,0,1,0,-7,18,2,1)):
                        c.xform(name,ws=True,matrix=m)
                        moved=fn.getPoints(om.MSpace.kWorld)
                        mx=om.MMatrix(m)
                        worst=max(worst,max(a.distanceTo(b*mx) for a,b in zip(moved,zero)))
                        count+=len(zero)
        finally:
            c.setAttr(name+'.waterLoad',0.)
            c.xform(name,ws=True,matrix=saved)
    print('Parent motion',count,'world sites. Peak error',worst,'cm',flush=True)
    assert worst<.00003

def publish(d,blank,registry):
    c.loadPlugin('ngSkinTools2',quiet=True)
    stations=rig.build(Path(blank),Path(registry))
    # Register XGen dependencies before Arnold enumerates its bundled procedurals.
    c.loadPlugin('xgenToolkit',quiet=True)
    c.loadPlugin('mtoa',quiet=True)
    import look
    look.build(stations)
    scene=d/'Tissue.mb'
    original=inspect(stations)
    c.file(rename=str(scene))
    c.file(save=True,type="mayaBinary",force=True)
    c.file(new=True,force=True)
    c.file(str(scene),open=True,force=True,executeScriptNodes=False,prompt=False)
    result=inspect(stations)
    error=max(math.dist(x,y) for x,y in zip(original[1],result[1]))
    print('Pre-save delta',len(original[1]),error,'cm',flush=True)
    assert error<.00003
    c.file(new=True,force=True)
    c.file(str(scene),open=True,force=True,executeScriptNodes=False,prompt=False)
    assert inspect(stations)==result
    move_bench(stations)
    from sample import sample
    for name in stations:
        dial=name+'.waterLoad'
        prefix=name+'Blade'
        if c.objExists(name+'VeinField'):
            ridge=[p[0] for p in sample(name+'VeinField.output',128)]
            count=sum(v>.06 for v in ridge)
            print('Independent relief',name,'samples',count,'range',min(ridge),max(ridge),flush=True)
            if not 30<count<len(ridge)/4 or max(ridge)<.52: raise ValueError('Disconnected veins on '+name)
            src=c.listConnections(name+'Relief.bumpValue',s=True,d=False,plugs=True)[0]
            assert src==name+'Crests.outputR'
        signals=[]
        for state in [0,.5,1]:
            c.setAttr(dial,state)
            signals.append(sample(prefix+'Tint.output'))
            sample(prefix+'Cuticle.output')
            sample(name+'Pores.output')
        c.setAttr(dial,0)
        assert len(set(tuple(signal) for signal in signals))==3
        assert max(signals[0])[0]-min(signals[0])[0]>.01
        assert max(abs(.5*(x[0]+z[0])-y[0]) for x,y,z in zip(*signals))<1e-5
    result=result[0]
    (d/'evidence.json').write_text(json.dumps(result))
    print('Exact binary re-evaluation complete.',flush=True)

if __name__=='__main__':
    try:
        publish(Path(sys.argv[1]),sys.argv[2],sys.argv[3])
    finally:
        maya.standalone.uninitialize()
