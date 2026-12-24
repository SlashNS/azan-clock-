import uharfbuzz as hb, glob
from fontTools.ttLib import TTFont
from fontTools.pens.recordingPen import DecomposingRecordingPen
from shapely.geometry import Polygon
from shapely.ops import unary_union
import io
def load(path):
    f=TTFont(path); f.flavor=None; b=io.BytesIO(); f.save(b); return f,b.getvalue()
def outline(text,path,size,direction='rtl',script='Arab',lang='ar',features=None,steps=10):
    f,data=load(path); face=hb.Face(data); font=hb.Font(face); buf=hb.Buffer(); buf.add_str(text); buf.direction=direction; buf.script=script; buf.language=lang
    hb.shape(font,buf,features or {}); gs=f.getGlyphSet(); order=f.getGlyphOrder(); up=face.upem; k=size/up; x=0;y=0; polys=[]
    for i,p in zip(buf.glyph_infos,buf.glyph_positions):
        pen=DecomposingRecordingPen(gs); gs[order[i.codepoint]].draw(pen); ox=x+p.x_offset; oy=y+p.y_offset; cs=[];cur=[]
        for op,a in pen.value:
            if op=='moveTo': cur=[a[0]]
            elif op=='lineTo': cur.append(a[0])
            elif op=='qCurveTo':
                pts=list(a)
                if pts[-1] is None:   # contour with no on-curve point
                    pts=pts[:-1]; st=((pts[-1][0]+pts[0][0])/2,(pts[-1][1]+pts[0][1])/2); cur=[st]; pts=pts+[st]
                p0=cur[-1]
                for n,c in enumerate(pts[:-1]):
                    e=pts[-1] if n==len(pts)-2 else ((c[0]+pts[n+1][0])/2,(c[1]+pts[n+1][1])/2)
                    for s in range(1,steps+1):
                        t=s/steps; cur.append(((1-t)**2*p0[0]+2*t*(1-t)*c[0]+t*t*e[0],(1-t)**2*p0[1]+2*t*(1-t)*c[1]+t*t*e[1]))
                    p0=e
            elif op=='curveTo':
                p0=cur[-1]; c1,c2,e=a
                for s in range(1,steps+1):
                    t=s/steps; cur.append(tuple((1-t)**3*p0[m]+3*t*(1-t)**2*c1[m]+3*t*t*(1-t)*c2[m]+t**3*e[m] for m in (0,1)))
            elif op in('closePath','endPath'):
                if len(cur)>2: cs.append(cur)
                cur=[]
        # non-zero fill: union of positively and subtraction of negatively wound contours
        area=lambda c:sum(c[j][0]*c[(j+1)%len(c)][1]-c[(j+1)%len(c)][0]*c[j][1] for j in range(len(c)))/2
        if cs:
            big=max(cs,key=lambda c:abs(area(c))); sg=1 if area(big)>0 else -1
            pos=unary_union([Polygon([((q[0]+ox)*k,(q[1]+oy)*k) for q in c]).buffer(0) for c in cs if area(c)*sg>0]); neg=[Polygon([((q[0]+ox)*k,(q[1]+oy)*k) for q in c]).buffer(0) for c in cs if area(c)*sg<0]
            polys.append(pos.difference(unary_union(neg)) if neg else pos)
        x+=p.x_advance; y+=p.y_advance
    return unary_union(polys), x*k
