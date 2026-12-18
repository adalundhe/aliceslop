"""Non-actuated pelvic and proximal thigh fascia in the Night study.

Fit to the actual paired muscle sections and their bone weights. See
Anatomy/HipFascia.md for the anatomical interpretation and omissions.
"""
import numpy as np
from nell_myology import M, N, norm
from nell_muscle_landmarks import interpolate


def _sections(rig,origin,basis,suffix,flip):
    """Read the already bound meshes in mirrored, pelvis-relative mm."""
    import bpy
    sections = {}
    for group in ('GluteMax','GluteMed','TFL','Sartorius','Hamstring','RectusFemoris','Vastus'):
        obj = bpy.data.objects[group+suffix]
        if obj.parent != rig or not obj.get('distributed'):
            raise ValueError('Bind the limb first '+obj.name)
        v = obj.data.vertices
        xyz = np.empty((len(v),3),np.float32)
        v.foreach_get('co',xyz.ravel())
        matrix = np.array(obj.matrix_basis)
        points = ((xyz @ matrix[:3,:3].T + matrix[:3,3]-origin) @ basis)*1000.*flip
        rings = points.reshape(-1,N+1,M,3)
        bone = obj.vertex_groups['thigh'+suffix].index
        weights = [sum(g.weight for g in v[i].groups if g.group==bone)
                   for i in range(0,len(v),M)]
        sections[group] = rings,np.reshape(weights,(-1,N+1))
    return sections


def _bands(hip,sections):
    # Store the thigh influence beside each station. The remaining weight
    # belongs to the pelvis. Bury the rim slightly in the attaching tissue.
    def rim(group,index,x,y,part=0):
        mesh,weights = sections[group]
        ring = mesh[part,index]
        pt = ring[np.argmax(ring @ [x,y,0.])]
        return np.r_[.78*pt+.22*ring.mean(axis=0),weights[part,index]]

    def fixed(point):
        return np.r_[point,0.]

    # The anterior TFL and its existing distal tract remain exposed. This
    # leaf meets the back edge of the tensor and continues to lateralis.
    def glute(i):
        return rim('GluteMax',i,-.15,1.)
    def tensor(i):
        return rim('TFL',i,-1.,.1)
    yield 'Gluteal aponeurosis and proximal iliotibial tract',[
        (glute(1),rim('GluteMed',1,-.4,1),3),
        (glute(8),rim('GluteMed',11,-.3,1),4),
        (glute(17),tensor(4),2),
        (glute(26),tensor(8),6),
        (glute(35),tensor(12),11),
        (glute(44),tensor(17),12),
        (glute(50),tensor(20),11),
        (glute(54),tensor(23),9),
        (rim('Hamstring',17,-.6,1.,2),tensor(26),7),
        (rim('Vastus',23,-1,.5),tensor(30),3),
        (rim('Vastus',28,-.3,1),tensor(33),1)],(-.3,1.,0.),1.65,.84

    # Turn the deep fascial surface under the lower border of maximus.
    # Land on the proximal semitendinosus and long biceps head, leaving
    # both distal hamstrings open for inspection.
    yield 'Infragluteal fascia lata',[
        (rim('GluteMax',28,0,-1),fixed(hip+[-26,-48,-26]),2),
        (rim('GluteMax',35,-.35,-1),rim('Hamstring',3,-1,-.6,1),7),
        (rim('GluteMax',40,-.7,-1),rim('Hamstring',6,-1,0,1),8),
        (rim('GluteMax',44,-1,-.6),rim('Hamstring',9,-1,.8,1),8),
        (rim('GluteMax',48,-1,0),rim('Hamstring',11,-1,-.6,2),7),
        (rim('GluteMax',52,-1,0),rim('Hamstring',13,-1,.3,2),3),
        (glute(54),rim('Hamstring',17,-.6,1.,2),1)],(-.65,0,-1.),1.35,.23

    # Connect the posterior sacral sheet to the ischial attachment.
    yield 'Sacrotuberous reinforcement',[
        (fixed([-77,1,-54]),fixed([-61,56,-34]),4),
        (fixed([-76,1,-93]),fixed([-56,46,-84]),6),
        (fixed([-68,2,-133]),fixed([-47,45,-126]),5),
        (fixed(hip+[-40,-65,-14]),fixed(hip+[-40,-32,-5]),3),
        (fixed(hip+[-21,-51,-46]),fixed(hip+[-22,-35,-40]),2)],(-1.,0.,0.),2.3,.62

    # The inguinal ligament itself belongs to nell_surface_anatomy.
    # Follow its caudal edge, then open over the femoral triangle.
    def inguinal(t):
        pubis = np.array([78.,5.,-169.])
        crest = hip+[55.,33.,100.]
        return fixed(pubis*(1-t)+crest*t+np.sin(np.pi*t)*np.array([14.,0.,-9.]))
    yield 'Iliac fascia at the femoral triangle',[
        (inguinal(.93),rim('Sartorius',1,-1,-1),.3),
        (inguinal(.76),rim('Sartorius',5,-1,-1),.9),
        (inguinal(.52),rim('Sartorius',9,-1,-1),1.2),
        (inguinal(.28),rim('Sartorius',13,-1,-1),1.3),
        (inguinal(.11),rim('Sartorius',16,-1,-1),1.1),
        (fixed([70,22,-187]),rim('Sartorius',18,-1,-1),.6)],(-1.,0.,0.),.78,.25,'pelvis'

    yield 'Fascia lata over the anterior hip',[
        (rim('Sartorius',0,-1,1),rim('TFL',0,1,-1),.6),
        (rim('Sartorius',5,-1,1),rim('TFL',4,1,-1),3),
        (rim('Sartorius',9,-1,1),rim('TFL',8,1,-1),6),
        (rim('Sartorius',12,-1,1),rim('TFL',12,1,-1),8),
        (rim('RectusFemoris',14,0,1),rim('TFL',16,1,-1),6),
        (rim('RectusFemoris',17,0,1),rim('Vastus',9,1,0),2),
        (rim('RectusFemoris',20,0,1),rim('Vastus',13,1,0),1)],(1.,.35,0.),1.02,.36,'anterior'


def _loft(rails,outward,depth,pale,bind='adjacent'):
    rows = interpolate([(*a,*b,c) for a,b,c in rails],5 if bind=='anterior' else 6)
    phi = np.arange(64)[None,:]*np.pi/32
    t = np.linspace(0.,1.,len(rows))[:,None]
    v = .5+.5*np.cos(phi)
    sheet = rows[:,None,:4]*(1-v[...,None])+rows[:,None,4:8]*v[...,None]
    xyz = sheet[:,:,:3]
    xyz += (rows[:,8:9]*np.sin(phi)**2)[...,None]*norm(np.asarray(outward))
    normal = norm(np.cross(np.gradient(xyz,axis=0),rows[:,None,4:7]-rows[:,None,:3]))
    grain = .104*np.cos(56*v+1.8*t)+.057*np.sin(91*v+3.*t)
    xyz += normal*(depth*np.sin(phi)*(.84+.16*np.sin(t*np.pi)+.18*grain))[...,None]
    tint = pale*(.83+.17*np.cos(6*v+t))+grain*.34
    rgb = np.array([.37,.12,.081])+tint[...,None]*[.36,.46,.32]
    rgb *= (1.+grain)[...,None]
    # Keep the narrow folds together. Different influences across a
    # submillimetre return can turn the sheet inside out in deep flexion.
    # The iliac floor stays with the inguinal attachment. Distribute the
    # anterior crease over the full length from crest to quadriceps.
    weight = np.clip(sheet[:,:,3].mean(axis=1,keepdims=True),0.,1.)
    if bind=='pelvis':
        weight[:] = 0.
    elif bind=='anterior':
        weight = t
    return xyz,np.broadcast_to(weight,xyz.shape[:2]),rgb


def build(rig,origin,basis,wrap):
    import bpy
    from nell_fibre_display import assign
    layer = bpy.data.collections.new('09 · Pelvic and proximal thigh fascia')
    bpy.context.scene.collection.children.link(layer)
    frame,pivot = np.array(basis),np.array(origin)
    mat = bpy.data.materials.new('Pelvic fascia')
    mat.diffuse_color = (.59,.37,.24,1.)
    for s,suffix in ((1,'.L'),(-1,'.R')):
        flip = np.array([1,s,1])
        owner = 'thigh'+suffix
        hip = (np.array(rig.data.bones[owner].head_local)-pivot) @ frame*1000*flip
        sections = _sections(rig,pivot,frame,suffix,flip)
        for name,*args in _bands(hip,sections):
            xyz,weight,rgb = _loft(*args)
            n,m = weight.shape
            points = xyz.reshape(-1,3)*flip
            faces = []
            for i in range(n-1):
                for j in range(m):
                    a,b = i*m+j,i*m+(j+1)%m
                    faces.append((a,b,b+m,a+m))
            # Cap the thin ends across the arch, preserving the fold.
            for offset,reverse in ((0,True),((n-1)*m,False)):
                for j in range(m//2):
                    q = (j,j+1,(-1-j)%m,(-j)%m)
                    f = tuple(offset+k for k in dict.fromkeys(q))
                    faces.append(f[::-1] if reverse else f)
            if s<0:
                faces = [f[::-1] for f in faces]
            mesh = bpy.data.meshes.new(name+suffix)
            mesh.from_pydata((points@frame.T*.001+pivot).tolist(),[],faces)
            mesh.polygons.foreach_set('use_smooth',np.ones(len(faces),bool))
            mesh.materials.append(mat)
            mesh.update()
            if mesh.validate() or not np.isfinite(points).all():
                raise ValueError('Invalid fascia '+name+suffix)
            assign(mesh,rgb.reshape(-1,3))
            obj = bpy.data.objects.new(name+suffix,mesh)
            layer.objects.link(obj)
            wrap(obj,points,owner,weight.ravel(),'pelvis')
            obj['anatomical_study_only'] = True
    return layer
