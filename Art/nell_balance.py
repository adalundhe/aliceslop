"""Redistribute support between pelvis, lower ribs and upper thorax.

Angular corrections on the connected bones only. No extra translations.
The control basis is dimensionless, fitted to the actual link lengths.
"""
from pathlib import Path
import sys
import bpy
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent))
from nell_spine import BODY,POSTURE,FACE,ROT,CHAIN,geometry,helper,angles,pose_tracks
from nell_admission_fit import control
from nell_support import _read,_write


def response(s):
    p=s.objects[POSTURE]
    b=s.objects[BODY]
    f=s.objects[FACE]
    control(p,'Waist offset','Shift the waist inside the pelvis-to-sternum line. Positive bows to Nell’s left.')
    control(p,'Rib balance','Carry the upper thorax across the pelvis. Positive carries left.')
    control(p,'Back curve','Deepen the lumbar and thoracic arcs together. Negative lengthens the spine.')
    p.update_tag()
    bpy.context.view_layer.update()
    # Finite differences of three desired centrelines give link tangents.
    # Their successive differences give relative rotations, preserving
    # every joint pivot and the length of every segment under any input.
    coords=geometry(b)
    u=coords[:,2]/coords[-1,2]
    def bend(x):
        t=np.diff(x)/np.diff(coords[:,2])
        return np.diff(np.r_[0.,np.arctan(t)])
    waist=bend(14.8*np.sin(np.pi*u)**2)
    ribs=bend(16.1*(u*u*(2.-u)))
    sag=bend(4.1*np.sin(2.*np.pi*u)*np.maximum(0.,np.sin(np.pi*u))**.55)
    # Carry a little of the thoracic rotation toward the loaded flank.
    twist=np.diff(.046*u**2*(3.-2.*u))
    for i,name in enumerate(CHAIN):
        w=np.array([-waist[i],0.,0.])
        r=np.array([-ribs[i],0.,twist[i]])
        a=np.array([0.,sag[i],0.])
        v={'Waist offset':w,'Rib balance':r,'Back curve':a,
           'Shift':-.57*w+.24*r,'Side bend':-.21*w-.49*r,
           'Incline':-.46*a,'Inhale':-.34*a,'Recovery':.48*a,
           'Flank.L':.23*r,'Flank.R':-.23*r}
        pb=b.pose.bones[name]
        h=helper(s,pb,'Balance · '+name)
        angles(h,p,pb.bone,v)
        for curve in h.animation_data.drivers:
            assert curve.driver.is_simple_expression
            if len(curve.keyframe_points)==2 and not curve.modifiers:
                for k,val in zip(curve.keyframe_points,(-2.,2.)):
                    k.co=(val,val)
                    k.interpolation='LINEAR'
                curve.extrapolation='LINEAR'
                curve.update()
        h.update_tag()
    b.update_tag()
    if not (p.animation_data and p.animation_data.action):
        s.frame_set(1)
        return
    standing=bool(s.objects.get('Nell · Recovery record'))
    fps=s.render.fps/s.render.fps_base
    samples=[]
    # A hand at the belt weights one side. The hip supports the shift
    # before the upper ribs redirect. Use offsets from the breath and
    # focus tracks so the whole trunk does not bend as one hinged rod.
    for fr in range(1,s.frame_end+1):
        s.frame_set(fr)
        samples.append([p['Side bend'],p['Shift'],p['Brace'],f['Rib expansion']])
    x=np.array(samples)
    def delay(i,amount):
        y=x[:,i]
        h=amount*fps
        ts=np.arange(len(y))-h
        if standing:
            # Periodic history after the recovery-to-idle join.
            j=96
            ts[j:]=j+(ts[j:]-j)%(len(y)-j-1)
        return np.interp(ts,np.arange(len(y)),y)
    if standing:
        waist=.215-.39*delay(1,.12)-.48*delay(0,.18)
        ribs=-.142+.35*delay(1,.19)-.34*delay(0,.23)
        arch=.41+.42*delay(2,.13)-.38*delay(3,.15)
    else:
        waist=.325-.97*delay(0,.13)+.076*delay(3,.10)
        ribs=-.21-.61*delay(0,.235)+.14*delay(3,.17)
        arch=.58+.69*delay(0,.26)-.44*delay(3,.20)
    for key,y in zip(('Waist offset','Rib balance','Back curve'),(waist,ribs,arch)):
        if standing:
            # Blend the pre-roll of the cycle into the entry.
            j=96
            h=12
            mix=(.5-.5*np.cos(np.pi*np.arange(h)/h))
            y[j-h:j]+=mix*(y[-h-1:-1]-y[j-h:j])
            y[-1]=y[j]
        for fr,val in enumerate(y,1):
            p[key]=float(np.tanh(val))
            p.keyframe_insert(data_path='["'+key+'"]',frame=fr,group='Trunk support')
        c=pose_tracks(p).find('["'+key+'"]',index=0)
        _write([c],_read([c]))
    p.update_tag()
    s.frame_set(1)
    invalid=[d.data_path for o in s.objects if o.animation_data for d in o.animation_data.drivers if not d.driver.is_valid]
    assert not invalid, invalid[:5]

if __name__=='__main__':
    response(bpy.context.scene)

