"""Mix the 108-frame platform take. Run with Python 3 from any directory.
All source recordings come from Art/Foley. Their credits stay with the banks.
"""
from array import array
from math import ceil, cos, exp, log10, pi, sin, sqrt
from pathlib import Path
import random
import sys
import wave

ROOT = Path(__file__).resolve().parents[1] / "Art/Foley"
RATE = 48000
LENGTH = RATE * 108 // 30


def load(name):
    with wave.open(str(ROOT / (name + ".wav"))) as f:
        assert (f.getframerate(), f.getsampwidth(), f.getnchannels()) == (RATE, 2, 1)
        samples = array("h", f.readframes(f.getnframes()))
    if sys.byteorder != "little":
        samples.byteswap()
    return [x / 32768 for x in samples]


def filter_band(x, low, high):
    # Roll off the subsonic component and lose high frequencies with distance.
    alpha, beta = [1.0 - exp(-2*pi*hz/RATE) for hz in (low, high)]
    bottom = ceiling = 0.
    y = []
    for sample in x:
        bottom += alpha * (sample - bottom)
        ceiling += beta * (sample - bottom - ceiling)
        y.append(ceiling)
    return y


def line(keys):
    # A smooth amplitude or position curve through points in seconds.
    v = []
    for (t0, a), (t1, b) in zip(keys, keys[1:]):
        k, n = round(t0*RATE), round(t1*RATE)
        v.extend(a + .5*(b-a)*(1.-cos(pi*(i-k)/(n-k))) for i in range(k, n))
    assert len(v) == LENGTH
    return v


def gain(db):
    return 10.**(db/20.)


def mix():
    stereo = [[0.]*LENGTH for _ in range(2)]
    room = [0.]*LENGTH

    def play(name, offset, trim, rate, db, pan, band, send=0., shape=None):
        samples = load(name)
        src = filter_band(samples[round(trim*RATE):], *band)
        start = round(offset * RATE)
        amp = gain(db)
        size = min(LENGTH-start, ceil((len(src)-1)/rate))
        for i in range(size):
            n = i + start
            x = i*rate
            j = int(x)
            sample = src[j] + (src[j+1]-src[j])*(x-j)
            level = shape[n] if shape is not None else 1.
            # Soften the cuts at the source ends.
            value = amp * level * sample * min(1., i/72., (size-i)/720.)
            p = pan[n] if isinstance(pan, list) else pan
            stereo[0][n] += value * sqrt((1.-p)*.5)
            stereo[1][n] += value * sqrt((1.+p)*.5)
            room[n] += send * value

    # Different sections of the same rainfall reach the two eaves.
    shelter = line([(0, 1.), (.6, .84), (1.5,.72), (3.6,1.)])
    play("City/rain", 0, .89, 1.0, -14., -.80, (120, 6700), shape=shelter)
    play("City/rain", 0, 6.24, .989, -14., .80, (108, 6100), shape=shelter)
    play("City/gutter", 0, 1.98, .862, -21., -.46, (400, 8700))
    play("City/window", 0, 4.8, .92, -19., .59, (260, 4300))
    play("City/wind", 0, 3.1, .883, -13., -.09, (40, 330))
    # The carriage moves across the field. A passing opening lets the
    # brighter rail noise through for a moment, then the wall muffles it.
    train = line([(0,.44),(.58,.54),(1.5,1.),(2.04,.90),(3.6,.37)])
    passing = line([(0,0.),(.85,.09),(1.42,1.),(1.97,.17),(2.45,.59),(3.6,.06)])
    shift = line([(0,.71),(.91,.38),(1.68,-.1),(3.6,-.84)])
    play("City/train", 0, .47, .82, -5.5, shift, (32, 960), .10, train)
    play("City/train", 0, .47, .82, -9., shift, (720, 5400), .16, passing)
    play("City/machine", 0, 2.13, .74, -13., -.08, (37, 310), .08, train)
    # Main snap lands at .62, then a duller strike, velvet and its return.
    play("City/latch", .491, .201, .993, -8.2, .62, (86, 9500), .65)
    play("City/clank", .589, .109, .681, -13.8, .45, (50, 4500), .75)
    play("Contacts/Cloth2", .766, .003, .825, -8.5, -.06, (530, 11100), .15)
    play("Contacts/Cloth3", 1.237, 0, .791, -14., -.25, (480, 8600), .13)

    # Unequal reflections from glass, timbers, opposite platform and canopy.
    wall = filter_band(room, 95, 4300)
    for ch, taps in enumerate([
        [(14,.22), (32,.17), (48,-.14), (66,.1), (85,.07)],
        [(18,.18), (27,.15), (55,.12), (70,-.08), (89,.06)],
    ]):
        for delay, level in taps:
            d = round(delay * RATE / 1000.)
            for i in range(d, LENGTH):
                stereo[ch][i] += wall[i-d] * level
        for delay in ([.0533,.0701,.0872], [.0483,.0684,.0921])[ch]:
            d = round(delay*RATE)
            past = [0.]*d
            damped = 0.
            for i, sample in enumerate(wall):
                j = i % d
                damped += .33 * (past[j]-damped)
                past[j] = sample + .56*damped
                stereo[ch][i] += .062*damped

    edge = line([(0,0.),(.065,1.),(3.42,1.),(3.6,0.)])
    peak = max(abs(x) for channel in stereo for x in channel)
    trim = min(1.18, gain(-5.) / peak)
    randomizer = random.Random(401)
    pcm = array('h')
    for i, pair in enumerate(zip(*stereo)):
        for x in pair:
            pcm.append(round(32767*x*edge[i]*trim + (randomizer.random()-randomizer.random())*.8))
    print("Peak %.2f dBFS, RMS %.2f dBFS" % (20*log10(max(map(abs,pcm))/32768),
          20*log10(sqrt(sum(v*v for v in pcm)/len(pcm))/32768)))
    if sys.byteorder != "little":
        pcm.byteswap()
    with wave.open(str(ROOT / "Nell-Platform.wav"), "wb") as out:
        out.setparams((2,2,RATE,LENGTH,"NONE","not compressed"))
        out.writeframes(pcm.tobytes())


if __name__ == "__main__":
    mix()
