"""A quiet lookout. Author separate editable tracks across an eight-second loop."""
import numpy as np
from nell_controls import FACE,path
from nell_spine import pose_tracks
from nell_support import _read,_write

def perform(s):
    f=s.objects[FACE]
    aim=s.objects['Nell · Gaze target']
    n=289
    assert s.frame_end==n
    t=(np.arange(n)-96)/24.
    def ramp(a,b):
        x=np.clip((t-a)/(b-a),0.,1.)
        return x*x*x*(10.+x*(-15.+6.*x))
    def cue(a,b,c,d,delay=0.):
        return ramp(a+delay,b+delay)-ramp(c+delay,d+delay)
    def amend(ob,k,v,index=0):
        curves=pose_tracks(ob)
        p=path(k) if k!='location' else k
        fc=next((c for c in curves if c.data_path==p and c.array_index==index),None)
        if not fc:
            for fr in range(1,n+1):
                ob.keyframe_insert(data_path=p,frame=fr,group='Listening')
            fc=next(c for c in pose_tracks(ob) if c.data_path==p and c.array_index==index)
        prior=_read([fc])[:,0]
        data=prior+v
        if k!='location':
            props=ob.id_properties_ui(k).as_dict()
            data=np.clip(data,props['min'],props['max'])
        data[-1]=data[96]
        _write([fc],data[:,None])
    # The aim first lands on a nearer edge, then resolves beyond it.
    # All three axes change on a single shared world target. No camera offsets.
    catch=cue(.52,.63,.99,1.14)
    edge=cue(1.15,1.31,2.18,2.34)
    look=cue(2.20,2.31,3.54,3.68)
    track=cue(2.86,3.47,4.03,4.19)
    lower=cue(4.13,4.28,5.30,5.48)
    return_=cue(6.55,6.71,7.32,7.48)
    hold=cue(-3.25,-3.12,-1.91,-1.81)
    check=cue(-1.52,-1.42,-.68,-.57)
    aim_delta=np.stack([.10*catch-.54*edge+.31*look+.08*track-.32*lower+.08*hold,
                        .24*catch-.34*edge+.52*look+.202*track-.36*lower+.105*return_-.17*hold+.085*check,
                        .052*catch-.014*edge+.098*look-.078*track+.05*lower+.027*return_+.1*check],1)
    # Corrective refixations with quiet holds in between.
    for at,dt,dy,dz in [(1.52,.46,-.044,.03),(2.54,.23,.037,.016),(3.68,.33,.073,-.019),
                        (4.64,.52,.061,.031),(5.77,.59,.055,-.051),(7.46,.28,-.045,.029)]:
        aim_delta+=cue(at,at+.072,at+dt,at+dt+.084)[:,None]*[0,dy,dz]
    for j in range(3):amend(aim,'location',aim_delta[:,j],j)
    # Register, locate, scrutinise, check below the sight line, re-establish watch.
    orient=cue(.52,.76,1.37,1.85)+.53*cue(-3.09,-2.65,-2.36,-1.72)
    focus=cue(1.57,2.01,2.28,2.71)+.63*cue(4.36,4.77,5.17,5.65)
    intent=cue(2.23,2.49,3.22,3.76)+.42*cue(6.57,6.88,7.27,7.73)
    settle=cue(3.27,3.82,4.24,4.83)+.47*cue(-2.21,-1.96,-1.24,-.64)
    for suffix,sign in [('.L',1.),('.R',-1.)]:
        delay=.026*sign
        watch=cue(2.26,2.61,3.34,3.91,delay)
        refine=cue(1.63,1.92,2.24,2.64,delay)+.58*cue(4.35,4.64,5.22,5.62,-delay)
        open_=cue(.53,.74,.90,1.38,-delay)+.57*cue(6.55,6.78,7.08,7.52,delay)
        amend(f,'Lid aperture'+suffix,(.32+.028*sign)*open_+.205*intent-.242*refine-.093*settle)
        amend(f,'Lid tension'+suffix,(.42+.05*sign)*refine+.168*watch+.10*settle)
        amend(f,'Lower lid'+suffix,(.055-.009*sign)*refine+.03*settle+.021*watch)
        amend(f,'Inner brow'+suffix,(.316+.098*sign)*orient+.183*watch-.139*settle)
        amend(f,'Brow tail'+suffix,(.15+.092*sign)*intent-.12*focus+.076*orient)
        amend(f,'Brow'+suffix,.107*open_+.064*watch-.16*refine)
        amend(f,'Knit'+suffix,(.28-.056*sign)*refine+.151*settle)
        amend(f,'Cheek'+suffix,(.189-.051*sign)*refine+.122*settle+.058*open_)
        amend(f,'Corner'+suffix,(.072+.051*sign)*settle-.045*watch-.041*refine)
        amend(f,'Lift'+suffix,(.117-.029*sign)*intent+.03*orient)
        amend(f,'Spread'+suffix,.064*intent+.035*refine)
        amend(f,'Depressor'+suffix,.064*intent+.035*open_)
    amend(f,'Nostrils',.115*intent+.061*orient)
    amend(f,'Jaw open',.107*intent+.042*orient-.021*settle)
    amend(f,'Lip contact',-.31*intent-.108*orient+.408*settle)
    amend(f,'Jaw tension',.144*settle+.084*focus)
    amend(f,'Lip pressure',.084*settle-.047*intent)
    amend(f,'Chin pad',.063*settle)
    amend(f,'Throat',.077*cue(3.53,3.77,3.99,4.43))
    for fr,label in [(110,'Peripheral cue'),(128,'Near edge'),(151,'Beyond the pillar'),
                     (174,'Track'),(197,'Check the platform'),(255,'Back on watch')]:
        s.timeline_markers.new(label,frame=fr)
    f.update_tag()
    aim.update_tag()
    s.frame_set(1)
