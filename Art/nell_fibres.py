"""Optional rebake for the free curves on Nell, separate from the lock bones."""


def solve_fibres(scene, body, history, wind, drag, response):
    """Bake head-local fibres. Each history item is (head deformation, pelvis, chest).

    Positions are metres, time is seconds. The sculpt is a curved stress-free
    shape. Root position and tangent stay clamped. All imports are local so
    this function can also run inside the standalone controls panel.
    """
    import numpy as np
    from mathutils.bvhtree import BVHTree

    ob = scene.objects.get('Nell · Free fibres')
    if not ob or not history:
        return
    face = scene.objects['Nell | Face controls']
    keys = ob.data.shape_keys.key_blocks
    n = len(ob.data.splines)
    p = np.empty((len(keys['Basis'].data), 3), dtype='f')
    keys['Basis'].data.foreach_get('co', p.ravel())
    rest = p.reshape(n, -1, 3).astype(float)
    count = rest.shape[1]

    def norm(a):
        return np.sqrt(np.maximum(1.e-18, np.einsum('...j,...j->...', a, a)))[..., None]

    def dot(a, b):
        return (a*b).sum(axis=-1, keepdims=True)

    lengths = norm(np.diff(rest, axis=1))
    span = lengths.sum(axis=1, keepdims=True)
    arc = np.zeros_like(rest[:, :, :1])
    arc[:, 1:] = np.cumsum(lengths, axis=1)/span
    free = np.maximum(0., (arc-.07)/.93)**1.28
    free[:, :2] = 0.
    mass_inv = np.minimum(1., free*19.)
    diameter = np.array([c.points[0].radius for c in ob.data.splines])[:, None, None]
    rng = np.random.default_rng(913)
    phase = rng.uniform(-np.pi, np.pi, (n, 1, 1))
    # Short flyaways resist bending more than long damp strands. Tip drag
    # accelerates the taper more strongly per unit of moving mass.
    omega = (25.*(.19/span)**.54 * (.80+.23*diameter)
             * rng.uniform(.93, 1.08, (n, 1, 1))*(1.51-.69*free))
    air_gain = (.72+.31*free)/np.sqrt(np.maximum(.27, diameter))

    # Sample a tangent plane on the actual cheek, brow and temple at each
    # station in bind space. Do not pull an embedded root out of the scalp.
    skin = scene.objects['head · Complexion']
    mesh = skin.data
    vertices = np.empty((len(mesh.vertices), 3), 'f')
    mesh.vertices.foreach_get('co', vertices.ravel())
    transform = np.array(face.matrix_world.inverted() @ skin.matrix_world)
    xyz = vertices @ transform[:3, :3].T + transform[:3, 3]
    indices = np.empty((len(mesh.loop_triangles), 3), 'i')
    mesh.loop_triangles.foreach_get('vertices', indices.ravel())
    tree = BVHTree.FromPolygons(xyz.tolist(), indices.tolist(), all_triangles=True)
    near = [tree.find_nearest(pt) for pt in p]
    normal = np.array([hit[1] for hit in near]).reshape(rest.shape)
    surface = np.array([hit[0] for hit in near]).reshape(rest.shape)
    gap = dot(rest-surface, normal)
    # A distant tangent plane becomes a bad proxy below the neck or behind
    # the shoulders. There, use the moving torso instead.
    guard = (norm(rest-surface) < .035)*mass_inv
    floor = gap + (.00036-gap)*guard
    floor = np.where(guard > 0., floor, -10.)

    h = scene.render.fps_base/scene.render.fps
    substeps = max(3, int(np.ceil(h*96)))
    dt = h/substeps
    pose = np.array([np.array(m) @ np.array(face.matrix_world) for m, _, _ in history])
    speed, accel = np.zeros_like(pose), np.zeros_like(pose)
    if len(pose) > 1:
        speed[:] = np.gradient(pose, h, axis=0)
    accel[1:-1] = np.diff(pose, n=2, axis=0)/h**2
    spine = np.array([np.array(chest)-np.array(hips) for _, hips, chest in history])
    spine /= norm(spine)
    chest = np.array([np.array(c) for _, _, c in history])
    across = np.array(body.data.bones['upper_arm.L'].head_local -
                      body.data.bones['upper_arm.R'].head_local)
    across /= norm(across)
    shoulder = across-dot(spine, across)*spine
    shoulder /= norm(shoulder)
    axes = np.stack((np.cross(shoulder, spine), shoulder, spine), axis=1)
    gravity = np.array(scene.gravity) if scene.use_gravity else np.zeros(3)
    # One world wind direction, rotated into the interpolated skull frame.
    breeze = np.array([-.94, .58, .13])
    offsets = rest[:, :1] @ np.array([7., 12., -5.])[:, None]
    q, v = rest.copy(), np.zeros_like(rest)

    def transform_points(matrix):
        return q @ matrix[:3, :3].T + matrix[:3, 3]

    def constrain():
        for _ in range(3):
            for k in (0, 1):
                a, b = slice(k, -1, 2), slice(k+1, None, 2)
                edge = q[:, b]-q[:, a]
                move = edge*(1.-lengths[:, k::2]/norm(edge))
                move /= np.maximum(1.e-8, mass_inv[:, a]+mass_inv[:, b])
                q[:, a] += mass_inv[:, a]*move
                q[:, b] -= mass_inv[:, b]*move

    def garment(center, rotation, radii):
        # Collar and shoulder volumes follow the chest independently of
        # the head. Project only penetrations to a local ellipsoid tangent.
        pos = (q-center) @ rotation.T
        scaled = pos/radii
        active = (np.einsum('ijk,ijk->ij', scaled, scaled) < 1.) & (mass_inv[..., 0] > 0)
        if not active.any():
            return
        u = scaled[active]
        grad = u/radii
        correct = (1.-norm(u))*grad/norm(grad)**2
        q[active] += .62*(correct @ rotation)*mass_inv[active]
        # Dissipate velocity on the cloth instead of bouncing off the nap.
        before[active] += .28*(q[active]-before[active])

    def resolve(q):
        # Reconstruct from the pinned tangent. Recheck near-contact points
        # against the mesh because a plane alone misses a turning cheek.
        out = rest.copy()
        for j in range(2, count):
            prev_pt = out[:, j-1]
            segment = q[:, j]-q[:, j-1]
            segment *= lengths[:, j-1]/norm(segment)
            target = prev_pt+segment
            proximity = norm(rest[:, j]-surface[:, j])-norm(target-rest[:, j])
            for k in np.flatnonzero(proximity[:, 0] < .001):
                pt, axis, _, _ = tree.find_nearest(target[k])
                axis = np.asarray(axis)
                # Rotate the segment onto the intersection of its length
                # sphere with the contact plane. Keep intentional buried roots.
                clearance = min(.00044, float(floor[k, j, 0]))
                advance = np.dot(np.asarray(pt)-prev_pt[k], axis)+clearance
                current = np.dot(segment[k], axis)
                if current >= advance:
                    continue
                length = lengths[k, j-1, 0]
                advance = min(length, advance)
                tangent = segment[k]-current*axis
                tangent *= np.sqrt(max(0., length**2-advance**2))/norm(tangent)
                target[k] = prev_pt[k]+tangent+axis*advance
            out[:, j] = target
        return out

    # Ends dragging over the shoulders release more slowly than the fringe.
    shoulder_weight = np.clip((-.078-rest[:, :, 2:])/.042, 0., 1.)
    follow = 1.-np.exp(-h/.087)
    guide = None
    baked = set()
    for frame in range(-12, len(history)):
        i = max(0, frame)
        prev = max(0, i-1)
        for step in range(1, substeps+1):
            mix = step/substeps
            def lerp(a):
                return a[prev]+mix*(a[i]-a[prev])
            head = lerp(pose)
            R = head[:3, :3]
            # Moving-frame forces include centripetal and angular acceleration
            # at each point, and the Coriolis term for its relative velocity.
            base_speed = inertial = 0.
            if frame > 0:
                vel = lerp(speed)
                base_speed = transform_points(vel) @ R
                inertial = (transform_points(lerp(accel))+2.*(v @ vel[:3, :3].T)) @ R
            tangent = np.empty_like(q)
            tangent[:, 1:-1] = q[:, 2:]-q[:, :-2]
            tangent[:, 0] = tangent[:, 1]
            tangent[:, -1] = q[:, -1]-q[:, -2]
            tangent /= norm(tangent)
            t = (frame-1+mix)*h
            gust = (.78+.27*np.sin(3.7*t+offsets-1.8*arc)
                    +.17*np.sin(7.8*t+offsets-4.1*arc)
                    +.093*np.sin(12.6*t+phase-5.3*arc))
            air = wind*gust*(breeze @ R)-base_speed-v
            along = dot(air, tangent)*tangent
            cross = air-along
            # Drag acts on local relative velocity. Flow along a fibre
            # imparts a fraction of the impulse of flow across its shaft.
            force = (gravity @ R-response*inertial
                     +drag*air_gain*((6.+12.*norm(cross))*cross + 1.65*along))*free
            delta = q-rest
            # Penalize curvature change relative to unequal rest segments.
            bend = np.diff(np.diff(delta, axis=1)/lengths, axis=1)
            bend *= (lengths[:, 1:]+lengths[:, :-1])*.5
            force[:, 1:-1] += 1430.*bend*mass_inv[:, 1:-1]
            force[:, 2:] -= 630.*bend*mass_inv[:, 2:]
            force[:, :-2] -= 630.*bend*mass_inv[:, :-2]
            v = (v+dt*(force-omega**2*delta))/(1.+dt*.67*drag*omega+(dt*omega)**2)
            before = q.copy()
            q += dt*v
            constrain()
            root = (lerp(chest)-head[:3, 3]) @ R
            basis = lerp(axes) @ R
            garment(root+.061*basis[2], basis, np.array([.064, .064, .068]))
            garment(root-.016*basis[2], basis, np.array([.078, .191, .070]))
            depth = np.maximum(0., floor-dot(q-surface, normal))
            q += depth*normal
            v = (q-before)/dt
            # Friction at the cheek suppresses chatter while allowing slip.
            v -= .21*(depth > 0.)*(v-dot(v, normal)*normal)

        if frame < 0:
            continue
        # Restore exact segment lengths, including the first clamped edge,
        # for the native per-frame pose. Free tips inherit the preceding bend.
        if guide is None:
            guide = q.copy()
        guide += follow*(q-guide)
        resolved = resolve(q+(guide-q)*shoulder_weight)
        fr = scene.frame_start+frame
        name = 'Wind %05d' % fr
        key = keys.get(name) or ob.shape_key_add(name=name, from_mix=False)
        key.data.foreach_set('co', resolved.astype('f').ravel())
        baked.add(key.path_from_id('value'))
        for f, value in ((fr-1, 0.), (fr, 1.), (fr+1, 0.)):
            key.value = value
            key.keyframe_insert('value', frame=f)
    # Poses are already integrated at the sampled rate. Avoid easing to a
    # stop on each frame of subframe playback and motion blur.
    anim = ob.data.shape_keys.animation_data
    for layer in anim.action.layers:
        for strip in layer.strips:
            bag = strip.channelbag(anim.action_slot)
            if bag:
                for curve in bag.fcurves:
                    if curve.data_path in baked:
                        for key in curve.keyframe_points:
                            key.interpolation = 'LINEAR'
    print('Free fibres', n, 'stations', count, 'frames', len(history), flush=True)
