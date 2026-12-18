"""Mix the eight-second inquest performance. Use --admission for the revised take.
Both versions start the two 24 kHz guides at samples 79200 and 194400
on the 48 kHz clock. Only the revised take fades the guide tails.
"""
import argparse
from array import array
from math import cos, log10, pi, sqrt
from pathlib import Path
import random
import runpy
import sys
import wave

bed = runpy.run_path(str(Path(__file__).with_name('nell-platform-audio.py')))
ROOT, RATE = bed['ROOT'], bed['RATE']
load, band, gain = bed['load'], bed['filter_band'], bed['gain']
N = 8 * RATE


def curve(knots):
    values = []
    for (t, a), (u, b) in zip(knots, knots[1:]):
        count = round(u*RATE) - round(t*RATE)
        values.extend(a + (b-a)*.5*(1-cos(pi*i/count)) for i in range(count))
    assert len(values) == N
    return values


def guide(name):
    with wave.open(str(ROOT / 'Guide' / name), 'rb') as f:
        assert (f.getnchannels(), f.getsampwidth(), f.getframerate()) == (1, 2, RATE//2)
        x = array('h', f.readframes(f.getnframes()))
    if sys.byteorder != 'little':
        x.byteswap()
    # Interpolate half-samples. Every original sample lands on an even index.
    y = []
    for i, a in enumerate(x):
        b = x[i+1] if i+1 < len(x) else 0
        c = x[i-1] if i else 0
        d = x[i+2] if i+2 < len(x) else 0
        y.extend((a/32768., (9*(a+b)-c-d)/524288.))
    return y


def mix(admission=False):
    stereo = [[0.]*N for _ in range(2)]
    space = [0.]*N
    hush = curve([(0,1.),(1.25,.96),(1.69,.57),(2.7,.56),(3.36,.78),
                  (3.86,.67),(4.16,.55),(6.14,.59),(7.21,.94),(8,.91)])
    roll = curve([(0,.41),(.6,.49),(1.4,.98),(2.9,.47),(3.4,.54),
                  (4.18,.31),(5.98,.24),(8,.14)])
    carriage = curve([(0,0.),(.94,.1),(1.41,.92),(1.96,.1),(2.55,.25),
                      (3.33,.09),(3.86,.2),(4.61,.04),(7.,0.),(8.,0.)])
    pan = curve([(0,.69),(.97,.38),(1.76,-.17),(3.6,-.78),(8,-.86)])

    def layer(name, start, trim, speed, level, side, low, high, env=None, send=0.):
        x = band(load(name)[round(trim*RATE):], low, high)
        begin, amp = round(start*RATE), gain(level)
        count = min(N-begin, int((len(x)-1)/speed))
        for i in range(count):
            n, f = begin+i, i*speed
            j = int(f)
            z = x[j]+(x[j+1]-x[j])*(f-j)
            z *= amp*min(1.,i/72.,(count-i)/720.)*hush[n]
            if env is not None:
                z *= env[n]
            p = side[n] if isinstance(side,list) else side
            stereo[0][n] += z*sqrt((1-p)*.5)
            stereo[1][n] += z*sqrt((1+p)*.5)
            space[n] += z*send

    # Two independent eaves, a closer drip and low air under the canopy.
    layer('City/rain',0,.68,1.,-15.5,-.80,120,6500)
    layer('City/rain',0,3.22,.991,-15.5,.80,105,5900)
    layer('City/gutter',0,1.98,.862,-23.,-.46,400,8700)
    layer('City/window',0,1.38,.92,-20.,.52,260,4300)
    layer('City/wind',0,3.1,.883,-14.,-.08,42,330)
    layer('City/train',0,.47,.82,-7.,pan,32,950,roll,.10)
    layer('City/train',0,.47,.82,-10.,pan,720,5400,carriage,.16)
    layer('City/machine',0,2.13,.74,-15.,-.08,37,305,roll,.08)
    layer('City/latch',.491,.201,.993,-10.,.62,86,9500,send=.65)
    layer('City/clank',.589,.109,.681,-15.,.45,50,4500,send=.75)
    layer('Contacts/Cloth2',.766,.003,.825,-11.,-.06,530,11100,send=.15)
    layer('Contacts/Cloth3',1.237,0,.791,-16.,-.25,480,8600,send=.13)
    layer('Contacts/Cloth1',3.414,0,.87,-21.,.15,420,6400,send=.1)
    layer('Contacts/Cloth3',6.643,.02,.89,-22.,-.05,350,6400,send=.10)

    # Anchor the original voice to centre and send a little into the roof.
    for filename, offset, db in [('forgive.wav',1.65,.4),('breathing.wav',4.05,0.)]:
        sound = guide(filename)
        if admission:
            # Fade before the synthetic extra vowel on "me" and hiss after
            # "breathing". The reflection bus then decays on its own.
            a,b = (.83,.92) if filename=='forgive.wav' else (2.02,2.08)
            first,last = round(a*RATE),round(b*RATE)
            sound = sound[:last]
            for j in range(first,last):
                sound[j] *= .5+.5*cos(pi*(j-first)/(last-first))
        start, amp = round(offset*RATE), gain(db)
        assert start+len(sound) <= N
        for n, sample in enumerate(sound,start):
            sample *= amp
            stereo[0][n] += sample
            stereo[1][n] += sample
            space[n] += sample*.42

    # Short asymmetric reflections and a darker tail from the high ceiling.
    wet = band(space,110,4600)
    for ch, taps in enumerate([[(14,.22),(32,.17),(48,-.14),(66,.10),(85,.07)],
                                [(18,.18),(27,.15),(55,.12),(70,-.08),(89,.06)]]):
        for lag, level in taps:
            d = round(lag*RATE/1000.)
            for i in range(d,N):
                stereo[ch][i] += wet[i-d]*level
        for lag in ([.0533,.0701,.0872],[.0483,.0684,.0921])[ch]:
            d = round(lag*RATE)
            path = [0.]*d
            damped = 0.
            for i, sample in enumerate(wet):
                j = i%d
                damped += .33*(path[j]-damped)
                path[j] = sample+.56*damped
                stereo[ch][i] += damped*.062

    fade = curve([(0,0.),(.055,1.),(7.79,1.),(8.,0.)])
    trim = min(1.,gain(-3.)/max(abs(v) for x in stereo for v in x))
    rng = random.Random(402)
    pcm = array('h')
    for i,pair in enumerate(zip(*stereo)):
        for v in pair:
            pcm.append(round(32767*v*fade[i]*trim+(rng.random()-rng.random())*.8))
    print('Peak %.2f dBFS, RMS %.2f dBFS' % (20*log10(max(map(abs,pcm))/32768),
            20*log10(sqrt(sum(v*v for v in pcm)/len(pcm))/32768)))
    if sys.byteorder != 'little':
        pcm.byteswap()
    destination = 'Nell-Admission.wav' if admission else 'Nell-Inquest.wav'
    with wave.open(str(ROOT / destination),'wb') as output:
        output.setparams((2,2,RATE,N,'NONE','not compressed'))
        output.writeframes(pcm.tobytes())


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--admission',action='store_true',help='Write the revised take with cleaned dialogue tails.')
    mix(parser.parse_args().admission)
