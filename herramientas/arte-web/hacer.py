# render en Chrome -> trama de serigrafia con tintas planas
import sys,io,numpy as np
from PIL import Image,ImageFilter
from playwright.sync_api import sync_playwright
P={'hero':(1920,1200,1),'mic':(960,1060,1),'teclas':(960,1060,1),'faders':(640,800,1),'perilla':(640,800,1),'onda':(640,800,1),'pads':(640,800,1)}
h=lambda s:np.array([int(s[i:i+2],16) for i in(0,2,4)],float)
T={'hero':['0a0a0c','4a5fd0','8fa2ff','f0813f','ffc7b0'],'mic':['14060b','a3203c','ef5a6f','ffd3c4'],'teclas':['0b1030','2f55c8','8fc2f2','f6f1dc'],
'faders':['170d22','6b3fa0','c79bff','f3e6ff'],'perilla':['1a0f05','b5501a','f79a3c','ffe6b8'],'onda':['06181c','0f7288','62c8cf','e9f7e0'],'pads':['101408','5f7a1c','cdf58c','fbffe6']}
B=np.array([[0]]);
for _ in range(3):B=np.block([[4*B,4*B+2],[4*B+3,4*B+1]])
B=(B+.5)/64
sel=sys.argv[1:] or P
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='C:/Program Files/Google/Chrome/Application/chrome.exe',args=['--use-angle=d3d11','--ignore-gpu-blocklist'])
  for n in sel:
    w,hh,k=P[n];pg=b.new_page(viewport={'width':w,'height':hh},device_scale_factor=1);pg.on('console',lambda m:print(m.text[:200]));pg.on('pageerror',lambda e:print('ERR',n,e))
    pg.goto('http://localhost:8799/escena.html?s='+n);pg.wait_for_function("document.title=='ok'",timeout=15000)
    im=Image.open(io.BytesIO(pg.screenshot())).convert('L');im.save(n+'_gris.png');pg.close()
    g=np.asarray(im,float)/255
    rng=np.random.default_rng(3);tr=np.tile(B,(hh//8+1,w//8+1))[:hh,:w]
    nz=np.asarray(Image.fromarray((rng.random((hh,w))*255).astype('uint8')).filter(ImageFilter.GaussianBlur(.6)),float)/255;nz=(nz-.5)*1.6+.5
    t=.45*tr+.55*nz
    I=np.array([h(c) for c in T[n]]);m=len(I)-1
    v=np.clip((g-.03)/.9,0,1)**.85*m
    a=np.clip(np.floor(v+t),0,m).astype(int)
    o=I[a]
    Image.fromarray(o.clip(0,255).astype('uint8')).resize((int(w*k),int(hh*k)),Image.NEAREST if k==1 else Image.LANCZOS).save(n+'.png')
  b.close()
