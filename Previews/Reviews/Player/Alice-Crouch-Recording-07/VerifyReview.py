"""Verify a packaged recording comparison with just Python 3."""
from pathlib import Path
from hashlib import sha256
import json,struct
base=Path(__file__).resolve().parent
def require(ok,why):
    if not ok:
        raise ValueError(why)
def data(path):
    return (base/path).read_bytes()
def signature(b):
    return sha256(b).hexdigest()
def movie(label):
    rows=[s.split(b',') for s in data(label+'.framehash').splitlines() if s and not s.startswith(b'#')]
    require(len(rows)==840 and all((int(row[0]),int(row[1]),int(row[2]),int(row[3]),int(row[4]))==(0,i,i,1,3110400)for i,row in enumerate(rows)), 'picture sequence')
    return b''.join(bytes.fromhex(row[-1].strip().decode('ascii')) for row in rows)
def main():
    listed=set()
    for row in (base/'Review.sha256').read_text().splitlines():
        digest,name=row.split('  ',1)
        path=Path(name)
        require(not path.is_absolute() and '..' not in path.parts and name not in listed,'unrecognized path')
        require(not (base/path).is_symlink() and signature(data(path))==digest,name)
        listed.add(name)
    proof=json.loads(data('Results.json'))
    hashes=movie('Reference')
    for key,label in [('before','Reference'),('after','Joined'),('reopened','Reopened')]:
        stat=proof[key]
        require(movie(label)==hashes and signature(hashes)==stat['frameHashList'],'decoded pictures for '+label)
        require(stat['decodedAudio']==proof['before']['decodedAudio'] and stat['decodedStereoPairs']==672000,'audio for '+label)
        require(stat['audio']==proof['before']['audio'] and stat['physics']==proof['before']['physics'],'scene for '+label)
        if key=='reopened':continue
        tape=data(label+'.ortp')
        require(len(tape)==304+168*1680+32 and struct.unpack_from('<4sIII',tape)==(b'ORTP',4,120,1680),'format')
        require(sha256(tape[:-32]).digest()==tape[-32:] and signature(tape)==stat['ortp'],'tape digest')
        require(signature(tape[304:-32])==stat['records']==proof['before']['records'],'tick rows')
        require(tape[16:80].decode()==stat['build'] and tape[80:144].decode()==stat['shot'],'provenance')
        require(tape[144:208].decode()==stat['assets']==proof['before']['assets'],'scene asset digest')
        require(signature(tape[208:304])==stat['opening']==proof['before']['opening'],'opening')
    require(proof['before']['build']!=proof['after']['build'] and proof['reopened']['sameApp'],'build separation')
    require(proof['rehearsalRemoved'] and proof['reopened']['rehearsalRestored'],'correct branch')
    require(proof['after']['ortp'] in proof['reopened']['playback'],'disk source')
    for key in ['changedTicks','changedFrames','changedAudioBytes','changedFields']:
        require(not proof.get(key) and not proof['reopened'].get(key),'mismatch in '+key)
    require('prior mismatches 10, patched 0' in data('Boundary.log').decode(),'listener regression')
    require(signature(data('Repair.patch'))==json.loads(data('Reviewed.json'))['correctedSourcePatch'],'patch identity')
    print(f"{len(listed)} files verified. Both 1,680-tick tapes match. All three 840-frame hash lists and all three PCM digests match.")
if __name__=='__main__':main()
