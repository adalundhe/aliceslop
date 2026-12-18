"""Place the concept and source renders on common scales. Requires ReportLab."""
from pathlib import Path
from reportlab.pdfgen.canvas import Canvas
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.lib.colors import HexColor
from reportlab.lib.utils import ImageReader

root = Path(__file__).resolve().parents[1]
pdf = root / 'output/pdf/Nell-Likeness.pdf'
pdf.parent.mkdir(exist_ok=True, parents=True)
concept = root / 'Art/Concepts/Nell-Full-Length.png'
fonts = Path('/System/Library/Fonts/Supplemental')
for font in ('Georgia','Arial','Arial Bold'):
    pdfmetrics.registerFont(TTFont(font, str(fonts / (font+'.ttf'))))
w, h = 1100, 728
c = Canvas(str(pdf), pagesize=(w,h), pageCompression=1)
c.setTitle('Nell  /  Form and likeness')
c.setAuthor('Saint Orra')
c.setSubject('Nell in Unreal Engine and Blender')
c.setCreator('Saint Orra')
ink, paper, brass, ash = '#111114','#F3EAE0','#DDB18B','#C4BFB8'

def label(x, y, s, font='Arial', size=13, color=ash, right=False):
    c.setFillColor(HexColor(color))
    c.setFont(font, size)
    (c.drawRightString if right else c.drawString)(x,y,s)

def start(no, title, text):
    c.setFillColor(HexColor(ink))
    c.rect(0,0,w,h,fill=1,stroke=0)
    label(34,692,'SAINT ORRA     /     NELL', 'Arial Bold',11,brass)
    label(w-34,692,'FORM AND LIKENESS      %02d   /   04'%no,'Arial Bold',11,brass,True)
    label(32,647,title,'Georgia',34,paper)
    label(34,30,text,'Arial',14,ash)
    c.bookmarkPage('p%d'%no)
    c.addOutlineEntry(title,'p%d'%no)

def photo(name, caption, ix, count=3, anchor=None):
    path = concept if name=='concept' else root / ('Previews/Nell-'+name+'.png')
    im=ImageReader(str(path))
    iw,ih=im.getSize()
    gap=12
    bw,bh=(w-68-(count-1)*gap)/count,526
    bx,by=34+ix*(bw+gap),96
    c.setFillColor(HexColor('#0D0D10'))
    c.rect(bx,by,bw,bh,fill=1,stroke=0)
    c.saveState()
    clip=c.beginPath()
    clip.rect(bx,by,bw,bh)
    c.clipPath(clip,stroke=0)
    # Anchor is the source landmark from the top left, its desired depth
    # within the crop, and one uniform scale. Preserve the camera's aspect.
    ax,ay,offset,s=anchor or (iw/2,ih/2,bh/2,max(bw/iw,bh/ih))
    x=bx+bw/2-ax*s
    y=by+bh-offset-(ih-ay)*s
    c.drawImage(im,x,y,iw*s,ih*s)
    c.restoreState()
    label(bx,71,caption,'Arial Bold',13,paper)

start(1,'Nell in clay',
      'One pose from Unreal, viewed in Blender with the hair, lashes and jewellery hidden. The plaster has no colour maps or bump detail.')
photo('Front','Front',0)
photo('Clay','Three-quarter view',1)
photo('Profile','Profile',2)
c.showPage()

start(2,'Facial proportions',
      'Both crops use the same eye line and approximate pupil spacing. The drawing supplies about 52 pixels between the pupils.')
photo('concept','Original drawing, enlarged',0,2,(520,131,256,103/52.5))
photo('Portrait','Unreal Engine 5.9  /  Bell Street',1,2,(694,1083,256,103/274))
c.showPage()

start(3,'The cut of the coat',
      'The shoulder pleats and elbow folds follow the arm down to the glove. Both views use the same pose.')
photo('Bodice','Blender  /  Untextured construction',0,2,(720,1370,262,.352))
photo('Studio','Blender  /  Costume and equipment',1,2,(730,968,262,.495))
c.showPage()

start(4,'The standing figure',
      'The crown and front sole set the scale. The foot placement and the drape of the skirt differ from the drawing.')
photo('concept','Original drawing',0,3,(512,23,10,506/1499))
photo('Full','Unreal Engine 5.9  /  Bell Street',1,3,(720,187,10,506/1807))
photo('Studio','Blender  /  Studio lighting',2,3,(720,115,10,506/1980))
c.showPage()
c.save()
