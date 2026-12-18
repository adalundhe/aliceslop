"""Define both the projected Blender eye and the UE optical functions."""
import json
from pathlib import Path

from nell_shader_math import Graph

art = Path(__file__).resolve().parent
out = art.parent/'AliceSlop/Shaders/Private/NellEyeOptics.ush'


def graphs():
    layers = json.loads((art/'Surfaces/NellEyeLayers.json').read_text())
    left, right = (layers['eyes'][s] for s in ('.L','.R'))
    for field in ('iris','cap'):
        assert len(left[field])==len(right[field])>24
        assert max(abs(a-b) for xy,uv in zip(left[field],right[field])
                   for a,b in zip(xy,uv)) < .001
    assert left['tearMm']==right['tearMm']
    aperture, inner = left['iris'][0]
    rim, outer = left['iris'][-1]
    radius, sag = left['cap'][-1]
    curve = (radius*radius+sag*sag)/(2*sag)
    ppm, ior = layers['pxPerMm'], layers['ior']

    # Rest is expressed in top-down atlas pixels in both engines.
    centre = Graph('NellEyeCentre', ['AtlasX'])
    side = centre.smooth(620.,635.,centre.inputs[0])
    for index, label in enumerate(('X','Y')):
        centre.output(label,centre.mix(right['centrePx'][index],left['centrePx'][index],side))

    # Unit vector from eye to viewer in the posed Rest chart (+u,+v,
    # outward optical axis). Trace from the convex cap to the iris plane.
    # Using the local tangent as an in-plane slope reverses the power of
    # the lens and shrinks the pupil even looking straight down the axis.
    ray = Graph('NellEyeRay', ['X','Y','ViewU','ViewV','ViewOut','Pupil'])
    x,y,vx,vy,vz,pupil = ray.inputs
    r = ray.min(rim,ray.sqrt(x*x+y*y)/ppm)
    iris = ray.mix(inner,outer,ray.clamp((r*r-aperture**2)/(rim**2-aperture**2)))
    nz = ray.sqrt(ray.max(0.,1.-(r/curve)**2))
    nx,ny = x/(curve*ppm), y/(curve*ppm)
    depth = ray.max(0.,iris-curve*(1.-nz))
    incidence = ray.clamp(vx*nx+vy*ny+vz*nz)
    transmitted = ray.sqrt(1.-(1.-incidence**2)/ior**2)
    # Refract -V into the cap. Travel is measured perpendicular to the
    # plane, so use the inward component of the transmitted vector.
    h = transmitted-incidence/ior
    path = ppm*depth/ray.max(.15,vz/ior+h*nz)
    fade = 1.-ray.smooth(.62*rim,rim,r)
    x = x-(vx/ior+h*nx)*path*fade
    y = y-(vy/ior+h*ny)*path*fade
    # Compress fibres outward as the opening expands. The limbus stays put.
    radial = ray.sqrt(x*x+y*y)/ppm
    dilated = aperture*ray.clamp(pupil,.72,1.28)
    mapped = ray.min(radial,dilated)*aperture/dilated + ray.max(0.,radial-dilated)*(rim-aperture)/(rim-dilated)
    factor = ray.mix(mapped/ray.max(.00001,radial),1.,ray.smooth(.94*rim,rim,radial))
    ray.output('PixelX',x*factor)
    ray.output('PixelY',y*factor)
    ray.output('RecessMm',depth)

    pigment = Graph('NellEyePigment', ['RadiusPx','Footprint','Response','Opposite','CosLight'])
    r,footprint,response,opposite,light = pigment.inputs
    far = pigment.smooth(1.5,6.,footprint)*response
    opening = 1.-pigment.smooth(6.,11.,r)
    fibres = pigment.smooth(8.,15.,r)*(1.-pigment.smooth(33.,46.,r))
    pool = pigment.clamp(opposite)**2*pigment.max(0.,light)*fibres
    for label,gain in zip(('R','G','B'),(.23,.21,.13)):
        pigment.output(label,1.+.64*pool+far*(gain*fibres-.15*opening))

    seat = Graph('NellEyeSeat', ['BelowMm','AboveMm'])
    low,high = seat.inputs
    upper = 1.-seat.smooth(.18,2.0,high)
    lower = 1.-seat.smooth(.01,.58,low)
    seat.output('Shelter',(1.-.30*upper)*(1.-.05*lower))
    seat.output('Bounce',(1.-seat.smooth(.6,4.9,low))*seat.smooth(.4,3.8,high)*seat.smooth(0.,.38,low))

    edge = Graph('NellEyeMeniscus', ['BelowMm','AboveMm','HalfWidthMm'])
    low,high,aa = edge.inputs
    h = left['tearMm']
    width = edge.clamp(aa,.015,.63)
    strip = edge.smooth(-width,width,low)*(1.-edge.smooth(h-width,h+width,low))
    edge.output('Wet',strip*edge.min(1.,h/(2.*width))*edge.smooth(.12,.84,high))

    # Film intensity uses F0 / 0.04, the fixed clear-coat interface in UE.
    # Blender consumes the identical result with Coat IOR explicitly at 1.5.
    film = Graph('NellEyeFilm', ['Iris','TearFilm','WindowReturn','ScleraReturn','Shelter','Shadow','Wet'])
    mask,tear,window,sclera,shelter,shadow,wet = film.inputs
    weight = tear*window*film.mix(sclera,1.,mask)*shelter*(1.-.36*shadow)
    film.output('Weight',film.mix(weight,.51,wet))
    width = Graph('NellEyeWidth', ['Iris','ScleraFilm','CorneaFilm','Wet'])
    iris,sclera,cornea,wet = width.inputs
    width.output('Roughness',width.mix(width.mix(sclera,cornea,iris),.045,wet))
    shade = Graph('NellEyeShade', ['Lid','LidOcclusion'])
    horizon,gain = shade.inputs
    shade.output('Shadow',shade.clamp(1.42*horizon*gain))
    diffuse = Graph('NellEyeDiffuse', ['Iris','Shadow','Shelter','Bounce'])
    iris,shadow,shelter,bounce = diffuse.inputs
    # The folded upper rim shades exposed sclera. Stroma sees the
    # aperture through the curved cap and a much smaller solid angle.
    visible = 1.-shadow*diffuse.mix(.64,.105,iris)
    edge_access = diffuse.mix(shelter*shelter,shelter,iris)
    diffuse.output('Gain',visible*(1.+.49*bounce)*edge_access)

    # Recover the authored capillary bed from the two Rest islands.
    # Old globes have a static lid silhouette in their RGB. Their alpha
    # remains the boundary of the iris. Only the measured gaps above
    # drive shelter, so the shadow cannot turn with the eyeball.
    sclera = Graph('NellEyeSclera', ['AtlasX'])
    x, = sclera.inputs
    left_weight = sclera.smooth(620.,635.,x)
    y = (x-sclera.mix(370.,905.,left_weight))/ppm + 30.22*(2.*left_weight-1.)-1.25
    arc = sclera.abs(sclera.abs(y)-30.45)/14.2
    edge_heat = sclera.smooth(.31,1.02,arc)
    for label,c,k in zip('RGB',bytes.fromhex('A79B92'),bytes.fromhex('89514B')):
        rgb = sclera.mix(c/255.,k/255.,edge_heat)
        sclera.output(label,((rgb+.055)/1.055)**2.4)
    return centre,ray,pigment,seat,edge,film,width,shade,diffuse,sclera


def source(groups):
    return ('// Generated by Art/nell_eye_optics.py from NellEyeLayers.json.\n'
            '#ifndef NELL_EYE_OPTICS_USH\n#define NELL_EYE_OPTICS_USH\n\n'
            +'\n'.join(g.hlsl() for g in groups)+'#endif\n')


def export(groups):
    out.parent.mkdir(parents=True,exist_ok=True)
    payload = source(groups)
    if not out.exists() or out.read_text()!=payload:
        out.write_text(payload)


if __name__ == '__main__':
    export(graphs())
