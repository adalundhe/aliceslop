"""Procedural tissue fields. Native Cycles on Metal. No imported images.

Run Blender through Tools/serial-unreal.py with -b --factory-startup
--disable-autoexec -t 2 --python-exit-code 1 -P Art/orra_surface_studies.py
-- --cycles-device METAL --size 2048 --study Undertaking
"""
import math
import sys
from pathlib import Path

import bpy
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'Art'))
from nell_metal import metal, require_native_shaders  # noqa: E402


def setting(key, default):
    return sys.argv[sys.argv.index(key) + 1] if key in sys.argv else default


def check(condition, detail):
    if not condition:
        raise RuntimeError("Saint Orra surface study · " + detail)


class Field:
    """Editable graph. Coordinates wrap round two circles in 4D noise space."""

    def __init__(self, name, side):
        self.mat = bpy.data.materials.new(name)
        self.mat.use_nodes = True
        self.tree = self.mat.node_tree
        self.tree.nodes.clear()
        uv = self.make("ShaderNodeTexCoord", "Rest UV")
        split = self.make("ShaderNodeSeparateXYZ", "No projection seam")
        self.plug(uv.outputs['UV'], split.inputs[0])
        self.u = self.op("MULTIPLY", split.outputs['X'], math.tau)
        self.v = self.op("MULTIPLY", split.outputs['Y'], math.tau)
        self.size = side
        self.coords = self.torus(self.u, self.v)

    def make(self, kind, label):
        n = self.tree.nodes.new(kind)
        n.label = label
        return n

    def plug(self, value, socket):
        if hasattr(value, 'node'):
            self.tree.links.new(value, socket)
        else:
            socket.default_value = value

    def collect(self, x, y, z, label):
        n = self.make("ShaderNodeCombineXYZ", label)
        for v, pin in zip((x, y, z), n.inputs):
            self.plug(v, pin)
        return n.outputs[0]

    def op(self, operation, *values):
        n = self.make("ShaderNodeMath", operation.title().replace('_', ' '))
        n.operation = operation
        n.hide = True
        for i, value in enumerate(values):
            self.plug(value, n.inputs[i])
        return n.outputs[0]

    def mad(self, x, gain, offset):
        return self.op("MULTIPLY_ADD", x, gain, offset)

    def band(self, x, a, b):
        n = self.make("ShaderNodeMapRange", "Falloff")
        n.interpolation_type = 'SMOOTHSTEP'
        n.clamp = True
        for key, value in (('Value', x), ('From Min', a), ('From Max', b)):
            self.plug(value, n.inputs[key])
        n.hide = True
        return n.outputs[0]

    def torus(self, u, v, aspect=1.0):
        x = self.op("SINE", u)
        y = self.op("COSINE", u)
        z = self.op("MULTIPLY", self.op("SINE", v), aspect)
        w = self.op("MULTIPLY", self.op("COSINE", v), aspect)
        return self.collect(x, y, z, "Periodic site"), w

    def at(self, n, site, frequency):
        self.plug(site[0], n.inputs["Vector"])
        self.plug(site[1], n.inputs["W"])
        n.inputs["Scale"].default_value = frequency / math.tau

    def noise(self, label, frequency, detail, rough, site=None, offset=0.0):
        n = self.make('ShaderNodeTexNoise', label)
        n.noise_dimensions = '4D'
        self.at(n, site or self.coords, frequency)
        n.inputs["Detail"].default_value = detail
        n.inputs["Roughness"].default_value = rough
        n.inputs["Distortion"].default_value = offset
        return n.outputs["Fac"]

    def cells(self, label, frequency, feature, site=None, randomness=.94):
        n = self.make("ShaderNodeTexVoronoi", label)
        n.voronoi_dimensions = '4D'
        n.feature = feature
        self.at(n, site or self.coords, frequency)
        n.inputs["Randomness"].default_value = randomness
        if 'Detail' in n.inputs:
            n.inputs['Detail'].default_value = 0.
        return n.outputs['Distance']

    def bent(self, a, b, gain_u, gain_v, aspect):
        return self.torus(self.mad(a, gain_u, self.u), self.mad(b, gain_v, self.v), aspect)

    def structure(self):
        # Pressed transverse skin diamonds. The islands do not all split.
        lay = self.noise("Direction of pull", 3.8, 3., .58)
        crest = self.noise("Puckering", 11., 3., .55)
        shore = self.bent(lay, crest, .53, .205, 1.48)
        open_loops = self.cells("Adjoining skin plates", 54., 'DISTANCE_TO_EDGE', shore)
        fissure = self.band(open_loops, .052, .001)
        base = self.noise("Papillary bed", 27., 4.6, .69, shore)
        edge = self.op("MULTIPLY", fissure, self.band(base, .287, .591))
        pits = self.cells("Follicular openings", 106., 'F1', shore)
        pitted = self.band(pits, .379, .141)
        loose = self.noise("Pulled margin", 137., 2., .71)
        granular = self.noise("Detached dry surface", 266., 2., .63)
        flake = self.op("MULTIPLY", self.band(crest, .44, .64), self.band(loose, .516, .649))
        film = self.mad(crest, 1.32, self.mad(base, .8, self.mad(loose, .44, -.74)))
        film = self.mad(flake, -.51, self.mad(pitted, -.31, self.mad(edge, -.382, film)))
        height = self.mad(base, .485, self.mad(loose, .267, self.mad(granular, .365, -.027)))
        height = self.mad(flake, .098, self.mad(edge, -.152, self.mad(pitted, -.29, height)))
        openness = self.mad(crest, .17, self.mad(granular, .28, .663))
        openness = self.mad(pitted, -.63, self.mad(edge, -.413, openness))
        return height, film, openness

    def stain(self):
        # Blotting follows broken capillaries. A second family branches
        # over the first. The broad films and isolated specks are separate.
        tissue = self.noise("Pale compression", 4.3, 3., .63)
        pull = self.noise("Longitudinal shear", 6.8, 5.2, .52)
        course = self.bent(tissue, pull, .49, .35, .74)
        bloom = self.noise("Oxidation tide", 9.4, 5.5, .718, course)
        granular = self.noise("Old deposits", 61., 4., .74)
        fold = self.cells("Broken superficial circulation", 7.3, 'DISTANCE_TO_EDGE', course)
        tributary = self.cells("Short branches", 17.7, 'DISTANCE_TO_EDGE', course)
        split = self.op("MULTIPLY", self.band(tributary, .032, .004), self.band(fold, .21, .044))
        red = self.mad(split, .59, self.band(fold, .019, .002))
        red = self.op("MULTIPLY", red, self.band(bloom, .414, .563))
        band = self.band(self.mad(granular, .25, bloom), .648, .76)
        density = self.mad(tissue, 1.05, self.mad(granular, .64, self.mad(pull, .41, -.56)))
        pale = self.mad(granular, .43, self.mad(bloom, 1.55, -.49))
        return density, self.mad(band, .525, red), pale

    def cord(self):
        # The bed shows through where the layered shell flakes away.
        wave = self.noise("Deformed keratin wall", 3.2, 3., .54)
        fracture = self.noise("Edge wear", 5.8, 3.4, .67)
        grain = self.bent(wave, fracture, .171, .38, .082)
        fibre = self.noise("Fine bundles", 221., 2.6, .63, grain)
        torn = self.noise("Lenticular chips", 83., 3., .67, grain)
        ridge = self.cells("Split sheaths", 67., 'DISTANCE_TO_EDGE', grain)
        divide = self.band(ridge, .073, .008)
        exposed = self.band(torn, .53, .66)
        peeling = self.op("MULTIPLY", divide, self.band(fracture, .349, .57))
        walls = self.mad(peeling, -.241, self.mad(torn, .565, self.mad(fibre, .744, -.078)))
        streak = self.mad(divide, -.22, self.mad(fibre, 1.4, -.142))
        return walls, self.mad(exposed, .48, self.mad(fracture, 1.14, -.174)), streak

    def fracture(self):
        # Split stone and hammer-work. Edges actually roll down into
        # a chipped trench. A second channel separates corrosion from dirt.
        stress = self.noise("Fired in the mould", 5.2, 4., .66)
        drift = self.noise("Inclusions", 18.2, 2., .61)
        chips = self.bent(stress, drift, .34, .07, .82)
        fissure = self.cells("Fracture system", 6.4, 'DISTANCE_TO_EDGE', chips)
        edge = self.band(fissure, .036, .004)
        narrow = self.band(fissure, .101, .028)
        scale = self.noise("Mineral crust", 58., 4.8, .75, chips)
        lost = self.band(self.mad(narrow, .258, scale), .539, .728)
        exposure = self.band(self.mad(drift, .292, stress), .524, .698)
        split = self.op("MULTIPLY", edge, exposure)
        dust = self.noise("Powder", 231., 2., .68)
        raw = self.op("MULTIPLY", lost, exposure)
        height = self.mad(scale, .817, self.mad(dust, .494, -.076))
        height = self.mad(raw, -.231, self.mad(split, -.32, height))
        grime = self.mad(raw, .23, self.mad(stress, 1.38, self.mad(dust, .59, -.491)))
        return height, grime, self.mad(split, .604, self.mad(raw, .58, 0.))

    def order(self):
        depth, rows = {}, {}
        for n in self.tree.nodes:
            d = 1 + max((depth[link.from_node.name] for sock in n.inputs
                         for link in sock.links if link.from_node.name in depth), default=-1)
            depth[n.name] = d
            n.location = (294 * d, -rows.get(d, 0))
            n.width = 227
            rows[d] = rows.get(d, 0) + (83 if n.hide else 552)

    def bake(self, scene, obj, data, destination, title, names):
        fields = self.collect(*data, names)
        emit = self.make("ShaderNodeEmission", "Linear channels")
        self.plug(fields, emit.inputs['Color'])
        matout = self.make("ShaderNodeOutputMaterial", "Bake")
        self.plug(emit.outputs[0], matout.inputs['Surface'])
        target = self.make("ShaderNodeTexImage", title)
        buf = bpy.data.images.new(title, self.size, self.size, alpha=False, is_data=True)
        target.image = buf
        buf.colorspace_settings.name = 'Non-Color'
        buf.file_format = "PNG"
        buf.filepath_raw = str(destination / (title + ".png"))
        for n in self.tree.nodes:
            n.select = False
        target.select = True
        self.tree.nodes.active = target
        obj.data.materials.append(self.mat)
        bpy.ops.object.select_all(action='DESELECT')
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        metal(scene)
        print("SAMPLE", self.mat.name, title, names, flush=True)
        result = bpy.ops.object.bake(type='EMIT', use_clear=True, margin=0, uv_layer="Rest")
        check("FINISHED" in result, title + " bake")
        values = np.empty(self.size * self.size * 4, dtype='f')
        buf.pixels.foreach_get(values)
        rgb = values.reshape(self.size, self.size, 4)[:, :, :3]
        check(np.isfinite(rgb).all(), title + " invalid channels")
        for i in range(3):
            channel = rgb[:, :, i]
            sigma = channel.std()
            check(sigma > .012, title + " disconnected " + str(i))
            # A repeat should not jump by more than an ordinary one-texel step.
            for row in (channel, channel.T):
                seam = np.mean(abs(row[-1] - row[0]))
                step = np.mean(abs(row[1:] - row[:-1]))
                print("SEAM", i, float(seam), float(step), flush=True)
                check(seam < step * 2.1 + .006, title + " projection seam")
            print(title, i, "mean", float(channel.mean()), "sigma", float(sigma),
                  "p01/50/99", np.percentile(channel, [1, 50, 99]), flush=True)
        buf.save()
        buf.pack()
        self.order()


def main():
    side = int(setting("--size", "2048"))
    study = setting("--study", "Undertaking")
    check(study.replace('-', '').isalnum(), "study name")
    check(side in (256, 512, 1024, 2048, 4096), "texture dimensions")
    out = ROOT / 'Saved' / 'OrraMetal' / study
    out.mkdir(parents=True, exist_ok=False)
    scene = bpy.context.scene
    metal(scene)
    scene.cycles.samples = 1
    scene.render.bake.use_selected_to_active = False
    scene.render.bake.target = 'IMAGE_TEXTURES'
    scene.view_settings.view_transform = 'Raw'
    for ob in list(scene.objects):
        bpy.data.objects.remove(ob, do_unlink=True)
    jobs = (
        ('OrraStratum', 'structure', 'Height · oil · cavity'),
        ('OrraLividity', 'stain', 'Pooling · capillaries · pallor'),
        ('OrraLamella', 'cord', 'Height · exposed bed · streak'),
        ('OrraFracture', 'fracture', 'Height · deposits · breaks'),
    )
    for j, (name, method, labels) in enumerate(jobs):
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata([(0., 0., 0.), (1., 0., 0.), (1., 1., 0.), (0., 1., 0.)], [], [(0, 1, 2, 3)])
        mesh.uv_layers.new(name='Rest').data.foreach_set(
            "uv", np.array([0, 0, 1, 0, 1, 1, 0, 1], dtype='f'))
        mesh.update()
        obj = bpy.data.objects.new(name, mesh)
        obj.location.x = 1.16 * (j - 1)
        scene.collection.objects.link(obj)
        graph = Field(name, side)
        graph.bake(scene, obj, getattr(graph, method)(), out, name, labels)
    require_native_shaders()
    bpy.ops.wm.save_as_mainfile(filepath=str(out / "Orra-Surface-Studies.blend"),
                               compress=True, check_existing=False)
    print("NATIVE_METAL_ATLAS", side, study, flush=True)


if __name__ == '__main__':
    main()

