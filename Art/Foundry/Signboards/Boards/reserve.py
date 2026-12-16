"""Reserve the open writing rectangle. An oblique edge may enter a corner
while all its vertices remain outside. Clip complete visible polygons."""
def clip(path,axis,threshold,sense):
    points = []
    for a,b in zip(path,path[1:]+path[:1]):
        da,db = sense*(a[axis]-threshold),sense*(b[axis]-threshold)
        if da>0.:
            points.append(a)
        if (da>0.)!=(db>0.):
            t = da/(da-db)
            points.append(tuple(u+(v-u)*t for u,v in zip(a,b)))
    return points


def candidates(parts,depth,reverse):
    planes = [(0.,1.),(-depth,-1.)] if reverse else [(0.,1.)]
    for part in parts:
        if part['role']=='blank':
            continue
        verts = part['vertices']
        for z,sign in planes:
            if all(sign*(p[2]-z)<.0001 for p in verts):
                continue
            for f in part['faces']:
                projected = clip([verts[i] for i in f],2,z+.0001*sign,sign)
                if projected:
                    yield part['name'],projected


def enters(path,field):
    l,b,r,t = field
    for axis,edge,sign in ((0,l,1),(0,r,-1),(1,b,1),(1,t,-1)):
        path = clip(path,axis,edge,sign)
        if not path:
            return False
    return True


def obstruction(parts,depth,reverse,field):
    for name,path in candidates(parts,depth,reverse):
        if enters(path,field):
            return name
    return None


def reserve(parts,depth,reverse,field):
    paths = [p for _,p in candidates(parts,depth,reverse) if enters(p,field)]
    if not paths:
        return field
    low,high = 0.,1.
    for _ in range(15):
        scale = .5*(low+high)
        test = [v*scale for v in field]
        if any(enters(p,test) for p in paths):
            high = scale
        else:
            low = scale
    if low<.58:
        raise ValueError('Rebuild backing, the field is obstructed')
    # Retreat half a millimetre after clipping the last raised edge.
    return [round(v*low,4)+(.05 if v<0. else -.05) for v in field]
