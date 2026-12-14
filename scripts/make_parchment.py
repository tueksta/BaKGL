#!/usr/bin/env python3
"""Build a high-resolution parchment from a BaK screen (8x).

Usage: make_parchment.py [SOURCE.PNG] [OUTPUT_DIR]
  SOURCE.PNG  a 320x200 parchment screen from image_extractor
              (default /tmp/bak-images/OPTIONS2.PNG: least text to fill in)
  OUTPUT_DIR  default ~/BaKGL/data/overrides/parchment
Writes OUTPUT_DIR/parchment_texture_8x.png (full-frame paper, no torn edge,
reusable) and OUTPUT_DIR/parchment_<source>_8x.png (that screen's paper with
its rough torn edge, transparent outside).
Tone: average paper colour = Gui::Color::buttonBackground.
Output is derived from game data: do not distribute it, only this script.
Needs: numpy, opencv-python, Pillow.
"""
import numpy as np, cv2
from PIL import Image
S=8
import sys
import os
src=sys.argv[1] if len(sys.argv)>1 else '/tmp/bak-images/OPTIONS2.PNG'
outdir=os.path.expanduser(sys.argv[2] if len(sys.argv)>2 else '~/BaKGL/data/overrides/parchment')
os.makedirs(outdir,exist_ok=True)
stem=os.path.splitext(os.path.basename(src))[0].lower()
out_tex=os.path.join(outdir,'parchment_texture_8x.png')
out_sheet=os.path.join(outdir,f'parchment_{stem}_8x.png')
print('writing',out_tex,'and',out_sheet)
a=np.array(Image.open(src).convert('RGB'))
H,W=a.shape[:2]
ai=a.astype(np.int32)
parch=[(144,100,52),(148,104,56),(152,108,56),(144,96,52),(156,112,60)]
isP=np.zeros((H,W),bool)
for c in parch: isP|=np.all(ai==c,axis=2)
black=np.all(ai==0,axis=2)
# ---- paper shape (as before)
nonP=(~isP).astype(np.uint8)
n,lab=cv2.connectedComponents(nonP,connectivity=4)
border=set(lab[0,:])|set(lab[-1,:])|set(lab[:,0])|set(lab[:,-1]); border.discard(0)
outside=np.isin(lab,list(border))&(cv2.dilate(black.astype(np.uint8),np.ones((3,3),np.uint8))>0)
paper=(~outside).astype(np.float32)
# smooth field at 8x: soft enough to lose the steps
m=cv2.resize(paper,(W*S,H*S),interpolation=cv2.INTER_LINEAR)
m=cv2.GaussianBlur(m,(0,0),S*1.1)
# rough tear: multi-scale noise added to the field before threshold
rng=np.random.default_rng(7)
def noise(cell,sig):
    g=rng.standard_normal((H*S//cell+2,W*S//cell+2)).astype(np.float32)
    g=cv2.resize(g,(W*S+cell*2,H*S+cell*2),interpolation=cv2.INTER_CUBIC)[:H*S,:W*S]
    return cv2.GaussianBlur(g,(0,0),sig)
rough=0.10*noise(24,4)+0.07*noise(8,1.5)+0.05*noise(3,0.7)
f=m-0.5+rough
alpha=np.clip(f/0.035+0.5,0,1)          # ~1.5px antialias
# the roughness noise can punch tiny holes or islands: keep one clean sheet
holes=(alpha<0.5).astype(np.uint8)
n,lab=cv2.connectedComponents(holes,connectivity=8)
edge=set(lab[0,:])|set(lab[-1,:])|set(lab[:,0])|set(lab[:,-1]); edge.discard(0)
alpha[(holes>0)&~np.isin(lab,list(edge))]=1
n,lab=cv2.connectedComponents((alpha>=0.5).astype(np.uint8),connectivity=8)
if n>2:
    big=1+np.argmax(np.bincount(lab.ravel())[1:])
    alpha[(lab>0)&(lab!=big)]=0
# soft dips inside the sheet (alpha between .5 and 1) would show as dots
near=cv2.dilate((alpha<0.5).astype(np.uint8),np.ones((7,7),np.uint8))>0
alpha[~near]=1
# ---- surface: the original parchment colours, text/vines filled in, upscaled smoothly
hole=cv2.dilate((~isP).astype(np.uint8)*255,np.ones((3,3),np.uint8))
fill=cv2.inpaint(a,hole,4,cv2.INPAINT_TELEA)
up=cv2.resize(fill,(W*S,H*S),interpolation=cv2.INTER_CUBIC).astype(np.float32)
up=cv2.GaussianBlur(up,(0,0),S*0.22)
# remap tones: darkest paper tone = button background (.604,.427,.220)
btn=np.array([.604,.427,.220],np.float32)*255
L=up.mean(2); inner=cv2.resize(isP.astype(np.uint8),(W*S,H*S),interpolation=cv2.INTER_NEAREST)>0
L0=L[inner].mean(); mc=up[inner].mean(0); mL=L[inner].mean()
dev=up-L[...,None]*(mc/mL)[None,None,:]
up=btn[None,None,:]*(L/L0)[...,None]+0.4*(dev-dev[inner].mean(0))
#print('L0',L0,'max ratio',np.percentile(L[inner],98)/L0)
# faint fine grain at 8x so close-ups are not glassy
gr=cv2.GaussianBlur(rng.standard_normal((H*S,W*S)).astype(np.float32),(0,0),0.8); gr/=gr.std()
up*= (1+0.012*gr)[...,None]
up_norim=up.copy()
# edge: slightly darker, browner rim inside the tear (same hue family)
d=cv2.distanceTransform((alpha>0.5).astype(np.uint8),cv2.DIST_L2,5)/S
rim=np.exp(-d/0.9)*(0.55+0.45*np.clip(noise(6,1.5)*0.8+0.5,0,1))
up*= (1-0.32*rim)[...,None]
up[...,2]*= (1-0.15*rim)            # a touch less blue = more 'browned'
tex=np.clip(up_norim,0,255).astype(np.uint8)
Image.fromarray(tex).save(out_tex)
img=np.dstack([np.clip(up,0,255),alpha*255]).astype(np.uint8)   # transparent outside, like the original
Image.fromarray(img).save(out_sheet)
