"""Fit a copy of Nell's layered complexion to each phalanx in rest space.

The original image datablocks and weather controls stay shared. A separate
keratin shader covers only the nail plates. Run after nell_rain.hand_surface.
"""
from pathlib import Path
import sys
import bpy
import numpy as np

sys.path.insert(0,str(Path(__file__).resolve().parent))
from nell_hand_pose import SPAN, STRIDE, SIDES, ROWS
from nell_hands import ramp
from nell_rain import attr
from nell_strain import FIELD, REFERENCE

def chart(mesh, side):
    # Separate longitudinal charts along unmarked edges of the 180 mm atlas.
    # Keep the seam under each digit. Use face corners so the last strip
    # doesn't interpolate back across the entire hand.
    ids=np.empty(len(mesh.loops),'i')
    mesh.loops.foreach_get('vertex_index',ids)
    digit,q=np.divmod(ids,STRIDE)
    row,col=np.divmod(q,SIDES)
    u=(col+SIDES//2)%SIDES
    idx=np.where((q<SPAN)&(u==0))[0]
    idx=idx[(idx>=2)&(idx+2<len(ids))]
    left=(u[idx-1]==SIDES-1)&(row[idx]==row[idx-1])
    right=(u[idx+1]==SIDES-1)&(row[idx]==row[idx+1])
    u[idx[left|right]]=SIDES
    offset=np.array([.053,.51,.128,.58,.281])[digit]
    bank=(digit+int(side=='L'))%2
    # Keep clear of the lips, brows and orbits.
    x=.008+.185*u/SIDES+.796*bank
    v=offset+np.array([.305,.352,.376,.342,.294])[digit]*row/(ROWS-1)
    uv=np.c_[x,v]
    nail=q>=SPAN
    nr,nc=np.divmod(q[nail]-SPAN,17)
    uv[nail]=np.c_[.02+.05*nc/16.,.1+.06*nr/18.]
    layer=mesh.uv_layers.get('Rest') or mesh.uv_layers.new(name='Rest')
    layer.data.foreach_set('uv',uv.astype('f').ravel())
    layer.active_render=True

    # Dorsal bands have a little extra warmth over the two joints.
    # The pads have a broader, softer blush. Keep wetting low inside the cuff.
    n=len(mesh.vertices)
    assert n==STRIDE*5
    digit,q=np.divmod(np.arange(n),STRIDE)
    row,col=np.divmod(q,SIDES)
    nail=q>=SPAN
    t=row/(ROWS-1)
    back=.5+.5*np.cos(col*2.*np.pi/SIDES)
    joint=np.exp(-((row-np.where(digit==0,53,36))/5.)**2)
    joint+=np.exp(-((row-64)/4.)**2)*(digit!=0)
    pad=np.exp(-((t-.85)/.13)**2)
    exposure=ramp(.26,.5,t)
    attr(mesh,'Sebum',.045+.064*back)
    attr(mesh,'Retained rain',(.073+.32*back+.12*joint)*exposure)
    attr(mesh,'Drift',(.013+.037*back)*exposure)
    c=mesh.color_attributes['Pigment']
    color=np.empty((n,4),'f')
    c.data.foreach_get('color',color.ravel())
    # Use the previous relief tint as a small local flush field. Preserve
    # irregularity in the nail fold and the new joint model.
    heat=np.clip((.243-color[:,1])/.115,0.,1.)
    blood=.11*heat+.13*joint+.095*pad+.07*(1.-back)
    color[~nail,:3]=np.array([.47,.260,.211])+blood[~nail,None]*[.035,-.161,-.107]
    # Crossfade to continuous vertex pigmentation at the longitudinal UV
    # seam on the pad. No chart breaks across the opening of the glove.
    merge=ramp(0.,2.6,np.abs(col-SIDES//2))
    color[~nail,3]=(.78-.18*blood[~nail])*merge[~nail]
    # Nail pigment still includes the free edge, lunula and side folds.
    color[nail,:3]=.68*color[nail,:3]+.32*np.array([.45,.25,.212])
    c.data.foreach_set('color',color.ravel())
    mesh.update()

def strain(ob,group):
    # Measure before the cuff and joints apply pressure. Normalizing by
    # bind area keeps rigid wrist turns from changing local roughness.
    mesh=ob.data
    areas=np.empty(len(mesh.polygons),'f')
    mesh.polygons.foreach_get('area',areas)
    rest=mesh.attributes.get(REFERENCE) or mesh.attributes.new(REFERENCE,'FLOAT','FACE')
    rest.data.foreach_set('value',areas)
    mod=ob.modifiers.new('Nell · Finger surface response','NODES')
    mod.node_group=group
    mesh.update()

def apply(s):
    if s.objects['armL · Skin'].data.materials[0].get('Hand complexion'):return
    skin=bpy.data.materials['Complexion'].copy()
    skin.name='Nell · Hand complexion'
    skin['Hand complexion']=True
    g=skin.node_tree
    for node in g.nodes:
        if node.label=='Lip pigment':node.inputs[1].default_value=0.
        if node.label=='Freckles':node.inputs[1].default_value=.17
        if node.label=='Flush':node.inputs[1].default_value=.19
        if node.label=='Skin relief':node.inputs[1].default_value=.73
        if node.label in {'Pore response','Surface spread','Skin glints'}:
            node.inputs[1].default_value*=.45
        if node.label=='Surface deposits · Complexion':node.label='Film and exposure · hands'
    # Keep only the layers relevant to the digits, including the original
    # scatter response and pore normal. The brow mark has no hand analogue.
    for node in list(g.nodes):
        if node.label=='Local pigmentation':
            if node.inputs[0].is_linked:g.links.remove(node.inputs[0].links[0])
            node.inputs[0].default_value=0.
        if node.label in {'Scar pigment','Mark profile','Facial surface','Healed mark','Bind coordinates'}:
            g.nodes.remove(node)
    group=s.objects['head · Complexion'].modifiers['Nell · Surface response'].node_group
    for side in 'LR':
        ob=s.objects['arm'+side+' · Skin']
        chart(ob.data,side)
        ob.data.materials[0]=skin
        strain(ob,group)
    nail=bpy.data.materials['Nail'].node_tree.nodes['Principled BSDF']
    nail.inputs['Specular IOR Level'].default_value=.34
    nail.inputs['Roughness'].default_value=.41
    nail.inputs['Coat Roughness'].default_value=.23
    bpy.context.view_layer.update()


def check(s):
    """Exercise the unkeyed hands in memory. Leave the controls as found."""
    ctrl=s.objects['Nell · Fingers']
    head=s.objects['head · Complexion'].data.materials[0]
    def layers(mat):
        return {n.label:n.image for n in mat.node_tree.nodes if n.type=='TEX_IMAGE'}
    for side in 'LR':
        ob=s.objects['arm'+side+' · Skin']
        mesh=ob.data
        skin,nail=mesh.materials[:2]
        assert nail!=skin and skin.get('Hand complexion')
        maps=layers(skin)
        assert len(maps)==4 and all(layers(head)[name]==image for name,image in maps.items())
        assert all(c.driver.is_valid for c in skin.node_tree.animation_data.drivers)
        uv=mesh.uv_layers['Rest'].data
        xy=np.empty((len(uv),2),'f')
        uv.foreach_get('uv',xy.ravel())
        quads=np.array([f.loop_start for f in mesh.polygons
                        if f.loop_total==4 and f.material_index==0])
        span=np.ptp(xy[quads[:,None]+np.arange(4)],axis=1)
        assert 0.<span.min() and span.max()<.01 and xy.min()>=0. and xy.max()<=1.
        def sample():
            m=ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
            v=np.empty(len(m.vertices),'f')
            m.attributes[FIELD].data.foreach_get('value',v)
            assert np.isfinite(v).all() and np.max(abs(v))<=1.
            return v.reshape(5,STRIDE)
        name='Index Middle.'+side
        old=ctrl[name]
        before=sample()
        try:
            ctrl[name]=.5
            ctrl.update_tag()
            bpy.context.view_layer.update()
            diff=sample()-before
            assert abs(diff[1]).max()>.04
            assert abs(diff[[0,2,3,4]]).max()<.0001
            print('Hand',side,'UV continuity, shared maps, driver and strain checks passed')
        finally:
            ctrl[name]=old
            ctrl.update_tag()
            bpy.context.view_layer.update()


if __name__=='__main__' and '--check' in sys.argv:
    if '--apply' in sys.argv:apply(bpy.context.scene)
    check(bpy.context.scene)
