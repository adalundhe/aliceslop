"""Portable body profile and small-angle response. Pure NumPy, no bpy.

Positive axes are forward, anatomical left and up. A profile describes
ordered spinal zones and paired paths. Long paths end on a named support.
Short paths repeat over a given number of links. All geometry in mm.
"""
import json
from pathlib import Path
import numpy as np


def read(path):
    profile=json.loads(Path(path).read_text())
    validate(profile)
    return profile


def names(profile):
    return [bone for zone in profile['zones'] for bone in zone['bones']]


def validate(profile):
    chain=names(profile)
    if (profile['unit']!='mm' or profile['axes']!=['forward','left','up'] or
            profile['version']!=1):
        raise ValueError('Unexpected units, axes or profile version')
    if not chain or len(chain)!=len(set(chain)):
        raise ValueError('Provide an ordered list of distinct joints')
    def vec(v):
        a=np.asarray(v,float)
        return a.shape==(3,) and np.isfinite(a).all()
    for z in profile['zones']:
        c=z['compliance']
        if not z['bones'] or not vec(c) or min(c)<=0:raise ValueError(z['name'])
    if (not np.isfinite([profile['gain'],profile['coupling'],profile['forward_degrees']]).all()
            or profile['gain']<=0 or profile['coupling']<0):raise ValueError('Invalid mechanics')
    seen=set()
    for pair in profile['pairs']:
        key=pair['name']
        if not key or key in seen:raise ValueError('Duplicate or missing line name')
        seen.add(key)
        if (not vec(pair['tip']) or not vec(pair['base']) or not np.isfinite(pair['strength'])
                or pair['strength']<=0):raise ValueError(key)
        if 'slips' in pair:
            if ('attach' in pair or not isinstance(pair['slips'],int)
                    or not 1<=pair['slips']<=len(chain)):raise ValueError(key)
        elif pair['attach'] not in chain:raise ValueError(key)
    if not seen:raise ValueError('At least one paired path is required')


def response(profile,joints):
    """Return radians per unit effort as [joint, axis] for each side.

    Minimize spring energy plus a penalty on abrupt curvature changes,
    under applied moments from the bind-pose line geometry. Joint origins
    are the base of each link followed by the endpoint of the final link.
    """
    validate(profile)
    chain=names(profile)
    count=len(chain)
    x=np.asarray(joints,dtype=float)
    if (x.shape!=(count+1,3) or not np.isfinite(x).all() or
            min(np.linalg.norm(np.diff(x,axis=0),axis=1))<.001):
        raise ValueError('Check joint count, coordinates and lengths')
    x=x-x[0]
    compliance=np.array([z['compliance'] for z in profile['zones'] for _ in z['bones']])
    D=np.diff(np.eye(count),axis=0)
    stiffness=np.array([np.diag(1./k)+profile['coupling']*D.T@D for k in compliance.T])
    result={}
    for pair in profile['pairs']:
        for sign,suf in ((1,'.L'),(-1,'.R')):
            mirror=np.array([1,sign,1])
            tag=pair['name']+suf
            moments=np.zeros((count,3))
            def pull(i,j,base,tip,scale):
                line=base-tip
                if np.linalg.norm(line)<.001:raise ValueError('Zero span on '+tag)
                force=line/np.linalg.norm(line)
                moments[i:j]+=np.cross(tip-x[i:j],force)*scale
            tip=mirror*pair['tip']
            base=mirror*pair['base']
            if 'slips' in pair:
                steps=pair['slips']
                for j in range(steps,count+1):
                    pull(j-steps,j,x[j-steps]+base,x[j]+tip,pair['strength']/steps)
            else:
                pull(0,chain.index(pair['attach'])+1,base,tip,pair['strength'])
            result[tag]=np.stack([np.linalg.solve(A,M)
                                  for A,M in zip(stiffness,moments.T)],axis=1)*profile['gain']
    return result
