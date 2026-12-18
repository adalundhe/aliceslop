"""Validate posed contacts at both simulation samples represented by each film frame."""
from pathlib import Path
from hashlib import sha256
import math, csv, json, sys
parts=('skin','glove','nail','mount','pommel','grip','guard','blade')
def need(ok,text):
    if not ok:
        raise ValueError(text)
def load(path, count, expected=None):
    data={}
    with path.open(newline='') as file:
        rows=csv.reader(file)
        header=next(rows)
        need(header[:6]==['frame','feature','cuts','outCm','under','over'] and len(header)==24,'Columns')
        last=-1
        for z in rows:
            need(len(z)==24 or (len(z)==25 and not any(z[3:])), 'Trailing data')
            t=int(z[0])
            if t!=last:
                need(last<t<count and (last<0 or len(data[last])==len(parts)), 'Position out of order')
                data[t]=[]
                last=t
            n=len(data[t])
            need(n<len(parts) and parts[n]==z[1],'Missing or duplicate part')
            need(int(z[2])==0,'Triangle crossing at '+str(t))
            if z[3]:
                need(float(z[3])<0 and all(math.isfinite(float(a)) for a in z[3:]),'Invalid margin at '+str(t))
                need(int(z[4])>0 and int(z[5])==0,'Ungrounded margin at '+str(t))
                need(int(z[6])%3==0 and int(z[7])%3==0,'Face address')
                need(float(z[12])==float(z[15]) and float(z[14])==float(z[17]),'Footprint mismatch')
                need(abs(float(z[3])-float(z[16])+float(z[13]))<1.e-6,'Sample points disagree with margin')
                data[t].append(z[1:])
            else:
                need(not any(z[3:]),'Missing separation')
                data[t].append(None)
    need(data and len(data[last])==len(parts),'Truncated')
    if expected is not None:
        need(list(data)==list(expected),'Missing samples')
    return data
def summary(data,which):
    values=[]
    disjoint=0
    for t in which:
        n=0
        for z in data[t]:
            if not z:continue
            values.append((-float(z[2]),t,z[0],int(z[5]),int(z[6])))
            n+=1
        if n==0:disjoint+=1
    return dict(poses=len(which),disjoint=disjoint,signed=len(values),closest=min(values)if values else None,
        closestByFeature={name:min([v for v in values if v[2]==name],default=None)for name in parts})
def measure(root,earlier):
    a=load(earlier/'Passage433/RunA/Clearance.csv',840)
    b=load(earlier/'Every433/RunB/Clearance.csv',840)
    need(len(set(a)&set(b))==52,'Overlap control')
    for i in set(a)&set(b):need(a[i]==b[i],'Inconsistent repeated control')
    ref={**a,**b}
    need(set(ref)==set(range(840)),'Missing film controls')
    data=load(root/'Clearance.csv',1680,range(1680))
    delta=[f for f in range(840)if data[2*f+1]!=ref[f]]
    report={name:summary(data,steps)for name,steps in [('even',range(0,1680,2)),('odd',range(1,1680,2)),
        ('complete',range(1680)),('fastInput',range(498,918)),('steady',range(650,918))]}
    report['filmDifferences']=delta
    report['sha256']=sha256((root/'Clearance.csv').read_bytes()).hexdigest()
    return report
def print_report(report):
    for group in ('even','odd','complete','fastInput','steady'):
        z=report[group]
        print(group,z['poses'],'poses,',z['disjoint'],'disjoint,',z['signed'],'margins, closest',z['closest'])
    print('Film control differences',len(report['filmDifferences']))
if __name__=='__main__':
    root=Path(__file__).resolve().parent
    x=measure(root,root.parent)
    print_report(x)
    need(json.loads(json.dumps(x))==json.loads((root/'Report.json').read_text()),'Mismatch in signed observations')
