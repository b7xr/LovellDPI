# LovellDPI logo: dark rounded "L" with a red-to-amber rim light, on a black tile.
import sys
from PIL import Image, ImageDraw, ImageFilter, ImageChops
out=sys.argv[1]

def lerp(a,b,t): return tuple(int(a[i]+(b[i]-a[i])*t) for i in range(len(a)))
RED=(255,40,36); AMBER=(255,176,48)

def render(size, rim_px=None, tile=True):
    S=max(512,min(2048,size*8)) if size<=64 else min(2048,size*2)
    k=S/1000.0
    def r(v): return int(round(v*k))
    img=Image.new('RGBA',(S,S),(0,0,0,0))
    # tile
    tmask=Image.new('L',(S,S),0)
    ImageDraw.Draw(tmask).rounded_rectangle([0,0,S-1,S-1],radius=r(225),fill=255)
    if tile:
        bg=Image.new('RGBA',(S,S),(6,6,6,255))
        glow=Image.new('L',(S,S),0)
        ImageDraw.Draw(glow).ellipse([r(150),r(120),r(850),r(820)],fill=40)
        glow=glow.filter(ImageFilter.GaussianBlur(r(160)))
        bg=Image.composite(Image.new('RGBA',(S,S),(34,30,28,255)),bg,glow)
        img.paste(bg,(0,0),tmask)
    # L mask: vertical bar + foot + concave inner fillet
    L=Image.new('L',(S,S),0);d=ImageDraw.Draw(L)
    x0,x1,y0,y1=250,455,195,790
    fx1,fy0=760,600
    R=r(70)
    d.rounded_rectangle([r(x0),r(y0),r(x1),r(y1)],radius=R,fill=255)
    d.rounded_rectangle([r(x0),r(fy0),r(fx1),r(y1)],radius=R,fill=255)
    fr=r(55)
    d.rectangle([r(x1),r(fy0)-fr,r(x1)+fr,r(fy0)],fill=255)
    d.ellipse([r(x1),r(fy0)-2*fr,r(x1)+2*fr,r(fy0)],fill=0)
    # horizontal colour ramp
    row=Image.new('RGBA',(256,1))
    for x in range(256):
        t=min(1,max(0,(x/256-0.25)/0.55));row.putpixel((x,0),lerp(RED,AMBER,t)+(255,))
    ramp=row.resize((S,S),Image.BILINEAR)
    # amber orb peeking behind the bar
    # dark sphere behind the bar, lit by an amber crescent on its right
    disc=Image.new('L',(S,S),0);ImageDraw.Draw(disc).ellipse([r(470),r(380),r(760),r(670)],fill=255)
    img.paste(Image.new('RGBA',(S,S),(12,10,9,255)),(0,0),disc)
    sh=Image.new('L',(S,S),0);ImageDraw.Draw(sh).ellipse([r(440),r(375),r(735),r(670)],fill=255)
    cres=ImageChops.subtract(disc,sh).filter(ImageFilter.GaussianBlur(r(7)))
    img.alpha_composite(Image.composite(Image.new('RGBA',(S,S),AMBER+(255,)),Image.new('RGBA',(S,S),(0,0,0,0)),cres))
    cg=cres.filter(ImageFilter.GaussianBlur(r(40))).point(lambda v:min(255,int(v*1.5)))
    img.alpha_composite(Image.composite(Image.new('RGBA',(S,S),AMBER+(255,)),Image.new('RGBA',(S,S),(0,0,0,0)),cg))
    # reflection under the foot
    refl=Image.new('L',(S,S),0)
    ImageDraw.Draw(refl).rounded_rectangle([r(260),r(805),r(760),r(840)],radius=r(18),fill=110)
    refl=refl.filter(ImageFilter.GaussianBlur(r(22)))
    img.alpha_composite(Image.composite(ramp,Image.new('RGBA',(S,S),(0,0,0,0)),refl))
    # outer glow of the rim
    rimw=int(max(r(7),(rim_px or 1.4)*S/size))
    er=L.filter(ImageFilter.GaussianBlur(rimw)).point(lambda v:255 if v>=250 else 0)
    rim=ImageChops.subtract(L,er)
    halo=rim.filter(ImageFilter.GaussianBlur(r(28))).point(lambda v:min(255,int(v*1.5)))
    img.alpha_composite(Image.composite(ramp,Image.new('RGBA',(S,S),(0,0,0,0)),halo))
    # body: dark vertical gradient
    col=Image.new('RGBA',(1,256))
    for y in range(256): col.putpixel((0,y),lerp((30,28,28),(8,8,8),y/256)+(255,))
    body=col.resize((S,S),Image.BILINEAR)
    # inner shading near the rim picks up the colour
    inner=ImageChops.subtract(L,L.filter(ImageFilter.GaussianBlur(r(40))).point(lambda v:255 if v>=250 else 0)).filter(ImageFilter.GaussianBlur(r(14)))
    body=Image.composite(Image.blend(body,ramp,0.18),body,inner.point(lambda v:int(v*0.6)))
    img.paste(body,(0,0),L)
    # crisp rim
    rimc=rim.filter(ImageFilter.GaussianBlur(max(1,rimw//4)))
    img.alpha_composite(Image.composite(ramp,Image.new('RGBA',(S,S),(0,0,0,0)),rimc))
    if tile:
        a=ImageChops.multiply(img.getchannel('A'),tmask);img.putalpha(a)
    return img.resize((size,size),Image.LANCZOS)

big=render(1024)
big.save(out+'/Lovell.png')
sizes=[16,20,24,32,40,48,64,96,128,256]
icons=[]
for s in sizes:
    rim=2 if s<=24 else 2 if s<=48 else None
    icons.append(render(s,rim_px=rim))
icons[-1].save(out+'/panel.ico',format='ICO',sizes=[(s,s) for s in sizes],append_images=icons[:-1])
# Contact sheet to check small sizes
sheet=Image.new('RGBA',(sum(sizes)+10*len(sizes)+10,276),(240,240,240,255))
x=10
for im in icons: sheet.alpha_composite(im,(x,10));x+=im.size[0]+10
sheet.save(out+'/sheet.png')
