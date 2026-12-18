"""Seeded attention behaviour. Run without Blender."""
from humanoid_attention import Watch, EDGES
from math import dist, isclose

points={'Arch':((2.48,1.48,1.477),1.),'Stair':((2.77,2.85,1.788),1.),
        'Rail':((1.51,1.192,1.29),.7),'Door':((3.23,1.188,1.558),.5)}

def take(seed):
    return Watch(seed,points,hold=.86)

def compare(g,h,t):
    p,q=g.sample(t),h.sample(t)
    assert dist(p.pop('aim'),q.pop('aim'))<1e-10
    for k in p:
        assert isclose(p[k],q[k],abs_tol=1e-10),(t,k,p[k],q[k])
    assert g.blink(t)==h.blink(t)

if __name__=='__main__':
    still=take(5)
    still.advance(12.)
    assert len(still.decisions)==4 and len(still.events)==1
    assert still.sample(0)==still.sample(12)
    still.advance(12.1,('Door',.15))
    assert len(still.events)==1
    still.advance(12.15,('Door',.9))
    assert still.events[-1].target=='Door'
    assert still.sample(12.23)['yaw']==0 and still.sample(12.23)['aim']!=points['Arch'][0]
    shot=take(16)
    shot.advance(12.)
    assert [e.target for e in shot.events]==['Arch','Stair','Stair','Arch','Arch']
    seen=set()
    for i in range(100):
        full,stream=take(i),take(i)
        full.advance(30.)
        for j in range(91):
            t=j/3.
            stream.advance(t)
            stream.discard_history()
            compare(full,stream,t)
        seen.update(e.state for e in full.events)
        assert stream.events[-1]==full.events[-1]
    assert seen==set(EDGES)
    print('100 seeds, exact hold, cue threshold, eye lead, skipped frames and bounded live history passed.')
