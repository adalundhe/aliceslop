"""Read-only regression for the pre-publication failure and batch exit path."""
import json, struct, subprocess, sys, zlib
from pathlib import Path
from controls import geometry, header, require, stamp
from weaver import receipt_entry

def batch():
    cases=(("lambda:'complete'",0,'WEAVER_OK complete'),("lambda:'batch'",0,'WEAVER_OK batch'),
           ("lambda:'paused'",0,'WEAVER_OK paused'),('lambda:1/0',1,'WEAVER_FAILED'),
           ('lambda:None',1,'WEAVER_FAILED'))
    for expr,code,marker in cases:
        p=subprocess.run([sys.executable,'-B','-c','from weaver import guarded; guarded('+expr+')'],
                         cwd=Path(__file__).resolve().parent,text=True,capture_output=True)
        require(p.returncode==code and marker in p.stdout+p.stderr,'Wrong process status for '+expr)
    print('Passed',len(cases),'batch status checks')

def pending(folder,drawings):
    src=json.loads((folder/'Drawing.json').read_text())
    plate=folder/'plate.pnt'
    with plate.open('rb') as f:
        _,_,_,w,h,_,_,_,size,crc,body,_=struct.unpack('<4sI16sII3f4I',f.read(60))
        require(zlib.crc32(f.read())==body,'Damaged encoded body')
    r=dict(complete=True,size=size+60,checksum=crc,samples=w*h,strands=src['geometry']['curves'],side=w)
    entry=receipt_entry(src,r,plate)
    header(plate,entry)
    require(plate.stat().st_size==size+60 and entry['digest']==stamp(plate),'Wrong payload')
    yarn=folder/'Drawing.yrn'
    require(src['scene']==stamp(drawings/(src['book']+'.ma')),'Wrong scene')
    require(src['drawing']==stamp(yarn)==stamp(drawings/src['book']/(src['key']+'.yrn')),'Wrong guide')
    require(geometry(yarn.read_bytes(),src['uuid'])==src['geometry'],'Geometry changed')
    for change in [dict(side=2*w),dict(samples=1),dict(strands=0),dict(uuid='x'),dict(digest='x')]:
        try:receipt_entry(src,{**r,**change},plate)
        except ValueError:pass
        else:raise AssertionError('Malformed receipt accepted')
    print(src['key'],w,h,'payload',size,'decoded CRC in header',crc,'5 bad metadata cases rejected')

if __name__=='__main__':
    batch()
    if len(sys.argv)>1:pending(Path(sys.argv[1]),Path(sys.argv[2]))
