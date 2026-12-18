"""Create an isolated observer for every game step in the signed 07 performance."""
from pathlib import Path
from hashlib import sha256
import subprocess, difflib
def digest(f):return sha256(f.read_bytes()).hexdigest()
def check(root,*files):
 subprocess.run(['shasum','-a','256','-c',*files],cwd=root,check=True,stdout=subprocess.DEVNULL)
w=Path(__file__).resolve().parent
q=w.parents[1]/'Traversal203'
u=q/'CrouchDressed01'
a=u/'Passage433'
b=u/'Every433'
h=q/'TrainASafe433'
links=['Outline.hpp','OutlineStudy.mm','Projection.hpp','Samples.hpp']
def preserve(p,s):
 assert not p.is_symlink()
 if not p.exists():
  with p.open('x') as t:t.write(s)
 assert p.read_text()==s,p
def prepare():
 assert (h/'Build.id').read_text().strip()=='edd5c63af21a40e90ed82f7afc36a6bfc38712e594149672214dbe24031fac6a'
 assert digest(b/'All.json')=='1c7018f81194b61d875f460160f240f482d068cd9514f010d485d2d3b550083e'
 check(a,'Inputs.sha256')
 check(b,'Passed.sha256')
 diffs=[]
 for f in links:
  v=source=(a/f).read_text()
  if f=='Outline.hpp':
   v=v.replace('std::array<bool,840> requested','std::array<bool,1680> requested').replace('requested[839]','requested[1679]')
  if f=='OutlineStudy.mm':
   v=v.replace('if(i&1) @autoreleasepool {','@autoreleasepool {').replace('shape.sample(r,city,unsigned(i/2));','shape.sample(r,city,unsigned(i));')
  diffs.extend(difflib.unified_diff(source.splitlines(True),v.splitlines(True),fromfile='a/'+f,tofile='b/'+f))
  preserve(w/f,v)
 assert len([z for z in diffs if z.startswith('+') and not z.startswith('+++')])==4
 preserve(w/'Change.diff',''.join(diffs))
 preserve(w/'Frames.txt',''.join('%d\n'%i for i in range(1680)))
 names=links+['Change.diff','Frames.txt','Register.py','Run.sh']
 preserve(w/'Inputs.sha256',''.join(digest(w/f)+'  '+f+'\n'for f in names))
 print('120 Hz reader',digest(w/'Inputs.sha256'))
if __name__=='__main__':prepare()
