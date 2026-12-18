#!/usr/bin/env python3
"""Check saved Night skin against Yard inputs without starting Blender or Unreal.

Run using python3 Tools/check-nell-complexion.py [--self-test]. Requires
zstd and NumPy. The bundled Blender Python is used if needed. Compare Night
with the unadjusted pigment, then check Yard's orbital colour correction
separately at base LOD. Neither check evaluates lighting or rendered pixels.
"""
import argparse
import ast
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import zlib
import textwrap

try:
    import numpy as np
except ImportError:
    root = Path('/Applications/Blender.app/Contents/Resources')
    binary = next(root.glob('*/python/bin/python3.*'), None)
    if not binary or binary.resolve() == Path(sys.executable).resolve():
        raise
    os.execv(str(binary), [str(binary), *sys.argv])

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT/'Art'
MAPS = ART/'Surfaces'
COUNTS = {'Complexion':95735, 'Vermilion':68793}
FIELDS = {'.corner_vert', 'Rest', 'Pigment', 'Dermal zones', 'Dermal coordinates',
          'Facial surface', 'Wet margin', 'Sebum', 'Retained rain', 'Drift', 'Expression chart'}
SOCKETS = {
    'BlushStrength': ('Flush', 1), 'BlushTint': ('Mix (Legacy)', 2),
    'LipStrength': ('Lip pigment', 1), 'LipTint': ('Mix (Legacy).001', 2),
    'FreckleStrength': ('Freckles', 1), 'ReliefStrength': ('Skin relief', 1),
    'Scar': ('Local pigmentation', 2), 'Soot': ('Soot', 2), 'Water': ('Water darkening', 2),
}
RESPONSES = {'amount': 'Pore response', 'smooth': 'Surface spread', 'specular': 'Skin glints'}
CONTROLS = {key for key,_ in SOCKETS.values()} | set(RESPONSES.values()) | {'Mix (Legacy).002'}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def night(path):
    # Blender 5.3 large BHead8. In this version mesh attribute names precede
    # their typed arrays, and node defaults follow their sockets. Never use
    # this layout for other versions. Fail closed on missing data.
    head = struct.Struct('<4siQqq')
    mesh, controls = {k:{} for k in COUNTS}, {k:{} for k in COUNTS}
    part = None
    field = label = ''
    with subprocess.Popen(['zstd', '-dq', '-c', str(path)], stdout=subprocess.PIPE) as proc:
        stream = proc.stdout
        require(stream.read(17) == b'BLENDER17-01v0503', 'Expected Night 5.3 blend')
        while raw := stream.read(head.size):
            code, typ, _, size, _ = head.unpack(raw)
            data = stream.read(size)
            if code != b'DATA':
                kind = code.rstrip(b'\0')
                name = data[40:105].partition(b'\0')[0]
                part = next((k for k in COUNTS if name in (('MEhead · '+k).encode(), ('MA'+k).encode())), None)
                field = label = ''
                continue
            if not part:
                continue
            if kind == b'ME':
                if field in FIELDS and size > 10000 and typ == 0:
                    mesh[part][field] = np.frombuffer(data, '<i4' if field=='.corner_vert' else '<f4')
                field = data.rstrip(b'\0').decode('ascii', errors='ignore') if size < 40 else ''
            elif kind == b'MA':
                if typ == 467:
                    label = data[288:352].partition(b'\0')[0].decode(errors='ignore')
                    if not label:
                        label = data[48:112].partition(b'\0')[0].decode(errors='ignore')
                if label in CONTROLS and typ in (474, 479) and size == 16:
                    value = struct.unpack_from('<f', data, 4)[0] if typ == 474 else struct.unpack_from('<3f', data)
                    controls[part].setdefault(label, []).append(value)
        require(proc.wait()==0, 'zstd failed')
    return mesh, controls


def sample(name, uv=None, mip=0):
    # All plates made by nell_dermis and nell_window_maps are unfiltered 8-bit.
    data = (MAPS/(name+'.png')).read_bytes()
    w, h, depth, mode = struct.unpack_from('>IIBB', data, 16)
    require((w,h,depth)==(2048,2048,8), name+' resolution')
    channels = {2:3,6:4}[mode]
    start = 8
    compressed = bytearray()
    while start < len(data):
        n, kind = struct.unpack_from('>I4s',data,start)
        if kind==b'IDAT':
            compressed += data[start+8:start+8+n]
        start += 12+n
    rows = np.frombuffer(zlib.decompress(compressed),'u1').reshape(h,-1)
    require(not rows[:,0].any(), name+' unsupported PNG filter')
    img = rows[:,1:].reshape(h,w,channels)
    if mip:
        # Deterministic input for the +2 bias tone probe. GPU derivatives,
        # cooked compression and the engine's mip kernel are outside this test.
        size = 1 << mip
        w, h = w//size, h//size
        img = img.reshape(h,size,w,size,channels).mean((1,3),dtype='f')
    if uv is None:
        return img.astype('f')/255
    xy = np.clip(uv*[w,-h]+[-.5,h-.5],0,w-1.00001)
    i,j = xy.astype(int).T
    u,v = (xy-np.floor(xy)).T[:,:,None]
    def fetch(x,y):
        c = img[y,x].astype('f')/255
        if name=='NellPigment':
            c = np.where(c<=.04045,c/12.92,((c+.055)/1.055)**2.4)
        return c
    a = (1-u)*fetch(i,j) + u*fetch(i+1,j)
    b = (1-u)*fetch(i,j+1) + u*fetch(i+1,j+1)
    return (1-v)*a + v*b


def rest(mesh, key):
    uv = np.empty((len(mesh['Pigment'])//4,2))
    uv[mesh['.corner_vert']] = mesh[key].reshape(-1,2)
    return uv


def freckle_coverage(rest_density, edge_density, strength):
    t = np.clip((edge_density - .046) / (.31 - .046), 0., 1.)
    centre = t * t * (3. - 2. * t)
    value = (rest_density * (1. - .92) + edge_density * .92) * (1. + .16 * centre)
    return np.clip(strength * value, 0., 1.)


def yard(src, knobs, maps, *, lip, orbital=None):
    """Replay pigment through col, before actor weather. None isolates the Night base."""
    base, detail, skin, gain, freckle = maps
    samples = {
        'NellPigment': base,
        'NellDetail': detail,
        'NellFreckle': freckle,
        'NellWindowTone': .5*gain,
    }
    if orbital is not None:
        samples['NellOrbit'], nearby = orbital
    env = {'tint': 1., 'vert': skin}

    def channel(value, key=''):
        if key:
            return value[:, ['RGBA'.index(key)]]
        if isinstance(value,np.ndarray) and value.ndim==2:
            return value[:, :3]
        return value

    def node(n):
        if isinstance(n, ast.Name):
            return env[n.id]
        if isinstance(n, ast.Subscript) and isinstance(n.value, ast.Name) and n.value.id=='night':
            return knobs[ast.literal_eval(n.slice)]
        if not isinstance(n, ast.Call):
            return ast.literal_eval(n)
        fn = n.func.id
        args = [node(a) for a in n.args]
        if fn == 'node':
            require(args and args[0] == 'Custom', f'unsupported node kind {args!r}')
            return {'_custom': True, 'description': '', 'output_type': '', 'declared': [], 'inputs': {}}
        if fn == 'skin_sample':
            return samples[args[0]]
        if fn == 'strength':
            return args[1]
        if fn == 'pigment':
            return np.array(args[1]) if any(k.arg=='is_linear' and node(k.value)
                                             for k in n.keywords) else linear(args[1])
        if fn == 'vec3':
            return np.array(args[:3])
        if fn == 'scalar':
            return args[0]
        if fn in ('scale_value','scaled'):
            return channel(args[0],*args[4:])*args[1]
        if fn == 'bounded_value':
            return np.clip(channel(args[0]),0.,1.)
        if fn == 'modulate':
            return channel(args[0])*(1.+channel(args[1])*args[2])
        if fn == 'op':
            op,a,b,_,_,*chan = args
            operator = {'Add': np.add, 'Multiply': np.multiply}[op]
            return operator(channel(a,*chan),channel(b))
        if fn == 'blend':
            a,b,alpha,_,_,*chan = args
            return channel(a) + (channel(b)-channel(a))*channel(alpha,*chan)
        raise ValueError(f'unknown pigment node {fn}')

    def replay(body):
        for stmt in body:
            if isinstance(stmt, ast.If):
                test = ast.unparse(stmt.test)
                require(test in ('not is_lip','is_lip'), 'unrecognised pigment condition '+test)
                if orbital is not None:
                    replay(stmt.body if (test == 'is_lip') == lip else stmt.orelse)
            elif isinstance(stmt, ast.Assign):
                env[stmt.targets[0].id] = node(stmt.value)
            elif isinstance(stmt, ast.For):
                require(isinstance(stmt.target, ast.Tuple) and [e.id for e in stmt.target.elts] == ['key', 'value', 'channel'],
                        'unrecognised custom input loop')
                require(isinstance(stmt.iter, ast.Tuple), 'expected literal custom input tuple')
                for item in stmt.iter.elts:
                    require(isinstance(item, ast.Tuple) and len(item.elts) == 3, 'invalid custom input entry')
                    in_key = ast.literal_eval(item.elts[0])
                    in_val = node(item.elts[1])
                    in_ch = ast.literal_eval(item.elts[2])
                    for sub in stmt.body:
                        require(isinstance(sub, ast.Expr) and isinstance(sub.value, ast.Call),
                                'unexpected statement in custom input loop')
                        sub_call = sub.value
                        if ast.unparse(sub_call.func) == 'mel.add_custom_input':
                            target_node = env[sub_call.args[0].id]
                            require(isinstance(target_node, dict) and target_node.get('_custom'), 'non-custom input target')
                            target_node['declared'].append(in_key)
                        elif isinstance(sub_call.func, ast.Name) and sub_call.func.id == 'link':
                            target_node = env[sub_call.args[1].id]
                            require(isinstance(target_node, dict) and target_node.get('_custom'), 'non-custom link target')
                            target_node['inputs'][in_key] = channel(in_val, in_ch) if in_ch else in_val
                        else:
                            raise ValueError('unrecognised custom input loop call ' + ast.unparse(sub_call))
            elif isinstance(stmt, ast.Expr):
                call = stmt.value
                if isinstance(call.func,ast.Name) and call.func.id=='link':
                    require(ast.unparse(call.args[0].args[0])=="'TextureCoordinate'"
                            and call.args[1].id=='orbit' and ast.literal_eval(call.args[2])=='UVs',
                            'orbital chart UV source')
                elif ast.unparse(call.func) == "skin_shader['wire']":
                    target_name = call.args[0].id
                    custom = env[target_name]
                    require(isinstance(custom, dict) and custom.get('_custom'), 'wire expects Custom node')
                    desc = custom['description']
                    require(desc == 'Nell • freckle coverage' and custom['output_type'].endswith('.CMOT_FLOAT1'),
                            f'unexpected Custom shader node {desc!r}')
                    require(custom['declared'] == ['RestDensity', 'EdgeDensity', 'FreckleStrength'],
                            f"unexpected Custom inputs {custom['declared']}")
                    sys.path.insert(0, str(ROOT / 'Tools'))
                    try:
                        import nell_skin_shader
                        nell_skin_shader.binding(desc)
                    finally:
                        sys.path.pop(0)
                    inp = custom['inputs']
                    env[target_name] = freckle_coverage(
                        inp['RestDensity'], inp['EdgeDensity'], inp['FreckleStrength']
                    )
                elif isinstance(call.func, ast.Attribute) and call.func.attr == 'set_editor_property':
                    target_name = call.func.value.id
                    target_obj = env[target_name]
                    key = ast.literal_eval(call.args[0])
                    if isinstance(target_obj, dict) and target_obj.get('_custom'):
                        if key == 'description':
                            target_obj['description'] = ast.literal_eval(call.args[1])
                        elif key == 'output_type':
                            target_obj['output_type'] = ast.unparse(call.args[1])
                        else:
                            raise ValueError('unexpected Custom property ' + key)
                    else:
                        require(target_name == 'nearby' and target_obj is samples['NellWindowTone'],
                                'unexpected tone sampler')
                        if key=='mip_value_mode':
                            require(ast.unparse(call.args[1]).endswith('.TMVM_MIP_BIAS'), 'tone mip mode')
                            env['mip_bias'] = True
                        else:
                            require(key=='const_mip_value' and env.get('mip_bias')
                                    and ast.literal_eval(call.args[1])==2, 'tone neighbourhood bias')
                            env['nearby'] = nearby
                else:
                    raise ValueError('unrecognised pigment expression '+ast.unparse(call))
            else:
                raise ValueError('unrecognised pigment statement '+ast.unparse(stmt))
            if 'col' in env:
                break
    replay(ast.parse(textwrap.dedent(src)).body)
    require('col' in env,'No final pigment node')
    if orbital is not None:
        require(('orbit' in env)==(not lip), 'orbital branch material selection')
    return env['col']


def weather(src):
    tree = ast.parse(textwrap.dedent(src))
    calls = [n for n in ast.walk(tree) if isinstance(n,ast.Call) and
             isinstance(n.func,ast.Name) and n.func.id=='wet_tint']
    guarded = [call for n in ast.walk(tree) if isinstance(n,ast.If)
               and ast.unparse(n.test)=='not is_lip' for stmt in n.body
               for call in ast.walk(stmt) if call in calls]
    require(len(guarded)==len(calls)==2 and {ast.literal_eval(call.args[2]) for call in calls}
            =={'Soot','Water'}, 'water or soot tint missing or applied to vermilion')


def coeffs(lip, window):
    # Parse the active handoff from Night plates to the Yard material graph.
    src = (ROOT/'Tools/materials.py').read_text()
    src = src[src.rindex("night=json.loads((scans/'NellWindow.json'"):]
    src = src.split("output(col,'BASE_COLOR')",1)[0]
    knobs = dict(window)
    for name in SOCKETS:
        if name in ('Water', 'Soot'):
            require(f"'{name}'" in src and 'night[key]' in src, 'missing '+name)
        elif name != 'Scar':
            line, = [s for s in src.splitlines() if f"night['{name}']" in s]
            require(f"'{name}',night['{name}']" in line, 'unbound '+name)
            if name.endswith('Tint'):
                require('is_linear=True' in line, 'wrong colour space '+name)
    required = ("gain=scale_value(tone,2.,", "strength('WindowTone',1.,",
                "strain_uv.set_editor_property('coordinate_index',1)", "scaled(strain,slope,",
                "basal=blend(vert,speckled,vert,", "col=op('Multiply',perfused,tint,")
    for link in required:
        require(link in src, 'missing shader link '+link)
    graph = src.split('\n',1)[1]
    weather(graph)
    def number(n):
        if isinstance(n, ast.IfExp) and isinstance(n.test, ast.Name) and n.test.id=='is_lip':
            n=n.body if lip else n.orelse
        return float(ast.literal_eval(n))
    for call in re.findall(r'=adapt\(([^)]+)\)',src):
        args=ast.parse('a('+call+')', mode='eval').body.args
        knobs[args[0].id] = (number(args[1]),number(args[2]))
    return knobs,graph


def scar_response(mesh):
    # Sample the middle of the healed mark between vertices. Its centre is
    # thinner than one forehead triangle and nearly disappears at mesh corners.
    expr = mesh['Expression chart'].reshape(-1,3,2)
    target = mesh['Rest'].reshape(-1,3,2)
    h=np.linspace(1606.7,1608.1,13)
    q=np.stack([.5+(16.52+.036*(h-1606.4)**2)/144,(h-1496)/144],axis=1)
    xy=[]
    for p in q:
        mask = (expr.min(1)<=p).all(1)&(p<=expr.max(1)).all(1)
        for src,dst in zip(expr[mask],target[mask]):
            mat=(src[1:]-src[0]).T
            if abs(np.linalg.det(mat))<1.e-12:
                continue
            t=np.linalg.solve(mat,p-src[0])
            if min(t)>=0 and sum(t)<=1:
                xy.append(t@(dst[1:]-dst[0])+dst[0])
                break
    require(len(xy)>=10, 'brow centre missing from Expression chart')
    xy=np.array(xy)
    ref=sample('NellWindowTone',np.concatenate([xy,xy+[.009,0],xy-[.009,0]]))
    centre,left,right=np.split(ref[:,:3],3)
    return np.median(2*centre/(left+right),axis=0)


def unlit(base, detail, skin, gains, weights, blush, lip, transmission, freckle):
    mask, red, wet = detail.T[:,:,None]
    strength, paint, freckle_strength = weights
    art=base+(blush-base)*red*strength
    art=art+(lip-art)*wet*paint
    cov=freckle_coverage(mask, freckle[:,0:1], freckle_strength)
    art*=1.-cov*(1.-np.array(transmission))
    v=skin[:,:3]
    a=skin[:,3:]
    return (v*(1-a)+art*a)*gains


def linear(rgb):
    return ((np.array(rgb)/255+.055)/1.055)**2.4


def skin_fields(mesh, oil, coverage, film_gain):
    # Compare the chart to the saved 3D field at individual skin vertices.
    # A whole-face correlation concealed a fan of scalp triangles projected
    # onto the forehead and a blank halo around the lip UV island.
    _, y, z = mesh['Dermal coordinates'].reshape(-1,3).T
    registered = mesh['Pigment'].reshape(-1,4)[:,3]>.9
    error = np.abs(oil-mesh['Sebum'])
    rows = []
    for name,region in [('face',registered),
                        ('forehead',(abs(y)<25)&(abs(z-60)<10)),
                        ('cheeks',(abs(abs(y)-37)<15)&(abs(z-6)<8)),
                        ('mouth border',(abs(y)<24)&(abs(z+28)<12))]:
        mask = registered & region
        e = error[mask]
        # Interpolation near the nose spans several depths. Limit the
        # overall p95 to two code values and each local patch to one.
        require(len(e)>250 and e.mean()<.002 and np.quantile(e,.95)<(2 if name=='face' else 1)/255.,
                f'{name} Sebum coverage MAE {e.mean():.5f} over {len(e)} samples')
        rows.append(f'{name} {e.mean():.5f}')
    # The intermittent film is unscaled on disk. Re-applying rain in this
    # channel used to erase dry-skin glints and clip the upper tail.
    a = coverage[registered]
    require(abs(film_gain-1.44)<1.e-5 and .44 < a.mean() < .48
            and np.allclose([a.min(),a.max()],[.09,.96],atol=1./255.),
            'Intermittent film gain or coverage differs from Night')
    return ', '.join(rows)


def plates(part, mesh, selected, tone, film):
    # Require location, amplitude and contrast. Storing a uniform blush with
    # the right average, or a shifted distribution, must fail independently.
    lip = part == 'Vermilion'
    blood = mesh['Dermal zones'].reshape(-1,3)[selected,0]
    gains = tone[selected]
    warmth = gains[:,0] - gains[:,1]
    corr = np.corrcoef(warmth,blood)[0,1]
    require(corr > (.70 if lip else .91), f'{part} perfusion correlation {corr:.4g}')
    expected = [.13,.015] if lip else [.116,.037]
    require(np.allclose([warmth.mean(), warmth.std()], expected, atol=.004),
            part+' redness gain or variation')
    require(np.allclose(gains.mean(0), [1.13,1.01,.94], atol=.012), part+' RGB undertone')
    fields = [(3, 'Wet margin', .975, .254)] if lip else [
        (0,'Sebum',.99,.215), (1,'Retained rain',.76,.085), (2,'Drift',.52,.0044)]
    report = [f'blush r={corr:.3f}']
    for channel,label,minimum,mean in fields:
        layer = film[selected,channel]
        r = np.corrcoef(layer,mesh[label][selected])[0,1]
        require(r > minimum and abs(layer.mean()-mean) < .15*mean,
                f'{part} {label} r={r:.4f} mean={layer.mean():.6g}')
        report.append(f'{label} r={r:.3f}')
    return ', '.join(report)


def material(part, controls, knobs, maps, graph, orbital):
    # The vermilion shares the same paint graph but has its own wet margin.
    absent = ('Water','Soot','Scar') if part == 'Vermilion' else ()
    src = {name: controls[node][index] for name,(node,index) in SOCKETS.items()
           if name not in absent}
    def color(params, adjusted=False):
        weights = [params[key] for key in ('BlushStrength','LipStrength','FreckleStrength')]
        gains = maps[3]
        if adjusted and part=='Complexion':
            orbit, nearby = orbital
            lower, upper, cheek = np.split(orbit[:,:3],3,axis=1)
            soften = .32+.68*np.clip(.46*lower+.29*cheek,0.,1.)
            gains = gains*(1.-soften)+2.*nearby[:,:3]*soften
            gains = gains*(1.-.11*upper)
            gains = gains*(1.+lower*np.array([.14,.085,.067]))
        return unlit(*maps[:3], gains, weights, params['BlushTint'], params['LipTint'], controls['Mix (Legacy).002'][2], maps[4])
    lip = part=='Vermilion'
    delta = abs(yard(graph, knobs, maps, lip=lip) - color(src))
    alpha = maps[2][:,3]
    overlap = (alpha>.1) & (alpha<.9)
    require(overlap.sum()>5000, part+' insufficient transition samples')
    stats = np.median(delta[overlap],axis=0)
    require(np.max(delta)<2e-6, f'{part} linear RGB max {delta.max():.5g} transition median {stats}')
    production = yard(graph, knobs, maps, lip=lip, orbital=orbital)
    err = np.max(abs(production-color(src,True)))
    require(err<2e-6, f'{part} orbital colour routing error {err:.5g}')
    for name,target in src.items():
        require(np.allclose(target, knobs[name], rtol=0, atol=2e-6), part+' '+name)
    # Probe the local extrema as well as relaxed skin and intermediate strain.
    # This catches sign inversions, reducing relief globally to hide a fold,
    # and accidentally running a lip through the face coefficients.
    ratios = np.array([.76,.88,1.,1.12,1.24])
    strain = np.clip((1.-ratios)/.24,-1.,1.)
    for prop,label in RESPONSES.items():
        slope,rest = controls[label][1:3]
        a,b = knobs[prop]
        intended = rest + slope*strain
        found = a + b*strain
        if prop == 'amount':
            intended *= src['ReliefStrength']
            found *= knobs['ReliefStrength']
        require(np.allclose(found,intended,atol=2e-6), f'{part} {label} {found} expected {intended}')
    return (f'Night vs unadjusted base pigment linear RGB max {delta.max():.2g} across {len(delta)} '
            f'samples ({overlap.sum()} transitions), Yard orbital correction '
            f'{"bypassed" if lip else "active"} vs expected max {err:.2g} before weather')


def corrupt(graph, label):
    """Mutate the actual weather guard or the named chart reads, never the first matching token."""
    tree = ast.parse(textwrap.dedent(graph))
    if label=='water on lips':
        guard, = [n for n in ast.walk(tree) if isinstance(n,ast.If)
                  and any(isinstance(c,ast.Call) and isinstance(c.func,ast.Name)
                          and c.func.id=='wet_tint' for c in ast.walk(n))]
        guard.test = ast.Constant(True)
    else:
        changes = {'swapped masks': {'flush':('G','R'), 'coverage':('R','G')},
                   'swapped orbital masks': {'upper':('G','B'), 'malar':('B','G')}}[label]
        for target,(before,after) in changes.items():
            matched = [n.value for n in ast.walk(tree) if isinstance(n,ast.Assign)
                       and ast.unparse(n.targets[0])==target and isinstance(n.value,ast.Call)
                       and ast.unparse(n.value.func) in ('op','scaled')]
            if matched:
                call, = matched
                require(ast.literal_eval(call.args[-1])==before, 'incorrect mask test target '+target)
                call.args[-1] = ast.Constant(after)
            else:
                require(target == 'coverage', 'missing mask test target ' + target)
                replaced = False
                for n in ast.walk(tree):
                    if isinstance(n, ast.For) and isinstance(n.iter, ast.Tuple):
                        for entry in n.iter.elts:
                            if (isinstance(entry, ast.Tuple) and len(entry.elts) == 3
                                    and ast.literal_eval(entry.elts[0]) == 'RestDensity'):
                                require(ast.literal_eval(entry.elts[2]) == before, 'incorrect mask test target ' + target)
                                entry.elts[2] = ast.Constant(after)
                                replaced = True
                require(replaced, 'missing Custom coverage RestDensity target')
    return ast.unparse(tree)


def rejects(label, fn):
    try:
        fn()
    except ValueError:
        print('  rejected', label)
    else:
        raise AssertionError('accepted '+label)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    meshes, controls = night(ART/'Nell-Night-Listening.blend')
    window = json.loads((MAPS/'NellWindow.json').read_text())
    # Verify every texel before bilinear interpolation. Interpolating
    # sqrt(finish) and then squaring loses energy near a steep boundary.
    def verify_finish(values):
        film = sample('NellWindowFilm')
        a,b = .54*window['NightOil'],.72*window['NightRain']
        target = np.clip(a*film[:,:,0]+b*film[:,:,1],0.,1.)
        err = np.abs(values**2-target)
        q=.5/255
        require(np.all(err <= q*(2*values+a+b+q)+1e-6),f'wet finish exceeds quantization by {err.max():.6f}')
        return err.mean()
    finish = sample('NellWindowResponse')[:,:,3]
    print('Night baked finish MAE',verify_finish(finish))
    if args.self_test:
        rejects('missing baked finish', lambda: verify_finish(np.zeros_like(finish)))
    healed = scar_response(meshes['Complexion'])
    require(np.allclose(healed,window['Scar'],atol=.019),f'healed mark {healed}')
    print('Healed mark RGB transmission',healed.round(4))
    for part,n in COUNTS.items():
        mesh = meshes[part]
        skin = mesh['Pigment'].reshape(-1,4)
        require(len(skin)==n and len(np.unique(mesh['.corner_vert']))==n,part+' coverage')
        uv = rest(mesh, 'Rest')
        selected = skin[:,3]>.1
        film = sample('NellWindowFilm',uv)
        plate = sample('NellWindowTone',uv)
        tone = 2.*plate[:,:3]
        if part=='Complexion':
            def verify_skin(oil,coverage):
                return skin_fields(mesh,oil,coverage,window['Film'])
            print('Sebum MAE',verify_skin(film[:,0],plate[:,3]))
            if args.self_test:
                _, y, z = mesh['Dermal coordinates'].reshape(-1,3).T
                for label, region in [('scalp projection',(abs(y)<10)&(abs(z-60)<8)),
                                      ('blank lip margin',(abs(y)<21)&(abs(z+28)<10))]:
                    bad_oil = np.where(region,.045,film[:,0])
                    rejects(label, lambda: verify_skin(bad_oil,plate[:,3]))
                rejects('rain folded into film coverage',lambda: verify_skin(
                    film[:,0],plate[:,3]*(.32+.68*mesh['Retained rain'])))
        print(part, plates(part, mesh, selected, tone, film))
        maps = (sample('NellPigment',uv),sample('NellDetail',uv),skin,tone,sample('NellFreckle',uv))
        orbital = (sample('NellOrbit',uv),sample('NellWindowTone',uv,mip=2))
        if part=='Complexion':
            require((orbital[0][selected,:3].max(0)>.90).all(), 'orbital masks missing from face')
        knobs,graph = coeffs(part=='Vermilion',window)
        def verify(k,shader=graph):
            return material(part,controls[part],k,maps,shader,orbital)
        print(part,verify(knobs))
        if args.self_test:
            guard = corrupt(graph,'water on lips')
            rejects('water on lips', lambda: weather(guard))
            swapped = corrupt(graph,'swapped masks')
            rejects('swapped masks', lambda: verify(knobs,swapped))
            if part=='Complexion':
                wrong_orbit = corrupt(graph,'swapped orbital masks')
                rejects('swapped orbital masks', lambda: verify(knobs,wrong_orbit))
            rejects('freckles omitted', lambda: verify(knobs,graph.replace('skin,transmitted','skin,scalar(1.,0,0)')))
            rejects('washout', lambda: plates(part,mesh,selected,.8*tone+.2,film))
            rejects('scrambled chart', lambda: plates(part,mesh,selected,tone[::-1],film))
            rejects('missing film', lambda: plates(part,mesh,selected,tone,film*.001))
            rejects('tone before alpha', lambda: verify(knobs,graph.replace(
                "'Multiply',basal,gain","'Multiply',speckled,gain").replace(
                "col=op('Multiply',perfused,tint","perfused=blend(vert,perfused,vert,0,0,'A')\n            col=op('Multiply',perfused,tint",1)))
            rejects('legacy tint', lambda: verify(dict(knobs,BlushTint=linear([196,118,104]))))
            rejects('legacy strength', lambda: verify(dict(knobs,FreckleStrength=.84)))
            rest_gain, slope = knobs['amount']
            rejects('inverted folds', lambda: verify(dict(knobs,amount=(rest_gain,-slope))))


if __name__ == '__main__':
    main()
