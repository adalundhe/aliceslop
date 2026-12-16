"""Original offline geometry and registration controls. No Maya imports."""
from hashlib import sha256
import json, math, os, struct, uuid, zlib
from pathlib import Path
import wire

def require(b, why):
    if not b:raise ValueError(why)

def stamp(path):
    h=sha256()
    with path.open('rb') as f:
        for block in iter(lambda:f.read(1<<20),b''):h.update(block)
    return h.hexdigest()

def record(value):
    return (json.dumps(value,sort_keys=True,indent=1,allow_nan=False)+'\n').encode()

def atomic(path,data):
    tmp=path.with_suffix(path.suffix+'.writing')
    with tmp.open('wb') as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())
    os.replace(tmp,path)

def pin(path, data):
    if path.exists():require(path.read_bytes()==data,'Stale or damaged input '+str(path))
    else:atomic(path,data)

def distinguish(signatures):
    require(len(signatures)>1 and len(set(signatures))>1,'One shape repeated throughout drawing')

def geometry(packet,uid):
    wire.inspect(packet,uid)
    raw=wire.HEADER.unpack_from(packet)
    count=raw[2];at=wire.HEADER.size
    lengths=[];widths=[];heights=[];shapes=[];knot_count=0
    plies=[];turns=[];diameters=[];fuzz=[];press=[];salts=set();dye_counts=[0,0]
    for _ in range(count):
        n,dye,nply,twist,salt,hairs,contrast,phase,diameter,lentil=wire.STRAND.unpack_from(packet,at)
        at+=wire.STRAND.size
        require(dye in (0,1) and 1<=nply<=8 and abs(twist)<=512 and salt not in salts and
                0<=hairs<=3 and 0<=contrast<=.5 and 0<=phase<=1 and .000099<=diameter<=.0501 and
                0<=lentil<=1,'Invalid yarn')
        salts.add(salt)
        plies.append(nply);turns.append(twist);diameters.append(diameter*1.e4)
        fuzz.append(hairs);press.append(lentil);dye_counts[dye]+=1
        a=wire.STATION.unpack_from(packet,at)
        # Exclude UID, translation, dye, per-thread salt and fibre lay.
        # A different tint or seed cannot make repeated geometry pass.
        curve=sha256()
        previous=None;length=0.
        for i in range(n):
            p=wire.STATION.unpack_from(packet,at);at+=wire.STATION.size
            if previous is not None:length+=math.dist(previous[:3],p[:3])
            previous=p
            local=tuple(p[k]-a[k] for k in range(3))+p[3:]
            curve.update(struct.pack('<8q',*(round(v*1.e6) for v in local)))
            widths.append(p[6]);heights.append(p[7])
        shapes.append(curve.hexdigest());lengths.append(length)
        knot_count+=n-1
    distinguish(shapes)
    require(min(lengths)>0 and min(widths)>0 and min(heights)>0,'Collapsed drawing')
    require(max(widths)>min(widths) and max(heights)>min(heights),'Unvarying sections')
    return dict(curves=count,knots=knot_count,distinctShapes=len(set(shapes)),
        geometryDigest=sha256(record(sorted(shapes))).hexdigest(),
        widthUm=[min(widths)*1.e4,max(widths)*1.e4],
        sectionDepthUm=[min(heights)*1.e4,max(heights)*1.e4],
        guideChordLengthCm=sum(lengths),dyeCurves=dye_counts,
        plies=[min(plies),max(plies)],signedTurns=[min(turns),max(turns)],
        filamentUm=[min(diameters),max(diameters)],protrusion=[min(fuzz),max(fuzz)],
        lentil=[min(press),max(press)])

def header(path,entry):
    with path.open('rb') as f:
        data=f.read(60)
        body=0
        for block in iter(lambda:f.read(1<<20),b''):body=zlib.crc32(block,body)
    require(len(data)==60,'Short print header')
    tag,rev,uid,w,h,x,y,z,size,crc,encoded,guard=struct.unpack('<4sI16sII3f4I',data)
    require((tag,rev,uid,w,h)==(b'PNT2',1,uuid.UUID(entry['uuid']).bytes,entry['side'],entry['side']),
            'Swapped plate or invalid size')
    require(body==encoded and zlib.crc32(data[:56])==guard and crc==entry['checksum'] and size+60==entry['size'],
            'Damaged PNT2 metadata')
    require(all(math.isclose(a,b,rel_tol=1.e-6) for a,b in zip((x,y,z),entry['cm'])),
            'Wrong physical extent')

def verify(path,entry,expected):
    require(all(entry.get(k)==v for k,v in expected.items()),'Stale print '+str(path))
    require(path.is_file() and path.stat().st_size==entry['size'] and stamp(path)==entry['digest'],
            'Incomplete texture '+str(path))
    header(path,entry)
    require(entry['complete'] and entry['samples']==entry['side']**2 and entry['coverage']>0 and
            entry['geometry']['distinctShapes']>1 and entry['distinctSectors']>1 and
            len(entry['shiftStepMm'])==8 and min(entry['shiftStepMm'])>0,'Invalid variation record')


def specification(r):
    # Resolved recipe and actual reopened guide ranges are separate evidence.
    return {k:r[k] for k in ('name','draft','warp','weft','warpTex','weftTex','ends','picks',
                               'napMm','mark','finish','warpDye','weftDye','maya')}

def reject_edits(c,command,node,params):
    for attr,change in (('phase',lambda x:(x+.373)%1.),('fibreUm',lambda x:x*1.125),
                        ('dyeIndex',lambda x:1-x),('lentil',lambda x:(x+.21)%1.)):
        plug=node+'.'+attr
        old=c.getAttr(plug)
        try:
            c.setAttr(plug,change(old))
            try:command(*params)
            except RuntimeError:print('Rejected changed live '+attr,node,flush=True)
            else:raise AssertionError('Native command ignored changed '+attr)
        finally:c.setAttr(plug,old)
