"""Native signal mixer for facial effort. Leave source tracks and their contacts intact."""
from pathlib import Path
import bpy,sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from nell_controls import FACE
from nell_spine import var
from nell_detail import slider

# Each row owns a response and a small additive trim. Left and right are
# independent. Trims are in normalized input units, not displacements.
REGIONAL={
 'Blink squeeze':(.18,'Blink support','Squeeze under the eye independently of closing the lids.'),
 'Lid resistance':(.28,'Lid tension','Tension around the eye during a look.'),
 'Lid opening':(.62,'Lid aperture','Resting aperture. Leaves the closure tracks connected.'),
 'Forehead lift':(.82,'Inner brow','Pull the inner arch without rotating the outer end.'),
 'Outer arch':(.68,'Brow tail','Carry the tail independently of the medial brow.'),
 'Brow draw':(.32,'Knit','Gather at the inner eyebrow.'),
 'Nasal pull':(.19,'Nose wrinkle','Lift beside the nasal bridge.'),
 'Cheek lift':(.39,'Cheek','Elevate the cheek pad independently of the eyelid.'),
 'Smile furrow':(.35,'Smile crease','Pull around the nasolabial line.'),
 'Corner height':(.33,'Corner','Bias the corners without moving the jaw.'),
 'Corner width':(.63,'Spread','Pull the lip corners laterally.'),
 'Corner drift':(.42,'Release','Let a corner relax against its lateral pull.'),
 'Lip elevator':(.61,'Lift','Lift the upper lip for a vowel.'),
 'Lip depressor':(.49,'Depressor','Lower one side of the lip.'),
 'Lip turn':(.49,'Upper curl','Reveal the wet margin of the upper lip.'),
 'Cheek tension':(.46,'Muzzle','Adjust upper cheek support over the mouth.'),
}
CENTRAL={
 'Lip projection':(.54,'Round','Advance the lips during rounding.'),
 'Funnel strength':(.42,'Lip funnel','Narrow the opening independently of projection.'),
 'Lip compression':(.31,'Lip pressure','Pressure after meeting. Leaves the seal independent.'),
 'Mouth slant':(.27,'Lip bias','Lateral mouth pull and asymmetry.'),
 'Upper lip tuck':(.54,'Upper tuck','Fold the upper lip inward.'),
 'Lower lip tuck':(.51,'Lower tuck','Fold the lower lip inward.'),
 'Lip rotation':(.64,'Lip roll','Evert the lip pads.'),
 'Vowel opening':(.82,'Vowel','Aperture of an open vowel.'),
 'Jaw excursion':(.85,'Jaw open','Rotate the jaw, its teeth and tongue together.'),
 'Jaw glide':(.40,'Jaw slide','Advance the lower jaw.'),
 'Jaw effort':(.46,'Jaw tension','Tension at the angle of the jaw.'),
 'Chin effort':(.35,'Chin pad','Raise the chin pad separately from closing the lips.'),
 'Nasal flare':(.63,'Nostrils','Flaring of the nostrils during recovery.'),
}
def install(s):
    face=s.objects[FACE]
    out=bpy.data.objects.new('Nell · Expression response',None)
    bpy.data.collections['Nell · Mechanical response'].objects.link(out)
    out.hide_render=out.hide_select=True
    out.hide_set(True)
    # Bypass the gain layer with one key, leaving animator source curves intact.
    slider(face,'Fine control',1.,'Blend between source acting at zero and all the individual responses at one.')
    replacement={}
    for group,suffixes in [(REGIONAL,('.L','.R')),(CENTRAL,('',))]:
        for key,(gain,name,hint) in group.items():
            for suffix in suffixes:
                source=name+suffix
                if source not in face:raise KeyError(source)
                scale=key+suffix
                trim='Trim '+key+suffix
                slider(face,scale,gain,hint+' One gives the original amplitude.')
                face[trim]=0.
                face.id_properties_ui(trim).update(min=-1.,max=1.,default=0.,description='Key a small independent offset. '+hint)
                out[source]=0.
                path='["'+source+'"]'
                replacement[path]=0
                d=out.driver_add(path).driver
                d.type='SCRIPTED'
                for token,k in [('raw',source),('gain',scale),('trim',trim),('mixing','Fine control')]:
                    var(d,token,face,k)
                # Neutral starting tension around the eyes. Zero in must
                # stay zero for every live channel. Avoid a threshold jump.
                neutral={'Knit':.07,'Lid tension':.05,'Cheek':.034}.get(name,0.)
                span=.115 if suffix else .083
                floor=-1 if face.id_properties_ui(source).as_dict().get('min',0.)<0 else 0
                adjusted='raw*gain'
                if neutral:
                    adjusted+=f'+(1-gain)*{neutral}*smoothstep(0,.08,raw)'
                if name in ('Vowel','Jaw open','Lip roll','Lip funnel','Round','Upper tuck','Lower tuck'):
                    # Do not introduce an opening into a held M or B.
                    var(d,'seal',face,'Lip contact')
                    offset=f'{span}*trim*(1-seal)'
                else:offset=f'{span}*trim'
                d.expression=f'max({floor},min(1.,raw+mixing*(({adjusted})+{offset}-raw)))'
                assert d.is_simple_expression
    # Keep the original driver expressions and their interactions. Swap
    # only the individual signal sources, never the animator's action.
    owners=[*s.objects,*bpy.data.shape_keys,*bpy.data.node_groups]
    owners.extend(m.node_tree for m in bpy.data.materials if m.node_tree)
    for owner in owners:
        if owner==out or not owner.animation_data:continue
        for c in owner.animation_data.drivers:
            for v in c.driver.variables:
                for t in v.targets:
                    if t.id==face and t.data_path in replacement:
                        key=t.data_path
                        t.id=out
                        t.data_path=key
                        replacement[key]+=1
    print('Response links',sum(replacement.values()),'unconnected',[k for k,v in replacement.items() if not v],flush=True)
    for k,val in [('Speech effort',.61),('Brow effort',.33),('Upper lip folds',.57),('Lower lip folds',.61)]:
        face[k]=val
        face.id_properties_ui(k).update(default=val)
    for side in ('.L','.R'):
        for key,val in [('Bridge gather',.43),('Forehead gather',.50),('Cheek roll',.42),('Lid fold',.48)]:
            face[key+side]=val
            face.id_properties_ui(key+side).update(default=val)
    face.update_tag()
    out.update_tag()
    s.frame_set(1)
    bad=[(ob.name,d.data_path) for ob in owners if ob.animation_data for d in ob.animation_data.drivers if not d.driver.is_valid]
    assert not bad,bad[:8]
    return out


def lip_rest(s):
    """Relax the arch of the contact line without separating either lip."""
    from nell_admission_fit import add,coordinates
    from nell_tissue import driver,ramp
    import numpy as np
    f=s.objects[FACE]
    for sign,side in ((1,'.L'),(-1,'.R')):
        slider(f,'Resting seam'+side,.74,'Raise the outer wet edge and relax the forward lip pad during contact.')
        for ob in (s.objects['head · Complexion'],s.objects['head · Vermilion']):
            v,points,basis=coordinates(ob,f)
            x,y,z=points.T
            w=y*sign
            h=z-1522.+.0052*y*y
            side_mask=ramp(-3.,4.,w)*ramp(61.,82.,x)
            contact=np.exp(-((w-18.)/10.)**2-(h/7.8)**2)
            arc=np.exp(-(y/11.)**2-(h/7.1)**2)
            pull=np.column_stack([-.71*arc-.17*contact,
                                  .69*sign*contact,1.31*contact-.35*arc])
            k=add(ob,v,(pull*side_mask[:,None])@basis,'Resting seam'+side)
            k.value=0.
            driver(k,f,'m*g*(.16+.84*c)',c='Lip contact',g='Resting seam'+side,m='Fine control')
    f.update_tag()
    s.frame_set(1)

