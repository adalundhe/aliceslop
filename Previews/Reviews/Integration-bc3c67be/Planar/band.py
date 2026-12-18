"""Use a fixed image-space band straddling the moving street boundary."""
from pathlib import Path
import statistics,sys,csv,os
assert os.environ.get('ORRA_JOB_FD')
here=Path(__file__).resolve().parent
s=here.parents[1]
sys.path.insert(0,str(s/'Measure'))
import measure
regions={'band':(348,312,467,424)}
measure.REGIONS=regions
results={}
with (here/'Band-samples.tsv').open('w') as f:
 out=csv.writer(f,delimiter='\t')
 for key in ['Course','Feather']:
  for mode,n in [('street-again',180),('settled',25)]:
   measure.measure(s/key/mode,n,out)
rows=list(csv.reader((here/'Band-samples.tsv').read_text().splitlines(),delimiter='\t'))
with (here/'Band.tsv').open('w') as f:
 t=csv.writer(f,delimiter='\t')
 t.writerow(['Input','From','Through','Previous_RMS','Trial_RMS','Previous_detail','Trial_detail','Previous_pct_at_limit','Trial_pct_at_limit'])
 for mode,intervals in [('street-again',[(1,39),(40,79),(80,119),(120,179),(1,179)]),('settled',[(17,24)])]:
  for lo,hi in intervals:
   values=[]
   for i in (7,8,9):
    for key in ['Course','Feather']:
     fragment=[float(r[i]) for r in rows if r[0]==str(s/key/mode) and lo<=int(r[1])<=hi]
     assert len(fragment)==hi-lo+1
     values.append(round(statistics.mean(fragment)*(100 if i==9 else 1),6))
   t.writerow([mode,lo,hi,*values])
print((here/'Band.tsv').read_text())
