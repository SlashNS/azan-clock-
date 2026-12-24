"""All outlines of the clock, exact arcs. x right, z up (body axes). One family with the same normal angles, so blends stay tangent."""
import math
from arch import arch, offset, poly
from shapely.geometry import Polygon, Point, box, LineString
from shapely.ops import unary_union
R=math.radians
C0=arch(75,124,66,46,150,26,48)
P1=46.0; T2=math.degrees(C0[1]['t1']); P3=48.0
def fam(a,zs,ap,r2r1=None,r1=None):
    """arch with the same joint angles: half width a, spring zs, apex height ap. r1 given, solve r2,r3"""
    c=lambda t:math.cos(R(t)); s=lambda t:math.sin(R(t))
    # x: a = r1(1-c1)+r2(c1-c2)+r3(c3-c2) ; z: ap-zs = r1 s1 + r2(s2-s1)+r3(s2-s3)
    A1,A2=c(P1)-c(T2), c(P3)-c(T2); B1,B2=s(T2)-s(P1), s(T2)-s(P3)
    X=a-r1*(1-c(P1)); Z=ap-zs-r1*s(P1); D=A1*B2-A2*B1
    r2=(X*B2-A2*Z)/D; r3=(A1*Z-B1*X)/D
    c1=(a-r1,zs); c2=(c1[0]+(r1-r2)*c(P1), c1[1]+(r1-r2)*s(P1)); q=(c2[0]+r2*c(T2),c2[1]+r2*s(T2)); c3=(q[0]+r3*c(T2),q[1]+r3*s(T2))
    segs=[]
    for ce,r,t0,t1 in ((c1,r1,0,R(P1)),(c2,r2,R(P1),R(T2)),(c3,-r3,R(T2),R(P3))):
        f=lambda t:(ce[0]+r*math.cos(t),ce[1]+r*math.sin(t)); segs.append(dict(c=ce,r=r,t0=t0,t1=t1,p0=f(t0),pm=f((t0+t1)/2),p1=f(t1)))
    return segs,(r1,r2,r3)
def blend(A,B,k):
    o=[]
    for a,b in zip(A,B):
        c=tuple(a['c'][i]+(b['c'][i]-a['c'][i])*k for i in (0,1)); r=a['r']+(b['r']-a['r'])*k; o.append(dict(c=c,r=r,t0=a['t0'],t1=a['t1']))
    o[-1]['t1']=math.acos(-o[-1]['c'][0]/o[-1]['r'])
    for q in o:
        f=lambda t:(q['c'][0]+q['r']*math.cos(t),q['c'][1]+q['r']*math.sin(t)); q['p0']=f(q['t0']); q['pm']=f((q['t0']+q['t1'])/2); q['p1']=f(q['t1'])
    return o
def shift(segs,dz):
    o=[]
    for s in segs:
        t=dict(s); t['c']=(s['c'][0],s['c'][1]+dz)
        for k in('p0','pm','p1'): t[k]=(s[k][0],s[k][1]+dz)
        o.append(t)
    return o
def closed(segs,zb,rc,n=40):
    """polygon with rounded bottom corners"""
    p=Polygon(poly(segs,zb,n))
    if rc:
        a=segs[0]['p0'][0]; k=[]
        sq=unary_union([box(-a,zb,-a+rc,zb+rc),box(a-rc,zb,a,zb+rc)]); ci=unary_union([Point(-a+rc,zb+rc).buffer(rc,64),Point(a-rc,zb+rc).buffer(rc,64)])
        p=p.difference(sq).union(ci.intersection(p))
    return p
if __name__=='__main__':
    print('T2',T2,'C0 r',[round(s['r'],2) for s in C0])
    for ap,r1 in ((188,56),(188,58),(186,56),(186,60),(184,58)):
        s,r=fam(62.8,124,ap,r1=r1); print(ap,r1,[round(v,1) for v in r],'apex',s[-1]['p1'])
