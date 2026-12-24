# Draws the logo and writes the icons of the phone app and of the PC program. Run: python logo/make_logo.py (needs Pillow and numpy)
from PIL import Image, ImageDraw, ImageFilter, ImageChops
import numpy as np
N=1024
def mir(p): return [(100-x,y) for x,y in p][::-1]
def poly(ps,s=N):
    m=Image.new('L',(s*2,s*2)); d=ImageDraw.Draw(m)
    for p in ps: d.polygon([(x/100*s*2,y/100*s*2) for x,y in p],fill=255)
    return m.resize((s,s),Image.LANCZOS)
def grad(c0,c1,y0=0,y1=100,s=N,diag=0):
    y,x=np.mgrid[0:s,0:s]/s*100; t=np.clip(((y+diag*x)-y0)/(y1-y0),0,1)[...,None]; return Image.fromarray((np.array(c0)*(1-t)+np.array(c1)*t).astype('uint8'),'RGB')
def bg(s=N):
    im=grad((58,66,78),(13,16,20)); n=np.random.RandomState(4).randn(s,1)*0+0; a=np.array(im).astype(float)
    r=np.random.RandomState(7).randn(s,s); 
    k=np.ones(61)/61; r=np.apply_along_axis(lambda v:np.convolve(v,k,'same'),1,r)*60; a+=r[...,None]; return Image.fromarray(np.clip(a,0,255).astype('uint8'))
def metal(im,ps,c0,c1,edge=(255,255,255),y0=5,y1=95):
    m=poly(ps); sh=m.filter(ImageFilter.GaussianBlur(14)); sh=ImageChops.offset(sh,0,16); im.paste((0,0,0),(0,0),sh.point(lambda v:int(v*.75)))
    im.paste(grad(c0,c1,y0,y1),(0,0),m)
    hi=ImageChops.subtract(m,ImageChops.offset(m,0,7)); im.paste(edge,(0,0),hi.point(lambda v:int(v*.75))); lo=ImageChops.subtract(m,ImageChops.offset(m,0,-7)); im.paste((0,0,0),(0,0),lo.point(lambda v:int(v*.45)))
def glow(im,ps,c,r,a): 
    m=poly(ps).filter(ImageFilter.GaussianBlur(r)); im.paste(c,(0,0),m.point(lambda v:int(min(255,v*a))))
# geometry in a 100x100 field; left half only, the right half is its mirror. Every blade: outer facet, inner facet
BL=[dict(o=[(7,13),(50,86),(50,77.5),(18.2,21)], i=[(7,13),(27.5,23.5),(50,63.5),(50,77.5),(18.2,21)]),
    dict(o=[(24.5,13),(50,58),(50,51.5),(31.2,18.6)], i=[(24.5,13),(36,19),(50,43.5),(50,51.5),(31.2,18.6)]),
    dict(o=[(38,13),(50,34),(50,29),(41.6,14.8)], i=[(38,13),(46.2,17.2),(50,23.8),(50,29),(41.6,14.8)])]
def icon(red=2, sc=1.0, body=None):
    im=body or bg(); T=lambda ps:[(50+(x-50)*sc,50+(y-49.5)*sc) for x,y in ps]
    for n,b in enumerate(BL):
        o,i=T(b['o']),T(b['i']); allp=[o,i,mir(o),mir(i)]; hot=n==red
        if hot: glow(im,allp,(255,64,26),62,1.5); glow(im,allp,(255,90,50),20,.55)
        m=poly(allp); sh=ImageChops.offset(m.filter(ImageFilter.GaussianBlur(12)),0,14); im.paste((0,0,0),(0,0),sh.point(lambda v:int(v*.8)))
        y0,y1=min(y for _,y in o+i),max(y for _,y in o+i)
        A=((255,150,112),(236,58,28)) if hot else ((252,253,255),(168,180,196)); B=((238,84,48),(166,26,12)) if hot else ((176,187,202),(84,95,111))
        im.paste(grad(*A,y0,y1),(0,0),poly([i,mir(i)])); im.paste(grad(*B,y0,y1),(0,0),poly([o,mir(o)]))
        hi=ImageChops.subtract(m,ImageChops.offset(m,0,5)); im.paste((255,235,225) if hot else (255,255,255),(0,0),hi.point(lambda v:int(v*.8)))
    return im

if __name__=='__main__':
    here=__import__('os').path.dirname(__import__('os').path.abspath(__file__)); root=here+'/..'
    full=icon(); m=Image.new('L',(N,N)); ImageDraw.Draw(m).rounded_rectangle((0,0,N-1,N-1),224,fill=255); pic=full.convert('RGBA'); pic.putalpha(m); pic.resize((512,512),Image.LANCZOS).save(here+'/valkyr.png',optimize=True)
    # Android: metal behind, blades in front, inside the circle that every launcher shows
    back=bg(); back.resize((432,432),Image.LANCZOS).save(root+'/phone/res/drawable-nodpi/icon_bg.webp',quality=88)
    a=np.array(icon(sc=.55,body=Image.new('RGB',(N,N),(0,0,0)))).astype(float); b=np.array(icon(sc=.55,body=Image.new('RGB',(N,N),(255,255,255)))).astype(float)       # the same drawing on black and on white gives the exact see-through picture
    al=np.clip(255-(b-a).mean(axis=2),0,255); c=np.where(al[...,None]>0,a*255/np.maximum(al[...,None],1),0); Image.fromarray(np.dstack([np.clip(c,0,255),al]).astype('uint8'),'RGBA').resize((432,432),Image.LANCZOS).save(root+'/phone/res/drawable-nodpi/icon_fg.webp',quality=94)
    sizes=[16,20,24,32,40,48,64,128,256]; ims=[]
    for s in sizes:
        q=pic if s>=48 else None
        if q is None: q=icon(sc=1.06).convert('RGBA'); q.putalpha(m)
        ims.append(q.resize((s,s),Image.LANCZOS))
    ims[-1].save(root+'/pc/src/app.ico',sizes=[(s,s) for s in sizes],append_images=ims[:-1])
