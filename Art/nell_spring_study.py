"""Render a temporary orthographic view of the final 480 frames of the muscle replay.

Run from Tools/nell-spring-study.sh. All display objects live only in memory.
"""
from pathlib import Path
from math import radians, cos, sin, hypot
import json
import hashlib
import sys
import re

import bpy
from mathutils import Matrix, Vector

art = Path(__file__).resolve().parent
dest = Path(sys.argv[sys.argv.index('--')+1])
scene = bpy.context.scene
rig = bpy.data.objects['Nell · Bell Street']
action = rig.animation_data.action
assert action['yard_study'] and scene.render.fps == 60
config = json.loads((art/'Anatomy/Nell.json').read_text())
rot = Matrix.Rotation(radians(config['forward_degrees']),3,'Z')
start = scene.frame_end - 479
starts = '--starts' in sys.argv
dash = '--dash' in sys.argv
if sum(x in sys.argv for x in ('--starts','--station','--dash')) > 1:
    raise ValueError('Choose a single jump review')
chapter = 'Dash jump' if dash else 'Standing starts' if starts else 'Gap jumps'
assert any(m.frame == start and m.name == chapter for m in scene.timeline_markers)
assert len([o for o in scene.objects if 'rest_mm' in o]) == 112
log = art.parent/'AliceSlop'/'Saved'/action['source']
with log.open('rb') as source:
    if hashlib.file_digest(source,'sha256').hexdigest() != action['source_sha256']:
        raise ValueError('The capture has changed. Bake the current course before filming.')
if dash:
    assert action['source']=='NellDashJump.log' and start==1
elif starts:
    assert action['source']=='NellJumpStarts.log' and start==1
elif '--station' in sys.argv:
    assert action['source']=='NellSpringReview.log' and start==1
else:
    assert action['source']=='NellYardCourse.log' and start==2881
trace = []
positions, grounded = [], []
for row in log.open():
    if 'YARD_VIEW ' in row:
        fields = row.split('YARD_VIEW ')[1].split()
        assert int(fields[0]) == len(positions)
        positions.append(tuple(map(float,fields[1:4])))
    if 'YARD_COURSE ' in row:
        fields = row.split('YARD_COURSE ')[1].split()
        assert int(fields[0]) == len(grounded)
        if dash:
            assert int(fields[1]) == 11
        grounded.append(bool(int(fields[3])))
    m = re.search(r'YARD_TRUNK (\d+) (.*)', row)
    if m:
        assert int(m[1]) == len(trace)
        t = [float(x) for x in m[2].split()]
        trace.append((-t[0],-t[9]))
assert len(trace)==len(positions)==len(grounded)==scene.frame_end
positions, grounded = positions[-480:], grounded[-480:]
scene.frame_set(start)

scene.render.engine = 'BLENDER_WORKBENCH'
display = scene.display.shading
display.light = 'STUDIO'
display.color_type = 'VERTEX'
display.show_specular_highlight = True
display.show_cavity = True
display.cavity_type = 'BOTH'
scene.display.render_aa = '8'
scene.view_settings.view_transform = 'Standard'
if scene.world is None:
    scene.world = bpy.data.worlds.new('Study')
scene.world.color = (.008,.014,.024)
scene.render.film_transparent = False
scene.render.resolution_x = 1080
scene.render.resolution_y = 1260
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = 'PNG'
scene.render.image_settings.color_mode = 'RGB'
scene.render.image_settings.compression = 12

def make(name, data):
    o = bpy.data.objects.new(name,data)
    scene.collection.objects.link(o)
    return o

def color(name,rgb):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*rgb,1)
    return mat

camera = scene.camera = make('Profile',bpy.data.cameras.new('Profile'))
camera.data.type = 'ORTHO'
camera.data.ortho_scale = 2.47
target = Vector((0,0,.71))
camera.location = target + rot @ Vector((1.08,3.7,.18))
camera.rotation_euler = (target-camera.location).to_track_quat('-Z','Y').to_euler()
bone = color('Links',(.57,.62,.67))
mint = color('Chest',(.23,.94,.79))
amber = color('Pelvis',(1.,.57,.15))
bright = color('Keys',(.95,.97,1.))
muted = color('Notes',(.5,.61,.71))
dim = color('Guide',(.07,.12,.17))
axial = [b for z in config['zones'] for b in z['bones']]

# Use the fitted bone and costal surfaces in the calibrated study.
assert bpy.data.collections.get('04 · Skeletal landmarks')

def label(x,y,body,size,tint):
    f = bpy.data.curves.new('Legend','FONT')
    f.body, f.size = body,size
    f.materials.append(tint)
    o = make('Caption',f)
    o.parent = camera
    o.location = (x,y,-1.)
    return o

def line(points,width,tint):
    d = bpy.data.curves.new('Plot','CURVE')
    d.dimensions = '3D'
    d.bevel_depth = width
    d.bevel_resolution = 1
    p = d.splines.new('POLY')
    p.points.add(len(points)-1)
    for v,xy in zip(p.points,points):
        v.co = (*xy,0,1)
    d.materials.append(tint)
    o = make('Plot',d)
    o.parent = camera
    o.location.z = -1.
    return o

title = 'DASH JUMP  +  ROLL' if dash else 'FROM REST' if starts else 'JUMP STUDY'
label(-.905,1.092,'NELL    /    '+title,.064,bright)
label(-.905,1.027,'Blender    ·    Muscle paths from Yard motion    /    Root-relative',.042,muted)
# TRUNK is logged before the whole-body turn. Its signed local pitch
# measures forward flexion even as the displayed skeleton inverts.
label(-.905,-.855,'Local pitch    ·    + forward',.043,bright)
chest_label = label(-.23,-.855,'',.043,mint)
pelvis_label = label(.105,-.855,'',.043,amber)
label(.905,-.855,'8 s    /    60 fps',.037,muted).data.align_x = 'RIGHT'
X = lambda i: -.9+1.8*i/479
trace = trace[-480:]
low = min(-10.,min(min(t) for t in trace))
high = max(70.,max(max(t) for t in trace))
Y = lambda a: -1.15+.25*(a-low)/(high-low)
line([(-.9,Y(0)),(.9,Y(0))],.0018,dim)
for j,tint in enumerate([amber,mint]):
    line([(X(i),Y(t[j])) for i,t in enumerate(trace)],.0033,tint)
cursor = line([(0,-1.15),(0,-.89)],.0024,bright)
cursor.location.z = -.92
# The fixed profile faces screen left. Show the measured feet-to-deck
# trajectory of the actor origin, with identical scale on both axes.
takeoffs = [i for i in range(1,480) if grounded[i-1] and not grounded[i]]
landings = [i for i in range(1,480) if not grounded[i-1] and grounded[i]]
assert len(takeoffs) == len(landings) == 3
scale = .00115
if dash:
    contact = action['dash_contact_frame']-start
    exit_step = action['dash_roll_exit_frame']-start
    assert contact == landings[0] and exit_step == contact+41 < takeoffs[1]
    # Fit the longer dash arc without stretching it or changing the
    # scale between the three flights.
    for first,last in zip(takeoffs,landings):
        x0,y0,_ = positions[first]
        span = hypot(positions[last][0]-x0,positions[last][1]-y0)
        rise = max(p[2] for p in positions[first:last+1])-positions[first-1][2]
        scale = min(scale,.474/max(1,span),.132/max(1,rise))
arcs = []
for i,(first,last) in enumerate(zip(takeoffs,landings)):
    assert first < last
    # Use the same first-air to first-contact displacement as the
    # controller check. The preceding frame supplies the deck height.
    x0, y0, _ = positions[first]
    z0 = positions[first-1][2]
    x1, y1, _ = positions[last]
    span = hypot(x1-x0,y1-y0)
    name = 'RUNNING' if x1-x0 > 1 else 'BACKWARD' if x1-x0 < -1 else 'VERTICAL'
    if dash and i == 0:
        assert x1-x0 > 1, 'Dash must travel forward'
        name = 'DASH'
    elif starts:
        name = 'DIAGONAL' if y1-y0 < -1 else 'RIGHT' if y1-y0 > 1 else 'FORWARD'
    sign = -1 if name=='BACKWARD' else 1
    pts = [(.665+scale*sign*span/2,.723)] + [
        (.665-scale*sign*(hypot(x-x0,y-y0)-span/2), .723+scale*(z-z0))
        for x,y,z in positions[first:last+1]]
    peak = max(z for _,_,z in positions[first-1:last+1])-z0
    distance = f'{span/100:.2f} m across' if span>1 else f'{peak/100:.2f} m up'
    # Switch during rest, halfway between the last catch and next lift.
    last_support = exit_step if dash and i == 1 else landings[i-1]
    cue = 0 if i==0 else (last_support+first)//2
    arcs.append((cue, first-1, pts, line(pts,.0033,mint), name, distance))
line([(.418,.721),(.912,.721)],.0021,dim).location.z = -1.02
heading = label(.423,.904,'',.052,bright)
caption = label(.423,.653,'',.041,muted)
marker = line([(0,-.008),(0,.008)],.009,amber)
marker.location.z = -.92
# One time index per input frame, including the first support frame.
def mark(s):
    i = s.frame_current-start
    if starts:
        def drift(at):
            t = max(0,min(1,(i-at)/48))
            return t*t*(3-2*t)
        # Keep an uninterrupted front view of the lateral transfer.
        angle = radians(74-67*drift(121)+103*drift(281))
        camera.location = target + rot @ Vector((3.85*cos(angle),3.85*sin(angle),.18))
        camera.rotation_euler = (target-camera.location).to_track_quat('-Z','Y').to_euler()
    cursor.location.x = X(i)
    pelvis,chest = trace[i]
    chest_label.data.body = f'Chest  {round(chest):+d}°'
    pelvis_label.data.body = f'Pelvis  {round(pelvis):+d}°'
    active = max(j for j,arc in enumerate(arcs) if i>=arc[0])
    for j,(_,first,pts,plot,name,distance) in enumerate(arcs):
        plot.hide_render = j!=active
        if j==active:
            heading.data.body = 'HAND-LED ROLL' if dash and contact <= i <= exit_step else name
            caption.data.body = distance
            marker.location.x,marker.location.y = pts[max(0,min(i-first,len(pts)-1))]
bpy.app.handlers.frame_change_pre.append(mark)
scene.frame_start = start
scene.render.filepath = str(dest/'study-####')
if '--distance' in sys.argv:
    # The baked rig already includes the live pelvis offset. Restore only
    # actor travel relative to the first air sample. Moving the camera by
    # its inverse keeps all skinned surfaces in their original local frame.
    bpy.app.handlers.frame_change_pre.remove(mark)
    for item in camera.children:
        item.hide_render = True
    scene.render.resolution_x,scene.render.resolution_y = 2688,720
    camera.data.ortho_scale = 14.
    camera.rotation_euler = (rot @ Vector((0,-1,0))).to_track_quat('-Z','Y').to_euler()
    deck = -1.365
    line([(-6.7,deck),(6.7,deck)],.007,muted)
    # Forward travel goes left on this camera. Leave extra room on the
    # landing side for the hand support, inversion and return to stride.
    origin = 2 if dash else 0
    for n in range(-6,7):
        line([(n,deck),(n,deck-.076)],.008,muted)
        text = label(n,deck-.27,'0' if n==origin else str(abs(n-origin))+' m',.135,muted)
        text.data.align_x='CENTER'
    line([(origin,deck-.09),(origin,deck+.13)],.017,amber)
    line([(origin,1.38),(origin,1.545)],.017,amber)
    title = label(-6.70,1.44,'',.205,bright)
    stats = label(6.70,1.44,'',.175,mint)
    stats.data.align_x = 'RIGHT'
    travel = line([(origin,deck-.023),(origin+1,deck-.023)],.015,mint)
    landing = line([(0,deck-.085),(0,deck+.13)],.016,mint)
    def locate(s):
        i = s.frame_current-start
        x,y,z = positions[i]
        camera.location = rot @ Vector((origin+(x0-x)*.01,5.,-deck+(z0-z)*.01))
    bpy.app.handlers.frame_change_pre.append(locate)
    for index in ([0] if starts or dash else [0,1]):
        row = 3 if dash else 0 if starts else index+1
        first,last = takeoffs[index],landings[index]
        x0,y0,_ = positions[first]
        z0 = positions[first-1][2]
        height = max(p[2] for p in positions[first:last])-z0
        dx = (x0-positions[last][0])/100
        end = max(first+79,exit_step) if dash else first+79
        assert all(abs(p[1]-y0)<.1 for p in positions[first-46:end+1])
        title.data.body = ('01    /    From rest','02    /    Running forward','03    /    Running backward',
                           '04    /    Dash jump  +  hand-led roll')[row]
        stats.data.body = f'{abs(dx):.2f} m across     /     {height:.0f} cm rise'
        travel.data.splines[0].points[1].co.x = origin+dx
        landing.location.x = origin+dx
        scene.frame_start = start+first-46
        scene.frame_end = start+end
        scene.render.filepath = str(dest/f'lane{row}-####')
        if '--check' in sys.argv:
            scene.frame_set(start+(first+last)//2)
            scene.render.filepath = str(dest/f'inspect{row}.png')
            bpy.ops.render.render(write_still=True)
        else:
            bpy.ops.render.render(animation=True)
elif '--check' in sys.argv:
    if dash:
        scene.frame_set(start+contact+18)
        scene.render.filepath = str(dest/'inspect-roll.png')
        bpy.ops.render.render(write_still=True)
    scene.frame_set(action['dash_reach_frame'] if dash else start+(78 if starts else 362))
    scene.render.filepath = str(dest/'inspect.png')
    bpy.ops.render.render(write_still=True)
else:
    bpy.ops.render.render(animation=True)
