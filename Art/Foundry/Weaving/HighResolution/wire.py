"""YRN1. Little endian, centimetres, linear sRGB, physical tangents, no bitmaps."""
import hashlib, math, struct, uuid, zlib
import drawing

# The order here is shared with Spindle.hpp.
MARKS=('','stripe','border','check','chalk','water','medallion','sprig','fleck',
       'seed','spot','mottle','shaded','shadow','curl','fog')
OPEN, EYE, PILE, BATT, SEALED, GILT, WALE, CREPE=1,2,4,8,16,32,64,128
HEADER=struct.Struct('<4s16s4I13f')
STRAND=struct.Struct('<IIiiI5f')
STATION=struct.Struct('<8f')

def flags(r):
    d,f=r['draft'],r['finish']
    return ((OPEN if d=='leno' or r['mark'] in ('open','eye') else 0) |
            (EYE if d=='eyelet' else 0) |
            (PILE if d in ('velveteen','plush','pile','loop') or f=='cut' else 0) |
            (BATT if d=='felt' else 0) |
            (SEALED if f in ('shellac','glaze','wax','rubber','tar','oil') else 0) |
            (GILT if r['weft']=='gilt' else 0) |
            (WALE if d=='wale' else 0) |
            (CREPE if f=='crape' else 0))

def packet(r,draw,lines,dyed,scatter):
    drawing.validate(r,draw,lines)
    if len(dyed)!=6 or len(scatter)!=3 or not all(0<=v<=1 for v in (*dyed,*scatter)):
        raise ValueError('Out-of-range source response')
    if not 0<=r['napMm']<=20:raise ValueError('Invalid nap')
    mark=MARKS.index(r['mark']) if r['mark'] in MARKS else 0
    uid=uuid.UUID(r['uuid']).bytes
    data=bytearray(HEADER.pack(b'YRN1',uid,len(lines),flags(r),mark,zlib.crc32(uid),
                               *r['cm'],r['napMm']*.1,*dyed,*scatter))
    for g in lines:
        y=g['yarn']
        data+=STRAND.pack(len(g['knots']),g['ink'],y.plies,y.twists*y.twistSign,
                         zlib.crc32(g['key'].encode(),zlib.crc32(uid)),
                         y.fuzz,y.contrast,y.phase,y.fibreUm*.0001,y.lentil)
        count=len(g['sections'])
        for i,k in enumerate(g['knots']):
            data+=STATION.pack(*k,*g['sections'][i%count])
    data+=struct.pack('<I',zlib.crc32(data))
    return bytes(data)

def inspect(data,uid):
    body=data[:-4]
    if zlib.crc32(body)!=struct.unpack('<I',data[-4:])[0]:
        raise ValueError('CRC mismatch')
    magic,raw,count,*_=HEADER.unpack_from(body)
    if (magic,raw)!=(b'YRN1',uuid.UUID(uid).bytes) or not 1<=count<=512:
        raise ValueError('Bad chart identity')
    offset=HEADER.size
    for _ in range(count):
        n,*_=STRAND.unpack_from(body,offset)
        if not 5<=n<=1025:raise ValueError('Bad curve size')
        offset+=STRAND.size+n*STATION.size
    if offset!=len(body):raise ValueError('Bad extent')
    return hashlib.sha256(data).hexdigest()
