"""Directional, deformation-bound finish for the solid locks and loose hair."""
import bpy
import numpy as np
from nell_lock_guides import _rest, _sections, _grid
from nell_rain import FACE, LOCKS

FIELD = 'Nell · Along the lock'
FRAME = 'Nell · Fibre scattering'


def coordinates(obj, face):
    """Wrap a continuous cylindrical noise field around each authored lock.

    X and Y wind around the section. Z runs slowly along arc length. A child
    strand gets its own lane, with no high frequency across its tiny diameter.
    A constant zero field leaves the eyebrow and lash islands untextured.
    """
    mesh = obj.data
    rest, xyz = _rest(obj, face)
    parts, station, u = _sections(mesh, rest)
    field = np.zeros_like(rest)
    for ids, k, n in parts:
        surface = xyz[_grid(ids, k, n, station, u)]
        centre = surface.mean(axis=1)
        arc = np.r_[0., np.cumsum(np.linalg.norm(np.diff(centre, axis=0),axis=1))]
        radius = np.linalg.norm(surface-centre[:,None],axis=2).mean(axis=1)
        r = np.percentile(radius,68) if k>3 else 0.
        phase = (int(ids[0])*.754877666)%1.
        angle = 2*np.pi*(u[ids]+phase)
        field[ids,0] = r*np.cos(angle) + phase*.23
        field[ids,1] = r*np.sin(angle) + (phase*7%1)*.29
        field[ids,2] = arc[station[ids]]*.021 + phase*.37
    attr = mesh.attributes.get(FIELD) or mesh.attributes.new(FIELD,'FLOAT_VECTOR','POINT')
    attr.data.foreach_set('vector',field.ravel())
    mesh.update()


def install(s, materials):
    if not bpy.data.materials['Chestnut'].node_tree.nodes.get(FRAME):
        for name in LOCKS:
            coordinates(s.objects[name],s.objects[FACE])
    for m in materials:
        tree = m.node_tree
        if tree.nodes.get(FRAME):
            continue
        bs = next(n for n in tree.nodes if n.type=='BSDF_PRINCIPLED')
        panel = tree.nodes.new('NodeFrame')
        panel.name = FRAME
        panel.label = 'Chestnut · separate wet threads and dry gaps'
        panel.location = bs.location.x-2490,bs.location.y-970
        def node(kind,label,x,y):
            n=tree.nodes.new('ShaderNode'+kind)
            n.parent=panel
            n.label=label
            n.location=(x*235,-y*245)
            return n
        def put(pin,v):
            if isinstance(v,bpy.types.NodeSocket):tree.links.new(v,pin)
            else:pin.default_value=v
        def read(name):
            a=bs.inputs[name]
            return a.links[0].from_socket if a.is_linked else a.default_value
        def scale(label,v,gain,bias,x,y):
            n=node('Math',label,x,y)
            n.operation='MULTIPLY_ADD'
            for p,w in zip(n.inputs,(v,gain,bias)):put(p,w)
            return n.outputs[0]
        def noise(label,p,f,x,y):
            n=node('TexNoise',label,x,y)
            put(n.inputs['Vector'],p)
            put(n.inputs['Scale'],f)
            put(n.inputs['Detail'],1.)
            put(n.inputs['Roughness'],.38)
            return n.outputs['Fac']
        fly=m.name!='Chestnut'
        # Keep the LOD and exposure inputs. At rain .67 a water shell used
        # to be about .25 and smooth. Leave a small, much broader response.
        coat=read('Coat Weight')
        rough=read('Roughness')
        film=read('Coat Roughness')
        if fly:
            put(bs.inputs['Roughness'],scale('Fine fibres',rough,.54,.246,1,0))
            put(bs.inputs['Coat Weight'],scale('Loose water',coat,.12,0.,1,1))
            put(bs.inputs['Coat Roughness'],scale('Broken meniscus',film,.7,.24,1,2))
            put(bs.inputs['Specular IOR Level'],.24)
            continue
        distant=next(n.outputs[0] for n in tree.nodes if n.label.startswith('Wide to close'))
        a=node('Attribute','Curved lock coordinates',0,0)
        a.attribute_name=FIELD
        flow=a.outputs['Vector']
        small=noise('Fine grain',flow,1210.,1,0)
        large=noise('Bundles',flow,485.,1,2)
        near=scale('Resolved grain',distant,-.48,.66,1,4)
        blend=node('MixRGB','Reduce subpixel contrast',2,0)
        for p,v in zip(blend.inputs,(near,large,small)):put(p,v)
        grain=blend.outputs[0]
        pigment=node('MixRGB','Chestnut fibres',5,0)
        pigment.blend_type='MULTIPLY'
        tint=scale('Melanin variation',grain,3.05,-.49,3,0)
        for p,v in zip(pigment.inputs,(1.,read('Base Color'),tint)):put(p,v)
        put(bs.inputs['Base Color'],pigment.outputs[0])
        tangent=node('Tangent','Across the shaft',5,2)
        tangent.direction_type='UV_MAP'
        tangent.uv_map='Rest'
        put(bs.inputs['Tangent'],tangent.outputs[0])
        put(bs.inputs['Anisotropic'],.65)
        put(bs.inputs['Sheen Weight'],.034)
        put(bs.inputs['Specular IOR Level'],scale('Soft reflections',grain,.37,.037,5,3))
        dry=scale('Dry intervals',grain,-.54,.575,3,1)
        put(bs.inputs['Roughness'],scale('Scattered light',rough,.49,dry,5,4))
        patch=scale('Water between fibres',large,.28,-.036,3,3)
        put(bs.inputs['Coat Weight'],scale('Interrupted rain film',coat,patch,0.,5,5))
        put(bs.inputs['Coat Roughness'],scale('Water roughness',film,.56,.27,5,6))
        ridge=node('Bump','Fibre relief',6,0)
        put(ridge.inputs['Distance'],.00083)
        put(ridge.inputs['Strength'],scale('Unresolved relief',distant,-.34,.81,3,4))
        put(ridge.inputs['Height'],grain)
        for name in ('Normal','Coat Normal'):
            put(bs.inputs[name],ridge.outputs[0])
    bpy.context.view_layer.update()
