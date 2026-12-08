import sys
sys.path.insert(0,'/mnt/project-files/LOGOS')
from logo import logo
from PIL import Image, ImageDraw, ImageFont
import numpy as np
K=4096/1932
src,dst=sys.argv[1],sys.argv[2]
im=Image.open(src).convert('RGB'); a=np.array(im).astype(int)
def box(x0,y0,x1,y1): return int(x0*K),int(y0*K),int(x1*K),int(y1*K)
FONT="/usr/share/fonts/opentype/inter/InterDisplay-Bold.otf"
def texte(t,w,h,couleur=(255,255,255)):
    f=ImageFont.truetype(FONT,400)
    bb=f.getbbox(t); t_im=Image.new('RGBA',(bb[2]-bb[0]+20,bb[3]-bb[1]+20),(0,0,0,0))
    ImageDraw.Draw(t_im).text((10-bb[0],10-bb[1]),t,font=f,fill=couleur+(255,))
    r=min(w/t_im.width,h/t_im.height)
    return t_im.resize((int(t_im.width*r),int(t_im.height*r)),Image.LANCZOS)
def coller(img,petit,cx,cy):
    img.paste(petit,(int(cx-petit.width/2),int(cy-petit.height/2)),petit)
# 1) Razor (2 textes blancs sur noir) -> noir
for b in [box(780,1090,1480,1290), box(620,1640,1310,1820)]:
    x0,y0,x1,y1=b; z=a[y0:y1,x0:x1]; m=z.min(axis=2)>60; z[m]=[0,0,0]
# 2) AIR : on recopie une rangee de la bande prise au-dessus du texte (la bande est droite a cet endroit)
for (x0,x1) in [(190,350),(470,620)]:
    X0,X1=int(x0*K),int(x1*K); ref=a[int(240*K),X0:X1].copy()
    for y in range(int(262*K),int(640*K)):
        a[y,X0:X1]=ref
# 3) pastille ronde -> gris clair uni avec bord
cx,cy,r=1378*K,556*K,180*K
yy,xx=np.mgrid[0:a.shape[0],0:a.shape[1]]
disque=(xx-cx)**2+(yy-cy)**2<r**2
a[disque]=[214,214,214]
img=Image.fromarray(a.clip(0,255).astype(np.uint8))
# textes CHELLES 3D
t=texte('CHELLES 3D',int(660*K),int(150*K)).rotate(180,expand=True); coller(img,t,1130*K,1190*K)
t=texte('CHELLES 3D',int(640*K),int(140*K)); coller(img,t,965*K,1730*K)
# C3D sur les bandes (sens de AIR : lu de bas en haut / de haut en bas)
for (x,y,rot) in [(262,447,-90),(545,452,90)]:
    t=texte('C3D',int(330*K),int(85*K)).rotate(rot,expand=True).transpose(Image.FLIP_LEFT_RIGHT); coller(img,t,x*K,y*K)
# logo C3D dans la pastille
lg=logo(int(260*K)).rotate(90,expand=True); coller(img,lg,cx,cy)
img.save(dst,quality=95)
img.resize((966,966)).save('/tmp/trot/apercu_decals.jpg')
