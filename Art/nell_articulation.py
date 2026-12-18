"""Shared speech and reaction shapes. Measured in original sculpt mm."""
import numpy as np
from nell_tissue import SILL,ROOF,ramp,g,fold

labels=['Round','Vowel','Labiodental','Sibilant','Spread.L','Spread.R','Lift.L','Lift.R','Follow.L','Follow.R']
def articulation(rest,paint):
    x,y,z=rest.T
    w=np.abs(y)
    sign=np.tanh(.25*y)
    lowline=1520+np.interp(w,np.arange(len(SILL)),SILL)
    roof=1520+np.interp(w,np.arange(len(ROOF)),ROOF)
    up=ramp(lowline-.12,roof+.12,z)
    h=z-.5*(lowline+roof)
    seal=1-ramp(2,22,w)
    front=ramp(39,74,x)
    lip=g(h/7.9)*g((w/23.)**2)
    flank=g((w-18)/9.4)*g(h/7.4)
    grain=g((w-10.)/7.2)
    pad=g((z-1510)/9.)*g(y/20)
    cheek=g((w-27)/14.)*g((h-3.)/12.)
    shapes={}
    def put(label,dx,dy,dz,mask=front):
        d=np.column_stack([mask*a for a in (dx,dy,dz)])
        d[abs(d)<.0015]=0
        shapes[label]=d
    # Contract and protrude. Move the corners with both lip margins so
    # the lip stays sealed if a rounded sound starts behind a closed M.
    put('Round',4.45*lip+1.13*flank+.55*pad,
        -sign*(3.92*flank+1.43*grain*g(h/9.2)+.86*cheek),
        .99*lip-.72*flank+.55*pad)
    # Open the central gate wider than the two sides. Give the lower
    # margin and chin groove different displacements to retain the roll.
    put('Vowel',-1.68*(1-up)*lip+.56*up*lip-.61*pad,
        -.80*sign*flank,(1.94*up-5.48*(1-up))*seal*g(h/8.3)-1.43*pad-.63*flank)
    put('Labiodental',(-3.9*(1-up)+.6*up)*lip-1.09*pad,
        sign*.44*grain*lip,(1.31*(1-up)+2.15*up)*lip+.72*pad)
    put('Sibilant',1.62*lip+.31*cheek,
        -sign*1.38*flank,(1.32*up-.48*(1-up))*g(h/5)*(.58+.42*grain)*lip)
    for s,suffix in [(1,'.L'),(-1,'.R')]:
        side=front*ramp(-1.5,5.,s*y)
        bend=w-24-.17*h
        trough=fold(bend,1.37)*g(h/5)
        put('Spread'+suffix,-1.36*flank-.86*lip+.46*trough+.85*cheek,
            s*(4.06*flank+1.46*lip+1.09*cheek),
            1.21*flank+.58*cheek+.46*grain*lip,side)
    for s,suffix in [(1,'.L'),(-1,'.R')]:
        side=front*ramp(-4.,5.,s*y)
        ala=g((w-13)/7.7)*g((z-1539)/9.)
        crease=fold(w-(23.6-.39*h),1.74)*g((h-10.)/11.)
        put('Lift'+suffix,1.14*up*lip+.68*ala+.72*crease+.69*cheek,
            s*(.7*ala-.61*cheek),
            3.45*up*grain*g(h/8.4)+1.52*ala+1.32*cheek,side)
    for s,suffix in [(1,'.L'),(-1,'.R')]:
        u=(w-30.)/13.65
        apex=1580+5.45*np.clip(1-u*u,0,1)**.79+1.14*u
        span=ramp(0,.33,1-u*u)*ramp(50,68,x)*ramp(0,4,s*y)*g((z-apex)/5.8)
        put('Follow'+suffix,0,.36,1.38*s*u,span)
    assert list(shapes)==labels
    return shapes
