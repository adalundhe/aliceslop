"""Reusable hand response model. This module does not depend on Blender.
All terms are normalized artistic responses. See Anatomy/Hands.md for references.
"""
import json
from pathlib import Path

def load(path=Path(__file__).parent/'Anatomy'/'NellHand.json'):
    config=json.loads(Path(path).read_text())
    assert config['version']==1
    assert all(len(config[k])==5 for k in ['digits','grip','fan','cupping','metacarpal_fraction'])
    assert all(0<x<1 for x in config['metacarpal_fraction'])
    return config

OPTIONS={
    'Grip':(0.,'Gather the four fingers. The thumb remains independent.'),
    'Uncurl':(0.,'Open the four fingers through the extensor hoods.'),
    'Fan':(-1.,'Spread or gather across the hand.'),
    'Cup':(-1.,'Roll the fourth and fifth rays into the palm.'),
    'Oppose':(-1.,'Sweep and roll the thumb toward the fingers.'),
    'Wrist extension':(-1.,'Lift the back of the hand. Negative flexes.'),
    'Wrist deviation':(-1.,'Tilt the hand sideways at the wrist.'),
    'Passive follow':(0.,'Amount of curl induced by extending the wrist.'),
}
PULLS={'FDS':'Superficial flexor. Favours the middle joint.',
       'FDP':'Deep flexor. Carries the distal joint with the middle joint.',
       'Intrinsic':'Flex the knuckle and resist curling the two outer joints.',
       'Extensor':'Open the finger and tension its dorsal expansion.'}

def terms(model,i,joint):
    """Joint transfer gains. Each result includes the direct joint control separately."""
    if i==0:return {}
    if joint=='Spread':return {'Fan':model['fan'][i]}
    superficial,deep,intrinsic,extensor,_=model['flexors'][joint]
    lead=model['digits'][i]+' '
    return {lead+'FDS':superficial,lead+'FDP':deep,lead+'Intrinsic':intrinsic,
            lead+'Extensor':extensor,'Uncurl':extensor,
            'Grip':model['grip'][i]*(superficial*.75+deep*.86+intrinsic*.34)}

def closure(profile,values,digits,side):
    """Coordinated joint effort, added after individual muscle pulls."""
    def ramp(a,b,x):
        t=min(1.,max(0.,(x-a)/(b-a)))
        return t*t*(3.-2.*t)
    fist=values.get('Fist',0.)
    clear=min(1.,values.get('Thumb clearance',0.)+ramp(0.,.49,fist))
    if side=='R':
        clear=max(clear,ramp(.50,.87,values.get('Index curl',0.)))
    wrap=min(1.,values.get('Thumb wrap',0.)+ramp(.76,1.,fist))
    a,b=profile[side]['clear'],profile[side]['wrap']
    delta={'Thumb '+k:-clear*(a[i]+wrap*(b[i]-a[i]))/scale
           for k,i,scale in [('Base',3,36.),('Tip',6,79.)]}
    for name,(lo,hi) in zip(digits[1:],profile['intervals']):
        f=min(1.,values.get(name+' curl',0.)+ramp(lo,hi,fist))
        for key,k in zip(profile['joints'][:3],profile['lead']):
            delta[name+' '+key]=f+k*f*(1.-f)
    return delta

def solve(model,values,direct=None,side='L'):
    direct=direct or {}
    out={}
    extra=closure(model['closure'],values,model['digits'],side) if 'closure' in model else {}
    for i,digit in enumerate(model['digits']):
        for j in ['Spread','Base','Middle','Tip']:
            if not i and j=='Middle':continue
            key=digit+' '+j
            x=direct.get(key,0.)+sum(v*values.get(k,0.) for k,v in terms(model,i,j).items())
            if i and j!='Spread':
                x+=model['flexors'][j][-1]*values.get('Wrist extension',0.)*values.get('Passive follow',.55)
            x=min(1.,max(-1.,x))+extra.get(key,0.)
            out[key]=min(1.,max(-1.,x))
    return out
