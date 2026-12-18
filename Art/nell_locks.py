"""Bake the loose masses of Nell's hair into eight native rotation tracks.

The comb, scalp, free fibre curves and existing shape-key animation are
independent. Run after settle_motion, optionally reusing its sampled history.
"""
from math import sin, cos, pi, tanh, ceil

from mathutils import Quaternion, Vector


def _hinge(matrices, bone, axis, fps, wind, drag, response, gravity,
           hz, damping, exposure, phase, cheek=0):
    """Damped bend and torsion about a moving attachment, in SI units."""
    start = bone.head_local
    shaft = bone.tail_local - start
    length = shaft.length
    n = shaft.normalized()
    lever = .68*length
    count = len(matrices)
    # The velocity of each section includes head translation and rotation
    # about its moving parent, including the upper lock for each lower end.
    centres = [m @ (start + lever*n) for m in matrices]
    spins = [m.to_quaternion() for m in matrices]
    rates = []
    for i, q in enumerate(spins):
        a, b = max(i-1, 0), min(i+1, count-1)
        rates.append((centres[b]-centres[a])*(fps/max(b-a, 1)))

    torque = []
    for i in range(count):
        if 0 < i < count-1:
            accel = (centres[i+1]-2*centres[i]+centres[i-1])*fps**2
            spin = spins[i].inverted()
            a = (spin @ spins[i-1]).to_exponential_map()
            b = (spin @ spins[i+1]).to_exponential_map()
            twist = (a+b).dot(n)*fps**2
        else:
            accel, twist = Vector(), 0.
        torque.append((accel, twist))

    # Narrow tresses shed gusts faster than the damp core. Give the load
    # time to settle before the first frame and retain the initial airflow.
    sub = max(6, ceil(180/fps))
    dt = 1/(fps*sub)
    omega = 2*pi*hz
    x, v = Vector(), Vector()
    twist = rate = 0.
    out = []
    for frame in range(-ceil(fps), count):
        i = max(0, frame)
        j = max(0, frame-1)
        for step in range(sub):
            u = (step+1)/sub
            t = (frame-1+u)/fps
            pose = spins[j].slerp(spins[i], u)
            parent_velocity = rates[j].lerp(rates[i], u)
            accel = torque[j][0].lerp(torque[i][0], u)
            angular = (1-u)*torque[j][1]+u*torque[i][1]
            # A shared crosswind propagates across the head. The changing
            # attack angle and speed of the lock determine its actual drag.
            gust = .85 + .38*sin(3.3*t+.43) + .23*cos(5.47*t) + .19*sin(8.31*t-.9)
            local = .19*sin(6.1*t+phase)+.13*cos(11.5*t-1.2*phase)
            flow = wind*Vector((-.67*gust+.22*local, .73*gust+local, .16*local))
            relative = pose.inverted() @ (flow-parent_velocity) - lever*v
            relative -= n*relative.dot(n)
            air = relative*min(7., exposure*(1.3+2.7*relative.length))
            # The sculpt already carries some sag under gravity. Preserve
            # most of that preload and let gravity change with head tilt.
            force = (pose.inverted() @ (gravity-response*accel) - .95*gravity + air)/lever
            if cheek:
                # The outer bend set by the comb holds the lock off the jaw.
                force += axis*(cheek*.005*omega**2/length)
            force -= n*force.dot(n)
            # Backward Euler on stiffness and damping, explicit air load.
            v = (v+dt*(force-omega**2*x))/(1+dt*2*damping*drag*omega+(dt*omega)**2)
            x += dt*v
            rate = (rate-dt*(.66*response*angular+.7*omega**2*twist))/(
                1+dt*1.13*drag*omega+.7*(dt*omega)**2)
            twist += dt*rate
        if frame < 0:
            continue
        # Smooth angular stop at the pin. The inner edge of a temple
        # lock has much less room before meeting the cheek than the outer.
        bend = x*(.22*tanh(x.length/.22)/max(x.length, 1.e-9))
        if cheek:
            inward = -cheek*bend.dot(axis)
            if inward > 0:
                clearance = .003/length
                bend += axis*(cheek*(inward-clearance*tanh(inward/clearance)))
        swing = n.rotation_difference((n+bend).normalized())
        out.append(swing @ Quaternion(n, .16*tanh(twist/.16)))
    return out


def bake(scene, body, wind=.54, drag=.94, response=1.08, history=None):
    """Replace only locks, ends and temple rotations in the current range."""
    from mathutils import Matrix
    frames = range(scene.frame_start, scene.frame_end+1)
    fps = scene.render.fps/scene.render.fps_base
    old = scene.frame_current, scene.frame_subframe
    bones = body.pose.bones
    try:
        if history is None:
            head = bones['head']
            rest_inv = head.bone.matrix_local.inverted()
            transforms = []
            for frame in frames:
                scene.frame_set(frame)
                transforms.append(body.matrix_world @ head.matrix @ rest_inv)
        else:
            transforms = [row[0] for row in history]
        if len(transforms) != len(frames):
            raise ValueError('Need a sampled head transform for each frame')

        lateral = (scene.objects['Nell | Face controls'].matrix_world.to_quaternion()
                   @ Vector((0., 1., 0.)))
        gravity = scene.gravity.copy() if scene.use_gravity else Vector()

        def solve(name, parents, *settings):
            pb = bones[name]
            rotations = _hinge(parents, pb.bone, lateral, fps, wind, drag,
                               response, gravity, *settings)
            basis = pb.bone.matrix_local.to_quaternion()
            pb.rotation_mode = 'QUATERNION'
            for frame, rot in zip(frames, rotations):
                pb.rotation_quaternion = basis.inverted() @ rot @ basis
                pb.keyframe_insert('rotation_quaternion', frame=frame, group=name)
            return rotations

        # L is exposed, C is bundled, R is caught below the ornament.
        # Each hanging section inherits its moving hinge in world space.
        for lane, rate, damping, area, phase in [
                ('L', 1.54, .50, 1.12, .3),
                ('C', 1.72, .67, .80, 1.25),
                ('R', 1.86, .59, .94, 2.55)]:
            name = 'locks.'+lane
            upper = solve(name, transforms, rate, damping, area, phase)
            root = bones[name].bone.head_local
            pin = Matrix.Translation(root)
            inv = Matrix.Translation(-root)
            parents = [m @ pin @ q.to_matrix().to_4x4() @ inv
                       for m, q in zip(transforms, upper)]
            solve('ends.'+lane, parents, .82*rate, damping-.04, 1.14*area, phase-.82)
        solve('temple.L', transforms, 2.13, .44, 1.18, .95, 1)
        solve('temple.R', transforms, 2.54, .52, .87, 2.7, -1)
        body.update_tag()
    finally:
        scene.frame_set(old[0], subframe=old[1])
