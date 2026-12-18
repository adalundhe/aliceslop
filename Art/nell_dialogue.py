"""Independent speaking take. Load Nell-Rig.blend, leaving the silent take intact."""
from pathlib import Path
from math import radians
import sys,bpy
from mathutils import Vector

art=Path(__file__).resolve().parent
sys.path.insert(0,str(art))
from nell_acting_take import scene,cam
from nell_oral import fit_mouth
face=scene.objects['Nell | Face controls']
fit_mouth(face,scene)
sound=art/'Anatomy/Nell-Guide.wav'
dest=art.parent/'AliceSlop/Saved/NellDialogueRigid'
dest.mkdir(exist_ok=True,parents=True)
assert Path(bpy.data.filepath).name=='Nell-Rig.blend'
scene.frame_end=132
scene.frame_start=1
scene.timeline_markers.clear()
scene.render.use_sequencer=False
track=scene.sequence_editor_create()
voice=track.strips.new_sound('Timing guide · Moira',str(sound),1,1)
voice.sound.pack()
scene.sync_mode='AUDIO_SYNC'
# The voice track starts after 18 frames. The pause before the second
# phrase is extended by twelve frames. Keep subframes in the curves.
def at(t):return 19+36*t+(12 if t>.83 else 0)
for name,t in [('F',.07),('ih',.29),('V',.387),('M',.45),('ee',.58),('I',1.03),
    ('n',1.155),('oo',1.35),('he',1.54),('w',1.65),('z',1.78),('B',1.84),
    ('r',1.92),('ee ',2.01),('th',2.11),('ng',2.29)]:
    scene.timeline_markers.new(name,frame=round(at(t)))
face.animation_data.action.use_fake_user=True
face.animation_data.action=None
for k in face.keys():
    if isinstance(face[k],float):face[k]=1. if k=='Relief' else 0.

def curve(k,pairs):
    assert k in face,k
    for n,w in pairs:
        face[k]=float(w)
        face.keyframe_insert(data_path='["'+k+'"]',frame=n,group=k)
def speak(k,pairs,lag=0):
    curve(k,[(1,0)]+[(at(t)+lag,v) for t,v in pairs]+[(132,0)])
speak('Bilabial support',[(.37,0),(.425,1),(.49,1),(.555,0),(1.759,0),(1.803,1),(1.873,1),(1.945,0)])
# Broad jaw stresses. Lip motion can start well before the chin changes
# direction. Neither the jaw nor the corners reset between syllables.
speak('Tongue tip',[(1.065,0),(1.166,.49),(1.245,.15),(1.363,0),(1.98,0),(2.059,.43),(2.103,1),(2.13,.84),(2.19,.05),(2.32,.21)])
speak('Jaw open',[(-.36,.011),(-.14,.085),(.055,.12),(.17,.31),(.29,.385),(.46,.083),(.59,.275),(.73,.07),(.82,.035),(.93,.16),(1.036,.636),(1.19,.26),(1.39,.19),(1.54,.30),(1.67,.21),(1.718,.36),(1.844,.075),(1.984,.41),(2.11,.22),(2.21,.29),(2.35,.13),(2.55,.07)])
speak('Lip contact',[(-.47,0),(-.32,1),(-.14,1),(.008,0),(.37,0),(.425,1),(.49,1),(.555,0),(.65,0),(.786,.93),(.881,.89),(.994,0),(1.759,0),(1.803,1),(1.873,1),(1.945,0),(2.29,0),(2.48,.82)])
speak('Lip pressure',[(-.31,.34),(-.08,.09),(.19,-.12),(.356,.05),(.454,.49),(.567,-.18),(.76,.21),(.90,.12),(1.04,-.23),(1.24,.045),(1.42,-.09),(1.65,-.1),(1.82,.62),(1.94,-.21),(2.24,0),(2.45,.36)])
speak('Labiodental',[(-.14,0),(-.005,.71),(.069,.83),(.159,0),(.29,0),(.365,.65),(.392,.78),(.468,0)])
speak('Vowel',[(-.03,0),(.126,.41),(.225,.21),(.29,.46),(.361,.065),(.457,0),(.57,.22),(.73,0),(.91,0),(1.025,.81),(1.166,.13),(1.28,.25),(1.375,.12),(1.49,.36),(1.62,.12),(1.72,.45),(1.81,0),(1.872,0),(1.96,.35),(2.06,.2),(2.12,.09),(2.17,.32),(2.355,.045),(2.52,0)])
speak('Round',[(-.3,.05),(.066,.22),(.157,.46),(.316,0),(.488,.04),(.662,0),(.92,.05),(1.04,.13),(1.128,.046),(1.255,.39),(1.36,.79),(1.405,.68),(1.518,.02),(1.57,.09),(1.646,.69),(1.711,.35),(1.795,.06),(1.91,.51),(2.01,.02),(2.168,.08),(2.42,.12)])
speak('Sibilant',[(1.69,0),(1.761,.44),(1.816,0),(2.032,0),(2.101,.39),(2.156,0)])
speak('Lip roll',[(-.06,0),(.16,.32),(.30,.27),(.383,0),(.48,0),(.54,.16),(.72,0),(.94,.11),(1.038,.55),(1.19,.08),(1.372,.31),(1.501,.16),(1.706,.27),(1.82,0),(1.94,.31),(2.1,.08),(2.175,.22),(2.32,.05)])
for suffix,sign in [('.L',1),('.R',-1)]:
    delay=.23*sign
    speak('Spread'+suffix,[(.18,0),(.27,.26),(.394,.045),(.472,.10),(.56,.65-.08*sign),(.72,.22),(.84,.08),(.966,.02),(1.106,.46),(1.224,.04),(1.357,0),(1.532,.59+.09*sign),(1.65,.02),(1.768,.24),(1.916,.02),(2.012,.68-.12*sign),(2.12,.31),(2.18,.38),(2.42,.11)],delay)
    speak('Lift'+suffix,[(-.1,0),(.032,.36+.08*sign),(.163,.03),(.286,.175),(.375,.30),(.467,0),(.55,.26-.14*sign),(.733,0),(.96,.03),(1.038,.3-.12*sign),(1.26,0),(1.53,.18),(1.66,0),(1.71,.12),(1.814,0),(2.01,.29+.11*sign),(2.11,.12),(2.29,.04)],delay)
    speak('Corner'+suffix,[(-.19,-.16),(.212,-.1),(.52,-.20+.12*sign),(.735,-.32+.12*sign),(.966,-.31),(1.31,-.18),(1.53,-.23),(1.78,-.32),(2.03,-.27),(2.26,-.38+.11*sign),(2.57,-.19)],delay)
    speak('Release'+suffix,[(.02,.08),(.124,.16),(.47,0),(.742,.10),(1.,.37),(1.24,.23),(1.62,.14),(1.821,.03),(2.16,.27),(2.48,.07)],delay)
    curve('Brow'+suffix,[(n+delay,v) for n,v in [(1,.07),(11,.09),(16,.28-.13*sign),(38,.37),(48,.21),(60,.19),(65,.49+.08*sign),(81,.34),(106,.08),(114,-.07),(132,.08)]])
    curve('Knit'+suffix,[(1,.15),(16,.39),(42,.55),(58,.34),(71,.42),(85,.38),(105,.83-.12*sign),(126,.51),(132,.46)])
    curve('Cheek'+suffix,[(1,.02),(37,.24),(51,.19),(73,.1),(96,.24),(110,.41),(132,.2)])
    for prop,start,close,hold,end in [('Blink',-3.55,-.28,1.35,7.6),('Lower lid',-2.5,-.16,1.48,7.1),('Blink support',-2.6,.48,1.8,8.8)]:
        points=[(1,0)]
        for t,strength in [(50,1),(111,.34)]:
            points.extend([(t+s+.12*sign,v*strength) for s,v in [(start,0),(close,1),(hold,1),(3.65,.43),(end,0)]])
        curve(prop+suffix,points+[(132,.055)])
curve('Look across',[(1,-.31),(9,-.34),(11,.19),(26,.17),(43,.16),(48,.08),(51,-.4),(61,-.41),(63,-.08),(96,-.09),(99,-.22),(115,-.22),(117,-.44),(132,-.43)])
curve('Look up',[(1,-.46),(9,-.43),(12,.02),(42,.05),(53,-.43),(62,-.41),(65,-.05),(97,-.04),(104,-.23),(117,-.55),(132,-.59)])
curve('Nostrils',[(1,.08),(17,.27),(28,.05),(44,.07),(56,.37),(74,.13),(105,.08),(120,.41),(132,.21)])
face.animation_data.action.name='Nell · Statement at the inquest'
scene.frame_set(1)
scene.render.resolution_x=576
scene.render.resolution_y=656
scene.cycles.samples=4
cam.data.lens=126
cam.data.shift_y=.05
scene.render.filepath='//../AliceSlop/Saved/NellDialogueRigid/line'
if '--draft' in sys.argv:
    scene.render.resolution_percentage=72
    frames=[21,35,40,68,80,97,103,107]
else:
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(art/'Nell-Dialogue.blend'),compress=True)
    frames=range(1,133)
for n in frames:
    scene.frame_set(n)
    scene.render.filepath=str(dest/f'line{n:04d}.png')
    bpy.ops.render.render(write_still=True)
