"""Nell's platform light and wet skin. The controls work in native Cycles."""
import bpy

FRAME='Nell · Reflected window'
WINDOW={
    'Window · unlit platform':(.735,1.02,18.1,(.655,.781,1.)),
    'Gas lamp edge':(.47,.69,11.0,(1.,.446,.214)),
    'Sky along the hair':(.81,1.14,10.3,(.427,.611,1.)),
    'Wet flagstones':(1.72,1.22,.55,(.402,.543,.75)),
}

def apply(s):
    for name,(width,height,watts,colour) in WINDOW.items():
        light=s.objects[name].data
        light.size=width
        light.size_y=height
        light.energy=watts
        light.color=colour
    for obj in s.objects:
        if obj.type=='LIGHT' and obj.name.startswith('Paving reflection'):
            obj.data.size=.64
            obj.data.size_y=1.06
            obj.data.energy=4.65
    for material in ('Complexion','Vermilion'):
        g=bpy.data.materials[material].node_tree
        if g.nodes.get(FRAME):continue
        skin=material=='Complexion'
        shader=next(n for n in g.nodes if n.type=='BSDF_PRINCIPLED')
        frame=g.nodes.new('NodeFrame')
        frame.name=FRAME
        frame.label='Retain pores and oil distribution under a thin film'
        frame.location=shader.location.x-320,shader.location.y-2200
        # Keep the underlying wetness, sebum, muscle strain and soot maps.
        # A drop can still catch a highlight over a larger matte area.
        for i,(key,weight,bias) in enumerate([
                ('Coat Weight',.43 if skin else .66,0.),
                ('Coat Roughness',.74 if skin else .86,.137 if skin else .044),
                ('Specular IOR Level',.90 if skin else .93,0.),
                ('Roughness',.89 if skin else .95,.085 if skin else .037)]):
            n=g.nodes.new('ShaderNodeMath')
            n.parent=frame
            n.operation='MULTIPLY_ADD'
            n.use_clamp=True
            n.label=key
            n.location=(i%2*238,-240*(i//2))
            pin=shader.inputs[key]
            if pin.links:g.links.new(pin.links[0].from_socket,n.inputs[0])
            else:n.inputs[0].default_value=pin.default_value
            n.inputs[1].default_value=weight
            n.inputs[2].default_value=bias
            g.links.new(n.outputs[0],pin)
    bpy.context.view_layer.update()
    import nell_complexion
    nell_complexion.apply(s)
