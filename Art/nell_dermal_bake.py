"""Sample Night's actual 3D shader fields on the Rest chart, without lighting.

Use a disposable scene and copies of the unposed meshes. The source objects,
materials, UVs, modifiers and files are never changed. Bake the same Blender
Noise Texture nodes with the original attribute or generated coordinates.
"""
import bpy
import numpy as np


def bake(size):
    origin = bpy.context.window.scene
    scene = bpy.data.scenes.new('Rest atlas sampling')
    bpy.context.window.scene = scene
    scene.render.engine = 'CYCLES'
    scene.cycles.samples = 1
    scene.cycles.device = 'CPU'
    scene.render.bake.margin_type = 'EXTEND'
    scene.render.bake.margin = 12
    target = bpy.data.images.new('Night attribute samples', size, size,
                                 alpha=True, float_buffer=True, is_data=True)
    target.colorspace_settings.name = 'Non-Color'
    layers = []
    try:
        for name in ('Complexion', 'Vermilion'):
            mesh = bpy.data.objects['head · '+name].data.copy()
            ob = bpy.data.objects.new('Bake '+name, mesh)
            scene.collection.objects.link(ob)
            bpy.context.view_layer.objects.active = ob
            ob.select_set(True)
            rest = mesh.uv_layers['Rest']
            mesh.uv_layers.active = rest
            rest.active_render = True
            if name == 'Complexion':
                # The rest chart projects from the front. Remove rear triangles
                # from the raster without changing Generated bounds.
                idx = np.empty(len(mesh.loops), 'i')
                mesh.loops.foreach_get('vertex_index', idx)
                face = np.empty(len(mesh.vertices), 'f')
                mesh.attributes['Facial surface'].data.foreach_get('value', face)
                uv = np.empty(2*len(idx), 'f')
                rest.data.foreach_get('uv', uv)
                triangles = uv.reshape(-1,3,2)
                visible = face[idx].reshape(-1,3).max(1)>=.05
                # The cast parks unprojected scalp corners at (.5,.5).
                # A triangle crossing the chart limit would stretch from
                # the hairline to the nose and overwrite every face pass.
                # Confirm the discontinuity against the actual bind edge
                # before excluding it, preserving ordinary central UVs.
                mm = np.empty((len(mesh.vertices),3),'f')
                mesh.attributes['Dermal coordinates'].data.foreach_get('vector',mm.ravel())
                def edges(a):
                    return np.linalg.norm(a-np.roll(a,1,axis=1),axis=2)
                span = 180.*edges(triangles)
                physical = edges(mm[idx].reshape(-1,3,3))
                sentinel = (triangles==.5).all(2).any(1)
                crossed = sentinel & (span>8.*np.maximum(physical,.1)).any(1)
                print('Scalp triangles excluded from Rest',int((visible & crossed).sum()),flush=True)
                triangles[~visible | crossed] = -2.
                rest.data.foreach_set('uv', uv)
            mat = bpy.data.materials.new('Sample '+name)
            mat.use_nodes = True
            mesh.materials.clear()
            mesh.materials.append(mat)
            tree = mat.node_tree
            nodes = tree.nodes
            nodes.clear()
            def node(kind):
                return nodes.new('ShaderNode'+kind)
            tex = node('TexImage')
            tex.image = target
            emit = node('Emission')
            tree.links.new(emit.outputs[0],node('OutputMaterial').inputs['Surface'])
            source = bpy.data.materials[name].node_tree.nodes
            response = source['Nell · Skin response'].node_tree.nodes

            def attr(key):
                n = node('Attribute')
                n.attribute_name = key
                return n.outputs['Vector']

            def noise(graph, key, coord):
                ref = next(n for n in graph if n.label == key)
                assert ref.bl_idname == 'ShaderNodeTexNoise'
                n = node('TexNoise')
                for key in ('noise_dimensions','noise_type','normalize'):
                    if hasattr(ref,key):
                        setattr(n,key,getattr(ref,key))
                for pin in ref.inputs:
                    if pin.name != 'Vector' and pin.enabled:
                        assert not pin.is_linked
                        n.inputs[pin.name].default_value = pin.default_value
                tree.links.new(coord,n.inputs['Vector'])
                return n.outputs['Fac']

            def render(*channels):
                if len(channels)==1:
                    rgb = channels[0]
                else:
                    combine = node('CombineXYZ')
                    for i,channel in enumerate(channels):
                        tree.links.new(channel,combine.inputs[i])
                    rgb = combine.outputs[0]
                tree.links.new(rgb,emit.inputs['Color'])
                nodes.active = tex
                bpy.context.view_layer.update()
                result = bpy.ops.object.bake(type='EMIT',use_clear=True,margin=12,
                                             margin_type='EXTEND',uv_layer='Rest')
                assert 'FINISHED' in result
                data = np.empty(size*size*4,'f')
                target.pixels.foreach_get(data)
                arr = data.reshape(size,size,4)[::-1].copy()
                area = arr[:,:,3]>.5
                assert np.isfinite(arr).all() and area.sum()>size*size*.002
                print(name,'sample coverage',area.sum(),arr[area,:3].mean(0,dtype='d'),flush=True)
                return arr

            coords = attr('Dermal coordinates')
            dermis = render(*(noise(response,label,coords) for label in
                ('Fine colour transitions','Patchy moisture','Break up reflected light')))
            zones = render(attr('Dermal zones'))
            if name=='Complexion':
                generated = node('TexCoord').outputs['Generated']
                weather = render(*(noise(source,label,generated) for label in
                    ('Broken film','Particulates','Drifting soot')))
                exposure = render(*(attr(k) for k in ('Sebum','Retained rain','Drift')))
                layers = [dermis,zones,weather,exposure]
            else:
                valid = dermis[:,:,3]>.5
                for dst,src in zip(layers,(dermis,zones)):
                    dst[valid] = src[valid]
                # Keep the Complexion exposure under the lip chart. Its
                # 12-pixel bake margin overlaps the moving outer skin.
                # Vermilion reads only Wet margin in the separate alpha.
            ob.select_set(False)
        for k in (0,2):
            a = layers[k]
            valid = a[:,:,3]>.5
            assert valid.mean()>.18 and np.all(a[valid,:3].std(0)>.01), 'Flat Night field'
            a[~valid,:3] = .5
        return [tuple(x[:,:,:3].transpose(2,0,1)) for x in layers]
    finally:
        bpy.context.window.scene = origin
        bpy.data.scenes.remove(scene)
        bpy.data.images.remove(target)
