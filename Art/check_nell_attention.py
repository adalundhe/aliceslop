"""Check playback, control isolation and a second take in memory. Never saves."""
from pathlib import Path
import sys, math, bpy
sys.path.insert(0, str(Path(__file__).resolve().parent))
import nell_attention as a
from nell_hand_response import INPUT, OUTPUT, FINGERS
from humanoid_hand import load, solve
from check_nell_load import pupil_miss

def live(s):
    hand, raw, out = (s.objects[n] for n in (INPUT, FINGERS, OUTPUT))
    hand['Index FDS.L'] = .33
    hand['Ring FDP.L'] = .19
    hand['Wrist extension.R'] = .27
    hand['Grip.L'] = .14
    hand.update_tag()
    bpy.context.view_layer.update()
    for suffix in ('.L', '.R'):
        def local(obj):
            return {k[:-2]: v for k,v in obj.items() if k.endswith(suffix)}
        expected = solve(load(), local(hand), local(raw),suffix[-1])
        assert len(expected) == 19
        assert all(abs(out[k+suffix]-v)<1e-5 for k,v in expected.items())
    print('Both hands match their response profiles.')
    a.start(s)
    saved = a._active['saved']
    g = a._active['graph']
    s.frame_set(s.frame_current+16)
    a._active['cue'] = ('Door', .1)
    s.frame_set(s.frame_current+1)
    assert g.events[-1].target=='Arch'
    a._active['cue'] = ('Door', 1.)
    s.frame_set(s.frame_current+1)
    assert g.events[-1].target=='Door'
    s.frame_set(s.frame_current+8)
    assert math.dist(s.objects[a.AIM].location,g.events[-1].pos)<1e-5
    print('Live gaze error in mm', pupil_miss())
    assert pupil_miss()<1.
    t=g.time
    s.frame_set(1)
    assert g.time>t
    a.stop(s)
    assert a.tick not in bpy.app.handlers.frame_change_pre
    for name,row in saved.items():
        ob=s.objects[name]
        if name==a.AIM:assert tuple(ob.location)==row
        else:assert all(ob[k]==v for k,v in row.items())
    print('Cue discrimination, continued attention across rewind and pose restoration passed.')

def take(s):
    graph=a.create(s)
    errs=[]
    face=s.objects[a.FACE]
    for f in range(1,289):
        t=(f-1)/24.
        graph.advance(t)
        s.frame_set(f)
        assert math.dist(s.objects[a.AIM].location,graph.sample(t)['aim'])<1e-5, f
        if max(face['Blink.L'],face['Blink.R'])<.01:
            errs.append((pupil_miss(),f))
    print('Worst gaze error (mm,frame)',max(errs), 'of',len(errs), flush=True)
    assert max(errs)[0]<1.
    old=s.objects[a.AIM].animation_data.action
    s.objects[a.DIRECTOR]['Seed']+=1
    s.timeline_markers.new('Cue Door',frame=50)
    s.timeline_markers.new('Director note',frame=49)
    # A manually deleted key must not break regeneration.
    keys=a.pose_tracks(s.objects[a.AIM])[0].keyframe_points
    keys.remove(keys[14])
    redo=a.bake(s)
    assert old.use_fake_user and old!=s.objects[a.AIM].animation_data.action
    assert s.timeline_markers.get('Director note').frame==49
    assert len(a.pose_tracks(s.objects[a.AIM])[0].keyframe_points)==s.frame_end-s.frame_start+1
    assert any(e.reason=='cue' and e.target=='Door' for e in redo.events)
    s.frame_set(58)
    assert math.dist(s.objects[a.AIM].location,s.objects['Sight · Door'].location)<1e-5
    print('Saved target continuity, distinct cue take and action retention passed.')

s=bpy.context.scene
a.register()
try:
    if s.objects[a.DIRECTOR]['Mode']=='Live':live(s)
    else:take(s)
finally:
    a.unregister()
