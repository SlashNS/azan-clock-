import math, numpy as np
from shapely.geometry import LineString, Polygon, Point, MultiPolygon, MultiLineString
from shapely.ops import unary_union, linemerge
from shapely import affinity
def reg(n,cx,cy,edge,rot):
    R=edge/(2*math.sin(math.pi/n)); return [(cx+R*math.cos(rot+2*math.pi*i/n), cy+R*math.sin(rot+2*math.pi*i/n)) for i in range(n)]
def pic(P,theta,k=1):
    """Hankin rays from each edge midpoint at contact angle theta; joined to the k-th neighbour's ray (k=1 plain star, k>1 deeper star)"""
    n=len(P); M=[((P[i][0]+P[(i+1)%n][0])/2,(P[i][1]+P[(i+1)%n][1])/2) for i in range(n)]
    out=[]; th=math.radians(theta)
    def ray(i,s):
        a,b=P[i],P[(i+1)%n]; e=math.atan2(b[1]-a[1],b[0]-a[0]); d=e+(th if s>0 else math.pi-th); return M[i],(math.cos(d),math.sin(d))
    for i in range(n):
        p,u=ray(i,1); q,v=ray((i+k)%n,-1)
        D=u[0]*(-v[1])+v[0]*u[1]
        if abs(D)<1e-9: continue
        t=((q[0]-p[0])*(-v[1])+v[0]*(q[1]-p[1]))/D
        X=(p[0]+t*u[0],p[1]+t*u[1]); out+= [LineString([p,X]),LineString([X,q])]
    return out
def tiling_3_12(edge,cx,cy,rings=2,rot=0):
    D=edge/math.tan(math.pi/12); S=[]
    for i in range(-rings,rings+1):
        for j in range(-rings,rings+1):
            x=cx+D*(i+j/2); y=cy+D*j*math.sqrt(3)/2; S.append(('12',reg(12,x,y,edge,math.pi/12)))
            for s in (1,-1):
                # triangle centres
                tx=x+D/2; ty=y+s*D/(2*math.sqrt(3)); S.append(('3',reg(3,tx,ty,edge,math.pi/2 if s>0 else -math.pi/2)))
    return S
def tiling_4_8(edge,cx,cy,rings=3,star_center=True):
    D=edge*(1+math.sqrt(2)); S=[]
    for i in range(-rings,rings+1):
        for j in range(-rings,rings+1):
            S.append(('8',reg(8,cx+D*i,cy+D*j,edge,math.pi/8))); S.append(('4',reg(4,cx+D*(i+.5),cy+D*(j+.5),edge,0)))
    return S
def tiling_4_6_12(edge,cx,cy,rings=2):
    D=edge*(3+math.sqrt(3)); S=[]
    for i in range(-rings,rings+1):
        for j in range(-rings,rings+1):
            x=cx+D*(i+j/2); y=cy+D*j*math.sqrt(3)/2; S.append(('12',reg(12,x,y,edge,math.pi/12)))
            for k in range(3):
                a=k*math.pi/3; S.append(('4',reg(4,x+D/2*math.cos(a),y+D/2*math.sin(a),edge,a+math.pi/4)))
            for s in (1,-1): S.append(('6',reg(6,x+D/2,y+s*D/(2*math.sqrt(3)),edge,math.pi/2)))
    return S
def lattice(lines,w): return unary_union([l.buffer(w/2,cap_style=1,join_style=1,quad_segs=6) for l in lines])
