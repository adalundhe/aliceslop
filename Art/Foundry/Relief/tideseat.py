"""Fixed seat, wet bearings and a recessed enamel staff for the relief.

Z up in cm relative to the hinge. The rebate bears at Y +2, 2 cm
in front of the bank. Only its sides extend round the free opening.
The staff is in imperial feet, with a separate mark for each inch.
"""
from math import sin, cos, radians, pi
from casting import Cast
FINISH={
    'Cast':(44,(.083,.074,.060),.56,0,0),
    'Verdigris':(44,(.064,.111,.093),.73,0,0),
    'Bushing':(44,(.227,.146,.073),.41,0,0),
    'Crown':(44,(.36,.243,.127),.326,0,0),
    'Touch':(44,(.192,.142,.111),.48,0,0),
    'Crease':(44,(.038,.022,.021),.84,0,0),
    'OldWhite':(43,(.456,.407,.306),.36,0,0),
    'Ink':(44,(.013,.015,.019),.55,0,0),
}
def casting(lod):
    iron=Cast()
    def block(label,x,y,z,a,b,c):
        iron.block(label,(x,y,z),(a,b,c))
    def nut(x,y,z):
        iron.turn('Verdigris',(x,y,z),(0,-1,0),[(0,1.72),(.37,1.72),(.49,1.5)],8 if lod else 12)
        iron.turn('Touch',(x,y-.49,z),(0,-1,0),[(0,1.22),(.94,1.22),(1.18,.85)],6,spin=.041*x+.008*z)
    # Clear opening at the back plate, x +-40, z -71..-5.
    for s in (-1,1):
        block('Cast',s*45,3,-38,10,2,66)
        block('Verdigris',s*48.,1.2,-38,3.2,1.6,66)
        block('Bushing',s*47,1.95,0,7,4.1,9.6)
        iron.turn('Bushing',(s*43.8,0,0),(s,0,0),
                  [(0,2.53),(1,2.53),(1,2.2),(6.2,2.2),(6.2,2.71),(7.,2.71),(7.,.8),(0,.8)],
                  10 if lod else 20,hollow=True)
        iron.turn('Touch',(s*33,0,0),(s,0,0),[(0,.73),(17.8,.73),(17.8,1.31),(18.5,1.31),(19.2,.86)],10)
        # A bronze pad catches the outside front edge at full travel.
        # Its inward face is at y' = -2 in the fully open local frame.
        a=radians(-68.)
        def p(x,y,z):
            return (s*x,y*cos(a)-z*sin(a),y*sin(a)+z*cos(a))
        iron.bar('Bushing',p(40.15,-2.89,-8.5),p(48.8,-2.89,-8.5),1.78,5.2,
                 along=(0,cos(a),sin(a)))
        iron.bar('Cast',p(47.4,-2.89,-9.3),(47.4*s,1.,-10.),2.72,2.3)
        if not lod:
            for z in (-8.,-29.,-50.,-68.):nut(44.96*s,2,z)
            block('Crease',46*s,1.7,-38,.34,.6,63.5)
    for z in (-75,0):
        block('Cast',0,3,z,100,2,8 if z else 10)
    iron.tube('Bushing',(-27,0,0),(27,0,0),.73,8 if lod else 16)
    # Staff set into its own cast curb at the side of the outlet.
    # The zero of this local inspection scale is 118 cm below the street.
    x=65.
    low=-104.
    block('Cast',x,2.85,-41.,17.6,2.3,135.)
    block('OldWhite',x,1.4,-41.,15.2,.6,130.)
    for s in (-1,1):
        block('Bushing',x+8.13*s,1.12,-41.,.94,1.16,131.5)
    for z in (-107.1,24.9):
        block('Crown',x,1.19,z,16.7,1.02,1.84)
    for i in range(51):
        if lod and i%3:continue
        span=14.8 if i%12==0 else 7.36 if i%6==0 else 4.89 if i%3==0 else 2.85
        block('Ink',x-7.5+span*.5,1.035,low+i*2.54,span,.13,.75 if i%12==0 else .43)
    for foot in range(1,5):
        z=low+foot*30.48-7.3
        for j in range(foot):
            block('Ink',x+2.15+(j-.5*(foot-1))*1.86,1.025,z,.8,.15,7.15)
        for dy in (-3.9,3.9):
            block('Ink',x+2.15,1.025,z+dy,1.86*foot+.6,.15,.65)
    if not lod:
        for y in (-101.15,16.1):
            nut(65,1.1,y)
    return iron.shapes

