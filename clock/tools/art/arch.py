"""Keel (mihrab) arch made of tangent arcs. Angles are of the outward normal, degrees from +x."""
import math
def arch(a, zs, r1, p1, r2, xq=0, p3=0):
    """half arch from (a,zs) to apex on x=0. returns list of arcs (p0, pm, p1, centre, r, a0, a1) for the right side"""
    d=math.radians; segs=[]
    c1=(a-r1, zs)
    def pt(c,r,t): return (c[0]+r*math.cos(t), c[1]+r*math.sin(t))
    segs.append((c1,r1,0.0,d(p1)))
    c2=(c1[0]+(r1-r2)*math.cos(d(p1)), c1[1]+(r1-r2)*math.sin(d(p1)))
    if xq:
        t2=math.acos((xq-c2[0])/r2); segs.append((c2,r2,d(p1),t2)); q=pt(c2,r2,t2)
        # reverse (keel) arc from x=xq to the apex, where the normal has turned back to p3
        r3=xq/(math.cos(d(p3))-math.cos(t2)); c3=(q[0]+r3*math.cos(t2), q[1]+r3*math.sin(t2))
        segs.append((c3,-r3,t2,d(p3)))
    else:
        t=math.acos(-c2[0]/r2); segs.append((c2,r2,d(p1),t))
    out=[]
    for c,r,t0,t1 in segs: out.append(dict(c=c,r=r,t0=t0,t1=t1,p0=pt(c,r,t0),pm=pt(c,r,(t0+t1)/2),p1=pt(c,r,t1)))
    return out
def offset(segs, d):
    """inward offset by d (exact for arcs); re-trims the crown to x=0"""
    o=[]
    for s in segs:
        r=s['r']-d; c=s['c']; t0,t1=s['t0'],s['t1']
        o.append(dict(c=c,r=r,t0=t0,t1=t1))
    s=o[-1]; c,r=s['c'],s['r']
    k=-c[0]/r; t=math.acos(max(-1,min(1,k))); s['t1']=t
    P=lambda c,r,t:(c[0]+r*math.cos(t), c[1]+r*math.sin(t))
    for s in o: s['p0']=P(s['c'],s['r'],s['t0']); s['pm']=P(s['c'],s['r'],(s['t0']+s['t1'])/2); s['p1']=P(s['c'],s['r'],s['t1'])
    return o
def poly(segs, z0, n=40):
    R=[]
    for s in segs:
        for i in range(n+1):
            t=s['t0']+(s['t1']-s['t0'])*i/n; R.append((s['c'][0]+s['r']*math.cos(t), s['c'][1]+s['r']*math.sin(t)))
    L=[(-x,z) for x,z in reversed(R)]
    x0=R[0][0]
    return [(-x0,z0),(x0,z0)]+R+L[1:]
if __name__=='__main__':
    import matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
    C=[(75,118,60,42,170),(75,114,66,46,150,26,48),(75,112,72,44,190,30,46),(75,118,62,46,130,22,42),(75,110,75,50,160,24,45)]
    f,ax=plt.subplots(1,5,figsize=(20,6.5))
    for A,p in zip(ax,C):
        s=arch(*p); q=poly(s,0); A.fill([x for x,_ in q],[z for _,z in q],color='#ece3d0',ec='#444')
        for d,c in ((10,'#1f3d5c'),(24,'#b8924a')):
            q=poly(offset(s,d),10 if d==10 else 106); A.plot([x for x,_ in q]+[q[0][0]],[z for _,z in q]+[q[0][1]],color=c)
        A.add_patch(plt.Circle((0,146),36.5,fill=False)); A.add_patch(plt.Rectangle((-50.5,31),101,60,fill=False))
        ap=s[-1]; slope=90-math.degrees(ap['t1']); A.set_title(f"{p}\napex z={ap['p1'][1]:.1f} slope {90-math.degrees(ap['t1']):.0f} -> from horiz {90-math.degrees(ap['t1']):.0f}",fontsize=8); A.set_aspect('equal')
    plt.tight_layout(); plt.savefig('arch.png',dpi=70)
