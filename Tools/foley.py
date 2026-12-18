"""Pack licensed mono 48 kHz recordings for Unreal's runtime buffer mixer."""
from pathlib import Path
import wave, struct, array, math
root = Path(__file__).resolve().parents[1]
paths = sorted((root/'Art'/'Foley').glob('*/*.wav'))
assert len(paths) > 30
data = bytearray(struct.pack('<4sI',b'OSN1',len(paths)))
names = set()
for path in paths:
    name = path.stem.lower()
    assert name not in names and len(name)<32, name
    names.add(name)
    with wave.open(str(path),'rb') as source:
        assert (source.getnchannels(),source.getframerate(),source.getsampwidth())==(1,48000,2)
        pcm=array.array('h',source.readframes(source.getnframes()))
    loop=name in ('rain','window','gutter','wind','draught','train','machine')
    if not loop:
        # Keep a soft pre-transient, remove varying amounts of digital silence.
        maximum = max(map(abs,pcm))
        begin=next(i for i,v in enumerate(pcm) if abs(v)>.024*maximum)
        pcm=pcm[max(0,begin-160):]
    assert 20<len(pcm)<1500000
    rms = max(math.sqrt(sum(x*x for x in pcm[i:i+2160])/2160.)/32768 for i in range(0,len(pcm),720))
    # Match perceptual weight on a 45ms window, not the highest impulse.
    gain=min(2.15,max(.35,(.19 if loop else .175)/max(.001,rms)))
    data.extend(struct.pack('<32sIf',name.encode(),len(pcm),gain))
    data.extend(pcm.tobytes())
    print(f'{name:18} {len(pcm)/48000:5.2f}s   {gain:4.2f}x')
(root/'AliceSlop'/'Content'/'Orra'/'foley.orra').write_bytes(data)
print(len(paths),'clips',len(data),'bytes')
