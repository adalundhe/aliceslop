"""Matched orthographic study of the evaluated Blender rig, 1 pixel per mm.

Run blender -b Art/Nell-Night.blend --disable-autoexec --python-exit-code 1
    -P Art/nell_spine_views.py [-- --test]
Writes RGB frames only. --test uses one Station/Night frame in /tmp.
A tiny scalar C triangle loop is compiled in a temporary directory for the
two CPU depth buffers. No Blender renderer, GPU or Python packages required.
"""
import ctypes
from pathlib import Path
import subprocess
import sys
import tempfile
import time

import blf
import bpy
import imbuf
import numpy as np

ART = Path(__file__).resolve().parent
sys.path.insert(0, str(ART))
from nell_spine import CHAIN, SEGMENTS, ROT
from nell_controls import BODY, FACE

WIDTHS, H, SS = (1000, 700), 1080, 2
W = sum(WIDTHS)
# Single scale and stationary datum for both cameras. Stance axes in mm are
# forward, anatomical left and up. Looking from the front and from her right.
CENTRE = np.array([0., -70., 1200.])
PROJECTIONS = (np.array([[0,1,0],[0,0,1],[1,0,0]]),
               np.array([[1,0,0],[0,0,1],[0,-1,0]]))
INK = (11, 17, 24)
IVORY = (255, 225, 165)
TURQUOISE = (79, 224, 215)
ROSE = (238, 142, 122)

RASTER = r"""
#include <math.h>
#include <stdint.h>
typedef struct {float x,y,z,light;} Point;
void triangles(int w,int h,float *depth,int count,Point *p,int *indices) {
    for(int k=0; k<count; ++k) {
        Point a=p[*indices++], b=p[*indices++], c=p[*indices++];
        float x=b.x-a.x,y=b.y-a.y,u=c.x-a.x,v=c.y-a.y;
        float det=x*v-y*u;
        if(fabsf(det)<1e-6f) continue;
        int i0=fmaxf(0,ceilf(fminf(a.x,fminf(b.x,c.x))));
        int i1=fminf(w-1,floorf(fmaxf(a.x,fmaxf(b.x,c.x))));
        int j0=fmaxf(0,ceilf(fminf(a.y,fminf(b.y,c.y))));
        int j1=fminf(h-1,floorf(fmaxf(a.y,fmaxf(b.y,c.y))));
        for(int j=j0; j<=j1; ++j) for(int i=i0; i<=i1; ++i) {
            float dx=i-a.x,dy=j-a.y;
            float s=(dx*v-dy*u)/det,t=(dy*x-dx*y)/det;
            if(s<0 || t<0 || s+t>1) continue;
            float z=a.z+s*(b.z-a.z)+t*(c.z-a.z);
            float *dest=depth+2*(j*w+i);
            if(z<=dest[0]) continue;
            dest[0]=z;
            dest[1]=a.light+s*(b.light-a.light)+t*(c.light-a.light);
        }
    }
}
// Four independent depth samples. Darken edges on the recessed side of
// a local depth step. Trace grazing and exposed surfaces with a fine rim.
void composite(int w,int h,float *depth,uint8_t *rgba,int stride) {
    int offsets[]={-2,2,-2*w,2*w};
    int far[]={-12,12,-12*w,12*w};
    for(int j=0;j<h;j+=2) for(int i=0;i<w;i+=2) {
        uint8_t *out=rgba+4*((j/2)*stride+i/2);
        float L=0;
        int n=0;
        for(int r=j;r<=j+1;r++) for(int s=i;s<=i+1;s++) {
            float *p=depth+2*(r*w+s);
            if(p[0]<-1000) continue;
            float light=p[1];
            if(s>=6 && r>=6 && s<w-6 && r<h-6)
                for(int k=0;k<4;k++){
                    if(p[0]-p[offsets[k]]>2) light+=22;
                    if(p[far[k]]-p[0]>9) light*=.82f;
                }
            L+=light;
            n++;
        }
        if(n>0){
            out[0]=(out[0]*(4-n)+.81f*L)*.25f;
            out[1]=(out[1]*(4-n)+.92f*L)*.25f;
            out[2]=(out[2]*(4-n)+L)*.25f;
        }
    }
}
"""


def compile_raster(tmp):
    path = Path(tmp)/'raster.so'
    subprocess.run(['cc', '-O3', '-std=c11', '-shared', '-fPIC',
                    '-o', str(path), '-x', 'c', '-'], input=RASTER, text=True, check=True)
    lib = ctypes.CDLL(str(path))
    i,p = ctypes.c_int, ctypes.c_void_p
    lib.triangles.argtypes = [i,i,p,i,p,p]
    lib.composite.argtypes = [i,i,p,p,i]
    lib.triangles.restype = lib.composite.restype = None
    return lib


def segment(img,a,b,width,colour,opacity=1.):
    """Analytic coverage, image pixels. Both ends are round."""
    x,y=a
    u,v=b
    r=.5*width
    xmin,xmax=max(0,int(min(x,u)-r-1)),min(W,int(max(x,u)+r+2))
    ymin,ymax=max(0,int(min(y,v)-r-1)),min(H,int(max(y,v)+r+2))
    if xmax<=xmin or ymax<=ymin:return
    region=img[ymin:ymax,xmin:xmax,:3]
    dy,dx=np.ogrid[ymin:ymax,xmin:xmax]
    dx,dy=dx-x,dy-y
    u,v=u-x,v-y
    t=np.clip((dx*u+dy*v)/max(1e-8,u*u+v*v),0.,1.)
    a=opacity*np.clip(r+.5-np.hypot(dx-t*u,dy-t*v),0.,1.)[...,None]
    region[:]=colour*a+region*(1.-a)+.5


def backdrop():
    x=np.concatenate([np.arange(w)-w//2 for w in WIDTHS])
    y=np.arange(H)-H//2
    grid=(x%50==0)[None,:]|(y%50==0)[:,None]
    bg=np.full((H,W,4),255,np.uint8)
    bg[:,:,:3]=INK+grid[...,None]*5+((x==0)[None,:,None]*6)
    bg[:,WIDTHS[0],:3]=(48,56,64)
    return bg


def diagram(scene):
    body,face=scene.objects[BODY],scene.objects[FACE]
    joints={}
    for n in (['pelvis']+CHAIN+SEGMENTS+['head']+
              [k+'.'+s for k in ('thigh','clavicle','scapula','upper_arm','forearm','hand') for s in 'RL']):
        b=body.pose.bones[n]
        joints[n]=np.array([body.matrix_world@b.head, body.matrix_world@b.tail])
    head=body.pose.bones['head']
    skull=body.matrix_world@head.matrix@head.bone.matrix_local.inverted()@body.matrix_world.inverted()@face.matrix_world
    joints['eyes']=np.array([skull@face.data.bones['Globe.'+s].head_local for s in 'RL'])
    joints['hips']=np.array([joints['thigh.'+s][0] for s in 'RL'])
    return {n: p@ROT*1000.-CENTRE for n,p in joints.items()}


def trace(img,view,pose,ghost):
    projection=PROJECTIONS[view]
    joints={n:xyz@projection[:2].T+[view*WIDTHS[0]+WIDTHS[view]/2,H/2] for n,xyz in pose.items()}
    def line(name,width,colour,alpha=1.):
        a,b=joints[name]
        if ghost:
            segment(img,a,b,1.6,ROSE,.93)
        else:
            segment(img,a,b,width+2.2,INK,.67*alpha)
            segment(img,a,b,width,colour,alpha)
    def dot(xy,width,colour):
        segment(img,xy,xy,width+2,INK)
        segment(img,xy,xy,width,colour)
    for s in 'LR':
        for n in ('scapula','clavicle','upper_arm','forearm','hand'):
            if ghost and n not in ('clavicle',):continue
            line(n+'.'+s,2.6,TURQUOISE,1. if n=='clavicle' else .68)
    line('hips',3.,TURQUOISE)
    line('eyes',2.4,TURQUOISE)
    line('head',2.3,IVORY,.75)
    for n in ['pelvis']+CHAIN+SEGMENTS:
        line(n,4.,IVORY)
    if ghost:return
    for n in ['pelvis']+CHAIN+SEGMENTS:
        dot(joints[n][0],6.8 if n in ['pelvis','lumbar','ribs','neck','skull cradle'] else 4.3,IVORY)
    dot(joints['skull cradle'][1],5.,IVORY)
    for n in ['hips','eyes']:
        for pt in joints[n]:dot(pt,5.,TURQUOISE)
    for s in 'RL':
        for n in ('upper_arm','forearm'):
            dot(joints[n+'.'+s][0],7.,TURQUOISE)


def surfaces(scene,cache):
    graph=bpy.context.evaluated_depsgraph_get()
    geometry=[]
    for ob in scene.objects:
        if ob.type!='MESH' or ob.hide_render:continue
        if ob.name.split(' · ')[0] not in ('head','armL','armR','body','skirt'):continue
        if ob.name.startswith('head · ') and ob.name.split(' · ')[1] not in ('Complexion','Vermilion','Skin','Cornea'):continue
        obj=ob.evaluated_get(graph)
        mesh=obj.data
        key=(ob.name,len(mesh.vertices),len(mesh.loop_triangles))
        if key not in cache:
            ix=np.empty((key[-1],3),dtype='i')
            mesh.loop_triangles.foreach_get('vertices',ix.ravel())
            cache[key]=ix
        xyz=np.empty((len(mesh.vertices),3),dtype='f')
        normals=np.empty_like(xyz)
        mesh.vertices.foreach_get('co',xyz.ravel())
        mesh.vertices.foreach_get('normal',normals.ravel())
        xform=np.array(obj.matrix_world)
        m=xform[:3,:3].T@ROT
        pos=xyz@(m*1000.).astype('f')+(xform[:3,3]@ROT*1000.-CENTRE).astype('f')
        normal=normals@np.linalg.inv(m).T.astype('f')
        normal/=np.maximum(1e-6,np.sqrt(np.einsum('ij,ij->i',normal,normal))[:,None])
        geometry.append((pos,normal,cache[key]))
    return geometry


def render(lib,canvas,view,geometry):
    VIEW=WIDTHS[view]
    depth=np.empty((SS*H,SS*VIEW,2),'f')
    depth[:,:,0]=-10000
    projection=PROJECTIONS[view].astype('f')
    sun=np.array([-.51,.69,.51],'f')@projection
    for xyz,normal,ix in geometry:
        p=np.empty((len(xyz),4),'f')
        p[:,0]=xyz[:,1-view]*SS+(VIEW*SS-1)*.5
        p[:,1]=xyz[:,2]*SS+(H*SS-1)*.5
        p[:,2]=xyz[:,view]*(1-2*view)
        p[:,3]=36.+50.*np.maximum(normal@sun,0.)+26.*(1.-abs(normal[:,view]))**3
        lib.triangles(SS*VIEW,SS*H,depth.ctypes.data,len(ix),p.ctypes.data,ix.ctypes.data)
    lib.composite(SS*VIEW,SS*H,depth.ctypes.data,canvas.ctypes.data+4*WIDTHS[0]*view,W)


def labels(img,canvas,fr):
    canvas[:54,:,:3]=INK
    canvas[-48:,:,:3]=INK
    canvas[54,:,:3]=(45,54,64)
    for x,c in [(32,IVORY),(328,TURQUOISE),(740,ROSE)]:
        segment(canvas,(x,26),(x+22,26),3,c)
    segment(canvas,(1566,26),(1666,26),1.5,(188,194,202))
    for x in (1566,1666):
        segment(canvas,(x,21),(x,31),1.5,(188,194,202))
    with img.with_buffer(write=True) as buffer:np.asarray(buffer)[:]=canvas
    with blf.bind_imbuf(0,img):
        def caption(x,y,text,size=18,rgb=(.70,.77,.81)):
            blf.size(0,size)
            blf.position(0,x,y,0)
            blf.color(0,*rgb,1.)
            blf.draw_buffer(0,text)
        caption(32,H-33,'FRONT',19)
        caption(1032,H-33,'RIGHT SIDE',19)
        caption(1537,H-33,'FRAME   %03d'%fr,18)
        caption(66,20,'Pelvis, spine and head')
        caption(362,20,'Hips, shoulders, arms and eye line')
        caption(774,20,'Opening pose')
        caption(1477,20,'100 mm')


def main():
    test='--test' in sys.argv
    scene=bpy.context.scene
    out=ART.parent/'AliceSlop/Saved/NellRain'
    if not test:out.mkdir(parents=True,exist_ok=True)
    assert scene.frame_start==1 and scene.frame_end>=192
    image=imbuf.new((W,H))
    image.compress=15
    scene.frame_set(1)
    before=diagram(scene)
    template=backdrop()
    cache={}
    with tempfile.TemporaryDirectory() as tmp:
        lib=compile_raster(tmp)
        start=time.monotonic()
        for fr in ([52] if test else range(1,193)):
            scene.frame_set(fr)
            canvas=template.copy()
            geometry=surfaces(scene,cache)
            for view in range(2):
                render(lib,canvas,view,geometry)
                trace(canvas,view,before,True)
                trace(canvas,view,diagram(scene),False)
            labels(image,canvas,fr)
            path=Path('/tmp/nell-axes-test.png') if test else out/f'axes{fr:04d}.png'
            imbuf.write(image,filepath=str(path))
            if fr%16==0 or test:print(path,round(time.monotonic()-start,2),flush=True)
    image.free()


if __name__=='__main__':main()
