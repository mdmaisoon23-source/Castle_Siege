import sys
from PIL import Image
RES="android/app/src/main/res"
def bgcol():
    s=open(RES+"/values/ic_launcher_background.xml").read().split("#")[-1][:6]
    return tuple(int(s[i:i+2],16) for i in (0,2,4))
BG=bgcol()
def bbox_vs_bg(im):
    im=im.convert("RGB"); w,h=im.size; px=im.load(); x0,y0,x1,y1=w,h,-1,-1
    for y in range(h):
        for x in range(w):
            p=px[x,y]
            if abs(p[0]-BG[0])+abs(p[1]-BG[1])+abs(p[2]-BG[2])>18:
                x0=min(x0,x); x1=max(x1,x); y0=min(y0,y); y1=max(y1,y)
    return (x0,y0,x1+1,y1+1)
def bbox_alpha(im):
    a=im.convert("RGBA").split()[3].point(lambda v:255 if v>40 else 0)
    return a.getbbox()
def pct(bb,base):
    return (bb[2]-bb[0])/base*100.0
for dens,px_size in (("mdpi",48),("xhdpi",96),("xxxhdpi",192)):
    d=RES+"/mipmap-"+dens
    sq=Image.open(d+"/ic_launcher.png"); rn=Image.open(d+"/ic_launcher_round.png")
    fg=Image.open(d+"/ic_launcher_foreground.png")
    fgsize=fg.size[0]
    b_sq=bbox_vs_bg(sq); b_rn=bbox_vs_bg(rn); b_fg=bbox_alpha(fg)
    visible_tile=fgsize*72.0/108.0   # the launcher shows the inner 72dp of the 108dp canvas
    safe=fgsize*66.0/108.0
    print("%-8s tile=%d  square %.1f%%  round %.1f%%  adaptive %.1f%% of visible tile (%.1f%% of 66dp safe width)"
          %(dens,px_size,pct(b_sq,sq.size[0]),pct(b_rn,rn.size[0]),pct(b_fg,visible_tile),pct(b_fg,safe)))
