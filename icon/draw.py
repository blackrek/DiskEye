"""Draw the DiskEye icon as SVG. The iris is a small disk map."""
import math
from pathlib import Path

# Inner ring sectors with their children: share of the circle, colour, [(share of parent, depth)].
SECTORS=[(.34,'#f2994a',[(.55,'#f6b26b',[(.6,'#f9cf9c')]),(.30,'#f6b26b',[])]),
         (.24,'#2bb5a0',[(.7,'#5ccbb9',[(.45,'#9be0d5'),(.3,'#9be0d5')])]),
         (.19,'#2f7fe0',[(.5,'#62a1ee',[]),(.35,'#62a1ee',[(.8,'#a5caf7')])]),
         (.14,'#8b5fd3',[(.8,'#ab8ae2',[(.5,'#cfbcf0')])]),
         (.09,'#d9b43a',[(.6,'#e6cb74',[])])]

def ring(cx,cy,a,b,r0,r1,fill,gap):
    pad=gap/2
    a0,b0=a+pad/r0,b-pad/r0
    a1,b1=a+pad/r1,b-pad/r1
    if b0<=a0:return ''
    p=lambda r,t:f'{cx+r*math.sin(t):.2f} {cy-r*math.cos(t):.2f}'
    big=int(b-a>math.pi)
    return (f'<path fill="{fill}" d="M{p(r1,a1)}A{r1} {r1} 0 {big} 1 {p(r1,b1)}'
            f'L{p(r0,b0)}A{r0} {r0} 0 {big} 0 {p(r0,a0)}Z"/>')

def iris(cx,cy,radii,gap,depth=3):
    out=[]
    def level(items,start,span,k):
        at=start
        for share,colour,*rest in items:
            size=span*share
            out.append(ring(cx,cy,at,at+size,radii[k]+(gap/2 if k else 0),radii[k+1]-gap/2,colour,gap))
            if k+1<depth and rest:level(rest[0],at,size,k+1)
            at+=size
    level(SECTORS,-.35,2*math.pi,0)
    return ''.join(out)

# Rounded square with the proportions of the macOS icon grid: 824 of 1024, radius 185.
SHAPE='M285 100H739C841 100 924 183 924 285V739C924 841 841 924 739 924H285C183 924 100 841 100 739V285C100 183 183 100 285 100Z'
def lens(w,h,cy=512):
    return f'M{512-w} {cy}C{512-w*.56} {cy-h*1.02} {512-w*.3} {cy-h*1.3} 512 {cy-h*1.3}S{512+w*.56} {cy-h*1.02} {512+w} {cy}C{512+w*.56} {cy+h*1.02} {512+w*.3} {cy+h*1.3} 512 {cy+h*1.3}S{512-w*.56} {cy+h*1.02} {512-w} {cy}Z'

def svg(body,defs=''):
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024"><defs>{defs}</defs>{body}</svg>'

DAY='<linearGradient id="d" x1="0" y1="0" x2="0" y2="1"><stop stop-color="#ffffff"/><stop offset="1" stop-color="#dfe8f6"/></linearGradient>'

def pupil(r,glint):
    s=f'<circle cx="512" cy="512" r="{r}" fill="#0d1730"/>'
    return s+(f'<circle cx="{512+r*.36:.0f}" cy="{512-r*.36:.0f}" r="{r*.27:.0f}" fill="#fff"/>' if glint else '')

def eye(w,h,line,radii,gap,hole,depth=3,glint=True):
    """The map fills the eyeball and is cut by the lids."""
    lids=lens(w,h)
    return svg(f'<path d="{SHAPE}" fill="url(#d)"/><clipPath id="c"><path d="{lids}"/></clipPath>'
               f'<g clip-path="url(#c)"><rect width="1024" height="1024" fill="#fff"/>{iris(512,512,radii,gap,depth)}</g>'
               f'<path d="{lids}" fill="none" stroke="#17233f" stroke-width="{line}" stroke-linejoin="round"/>'+pupil(hole,glint),DAY)

# Small sizes keep one or two thick rings: thin sectors blur below 48 px.
DRAWINGS={'eye':eye(362,236,30,[108,184,252,312],10,98),
          'eye-32':eye(382,258,46,[128,232,330],16,112,2),
          'eye-16':eye(382,270,70,[140,330],22,130,1,False)}

def drawing(size):
    """Name of the drawing for an icon of this many pixels."""
    return 'eye' if size>40 else 'eye-32' if size>20 else 'eye-16'

if __name__=='__main__':
    for name,data in DRAWINGS.items():Path(name+'.svg').write_text(data,encoding='utf-8')
