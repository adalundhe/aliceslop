"""Blender -b Art/Nell-Quiet[-Live].blend --disable-autoexec -P Art/nell_tilt.py"""
from pathlib import Path
import sys
import bpy
import numpy as np

ART=Path(__file__).resolve().parent
sys.path.insert(0,str(ART))
import nell_controls, nell_brow, nell_spine, nell_nape
from nell_spine import CHAIN, LINES, ROT, SIDES
from nell_admission_fit import coordinates, ramp
from humanoid_pull import Site, Pull, gauge, patch, field


def tissue(s):
    b=s.objects[nell_controls.BODY]
    p=s.objects[nell_controls.POSTURE]
    f=s.objects[nell_controls.FACE]
    coll=bpy.data.collections.new('Nell · Muscle attachments')
    s.collection.children.link(coll)
    centre=np.array(b.data.bones[CHAIN[0]].head_local)
    def site(bone,point):
        return Site(bone,tuple(centre+ROT@point*.001))
    # Soft tissue under a fitted coat. Use the same continuous field on the
    # adjoining panels. Leave the rigid metal, belt and throat hardware alone.
    panels=[]
    for item in ('Jacquard','Wine silk','Cotton lawn'):
        ob=s.objects['body · '+item]
        v,_,_=coordinates(ob,f)
        panels.append((ob,v,(v-centre)@ROT*1000))
    skin=s.objects['head · Complexion']
    bind,d,basis=coordinates(skin,f)
    x,y,z=d.T
    cover=(1-ramp(21,40,x)*ramp(1474,1494,z))*(1.-ramp(1500,1527,z))
    for sign,side in SIDES:
        mirror=np.array([1,sign,1])
        for name,a,bend,normal,width,depth,rise,slide in [
          ('Erector',(-90,42,27),(-94,44,308),(-1,.3,0),34,32,1.72,4.1),
          ('Flank',(-9,104,26),(-22,104,217),(0,1,0),47,35,1.69,5.8),
          ('Internal oblique',(10,100,20),(82,79,217),(.35,1,0),48,41,1.12,5.4),
          ('External oblique',(80,52,25),(16,112,260),(.44,1,0),44,42,1.35,5.9)]:
            top,bottom,_,idx=LINES[name]
            label=name+side
            line=Pull(label,site('pelvis',mirror*bottom),site(CHAIN[idx],mirror*top),.046)
            pair=gauge(b,coll,line)
            for ob,v,points in panels:
                delta=patch(points,mirror*a,mirror*bend,mirror*normal,width,depth,rise,slide)
                if abs(delta).max()<.003:continue
                field(ob,b,'Fascia · '+label,v,delta@ROT.T*.001,pair,(p,label),.46)
        # Length from medial clavicle to the mastoid region. The neck already
        # has separate contraction controls. Here the actual span also matters.
        line=Pull('SCM'+side,site('clavicle'+side,mirror*(36,23,346)),
                  site('head',mirror*(15,52,479)+[0,-10,0]),.082)
        pair=gauge(b,coll,line)
        delta=patch(d,mirror*(28,16,1432),mirror*(0,53,1517),mirror*(.56,.95,0),13.,22.,1.32,3.8)
        field(skin,b,'Mastoid glide'+side,bind,(delta*cover[:,None])@basis*.001,pair)
        # Attachment between the upper shoulder and the back of the skull.
        line=Pull('Upper trapezius'+side,site('clavicle'+side,mirror*(-11,127,353)),
                  site('head',mirror*(-27,26,491)+[0,-7,0]),.072)
        pair=gauge(b,coll,line)
        delta=patch(d,mirror*(-53,62,1422),mirror*(-69,23,1522),
                    mirror*(-1,.7,0),26.,25.,1.26,3.6)
        field(skin,b,'Nape glide'+side,bind,(delta*cover[:,None])@basis*.001,pair)
        for ob,v,points in panels:
            delta=patch(points,mirror*(-18,136,358),mirror*(-38,20,428),
                        mirror*(-.5,0,1),44,43,1.66,4.8)
            if abs(delta).max()>.007:
                field(ob,b,'Shoulder glide'+side,v,delta@ROT.T*.001,pair)
    bpy.context.view_layer.update()
    for o in [skin]+[ob for ob,_,_ in panels]:
        for curve in o.data.shape_keys.animation_data.drivers:
            assert curve.driver.is_valid, (o.name,curve.data_path,curve.driver.expression)


def main():
    path=Path(bpy.data.filepath)
    assert path.stem in ('Nell-Quiet','Nell-Quiet-Live')
    shot=path.stem=='Nell-Quiet'
    s=bpy.context.scene
    s.frame_set(1)
    text=bpy.data.texts['nell_controls.py']
    text.clear()
    text.write((ART/text.name).read_text())
    nell_brow.install(s,shot)
    nell_spine.install(s,shot)
    tissue(s)
    if shot:
        nell_controls.settle_motion(s,s.objects[nell_controls.BODY],wind=.48,drag=.96,response=1.,load=.35)
        s.render.filepath='//../AliceSlop/Saved/NellTilt/shot'
        s.cycles.samples=7
        s.render.use_sequencer=False
    nell_nape.install(s)
    guide=bpy.data.texts['Nell | How to pose']
    guide.write('\nTilt revision. Try Side bend and Neck sway separately while keeping the gaze target still. '
                'Brow effort scales excursion from rest. Use Spine tension to load either diagonal over the planted pelvis. '
                'Adjust Brace to stiffen a loaded turn. Rebake secondary motion after posing. See Art/Nell-Tilt.md.\n')
    s.frame_set(1)
    bpy.context.preferences.filepaths.save_version=0
    name='Nell-Tilt.blend' if shot else 'Nell-Tilt-Live.blend'
    bpy.ops.wm.save_as_mainfile(filepath=str(ART/name),compress=True)


if __name__=='__main__':main()
