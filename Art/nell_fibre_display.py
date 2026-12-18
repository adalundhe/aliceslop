"""Optional Workbench tissue colour in bind coordinates.

The loft axes supply the fibre direction and the tendon fractions bound
the transition. These colours are inspection aids. They do not contribute
mass, change the muscle simulation or replace Nell's surface materials.
"""
import numpy as np
from nell_myology import u, theta
from nell_torso_layers import ease

def colours(name,index,ends):
    # A tendon spreads into the face of its muscle at different distances
    # around the girth. The same material points follow every animation.
    group=name.split('.')[0]
    phase=theta+index*1.341
    line=phase+.048*np.sin(2.*phase+4.*u)+.12*u
    if group in ('Trapezius','External oblique','Internal oblique','Serratus','Pectoral','Latissimus','Rectus abdominis') or group.startswith('Transversus'):
        # Follow each fascicle in its own parametrisation. The upper and
        # lower trapezius converge on the spine of the shoulder blade.
        v=.5+.5*np.cos(theta)
        line=(u-.62)*np.exp(1.06*v)*11. if group=='Trapezius' else 3.94*v+.056*np.sin(5.*u+index)
    streak=.16*np.cos(9.*line)+.075*np.cos(14.*line+.22)+.058*np.sin(4.*line)
    sweep=.023*np.sin(phase*2.+u)+.014*np.sin(phase*5.+2.)+.009*np.sin(phase*8.)
    lead,tail=ends
    fade=.055 if tail-lead>.6 else .036
    d=np.minimum(u-lead+sweep,tail-u-.82*sweep)
    sinew=1.-ease((d+fade*.72)/(fade*1.78))
    veil=.036+.073*(.5+.5*np.sin(7.*line-1.3*u))**5
    veil+=.28*np.exp(-((d-.022)/.073)**2)*np.maximum(0.,np.sin(9.*line))**4
    if group=='Rectus abdominis':
        v=.5+.5*np.cos(theta)
        for knot in (.405,.605,.798):
            veil+=.87*np.exp(-((u-knot+.019*v**2)/.014)**2)
    deep=group in ('Multifidus','Internal oblique','GluteMin','TibPosterior','PecMinor','Subscapularis')
    base=np.array([.274,.032,.021] if deep else [.396,.055,.032])
    flesh=base*(1.+streak+.073*np.sin(index*2.3)+.046*np.cos(u*6.))[:,:,None]
    attachment=np.array([.69,.54,.37])*(1.+.25*streak)[:,:,None]
    film=(sinew+(1.-sinew)*np.clip(veil,0.,1.))[:,:,None]
    return ((1.-film)*flesh+film*attachment).reshape(-1,3)


def assign(mesh,values):
    layer=mesh.color_attributes.new(name='Fibres', type='FLOAT_COLOR', domain='POINT')
    rgba=np.ones((len(mesh.vertices),4),np.float32)
    rgba[:,:3]=values
    layer.data.foreach_set('color',rgba.ravel())
    mesh.color_attributes.active_color=layer


def finish(scene):
    # Preserve the palette on bones and fascia when the viewport is
    # switched to vertex colours. The material slots remain selectable.
    for obj in scene.objects:
        if obj.type=='MESH' and 'Fibres' not in obj.data.color_attributes:
            assign(obj.data,obj.data.materials[0].diffuse_color[:3])
