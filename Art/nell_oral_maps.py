"""Write two linear material data textures for OrraGroom::OralChart.

UV2 is projected from NP01 head · Skin rest coordinates (centimetres).
Upper half = six crowns. Lower half = oral backing and paired inner canthi.
The incisor centres follow Art/nell_oral.py. Film strengths, striae, folds
and colour modulation are authored detail, not measured enamel scans.
"""
from math import cos, sin, exp
from pathlib import Path
import struct
import zlib

OUT = Path(__file__).resolve().parent / 'Surfaces'
W, H = 1024, 512


def fields(u, v):
    if v < .5:
        y, z = (u-.5)/.24, (.25-v)/.39
        j = min(2, int(abs(y)/.626))
        x = (abs(y)-.315-.626*j)/.311
        # Incisal translucency, vertical lobes and gently scalloped ridges.
        phase = 9.4*x + .6*sin(z*6+y)
        fine = sin(33*x+1.8*z) * cos(8*z+2*y)
        line = 118*z + 3*x*x + .58*sin(phase)
        edge = exp(-((z+.40-.075*j-.016*cos(phase))/.116)**2)
        body = .46 + .036*cos(phase) + .014*fine - .067*edge
        film = .44 + .16*edge + .045*cos(phase)
        return (body,film,.105+.017*sin(line)), (.5+.045*sin(phase)+.02*fine,.5+.016*cos(line),.5+.022*cos(phase)-.064*edge-.018*x*x)
    if u < .5:
        y, z = (u-.25)/.09, (.75-v)/.21
        fold = 29*z + 1.6*sin(7*y) + .38*sin(16*y+z)
        film = .39+.075*cos(fold)+.06*sin(11*y)
        return (.54+.035*sin(fold),film,.15+.033*cos(fold)), (.5+.031*sin(22*y),.5+.066*sin(fold),.47+.024*cos(fold))
    # Raised wet ridge following the medial fold. Each side gets its own
    # slight irregularity. These islands stay separate at lower mips.
    side = 1 if u>.75 else -1
    x, z = (u-.75-side*.125)/.055, (.75-v)/.16
    t = z+.21*x*x+.055*sin(9*x+side)
    ridge = exp(-(t/.33)**2)
    return (.41-.064*ridge,.66+.20*ridge,.087-.031*ridge), (.5+.032*x*ridge,.5+.084*t*ridge,.51+.036*ridge-.018*cos(13*x+side))


def chunk(tag, data):
    return struct.pack('>I',len(data))+tag+data+struct.pack('>I',zlib.crc32(tag+data))


def check_chart():
    """Audit every NP01 point and half-precision UV against atlas borders."""
    path = OUT.parents[1]/'AliceSlop/Content/Orra/nell_neutral.orra'
    data = zlib.decompress(path.read_bytes()[4:])
    assert struct.unpack_from('<4s3i',data) == (b'NP01',0,1,5)
    pos = 16
    for expected in (95735,68793,180487,4242):
        count, moving, fixed = struct.unpack_from('<3i',data,pos)
        assert count == expected and moving == 0
        pos += 12
        points = pos+4*fixed
        pos += 22*fixed
    assert fixed==4242
    # The ordered neutral bind separates backing, six tooth shells,
    # canthi and two unrelated small features. The runtime independently
    # identifies enamel from the dental motion tag in head · Skin.
    for i in range(fixed):
        _,y,z = struct.unpack_from('<3f',data,points+i*12)
        if i<810:
            u,v=.25+y*.09, .75+(149-z)*.21
        elif i<3402:
            u,v=.5+y*.24, .25+(149.5-z)*.39
        elif i<3886:
            u,v=(.625 if y<0 else .875)+(abs(y)-1.79)*.55, .75+(154.70-z)*1.6
        else:
            assert z>150.1 and not 154.5<z<154.9
            continue
        u,v=struct.unpack('<2e',struct.pack('<2e',u,v))
        assert .01<u<.99 and .01<v<.99 and abs(v-.5)>.01
        assert (v<.5)==(810<=i<3402)
        assert v<.5 or (u<.5)==(i<810)
        assert i<3402 or (u>.75)==(y>0)


def write():
    check_chart()
    planes = [bytearray(),bytearray()]
    for j in range(H):
        for p in planes:
            p.append(0)
        for i in range(W):
            for p, rgb in zip(planes, fields((i+.5)/W,(j+.5)/H)):
                p.extend(round(255*c) for c in rgb)
    for name, raw in zip(('NellOralResponse','NellOralRelief'),planes):
        header = struct.pack('>IIBBBBB',W,H,8,2,0,0,0)
        png = b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',header)+chunk(b'IDAT',zlib.compress(raw,6))+chunk(b'IEND',b'')
        (OUT/(name+'.png')).write_bytes(png)
        print(name,len(png))


if __name__=='__main__':
    write()
