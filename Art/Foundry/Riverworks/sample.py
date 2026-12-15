from maya import cmds as c,OpenMaya as om,OpenMayaRender as render
import sys,traceback

def sample(plug,n=16):
    u,v,w=om.MFloatArray(),om.MFloatArray(),om.MFloatArray()
    for j in range(n):
        for i in range(n):
            u.append((i+.5)/n)
            v.append((j+.5)/n)
            w.append(1./n)
    colour=om.MFloatVectorArray()
    alpha=om.MFloatVectorArray()
    render.MRenderUtil.sampleShadingNetwork(plug,n*n,False,False,om.MFloatMatrix(),None,u,v,None,None,None,None,w,colour,alpha)
    rows=[tuple(colour[i][k] for k in range(3)) for i in range(colour.length())]
    print(plug,len(rows),min(rows),max(rows),rows[0],rows[-1],flush=True)
    assert len(rows)==n*n
    return rows


