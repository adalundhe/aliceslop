"""An event-driven lookout, in seconds. No Blender or frame-rate dependency.
The graph makes decisions only on an expired dwell or a credible fresh cue.
A renderer can keep one Watch for the lifetime of a character.
"""
from dataclasses import dataclass
from random import Random
from math import dist, atan2

# Conditional transition weights. Staying in a state samples a new dwell,
# without replaying its entry motion or changing the gaze target.
EDGES={
 'Watch':   {'Watch':.41, 'Locate':.32, 'Listen':.20, 'Recheck':.07},
 'Locate':  {'Inspect':.52, 'Listen':.18,'Watch':.14, 'Locate':.16},
 'Inspect': {'Inspect':.24,'Watch':.29, 'Listen':.26,'Locate':.21},
 'Listen':  {'Listen':.28, 'Locate':.24,'Recheck':.33,'Watch':.15},
 'Recheck': {'Watch':.38, 'Inspect':.35,'Recheck':.27}}
DWELL={'Watch':(2.4,5.7),'Locate':(.65,1.33),'Inspect':(1.65,3.65),
       'Listen':(1.8,4.2),'Recheck':(.84,1.68)}

@dataclass(frozen=True)
class Event:
    time:float
    state:str
    target:str
    pos:tuple
    effort:float
    side:float
    reason:str

def smooth(t):
    t=max(0.,min(1.,t))
    return t*t*t*(10.+t*(-15.+6.*t))

class Watch:
    def __init__(self,seed,targets,hold=1.,still=.46,threshold=.52):
        assert len(targets)>1 and hold>0. and 0<=still<=1
        self.choices=targets.copy()
        self.rng=Random(seed)
        self.hold=hold
        self.still=still
        self.threshold=threshold
        self.last_seen={}
        self.previous=None
        self.time=0.
        self.events=[]
        self.decisions=[]
        self.blinks=[]
        self.next_blink=self.rng.uniform(2.3,4.45)
        self._enter(0.,'Watch',next(iter(targets)),'initial')

    def _enter(self,t,state,target,reason):
        last=self.events[-1] if self.events else None
        u=self.rng.random()
        a,b=DWELL[state]
        self.deadline=t+self.hold*(a+(b-a)*u)
        self.decisions.append((t,state,target,self.deadline,reason))
        if last and (state,target)==(last.state,last.target):return
        if last and last.target!=target:
            self.previous=last.target
            self.last_seen[last.target]=t
        self.events.append(Event(t,state,target,tuple(self.choices[target][0]),
                                 self.rng.uniform(.81,1.06),self.rng.choice((-1.,1.)),reason))

    def _decide(self,t):
        old=self.events[-1]
        row=EDGES[old.state].copy()
        row[old.state]*=(.35+2.*self.still)
        if self.previous is None:row.pop('Recheck',None)
        state=self.rng.choices(list(row),list(row.values()))[0]
        target=old.target
        if state=='Recheck' and old.state!=state:target=self.previous
        if state=='Locate' and old.state!=state:
            # Prefer salient, less recently checked points. No left/right cycle.
            weights={}
            for key,(pos,weight) in self.choices.items():
                if key==target or weight<=0:continue
                recency=min(1.,(t-self.last_seen.get(key,-30.))/8.)
                weights[key]=weight*(.10+.9*recency)
            if weights:target=self.rng.choices(list(weights),list(weights.values()))[0]
            else:state='Watch'
        self._enter(t,state,target,'dwell')

    def advance(self,t,cue=None):
        if t<self.time:raise ValueError('Replay the seed for backward scrubbing')
        # Schedule in physical time so skipped viewport frames cannot change
        # the order of random draws from the seed.
        while min(self.next_blink,self.deadline)<=t:
            if self.deadline<=self.next_blink:
                self._decide(self.deadline)
                continue
            b=self.next_blink
            if any(0<=b-e.time<.36 and e.state=='Locate' for e in self.events):
                self.next_blink=b+.46
                continue
            self.blinks.append((b,self.rng.uniform(.9,1.14)))
            self.next_blink=b+self.rng.uniform(3.21,6.23)
        if cue:
            name,weight=cue
            if name not in self.choices:raise KeyError(name)
            if weight>=self.threshold and t-self.events[-1].time>=.47:
                label='Inspect' if name==self.events[-1].target else 'Locate'
                self._enter(t,label,name,'cue')
        self.time=t

    def sample(self,t):
        # All components have independent onset and release times. Holds are
        # constant. New decisions interpolate from the current state.
        initial=self.events[0]
        pos=initial.pos
        track=initial
        yaw=tilt=0.
        intensity={key:0. for key in EDGES}
        register=cheek=returning=0.
        asym=initial.side
        for e in self.events[1:]:
            dt=t-e.time
            if dt<0:break
            moving=e.target!=track.target
            if moving:
                amount=dist(e.pos,track.pos)
                rate=smooth(dt/(.098+min(.075,.038*amount)))
                pos=tuple(a+(b-a)*rate for a,b in zip(pos,e.pos))
                h=smooth((dt-.105)/(.48+.17*amount))
                pan=atan2(e.pos[1],e.pos[0])-atan2(initial.pos[1],initial.pos[0])
                yaw+=h*(.46*pan-yaw)
                tilt+=smooth((dt-.24)/.73)*(.42*(e.pos[2]-initial.pos[2])-tilt)
                register+=e.effort*(smooth((dt-.025)/.19)-smooth((dt-.27)/.55))
            mix=smooth((dt-.11)/(.44 if e.state=='Locate' else .66))
            for k in intensity:intensity[k]+=mix*((e.effort if e.state==k else 0.)-intensity[k])
            asym+=mix*(e.side-asym)
            if e.state=='Inspect':
                cheek+=e.effort*(smooth((dt-.14)/.32)-smooth((dt-.72)/.84))
            if e.state in ('Listen','Watch'):
                returning+=e.effort*(smooth((dt-.11)/.31)-smooth((dt-.5)/.67))
            track=e
        return dict(aim=pos,yaw=yaw,tilt=tilt,asym=asym,notice=register,
                    cheek=cheek,release=returning,**intensity)

    def blink(self,t,delay=0.):
        value=0.
        for start,scale in self.blinks:
            u=(t-start-delay)/scale
            if 0.<u<.38:value=max(value,smooth(u/.093)-smooth((u-.131)/.201))
        return value

    def discard_history(self):
        """Optional streaming mode. Keep the origin, a settled pose and active transitions.

        The first target defines the neutral head orientation. After settling,
        each change of target completely replaces the previous aim and angles.
        Call only for forward playback, never while authoring an editable take.
        """
        cutoff=self.time-2.
        while len(self.events)>2 and self.events[2].time<cutoff:
            del self.events[1]
        self.decisions=self.decisions[-8:]
        self.blinks=[pair for pair in self.blinks if pair[0]>=cutoff]

