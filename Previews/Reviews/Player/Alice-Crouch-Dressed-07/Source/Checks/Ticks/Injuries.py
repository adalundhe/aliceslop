"""Reject plausible errors after the pose records have been collected."""
from Substeps import *
import tempfile
def check_cases(file,count):
    raw=file.read_text().splitlines(keepends=True)
    need(len(raw)==1+count*8,'Expected eight features per pose')
    expected=range(count)
    load(file,count,expected)
    k=next(i for i,r in enumerate(raw[1:],1) if r.split(',')[1]=='pommel' and r.split(',')[3] and not int(r.split(',')[0])%2)
    need(k%8==5,'Expected the pommel')
    def change(column,value):
        rows=raw[:]
        words=rows[k].split(',')
        words[column]=str(value)
        rows[k]=','.join(words)
        return rows
    halfway=(count//2)//2*16+1
    cases=[
        ('one even tick missing',raw[:halfway]+raw[halfway+8:], 'Missing samples'),
        ('odd data replaced by even',raw[:halfway]+raw[halfway:halfway+8]+raw[halfway:halfway+8]+raw[halfway+16:], 'Missing or duplicate part'),
        ('swapped grip',change(1,'grip'),'Missing or duplicate part'),
        ('crossing',change(2,1),'Triangle crossing'),
        ('wrong side',change(3,.01),'Invalid margin'),
        ('inconsistent scalar',change(3,-.11),'Sample points disagree'),
        ('one missing sign',change(4,0),'Ungrounded margin'),
        ('upper sign',change(5,1),'Ungrounded margin'),
        ('different vertical position',change(17,388.5),'Footprint mismatch'),
        ('not finite',change(14,'nan'),'Invalid margin'),
        ('cut off',raw[:-1],'Truncated'),
    ]
    with tempfile.TemporaryDirectory() as t:
        f=Path(t)/'test.csv'
        for label,rows,reason in cases:
            f.write_text(''.join(rows))
            try:load(f,count,expected)
            except ValueError as e:
                need(str(e).startswith(reason),label+': '+str(e))
                print(label,'rejected',str(e))
            else:raise ValueError('Accepted '+label)
    need(sha256(file.read_bytes()).hexdigest()==sha256(''.join(raw).encode()).hexdigest(),'Source changed')
    print(len(cases),'inconsistent inputs rejected, source bytes preserved')
if __name__=='__main__':
    check_cases(Path(__file__).with_name('Clearance.csv'),1680)
