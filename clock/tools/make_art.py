"""Draws the clock's screen art: two backgrounds, the prayer names in calligraphy and the icons.
Needs Python packages numpy, cairocffi, shapely, fonttools and uharfbuzz, and the Aref Ruqaa Bold font.
Run: FONT=aref-ruqaa-arabic-700-normal.woff python tools/make_art.py components/ui/assets"""
import sys, math, os, subprocess, json, zlib
import numpy as np, cairocffi as cairo
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'art'))
from shape import C0, offset, poly; from girih import *; from text_ar import outline
from shapely.geometry import Polygon, LineString; from shapely import affinity
OUT=sys.argv[1]; W,H=800,480
LAP,LAP2,GOLD,IVO=(0.066,0.137,0.267),(0.114,0.227,0.4),(0.851,0.698,0.373),(0.965,0.925,0.831)
def surf(w=W,h=H): s=cairo.ImageSurface(cairo.FORMAT_ARGB32,w,h); return s,cairo.Context(s)
def path(c,g):
    for q in (g.geoms if hasattr(g,'geoms') else [g]):
        if q.geom_type=='LineString': xy=list(q.coords); c.move_to(*xy[0]); [c.line_to(*p) for p in xy[1:]]; continue
        for r in [q.exterior]+list(q.interiors): xy=list(r.coords); c.move_to(*xy[0]); [c.line_to(*p) for p in xy[1:]]; c.close_path()
def arch(cx,half,top,bottom,ky=1.0,grow=0):
    """keel arch in screen pixels: apex at top, feet at bottom"""
    s=half/75; ap=212.2; g=Polygon(poly(offset(C0,-grow/s) if grow else C0,-90,60)); g=affinity.translate(g,0,-ap); g=affinity.scale(g,s,-s*ky,origin=(0,0)); g=affinity.translate(g,cx,top)
    from shapely.geometry import box
    return g.intersection(box(-999,-999,1999,bottom))
def lattice(cx,cy,edge,rings=3):
    L=[]
    for k,Q in tiling_4_6_12(edge,cx,cy,rings): L+=pic(Q,63,4) if k=='12' else pic(Q,63)
    return L
def glow(c,cx,cy,r,rgb,a):
    g=cairo.RadialGradient(cx,cy,0,cx,cy,r); g.add_color_stop_rgba(0,*rgb,a); g.add_color_stop_rgba(1,*rgb,0); c.set_source(g); c.paint()
def base(c,top=(0.075,0.157,0.302),bot=(0.045,0.098,0.196)):
    g=cairo.LinearGradient(0,0,0,H); g.add_color_stop_rgb(0,*top); g.add_color_stop_rgb(1,*bot); c.set_source(g); c.paint()
def rgb565(s,name):
    a=np.frombuffer(s.get_data(),np.uint8).reshape(s.get_height(),-1,4)[:,:s.get_width(),:3].astype(np.float32)
    B=np.array([[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]],np.float32)/16-0.47; h,w=a.shape[:2]; d=np.tile(B,(h//4+1,w//4+1))[:h,:w]  # ordered dither hides banding
    b=np.clip(np.round(a[...,0]/255*31+d),0,31).astype(np.uint16); g=np.clip(np.round(a[...,1]/255*63+d),0,63).astype(np.uint16); r=np.clip(np.round(a[...,2]/255*31+d),0,31).astype(np.uint16)
    open(f'{OUT}/{name}.z','wb').write(zlib.compress((r<<11|g<<5|b).astype('<u2').tobytes(),9)); BGS.append(name)
def a8(s,name):
    a=np.frombuffer(s.get_data(),np.uint8).reshape(s.get_height(),-1,4)[:,:s.get_width(),3]; a.tofile(f'{OUT}/{name}.bin'); ITEMS.append((name,a.shape[1],a.shape[0],'LV_COLOR_FORMAT_A8',a.shape[1]))
ITEMS=[]; BGS=[]
# ---- home
CARD=[(16+i*128.4,122) for i in range(6)]; CT,CB=334,472; NX,NHALF,NT,NB=656,127,12,322
s,c=surf(); base(c); glow(c,NX,120,330,GOLD,0.10)
c.save(); c.set_line_width(1.1); [path(c,l) for l in lattice(250,150,27,4)]; c.set_source_rgba(*GOLD,0.085); c.stroke(); c.restore()
n=arch(NX,NHALF,NT,NB); path(c,n); g=cairo.LinearGradient(0,NT,0,NB); g.add_color_stop_rgba(0,*LAP2,0.95); g.add_color_stop_rgba(1,0.07,0.15,0.29,0.95); c.set_source(g); c.fill()
c.save(); path(c,arch(NX,NHALF-9,NT+13,NB-9)); c.clip(); c.set_line_width(1.2); [path(c,l) for l in lattice(NX,NT+74,13.5,3)]; g=cairo.LinearGradient(0,NT,0,NT+150); g.add_color_stop_rgba(0,*GOLD,0.62); g.add_color_stop_rgba(.55,*GOLD,0.22); g.add_color_stop_rgba(1,*GOLD,0); c.set_source(g); c.stroke(); c.restore()
c.set_line_join(cairo.LINE_JOIN_MITER)
for d,w_,al in ((0,2.4,1),(8,1.1,.75)): path(c,arch(NX,NHALF-d,NT+d*1.45,NB-d)); c.set_line_width(w_); c.set_source_rgba(*GOLD,al); c.stroke()
for x,w_ in CARD:
    q=arch(x+w_/2,w_/2,CT,CB,0.62); path(c,q); c.set_source_rgba(0.145,0.271,0.459,0.80); c.fill(); path(c,arch(x+w_/2,w_/2-1,CT+1,CB-1,0.62)); c.set_line_width(1.2); c.set_source_rgba(*GOLD,0.50); c.stroke()
rgb565(s,'bg_home')
# ---- azan
s,c=surf(); base(c,(0.06,0.13,0.26),(0.035,0.078,0.16)); glow(c,400,205,430,GOLD,0.22)
c.save(); path(c,arch(400,262,14,470)); c.clip(); c.set_line_width(1.6); [path(c,l) for l in lattice(400,196,38,2)]; g=cairo.RadialGradient(400,196,60,400,196,320); g.add_color_stop_rgba(0,*GOLD,0.10); g.add_color_stop_rgba(.4,*GOLD,0.30); g.add_color_stop_rgba(1,*GOLD,0.04); c.set_source(g); c.stroke(); c.restore()
for d,w_,al in ((0,3,1),(10,1.2,.7)): path(c,arch(400,262-d,14+d*1.45,500)); c.set_line_width(w_); c.set_source_rgba(*GOLD,al); c.stroke()
rgb565(s,'bg_azan')
# ---- plain page background (menu)
s,c=surf(); base(c,(0.071,0.149,0.29),(0.047,0.102,0.204)); c.set_line_width(1.1); [path(c,l) for l in lattice(690,90,34,3)]; g=cairo.LinearGradient(300,480,800,0); g.add_color_stop_rgba(0,*GOLD,0); g.add_color_stop_rgba(1,*GOLD,0.13); c.set_source(g); c.stroke(); rgb565(s,'bg_page')
# ---- highlight for the next prayer
s,c=surf(122,CB-CT); path(c,arch(61,61,0,CB-CT,0.62)); c.set_source_rgba(1,1,1,1); c.fill(); a8(s,'arch_card')
# ---- prayer names
F=os.environ.get('FONT','aref-ruqaa-arabic-700-normal.woff')
AR=dict(fajr='الفجر',sunrise='الشروق',dhuhr='الظهر',asr='العصر',maghrib='المغرب',isha='العشاء')
def word(txt,name,size,maxw):
    g,_=outline(txt,F,20,steps=10); k=size/20; g=affinity.scale(g,k,-k,origin=(0,0)); b=g.bounds; q=min(1,maxw/(b[2]-b[0])); g=affinity.scale(g,q,q,origin=(0,0)); b=g.bounds; w_,h_=math.ceil(b[2]-b[0])+4,math.ceil(b[3]-b[1])+4
    s,c=surf(w_,h_); path(c,affinity.translate(g,2-b[0],2-b[1])); c.set_fill_rule(cairo.FILL_RULE_WINDING); c.set_source_rgba(1,1,1,1); c.fill(); a8(s,name)
for k,t in AR.items(): word(t,f'ar_{k}_l',118,380); word(t,f'ar_{k}_m',62,170); word(t,f'ar_{k}_s',27,86)
word('السلام عليكم','ar_salam',56,200)
# ---- icons
IC=dict(gear='<path d="M4 7h8.500M17.500 7H20M4 17h2.500M11.500 17H20"/><circle cx="15" cy="7" r="2.500"/><circle cx="9" cy="17" r="2.500"/>',
 lamp='<path d="M9 17.500h6M10 21h4M8.500 14.500a6 6 0 1 1 7 0l-.5 3h-6z"/>',back='<path d="M14.500 5.500 8 12l6.500 6.500"/>',play='<path d="M8 5.500v13l10.500-6.500z" fill="#fff"/>',stop='<rect x="6.500" y="6.500" width="11" height="11" rx="1.500" fill="#fff"/>',down='<path d="M12 4v11M7.500 11 12 15.500 16.500 11M5 20h14"/>',tick='<path d="M5 12.500 10 17.500 19.500 7"/>',
 belloff='<path d="M6 16.500V11c0-1 .3-2 .7-2.800M9.500 5.500A6 6 0 0 1 18 11v4M4 3l16 18M15 18.500H4.500l1.500-2"/>',wifioff='<path d="M4 4l16 16M12 19.500h.010M8.500 15.800a5 5 0 0 1 5.200-1.200M5.300 12.300a9.500 9.500 0 0 1 3.500-2.200M2.500 8.800a13.500 13.500 0 0 1 3.500-2.300M11 6a13.500 13.500 0 0 1 10.500 2.800M15.500 10.500a9.500 9.500 0 0 1 3.200 1.800"/>',
 alarm='<circle cx="12" cy="13" r="7.500"/><path d="M12 9v4l2.500 2M4 5.500 6.500 3M20 5.500 17.500 3"/>',sound='<path d="M4 9.500v5h3.500l5 4v-13l-5 4zM16 9a4.500 4.500 0 0 1 0 6M18.500 6.500a8 8 0 0 1 0 11"/>',note='<path d="M9 18V6l10-2.500v12"/><circle cx="6.500" cy="18" r="2.500"/><circle cx="16.500" cy="15.500" r="2.500"/>',
 sun='<circle cx="12" cy="12" r="4"/><path d="M12 3v2.500M12 18.500V21M3 12h2.500M18.500 12H21M5.600 5.600l1.800 1.800M16.600 16.600l1.800 1.800M5.600 18.400l1.800-1.800M16.600 7.400l1.800-1.800"/>',phone='<rect x="7" y="3" width="10" height="18" rx="2.200"/><path d="M11 18h2"/>',bell='<path d="M6 16.500V11a6 6 0 0 1 12 0v5.500l1.500 2h-15zM10 21h4"/>',chip='<rect x="7" y="7" width="10" height="10" rx="1.500"/><path d="M10 7V4M14 7V4M10 20v-3M14 20v-3M7 10H4M7 14H4M20 10h-3M20 14h-3"/>',trash='<path d="M5 7h14M10 7V4.500h4V7M7 7l1 13h8l1-13"/>')
for k,v in IC.items():
    for px in ((44,) if k in ('note','sound','sun','phone','bell','chip') else (30,)):
        svg=f'<svg xmlns="http://www.w3.org/2000/svg" width="{px}" height="{px}" viewBox="0 0 24 24" fill="none" stroke="#fff" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round">{v}</svg>'
        png=subprocess.run(['rsvg-convert','-w',str(px),'-h',str(px)],input=svg.encode(),capture_output=True,check=True).stdout; import io; s=cairo.ImageSurface.create_from_png(io.BytesIO(png)); a8(s,f'ic_{k}')
with open(f'{OUT}/ui_assets.h','w') as f:
    f.write('// Made by tools/make_art.py\n#pragma once\n#include "lvgl.h"\n'+''.join(f'extern const lv_image_dsc_t {n};\n' for n,*_ in ITEMS)+'// backgrounds, 800 x 480 RGB565, squeezed with zlib\n'+''.join(f'extern const uint8_t ui_{n}_data[], ui_{n}_end[];\n' for n in BGS))
with open(f'{OUT}/ui_assets.c','w') as f:
    f.write('// Made by tools/make_art.py. The pictures are pulled in from the .bin files next to this one.\n#include "ui_assets.h"\n#ifdef ESP_PLATFORM\n#define SEC ".rodata.ui_assets"\n#else\n#define SEC ".rodata"\n#endif\n#define PIC(n, w_, h_, fmt, stride_) \\\n    __asm__(".pushsection " SEC ", \\"a\\"\\n.balign 4\\nui_" #n "_data:\\n.incbin \\"" ASSET_DIR "/" #n ".bin\\"\\nui_" #n "_end:\\n.balign 4\\n.popsection"); \\\n    extern const uint8_t ui_##n##_data[]; \\\n    const lv_image_dsc_t n = { .header = { .magic = LV_IMAGE_HEADER_MAGIC, .cf = fmt, .w = w_, .h = h_, .stride = stride_ }, .data_size = (stride_) * (h_), .data = ui_##n##_data };\n'+''.join(f'PIC({n}, {w}, {h}, {cf}, {st})\n' for n,w,h,cf,st in ITEMS)+'#define RAW(n) __asm__(".pushsection " SEC ", \\"a\\"\\n.global ui_" #n "_data\\n.global ui_" #n "_end\\n.balign 4\\nui_" #n "_data:\\n.incbin \\"" ASSET_DIR "/" #n ".z\\"\\nui_" #n "_end:\\n.byte 0\\n.balign 4\\n.popsection");\n'+''.join(f'RAW({n})\n' for n in BGS))
print(len(ITEMS),'pictures',sum(os.path.getsize(f'{OUT}/{n}.bin') for n,*_ in ITEMS)//1024,'KB, backgrounds',sum(os.path.getsize(f'{OUT}/{n}.z') for n in BGS)//1024,'KB')
