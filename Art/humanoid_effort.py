"""Character effort, resistance and breathing. No Blender dependency.

Quantities are normalized direction and effort, not clinical measurements.
advance runs forward in seconds. Preserve the state across interruptions.
"""
from dataclasses import dataclass
from math import exp, sqrt, sin, cos, tanh, pi


def clamp(x):
    return max(0.,min(1.,x))


def ease(u):
    u=clamp(u)
    return u*u*u*(10.+u*(6.*u-15.))


def chase(x,target,tau,dt):
    return x+(target-x)*(1.-exp(-dt/tau))


def resist(request,limits,preload=0.,free=.62):
    """Shared travel budget. A bent spine has less free twist available.

    Limits may be asymmetric by selecting the appropriate side before the
    call. Return attainable pose and the reaction against further travel.
    """
    if len(request)!=len(limits) or min(limits)<=0 or not 0.<free<1.:
        raise ValueError('Fit a positive travel budget to each axis')
    r=sqrt(sum((q/L)**2 for q,L in zip(request,limits)))
    threshold=free*(1.-.23*clamp(preload))
    if r<=threshold:return tuple(request),0.
    span=1.-threshold
    u=(r-threshold)/span
    h=tanh(u)
    scale=(threshold+span*h)/r
    return tuple(scale*x for x in request),h*h


@dataclass
class Motion:
    tension: float=0.
    resistance: float=0.
    shortening: float=0.
    step: float=0.
    voice: float=0.
    hold: float=0.


@dataclass
class Effort:
    fast: float=0.
    demand: float=0.
    ventilation: float=0.
    phase: float=.0
    volume: float=.0
    rate: float=.235
    depth: float=.28

    def advance(self,dt,load):
        if not 0.<dt<=.1:raise ValueError('Substep at 10 Hz or faster')
        effort=clamp(load.tension)
        # Static force still has a cost. Shortening and controlled
        # lengthening load the character differently at the same speed.
        speed=min(1.,abs(load.shortening))
        work=effort*speed*(.58 if load.shortening>0 else .24)
        target=clamp(.58*effort**1.3+work+.38*clamp(load.step)+.29*clamp(load.resistance))
        self.fast=chase(self.fast,target,.17 if target>self.fast else .85,dt)
        self.demand=chase(self.demand,target,1.12 if target>self.demand else 2.87,dt)
        self.ventilation=chase(self.ventilation,clamp(.38*self.fast+.62*self.demand),
                               .43 if self.fast>self.ventilation else 1.21,dt)
        self.rate=.241+.174*self.fast+.125*self.ventilation
        self.depth=.285+.44*self.ventilation
        self.phase=(self.phase+dt*self.rate*(1.-clamp(load.hold)))%1.
        inhale=.367+.065*self.fast
        u=self.phase
        envelope=ease(u/inhale) if u<inhale else 1.-ease((u-inhale)/(1.-inhale))
        target=self.depth*envelope
        voice=clamp(load.voice)
        # A voiced interval spends the breath. At release resume at the
        # current capacity rather than jumping to the oscillator's position.
        if voice:
            self.phase=max(self.phase,inhale)
            target=(1.-voice)*target+voice*max(0.,self.volume-.037)
        before=self.volume
        self.volume=chase(self.volume,target,.134 if voice else .088,dt*(1.-clamp(load.hold)))
        return self.volume,(self.volume-before)/dt

