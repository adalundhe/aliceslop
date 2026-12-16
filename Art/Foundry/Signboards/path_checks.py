"""Relocation checks independent of an open Maya session. Input is a generated sign assembly."""
from pathlib import Path
import sys
import shutil
import tempfile
from portable import expected, portable

def controls(folder):
    count=0
    names=expected((folder/'raised.pnt').is_file())
    with tempfile.TemporaryDirectory(prefix='shop-')as area:
        stage=Path(area)
        scene=stage/'Lettering.ma'
        shutil.copyfile(folder/scene.name,scene)
        for member in names.values():(stage/member).touch()
        metal='ChasingPaint'in names
        old=scene.read_bytes()
        portable(scene,metal,True)
        clean=scene.read_bytes()
        def reject():
            nonlocal count
            try:portable(scene,metal)
            except ValueError:count+=1
            else:raise ValueError('Admitted stale or redirected material')
        for node,f in names.items():
            (stage/f).rename(stage/'missing')
            reject()
            (stage/'missing').rename(stage/f)
            wrong=next(n for n in names.values() if n!=f)
            for target in (wrong,str(folder/f)):
                scene.write_bytes(clean.replace(('"'+f+'"').encode(),('"'+target+'"').encode()))
                reject()
            scene.write_bytes(clean.replace(('createNode file -n "'+node+'"').encode(),b'createNode file -n "unknown"'))
            reject()
            scene.write_bytes(clean)
        if b'externalContentTable' in old:
            scene.write_bytes(old)
            reject()
        scene.write_bytes(clean)
        portable(scene,metal)
    return count
if __name__=='__main__':
    for arg in sys.argv[1:]:
        if not Path(arg).exists():raise FileNotFoundError(arg)
        print(Path(arg).name,controls(Path(arg).resolve()),'wrong paths or cached associations rejected')
