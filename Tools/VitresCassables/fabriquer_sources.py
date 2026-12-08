# CHELLES 3D - fabrique les sons de verre brise et la fissure en etoile (originaux, faits par calcul)
# dans Tools\VitresCassables\Sources (python + numpy + pillow). Deja fait : les fichiers sont sur le PC.
import numpy as np, wave, math, random
from PIL import Image, ImageDraw, ImageFilter
import os, sys
OUT=os.path.join(os.path.dirname(os.path.abspath(__file__)), "Sources") + os.sep
os.makedirs(OUT, exist_ok=True)
# ---------- sons de vitre qui se brise
SR=44100
def son(graine, duree, nom, force=1.0):
    rng=np.random.default_rng(graine)
    n=int(SR*duree); t=np.arange(n)/SR; s=np.zeros(n)
    # choc initial : bruit filtre (aigu) a decroissance rapide
    bruit=rng.standard_normal(n)
    aigu=bruit-np.concatenate([[0],bruit[:-1]])  # passe-haut simple
    s+=aigu*np.exp(-t*28)*0.55*force
    s+=bruit*np.exp(-t*60)*0.25*force
    # eclats : petits tintements aigus
    nb=int(160*force)
    for i in range(nb):
        debut=abs(rng.exponential(0.18))+ (0.0 if i<20 else rng.uniform(0,0.15))
        if debut>duree-0.1: continue
        f=rng.uniform(2800,9500); d=rng.uniform(0.015,0.09); a=rng.uniform(0.05,0.22)*math.exp(-debut*2.2)
        k=int(debut*SR); m=min(n-k,int(d*SR*6))
        tt=np.arange(m)/SR
        env=np.exp(-tt/d)
        s[k:k+m]+=a*env*(np.sin(2*np.pi*f*tt+rng.uniform(0,6))+0.5*np.sin(2*np.pi*f*1.73*tt))
        # petit clic
        s[k:k+min(m,40)]+=rng.standard_normal(min(m,40))*a*0.8
    # fondu
    s*=np.minimum(1,(duree-t)/0.15)
    s/=np.max(np.abs(s))*1.05
    d=(s*32767).astype(np.int16)
    with wave.open(OUT+nom,"wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes(d.tobytes())
son(1,1.4,"S_Vitre_Brisee_1.wav"); son(7,1.6,"S_Vitre_Brisee_2.wav",1.2); son(13,1.2,"S_Vitre_Brisee_3.wav",0.9)
son(21,0.45,"S_Vitre_Fissure.wav",0.25)
# ---------- texture fissure (impact etoile) 512x512, blanc + alpha
random.seed(5); N=512; C=N/2
img=Image.new("RGBA",(N,N),(255,255,255,0)); dr=ImageDraw.Draw(img)
rayons=[]
for i in range(15):
    a=i*2*math.pi/15+random.uniform(-0.15,0.15); L=random.uniform(150,250)
    pts=[(C,C)]; r=0; ang=a
    while r<L:
        r+=random.uniform(12,26); ang+=random.uniform(-0.18,0.18)
        pts.append((C+r*math.cos(ang),C+r*math.sin(ang)))
    rayons.append(pts)
    for j in range(len(pts)-1):
        w=max(1,int(4*(1-j/len(pts)))+1)
        dr.line([pts[j],pts[j+1]],fill=(255,255,255,235),width=w)
# anneaux qui relient les rayons
for anneau in (35,70,115,165):
    for i in range(len(rayons)):
        A=rayons[i]; B=rayons[(i+1)%len(rayons)]
        def p(R,rr):
            for q in R:
                if math.hypot(q[0]-C,q[1]-C)>=rr: return q
            return R[-1]
        if random.random()<0.85:
            pa=p(A,anneau+random.uniform(-8,8)); pb=p(B,anneau+random.uniform(-8,8))
            dr.line([pa,pb],fill=(255,255,255,190),width=2 if anneau<100 else 1)
# trou central blanc opaque
dr.ellipse([C-14,C-14,C+14,C+14],fill=(255,255,255,255))
for k in range(30):
    a=random.uniform(0,6.28); r=random.uniform(14,32)
    dr.line([(C,C),(C+r*math.cos(a),C+r*math.sin(a))],fill=(255,255,255,220),width=2)
img=img.filter(ImageFilter.GaussianBlur(0.6))
img.save(OUT+"T_Vitre_Fissure.png")
print("ok")
