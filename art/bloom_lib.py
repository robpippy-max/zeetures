"""The desert bloom's plants (weather stage 2; owner, 2026-11-27: "the rest
of weather, stage 2"): after torrential rain (or, less, showers) the dry
open floors bloom by season: spring wildflowers, summer barrel cacti with
fruit, autumn mushrooms (some toxic). Our own drawing, no game pixels: the
approved mock-up recipes (tools/mockups/weather: shade.py, props.py,
growth.py) gathered here, each plant drawn at every stage of its growth.

    python3 bloom.py OUT_DIR

writes OUT_DIR/zbwf.png (wildflowers: 6 clumps x 6 stages), zbms.png
(mushrooms: 4 good clusters then 2 toxic x 6 stages) and zbcf.png (barrel
cacti: 4 x 6 stages, the last with its fruit, then each without its fruit
once eaten), frames stacked top to bottom (openc2e-frames); bloom.cos and
Weather's bloom use them.
"""
import math, random
import numpy as np
from PIL import Image, PngImagePlugin

# ---- shading (shade.py) ----
# shaded primitives on a supersampled float canvas (light from upper left)
L=np.array([-0.55,-0.65,0.52]); L=L/np.linalg.norm(L)
BOUNCE=np.array([214,170,110],float)  # warm light off the sand
RIM=np.array([200,220,255],float)
def light_col(N,base,light,dark,spec,Lvec=None):
    Lv=L if Lvec is None else Lvec
    lam=np.clip(N@Lv,0,1)
    t=0.18+0.82*lam**0.9
    col=np.where(t[...,None]<0.62, dark+(base-dark)*(t[...,None]/0.62), base+(light-base)*((t[...,None]-0.62)/0.38))
    bounce=np.clip(N[...,1],0,1)**1.5*0.30   # faces turned down catch the sand's light
    col=col+(BOUNCE-col)*bounce[...,None]*0.55
    rim=np.clip(1-N[...,2],0,1)**3*np.clip(N[...,0],0,1)*0.45  # cool rim on the right edge
    col=col+(RIM-col)*rim[...,None]
    R=2*N[...,2:3]*N-np.array([0,0,1.0]); sp=np.clip(-(R@Lv),0,1)**20*spec*255
    return col+sp[...,None]
class Canvas:
    def __init__(s,w,h,SS=4):
        s.SS=SS; s.W=w*SS; s.H=h*SS; s.rgb=np.zeros((s.H,s.W,3)); s.a=np.zeros((s.H,s.W)); s.w=w; s.h=h
        yy,xx=np.mgrid[0:s.H,0:s.W]; s.xx=xx+0.5; s.yy=yy+0.5
    def _paint(s,mask,col,alpha=1.0):
        m=mask*alpha
        s.rgb=s.rgb*(1-m[...,None])+col*m[...,None]; s.a=np.maximum(s.a,m) if alpha>=1 else s.a+(1-s.a)*m
    def shadow(s,cx,cy,rx,ry,k=0.45):
        S=s.SS; d=((s.xx-cx*S)/(rx*S))**2+((s.yy-cy*S)/(ry*S))**2
        m=np.clip(1-d,0,1)**1.5*k
        s.rgb=s.rgb*(1-m[...,None]); s.a=s.a+(1-s.a)*m
    def ellipsoid(s,cx,cy,rx,ry,base,light=None,dark=None,spec=0.25,texture=0.0,seed=0,clip=None,flat=0.0,ribs=0):
        S=s.SS; X=(s.xx-cx*S)/(rx*S); Y=(s.yy-cy*S)/(ry*S); d=X*X+Y*Y
        inside=d<1
        if clip is not None: inside&=clip(X,Y)
        Z=np.sqrt(np.clip(1-d,0,1))*(1-flat)+flat
        N=np.dstack([X,Y,Z]); N/=np.linalg.norm(N,axis=2)[...,None]+1e-9
        base=np.array(base,float); light=np.array(light if light else [min(255,c*1.45+26) for c in base],float); dark=np.array(dark if dark else [c*0.30 for c in base],float)
        lam=np.clip((N@L),0,1); t=0.18+0.82*lam
        col=light_col(N,base,light,dark,spec)
        if ribs: col=col*(t*0+1)[...,None]*(0.72+0.28*np.cos(np.arcsin(np.clip(X/np.sqrt(np.clip(1-Y*Y,1e-6,1)),-1,1))*ribs)**2)[...,None]
        if texture:
            rng=np.random.default_rng(abs(int(seed))); n=rng.normal(0,1,(s.H//S+2,s.W//S+2))
            n=np.kron(n,np.ones((S,S)))[:s.H,:s.W]; col=col*(1+texture*n[...,None])
        edge=np.clip((1-d)*rx*S/2,0,1)  # soft edge
        s._paint(np.where(inside,edge,0),np.clip(col,0,255))
    def cylinder(s,x0,y0,x1,y1,r,base,light=None,dark=None,texture=0.0,seed=0,ribs=0):
        S=s.SS; dx=(x1-x0)*S; dy=(y1-y0)*S; Ln=math.hypot(dx,dy)+1e-9; ux,uy=dx/Ln,dy/Ln
        px=s.xx-x0*S; py=s.yy-y0*S; along=px*ux+py*uy; across=(-px*uy+py*ux)/(r*S)
        inside=(along>=0)&(along<=Ln)&(np.abs(across)<1)
        Z=np.sqrt(np.clip(1-across**2,0,1)); N=np.dstack([across*-uy,across*ux,Z])
        base=np.array(base,float); light=np.array(light if light else [min(255,c*1.4+22) for c in base],float); dark=np.array(dark if dark else [c*0.30 for c in base],float)
        col=light_col(N,base,light,dark,0.15)
        if ribs: col=col*(0.75+0.25*np.cos(across*math.pi*ribs/2)**2)[...,None]
        if texture:
            rng=np.random.default_rng(abs(int(seed))); n=rng.normal(0,1,(s.H//S+2,s.W//S+2)); n=np.kron(n,np.ones((S,S)))[:s.H,:s.W]; col=col*(1+texture*n[...,None])
        s._paint(inside.astype(float),np.clip(col,0,255))
    def ground(s,base_y,height,k=0.45):
        S=s.SS; f=np.clip((s.yy-(base_y-height)*S)/(height*S),0,1)**2*k
        s.rgb=s.rgb*(1-f[...,None])
    def cast(s,cx,cy,rx,ry,k=0.5,lean=0.35):
        S=s.SS; X=(s.xx-cx*S-(cy*S-s.yy)*lean)/(rx*S); Y=(s.yy-cy*S)/(ry*S); d=X*X+Y*Y
        m=np.clip(1-d,0,1)**1.3*k*(s.yy<=cy*S+ry*S)
        s.rgb=s.rgb*(1-m[...,None]); s.a=s.a+(1-s.a)*m
    def image(s):
        arr=np.dstack([s.rgb,s.a*255]).clip(0,255).astype(np.uint8)
        return Image.fromarray(arr,'RGBA').resize((s.w,s.h),Image.LANCZOS)

def darken(c,cx,cy,rx,ry,k):
    """a soft shadow thrown on what is already painted (not adding alpha)"""
    S=c.SS; d=((c.xx-cx*S)/(rx*S))**2+((c.yy-cy*S)/(ry*S))**2
    m=np.clip(1-d,0,1)**1.2*k*(c.a>0)
    c.rgb=c.rgb*(1-m[...,None])

# ---- leaves and curves (props.py) ----
def leaf(c,x,y,ang,L,W,col,seed):
    # a long leaf: two shaded halves along a midrib
    dx,dy=math.cos(ang),math.sin(ang)
    for k in range(6):
        t=k/5; cx=x+dx*L*t; cy=y+dy*L*t; wv=W*math.sin(math.pi*min(0.999,max(0.05,t)))
        c.ellipsoid(cx,cy,max(0.7,wv),max(0.7,wv*0.7),col,spec=0.25,texture=0.05,seed=seed+k,flat=0.2)
    c.cylinder(x,y,x+dx*L*0.95,y+dy*L*0.95,0.22,tuple(min(255,int(v*1.3)) for v in col))

def _bezier(p0,p1,p2,n=8):
    return [((1-t)**2*p0[0]+2*(1-t)*t*p1[0]+t*t*p2[0],(1-t)**2*p0[1]+2*(1-t)*t*p1[1]+t*t*p2[1]) for t in [i/n for i in range(n+1)]]

# ---- the plants (growth.py) ----
# Plants that grow, for the desert bloom: drawn at any stage t (0 to 1) of
# their growth, from the same choices at every stage, so a run of stages is
# one plant coming up. Shading as in props (light from the upper left).

def _ease(a, b, t):
    """0 before a, 1 after b, smooth between"""
    if t <= a: return 0.0
    if t >= b: return 1.0
    u = (t - a) / (b - a); return u * u * (3 - 2 * u)

def wildflowers_at(seed, t, w=56, h=44):
    """stems rise and lengthen first, leaves unfurl, then the buds swell and
    the flowers open"""
    r = random.Random(seed)
    leaves = []
    for k in range(9):
        leaves.append((r.uniform(6, w - 6), r.choice([-1, 1]) * r.uniform(0.45, 1.1) - math.pi / 2, r.uniform(7, 12), r.uniform(1.4, 2.0),
                       (58 + r.randint(0, 20), 112 + r.randint(0, 24), 46), seed * 10 + k, r.uniform(0.0, 0.25)))
    stems = []
    for k in range(7):
        x = r.uniform(10, w - 10); length = r.uniform(16, 28); lean = r.uniform(-0.55, 0.55); jig = r.uniform(-3, 3)
        g = (54 + r.randint(0, 10), 104 + r.randint(0, 14), 42)
        nod = lean * 1.4 + r.uniform(-0.3, 0.3); kind = r.choice(['poppy', 'daisy', 'bell', 'poppy'])
        col = r.choice([(206, 44, 32), (226, 100, 24), (214, 56, 80)])
        stems.append((x, length, lean, jig, g, nod, kind, col, r.uniform(0.0, 0.2)))
    c = Canvas(w, h)
    grow = _ease(0.0, 0.45, t)
    if grow > 0.08:
        c.cast(w / 2 + 3, h - 2, w * 0.44 * grow, 3.0, 0.55); c.shadow(w / 2, h - 2, w * 0.42 * grow, 2.4, 0.45)
    # leaves unfurl: from folded up along the shoot to their own angle and length
    for x, ang, L, Wd, col, sd, delay in leaves:
        u = _ease(0.12 + delay, 0.55 + delay, t)
        if u <= 0: continue
        a = -math.pi / 2 + (ang + math.pi / 2) * u
        leaf(c, x, h - 2, a, L * (0.3 + 0.7 * u), Wd * (0.45 + 0.55 * u), col, sd)
    heads = []
    for x, length, lean, jig, g, nod, kind, col, delay in stems:
        s = _ease(0.0 + delay, 0.5 + delay, t)          # the stem rises and lengthens
        if s <= 0: continue
        L = length * (0.12 + 0.88 * s); ln = lean * (0.3 + 0.7 * s)   # it straightens up, then leans as it gets heavy
        tipx = min(w - 6, max(6, x + math.sin(ln) * L)); tipy = h - 2 - math.cos(ln) * L
        mid = (x + math.sin(ln * 0.3) * L * 0.5 + jig * s, h - 2 - L * 0.55)
        pts = _bezier((x, h - 2), mid, (tipx, tipy))
        for (ax, ay), (bx, by) in zip(pts, pts[1:]):
            c.cylinder(ax, ay, bx, by, 0.6 + 0.35 * s, g, texture=0.04, seed=int(ax * 7))
        bud = _ease(0.42 + delay, 0.7 + delay, t)       # the bud swells
        opn = _ease(0.68 + delay * 0.5, 0.98, t)         # and opens
        nd = nod * opn
        heads.append((tipx + math.sin(nd) * 1.5 * opn, tipy + 1.0 * opn, kind, nd, col, bud, opn, g))
    heads.sort(key=lambda h_: h_[1])
    for x, y, kind, nod, col, bud, opn, g in heads:
        if bud <= 0: continue
        if opn <= 0.05:
            # a closed bud: green, the petals' colour showing at the tip as it fills
            rb = 0.6 + 1.6 * bud
            c.ellipsoid(x, y - rb * 0.4, rb * 0.75, rb, g, spec=0.3, texture=0.04, seed=3)
            if kind != 'bell' and bud > 0.5:
                tip = (238, 234, 226) if kind == 'daisy' else col
                c.ellipsoid(x, y - rb * 1.0, rb * 0.45, rb * 0.45, tip, spec=0.3)
            continue
        darken(c, x + 1.5, y + 3.5, 4.5 * opn, 2.6 * opn, 0.4)
        o = opn
        if kind == 'poppy':
            sx = math.sin(nod)
            for a in range(5):
                ang = a * 72 * math.pi / 180 - 0.3
                c.ellipsoid(x + math.cos(ang) * 2.2 * o + sx * 0.6, y + math.sin(ang) * 1.5 * o - 0.4, 1.4 + 1.5 * o, 1.4 + 1.0 * o, col, spec=0.35, texture=0.05, seed=a)
            c.ellipsoid(x + sx * 1.2, y + 0.1, 2.0 * o, 1.5 * o, tuple(int(v * 0.35) for v in col), spec=0.0, flat=0.7)
            if o > 0.5: c.ellipsoid(x + sx * 1.4, y - 0.2, 0.9, 0.8, (26, 20, 22), spec=0.6)
            c.ellipsoid(x - 0.4 - sx * 0.8, y + 1.8 * o, 1.6 + 1.4 * o, 0.8 + 0.6 * o, col, light=tuple(min(255, int(v * 1.6) + 30) for v in col), spec=0.5, clip=lambda X, Y: Y > -0.2)
        elif kind == 'daisy':
            sq = 1 - abs(math.sin(nod)) * 0.5
            for a in range(10):
                ang = a * 36 * math.pi / 180; px = x + math.cos(ang) * 2.8 * sq * o; py = y + math.sin(ang) * 2.2 * o
                c.ellipsoid(px, py, (1.6 * sq + 0.3) * (0.5 + 0.5 * o), 1.1, (238, 234, 226), light=(255, 255, 255), dark=(150, 150, 168), spec=0.2)
            c.ellipsoid(x + math.sin(nod) * 0.8, y, 1.0 + 0.6 * o, 0.9 + 0.5 * o, (226, 168, 28), spec=0.45, texture=0.15, seed=7)
        else:
            bx = x + math.sin(nod) * 2.0; by = y + 2.0 * o
            c.ellipsoid(bx, by, 1.4 + 0.7 * o, 2.0 + 1.0 * o, (110, 84, 190), spec=0.45, texture=0.04, seed=9)
            if o > 0.4: c.ellipsoid(bx + math.sin(nod) * 0.6, by + 2.6 * o, 1.7 * o, 0.8 * o, (46, 30, 90), flat=0.6, spec=0.0)
    c.ground(h - 2, 12, 0.35)
    return c.image()

def mushrooms_at(seed, t, toxic=False, w=38, h=32):
    """each mushroom in turn pushes up out of the ground: the cap breaks
    through, the stalk lengthens under it, then the cap opens out"""
    r = random.Random(seed)
    shrooms = [(10, 0.8), (20, 1.12), (30, 0.74)]
    order = [0, 1, 2]; r.shuffle(order)
    starts = {order[0]: 0.0, order[1]: 0.28 + r.uniform(-0.05, 0.05), order[2]: 0.52 + r.uniform(-0.05, 0.05)}
    capcols = [(176, 34, 30) if toxic else (122 + r.randint(0, 26), 78, 44) for _ in shrooms]
    spots = [[(r.uniform(-2.7, -0.45), r.uniform(0.3, 0.85)) for _ in range(6)] for _ in shrooms]
    c = Canvas(w, h)
    base = h - 2
    vis = [max(0.0, min(1.0, (t - starts[i]) / 0.48)) for i in range(3)]
    spread = max(vis)
    if spread > 0:
        c.cast(w / 2 + 3, base, w * 0.44 * (0.3 + 0.7 * spread), 3.0, 0.6 * spread); c.shadow(w / 2, base, w * 0.42 * (0.3 + 0.7 * spread), 2.4, 0.5 * spread)
    for i, (x, sc) in enumerate(shrooms):
        u = vis[i]
        if u <= 0: continue
        sh_full = 9.5 * sc; cw_full = 7.4 * sc
        emerge = _ease(0.0, 0.3, u)        # the cap breaking through the soil
        lift = _ease(0.25, 0.7, u)         # the stalk lengthening under it
        opn = _ease(0.62, 1.0, u)          # the cap opening out
        cw = cw_full * (0.5 + 0.5 * opn); cry = cw * (0.82 + 0.22 * (1 - opn)) * (0.6 + 0.4 * emerge)   # a round button, then a cap
        stalk = sh_full * lift
        capy = base - stalk + (1 - emerge) * cry * 0.9   # below ground at first, only its top showing
        # the soil it pushes up: a little crumbled mound
        if emerge < 1 or lift < 0.4:
            k = 1 - lift
            c.ellipsoid(x, base, cw_full * 0.8, 2.2 * k + 0.6, (150, 120, 80), light=(200, 170, 120), dark=(84, 64, 40), texture=0.15, seed=i + 40, flat=0.4, clip=lambda X, Y: Y < 0)
        if stalk > 0.5:
            c.cylinder(x, base, x, capy + 1, 2.0 * sc * (0.7 + 0.3 * lift), (232, 222, 200), texture=0.07, seed=int(x))
            darken(c, x + 0.6, capy + 2.2 * sc, 2.6 * sc, 2.4 * sc, 0.6 * opn + 0.2)
        if opn > 0.3:
            c.ellipsoid(x, capy + 0.8, cw * 0.96, 1.7 * sc * opn, (84, 60, 46), flat=0.15, spec=0.0)
            for g_ in range(-5, 6):
                gx = x + g_ * cw * 0.17; c.cylinder(gx, capy + 0.4, x + g_ * cw * 0.05, capy + 1.5 * sc * opn, 0.18, (140, 112, 88))
        clipy = (base - capy) / max(0.1, cry)       # nothing of the cap below the ground line
        cut = min(0.04 + 0.96 * (1 - opn), 1.0)
        c.ellipsoid(x, capy, cw, cry, capcols[i], spec=0.55, texture=0.08, seed=int(x) + 5,
                    clip=lambda X, Y, cut=cut, clipy=clipy: (Y < cut) & (Y < clipy))
        if opn > 0.3:
            c.ellipsoid(x, capy + 0.2, cw, 0.9 * sc * opn, tuple(int(v * 0.55) for v in capcols[i]), flat=0.6, spec=0.0)
        if toxic and emerge > 0.5:
            for a, rr in spots[i]:
                sy = capy + math.sin(a) * cry * rr
                if sy < base - 0.5:
                    c.ellipsoid(x + math.cos(a) * cw * rr, sy, 0.95 * sc * (0.5 + 0.5 * opn), 0.75 * sc * (0.5 + 0.5 * opn), (246, 240, 228), spec=0.3, flat=0.45)
    c.ground(base, 9, 0.4)
    return c.image()

# ---------------------------------------------------------------- more kinds
FLOWER_KINDS = {
    # kind: (stem height range, stem count range, colours)
    'poppy':  ((16, 26), (4, 7), [(206, 44, 32), (226, 100, 24), (214, 56, 80), (236, 226, 214)]),
    'daisy':  ((12, 20), (5, 8), [(238, 234, 226), (246, 206, 60), (232, 150, 190)]),
    'aster':  ((14, 22), (5, 8), [(176, 136, 222), (140, 104, 206), (214, 140, 214)]),
    'bell':   ((16, 24), (4, 6), [(110, 84, 190), (84, 110, 204), (236, 236, 244)]),
    'tulip':  ((14, 22), (3, 5), [(208, 36, 44), (244, 200, 44), (206, 52, 140), (246, 140, 44)]),
    'star':   ((8, 14),  (6, 9), [(250, 222, 70), (244, 244, 236), (250, 170, 60)]),
    'spike':  ((26, 36), (3, 5), [(120, 90, 210), (214, 96, 170), (90, 120, 220), (236, 230, 240)]),
    'umbel':  ((18, 28), (3, 5), [(242, 238, 226), (238, 196, 206), (246, 214, 92)]),
    'thistle': ((20, 30), (2, 4), [(170, 70, 190), (196, 90, 170)]),
}

def flowers_at(seed, t, w=64, h=52):
    """a clump of one or two kinds of wildflower, grown to stage t: stems
    rise and lengthen, leaves unfurl, buds swell, the flowers open (a spike
    opens from its foot up)"""
    r = random.Random(seed * 7919)
    allk = list(FLOWER_KINDS); kinds = [allk[seed % len(allk)]]   # every kind turns up across the clumps
    if r.random() < 0.35: kinds.append(r.choice([k for k in allk if k != kinds[0]]))
    c = Canvas(w, h); base = h - 2
    grow = _ease(0.0, 0.45, t)
    if grow > 0.08:
        c.cast(w / 2 + 3, base, w * 0.42 * grow, 3.0, 0.5); c.shadow(w / 2, base, w * 0.40 * grow, 2.4, 0.42)
    leaves = [(r.uniform(6, w - 6), r.choice([-1, 1]) * r.uniform(0.45, 1.1) - math.pi / 2, r.uniform(6, 12), r.uniform(1.2, 2.0),
               (52 + r.randint(0, 24), 104 + r.randint(0, 30), 42 + r.randint(0, 10)), seed * 13 + k, r.uniform(0, 0.25)) for k in range(r.randint(6, 11))]
    for x, ang, L, Wd, col, sd, delay in leaves:
        u = _ease(0.12 + delay, 0.55 + delay, t)
        if u <= 0: continue
        leaf(c, x, base, -math.pi / 2 + (ang + math.pi / 2) * u, L * (0.3 + 0.7 * u), Wd * (0.45 + 0.55 * u), col, sd)
    stems = []
    for kind in kinds:
        (h0, h1), (n0, n1), cols = FLOWER_KINDS[kind]
        col = r.choice(cols)
        for k in range(r.randint(n0, n1) // len(kinds) + 1):
            stems.append((kind, r.uniform(8, w - 8), r.uniform(h0, h1), r.uniform(-0.45, 0.45), r.uniform(-3, 3),
                          (50 + r.randint(0, 14), 98 + r.randint(0, 18), 40), col, r.uniform(0, 0.2), r.random()))
    heads = []
    for kind, x, length, lean, jig, g, col, delay, rnd in stems:
        s = _ease(delay, 0.5 + delay, t)
        if s <= 0: continue
        L = min(length, h - 8) * (0.12 + 0.88 * s); ln = lean * (0.3 + 0.7 * s)
        if kind in ('spike', 'tulip', 'thistle'): ln *= 0.4   # these stand up straighter
        tipx = min(w - 5, max(5, x + math.sin(ln) * L)); tipy = base - math.cos(ln) * L
        pts = _bezier((x, base), (x + math.sin(ln * 0.3) * L * 0.5 + jig * s, base - L * 0.55), (tipx, tipy))
        for (ax, ay), (bx, by) in zip(pts, pts[1:]):
            c.cylinder(ax, ay, bx, by, 0.55 + 0.35 * s, g, texture=0.04, seed=int(ax * 7))
        bud = _ease(0.42 + delay, 0.7 + delay, t); opn = _ease(0.66 + delay * 0.5, 0.98, t)
        heads.append((tipy, kind, tipx, col, bud, opn, g, ln, rnd, pts))
    heads.sort(key=lambda h_: h_[0])
    for y, kind, x, col, bud, opn, g, ln, rnd, pts in heads:
        if bud <= 0: continue
        lit = tuple(min(255, int(v * 1.35) + 24) for v in col)
        if kind == 'spike':
            # florets up the top of the stem, opening from the foot upwards
            n = 9
            for i in range(n):
                fy = y + i * 2.1; fx = x + math.sin(ln) * (i * 2.1)
                oi = _ease(i / n * 0.6, i / n * 0.6 + 0.4, opn)
                rad = 0.6 + 0.6 * bud + 0.9 * oi
                cc = col if oi > 0.2 else g
                c.ellipsoid(fx - 1.2, fy, rad, rad * 0.8, cc, spec=0.3, texture=0.05, seed=i)
                c.ellipsoid(fx + 1.2, fy + 1, rad, rad * 0.8, cc, spec=0.3, texture=0.05, seed=i + 20)
            continue
        if opn <= 0.05:
            rb = 0.6 + 1.6 * bud
            c.ellipsoid(x, y - rb * 0.4, rb * 0.75, rb, g, spec=0.3, texture=0.04, seed=3)
            if bud > 0.5 and kind != 'umbel':
                c.ellipsoid(x, y - rb, rb * 0.45, rb * 0.45, col, spec=0.3)
            continue
        o = opn
        darken(c, x + 1.5, y + 3.5, 4.5 * o, 2.6 * o, 0.35)
        if kind == 'poppy':
            for a in range(5):
                ang = a * 72 * math.pi / 180 - 0.3
                c.ellipsoid(x + math.cos(ang) * 2.2 * o, y + math.sin(ang) * 1.5 * o - 0.4, 1.4 + 1.5 * o, 1.4 + 1.0 * o, col, spec=0.35, texture=0.05, seed=a)
            c.ellipsoid(x, y + 0.1, 2.0 * o, 1.5 * o, tuple(int(v * 0.35) for v in col), spec=0.0, flat=0.7)
            if o > 0.5: c.ellipsoid(x, y - 0.2, 0.9, 0.8, (26, 20, 22), spec=0.6)
        elif kind in ('daisy', 'aster'):
            n = 12 if kind == 'daisy' else 18; pr = 2.8 if kind == 'daisy' else 2.4
            for a in range(n):
                ang = a * 2 * math.pi / n
                c.ellipsoid(x + math.cos(ang) * pr * o, y + math.sin(ang) * pr * 0.75 * o, (1.4 if kind == 'daisy' else 1.0) * (0.5 + 0.5 * o), 0.8, col,
                            light=lit, dark=tuple(int(v * 0.55) for v in col), spec=0.2)
            c.ellipsoid(x, y, 1.0 + 0.6 * o, 0.9 + 0.5 * o, (226, 168, 28) if col[2] > 150 or kind == 'aster' else (150, 96, 30), spec=0.45, texture=0.15, seed=7)
        elif kind == 'bell':
            for k_ in (-1, 1):
                bx = x + k_ * 2.0 * o; by = y + 1.5 + 2.0 * o
                c.cylinder(x, y, bx, by - 1.5, 0.3, g)
                c.ellipsoid(bx, by, 1.3 + 0.7 * o, 1.9 + 1.0 * o, col, spec=0.45, texture=0.04, seed=9 + k_)
                if o > 0.4: c.ellipsoid(bx, by + 2.4 * o, 1.6 * o, 0.7 * o, tuple(int(v * 0.4) for v in col), flat=0.6, spec=0.0)
        elif kind == 'tulip':
            hgt = 2.4 + 2.2 * o
            c.ellipsoid(x, y - hgt * 0.5, 1.8 + 0.6 * o, hgt, tuple(int(v * 0.7) for v in col), spec=0.3, seed=5)   # the back petal
            for k_ in (-1, 1):
                c.ellipsoid(x + k_ * 1.3 * (0.5 + o), y - hgt * 0.45, 1.5 + 0.4 * o, hgt * 0.95, col, spec=0.5, texture=0.04, seed=6 + k_)
            if o > 0.6: c.ellipsoid(x, y - hgt * 0.95, 1.0 * o, 0.5, tuple(int(v * 0.4) for v in col), flat=0.7)
        elif kind == 'star':
            for a in range(5):
                ang = a * 72 * math.pi / 180 - math.pi / 2
                for k_ in range(3):
                    d_ = (0.8 + k_ * 0.9) * o
                    c.ellipsoid(x + math.cos(ang) * d_, y + math.sin(ang) * d_ * 0.8, 0.9 - k_ * 0.2, 0.9 - k_ * 0.2, col, light=lit, spec=0.3)
            c.ellipsoid(x, y, 0.8, 0.8, (200, 120, 30), spec=0.4)
        elif kind == 'umbel':
            # a flat-topped head of many tiny florets on short rays
            rr = random.Random(int(x * 13))
            for k_ in range(14):
                a = rr.uniform(-1, 1); fx = x + a * 4.2 * o; fy = y - (1 - a * a) * 1.6 * o - 0.4
                if k_ < 7: c.cylinder(x, y + 2, fx, fy, 0.18, g)
                c.ellipsoid(fx, fy, 0.75 + 0.35 * o, 0.65 + 0.3 * o, col, light=lit, spec=0.25)
        elif kind == 'thistle':
            c.ellipsoid(x, y + 1.2, 2.0 + 0.8 * o, 2.2 + 0.6 * o, (88, 120, 66), spec=0.25, texture=0.12, seed=4)   # the spiny bulb
            for k_ in range(7):
                a = -math.pi / 2 + (k_ - 3) * 0.28
                c.cylinder(x, y - 0.4, x + math.cos(a) * 3.4 * o, y - 0.4 + math.sin(a) * 3.4 * o, 0.45, col)
            c.ellipsoid(x, y - 1.2 * o, 2.0 * o + 0.4, 1.2 * o + 0.3, col, light=lit, spec=0.3, texture=0.1, seed=8)
    c.ground(base, 12, 0.35)
    return c.image()

MUSH_KINDS = {
    # kind: cap colour, stalk colour, cap shape, size, toxic marks
    'brown':      dict(cap=(126, 80, 46), stalk=(232, 222, 200), shape='dome', size=(0.9, 1.15), n=(2, 4)),
    'fly':        dict(cap=(180, 30, 26), stalk=(236, 230, 214), shape='dome', size=(0.9, 1.2), n=(1, 3), spots=True, ring=True),
    'parasol':    dict(cap=(206, 184, 150), stalk=(214, 196, 170), shape='flat', size=(1.2, 1.5), n=(1, 2), scales=True, ring=True, tall=1.8),
    'puffball':   dict(cap=(238, 234, 222), stalk=None, shape='ball', size=(1.0, 1.5), n=(2, 4)),
    'inkcap':     dict(cap=(232, 228, 220), stalk=(240, 236, 228), shape='bell', size=(0.9, 1.1), n=(2, 3), tall=1.5, inky=True),
    'chanterelle': dict(cap=(236, 168, 46), stalk=(232, 164, 52), shape='funnel', size=(0.8, 1.1), n=(2, 4)),
    'deathcap':   dict(cap=(176, 186, 140), stalk=(240, 240, 228), shape='dome', size=(1.0, 1.2), n=(1, 2), ring=True, volva=True),
    'violet':     dict(cap=(120, 70, 150), stalk=(178, 140, 196), shape='dome', size=(0.7, 0.9), n=(2, 4)),
    'bonnet':     dict(cap=(150, 120, 100), stalk=(200, 186, 170), shape='cone', size=(0.45, 0.6), n=(5, 7), tall=1.6),
}
TOXIC_KINDS = ('fly', 'deathcap', 'violet')

def mushroom_cluster_layout(seed, w=44, toxic=None):
    """how many mushrooms a cluster has, and where each stands across it
    (the same draw as mushroom_cluster_at)"""
    r = random.Random(seed * 104729)
    pool = [k for k in MUSH_KINDS if (toxic is None or (k in TOXIC_KINDS) == toxic)]
    kind = pool[seed % len(pool)]; M = MUSH_KINDS[kind]
    n = r.randint(*M['n'])
    xs = sorted(r.uniform(8, w - 8) for _ in range(n))
    return n, xs

def mushroom_cluster_at(seed, t, w=44, h=40, toxic=None, only=None):
    """a cluster of one kind of mushroom; each comes up in turn: its cap
    breaks through the soil, the stalk lengthens under it, the cap opens.
    only=i draws just its i-th mushroom (and its own shadow), so each can be
    set on the ground where it stands (owner, 2026-11-27: some were not
    quite on the ground on the dunes' slopes)"""
    r = random.Random(seed * 104729)
    pool = [k for k in MUSH_KINDS if (toxic is None or (k in TOXIC_KINDS) == toxic)]
    kind = pool[seed % len(pool)]; M = MUSH_KINDS[kind]
    n = r.randint(*M['n']); base = h - 2
    xs = sorted(r.uniform(8, w - 8) for _ in range(n))
    shrooms = [(x, r.uniform(*M['size']), r.uniform(-0.04, 0.04)) for x in xs]
    order = list(range(n)); r.shuffle(order)
    starts = {order[i]: i * (0.5 / max(1, n - 1)) + r.uniform(-0.04, 0.04) if n > 1 else 0.0 for i in range(n)}
    capcol = tuple(max(0, min(255, int(v * r.uniform(0.9, 1.1)))) for v in M['cap'])
    c = Canvas(w, h)
    vis = [max(0.0, min(1.0, (t - starts[i]) / 0.5)) for i in range(n)]
    if only is not None:
        u = vis[only]; sx_, ssc = shrooms[only][0], shrooms[only][1]
        if u > 0:
            c.cast(sx_ + 2, base, 6.5 * ssc * (0.3 + 0.7 * u), 2.2, 0.55 * u); c.shadow(sx_, base, 6.0 * ssc * (0.3 + 0.7 * u), 1.8, 0.45 * u)
    else:
        spread = max(vis) if vis else 0
        if spread > 0:
            c.cast(w / 2 + 3, base, w * 0.42 * (0.3 + 0.7 * spread), 3.0, 0.55 * spread); c.shadow(w / 2, base, w * 0.40 * (0.3 + 0.7 * spread), 2.4, 0.45 * spread)
    draw_order = sorted(range(n), key=lambda i: shrooms[i][1])
    if only is not None:
        draw_order = [only]
    for i in draw_order:
        x, sc, tilt = shrooms[i]; u = vis[i]
        if u <= 0: continue
        emerge = _ease(0.0, 0.3, u); lift = _ease(0.25, 0.7, u); opn = _ease(0.62, 1.0, u)
        tall = M.get('tall', 1.0)
        sh_full = 9.0 * sc * tall; cw_full = 7.0 * sc
        if M['shape'] == 'ball':
            rad = cw_full * 0.7 * (0.3 + 0.7 * _ease(0.0, 1.0, u))
            cy_ = base - rad * 0.8 * (0.4 + 0.6 * emerge)
            c.ellipsoid(x, cy_, rad, rad * 0.85, capcol, light=(255, 255, 250), dark=(150, 140, 120), spec=0.3, texture=0.12, seed=int(x),
                        clip=lambda X, Y, cy_=cy_, rad=rad: Y < (base - cy_) / (rad * 0.85))
            continue
        if emerge < 1 or lift < 0.4:
            k = 1 - lift
            c.ellipsoid(x, base, cw_full * 0.7, 2.0 * k + 0.5, (150, 120, 80), light=(200, 170, 120), dark=(84, 64, 40), texture=0.15, seed=i + 40, flat=0.4, clip=lambda X, Y: Y < 0)
        stalk = sh_full * lift
        shape = M['shape']
        cw = cw_full * (0.5 + 0.5 * opn)
        if shape == 'dome':   cry = cw * (0.82 + 0.22 * (1 - opn))
        elif shape == 'flat': cry = cw * (0.95 - 0.6 * opn)
        elif shape == 'bell': cw = cw_full * 0.55; cry = cw_full * (0.9 + 0.2 * opn)
        elif shape == 'cone': cw = cw_full * 0.6; cry = cw_full * 0.9
        else:                 cry = cw * (0.8 - 0.45 * opn)   # funnel
        cry *= (0.6 + 0.4 * emerge)
        capy = base - stalk + (1 - emerge) * cry * 0.9
        topx = x + tilt * stalk * 4
        if M.get('volva') and lift > 0.3:
            c.ellipsoid(x, base - 1.2, 2.6 * sc, 1.8 * sc, (236, 232, 214), spec=0.2, texture=0.08, seed=i + 7, clip=lambda X, Y: Y < 0.3)
        if stalk > 0.5 and M['stalk']:
            c.cylinder(x, base, topx, capy + 1, (1.6 if shape != 'cone' else 0.7) * sc * (0.7 + 0.3 * lift), M['stalk'], texture=0.07, seed=int(x))
            if M.get('ring') and lift > 0.7:
                ry_ = capy + (base - capy) * 0.3
                c.ellipsoid((x + topx) / 2, ry_, 2.4 * sc, 0.9 * sc, M['stalk'], spec=0.2, flat=0.3, clip=lambda X, Y: Y > -0.3)
            darken(c, topx + 0.6, capy + 2.0 * sc, 2.4 * sc, 2.2 * sc, 0.5 * opn + 0.2)
        if opn > 0.3 and shape in ('dome', 'flat'):
            c.ellipsoid(topx, capy + 0.8, cw * 0.96, 1.6 * sc * opn, (84, 60, 46) if kind != 'deathcap' else (214, 214, 200), flat=0.15, spec=0.0)
            for g_ in range(-5, 6):
                gx = topx + g_ * cw * 0.17; c.cylinder(gx, capy + 0.4, topx + g_ * cw * 0.05, capy + 1.4 * sc * opn, 0.18, (140, 112, 88) if kind != 'deathcap' else (196, 196, 180))
        clipy = (base - capy) / max(0.1, cry)
        if shape == 'funnel':
            cut = 0.35
            c.ellipsoid(topx, capy, cw, cry, capcol, spec=0.45, texture=0.08, seed=int(x) + 5, clip=lambda X, Y, clipy=clipy: (Y < 0.35) & (Y < clipy))
            if opn > 0.4:   # the dished top, in shade, and the frilled edge
                c.ellipsoid(topx, capy - cry * 0.15, cw * 0.8, cry * 0.35, tuple(int(v * 0.62) for v in capcol), flat=0.6, spec=0.0)
                for g_ in range(-4, 5): c.cylinder(topx + g_ * cw * 0.2, capy + cry * 0.2, topx + g_ * cw * 0.08, capy + cry * 0.8, 0.25, tuple(int(v * 0.8) for v in capcol))
        else:
            cut = {'dome': min(0.04 + 0.96 * (1 - opn), 1.0), 'flat': 0.25, 'bell': 0.9, 'cone': 0.85}[shape]
            c.ellipsoid(topx, capy, cw, cry, capcol, spec=0.5, texture=0.09 if not M.get('scales') else 0.16, seed=int(x) + 5,
                        clip=lambda X, Y, cut=cut, clipy=clipy: (Y < cut) & (Y < clipy))
        if opn > 0.3 and shape in ('dome', 'flat'):
            c.ellipsoid(topx, capy + 0.2, cw, 0.9 * sc * opn, tuple(int(v * 0.55) for v in capcol), flat=0.6, spec=0.0)
        if M.get('spots') and emerge > 0.5:
            rr = random.Random(int(x * 31))
            for k_ in range(7):
                a = rr.uniform(-2.7, -0.45); d_ = rr.uniform(0.3, 0.85); sy = capy + math.sin(a) * cry * d_
                if sy < base - 0.5: c.ellipsoid(topx + math.cos(a) * cw * d_, sy, 0.9 * sc * (0.5 + 0.5 * opn), 0.7 * sc * (0.5 + 0.5 * opn), (246, 240, 228), spec=0.3, flat=0.45)
        if M.get('scales') and opn > 0.3:
            rr = random.Random(int(x * 17))
            c.ellipsoid(topx, capy - cry * 0.6, cw * 0.25, cry * 0.25, (120, 84, 54), spec=0.2)   # the dark centre
            for k_ in range(10):
                a = rr.uniform(-2.8, -0.35); d_ = rr.uniform(0.35, 0.9)
                c.ellipsoid(topx + math.cos(a) * cw * d_, capy + math.sin(a) * cry * d_, 0.7, 0.45, (140, 104, 70), spec=0.1, flat=0.5)
        if M.get('inky') and opn > 0.4:
            c.ellipsoid(topx, capy + cry * 0.75, cw * 0.95, cry * 0.25, (60, 58, 66), flat=0.5, spec=0.2, clip=lambda X, Y: Y > -0.2)   # the inky rim
    c.ground(base, 9, 0.4)
    return c.image()

# ---------------------------------------------------------------- cacti
CACTUS_GREENS = [(70, 128, 72), (86, 136, 96), (60, 110, 82), (104, 140, 70), (72, 120, 104)]

def _spines(c, pts, r, n=40):
    for k in range(n):
        x, y = r.choice(pts)
        c.ellipsoid(x + r.uniform(-1.2, 1.2), y + r.uniform(-1.2, 1.2), 0.45, 0.45, (240, 232, 200), spec=0.0)

def cactus_kind(seed, kind=None, w=48, h=72):
    """one of several kinds of cactus, its size, colour and lean varied:
    barrel, column, arms (a column with branching arms), pear (prickly pear
    pads), cluster (a clump of small round ones)"""
    from props import cactus as barrel
    r = random.Random(seed * 3571)
    kinds = ['barrel', 'column', 'arms', 'pear', 'cluster']
    kind = kind or kinds[seed % len(kinds)]
    col = r.choice(CACTUS_GREENS)
    lean = r.choice([0, 0, 1, -1]) * r.uniform(0.08, 0.26)   # some lean over
    c = Canvas(w, h); base = h - 2; cx = w / 2
    if kind == 'barrel':
        sc_ = r.uniform(0.8, 1.2); img = barrel(seed=seed, w=int(40 * sc_), h=int(48 * sc_), fruit=r.random() < 0.7)
        out = Image.new('RGBA', (w, h), (0, 0, 0, 0)); out.alpha_composite(img, (int(cx - img.width / 2), h - img.height))
        return out
    c.cast(cx + 4, base, 13, 3.0, 0.55); c.shadow(cx, base, 12, 2.3, 0.5)
    pts = []
    def column(x0, y0, length, rad, ang, ribs=7):
        x1 = x0 + math.sin(ang) * length; y1 = y0 - math.cos(ang) * length
        c.cylinder(x0, y0, x1, y1, rad, col, texture=0.06, seed=int(x0 * 7 + y0), ribs=ribs)
        c.ellipsoid(x1, y1, rad, rad * 0.9, col, spec=0.15, texture=0.06, seed=int(x1), ribs=ribs, clip=lambda X, Y: Y < 0.2)
        for k in range(int(length / 3)):
            t_ = k / max(1, length / 3); pts.append((x0 + (x1 - x0) * t_, y0 + (y1 - y0) * t_))
        return x1, y1
    if kind == 'column':
        L = r.uniform(38, 62); rad = r.uniform(4.2, 6.0)
        tx, ty = column(cx, base, L, rad, lean)
        if r.random() < 0.6:   # flowers or fruit on the crown
            for k in range(r.randint(1, 3)):
                c.ellipsoid(tx + r.uniform(-3, 3), ty - 1 - r.uniform(0, 2), 1.8, 2.2, r.choice([(204, 34, 112), (240, 214, 120)]), spec=0.5)
    elif kind == 'arms':
        L = r.uniform(46, 64); rad = r.uniform(4.6, 5.8)
        tx, ty = column(cx, base, L, rad, lean * 0.6)
        for side in r.sample([-1, 1], r.randint(1, 2)):
            f = r.uniform(0.35, 0.6); ax = cx + math.sin(lean * 0.6) * L * f; ay = base - math.cos(lean * 0.6) * L * f
            ex = ax + side * r.uniform(8, 12)
            c.cylinder(ax, ay, ex, ay - 2, rad * 0.75, col, texture=0.06, seed=int(ex), ribs=5)        # the elbow
            column(ex, ay - 1, r.uniform(12, 22), rad * 0.72, side * r.uniform(0.0, 0.15), ribs=5)       # the arm turning up
    elif kind == 'pear':
        # flat pads, one on another, turned this way and that
        pads = [(cx, base - 9, 0.0)]
        for k in range(r.randint(2, 4)):
            px, py, pa = r.choice(pads)
            ang = pa + r.uniform(-0.7, 0.7)
            pads.append((px + math.sin(ang) * 12, py - math.cos(ang) * 13, ang))
        for px, py, pa in pads:
            c.ellipsoid(px, py, 6.2, 8.2, col, light=tuple(min(255, int(v * 1.5) + 20) for v in col), spec=0.25, texture=0.07, seed=int(px * 3 + py), flat=0.45)
            for k in range(9):
                pts.append((px + r.uniform(-4.5, 4.5), py + r.uniform(-6, 6)))
        for px, py, pa in pads[1:]:
            if r.random() < 0.6:   # fruit on the pads' rims
                fx = px + math.sin(pa) * 7.5; fy = py - math.cos(pa) * 8.5
                c.ellipsoid(fx, fy, 2.0, 2.6, r.choice([(204, 34, 112), (190, 40, 60), (226, 120, 40)]), spec=0.5, texture=0.05, seed=int(fx))
    elif kind == 'cluster':
        for k in range(r.randint(3, 6)):
            x = cx + r.uniform(-14, 14); rad = r.uniform(3.6, 6.6); y = base - rad * 0.85 - r.uniform(0, 3)
            c.ellipsoid(x, y, rad, rad * 1.05, col, spec=0.2, texture=0.07, seed=k + seed, ribs=6, clip=lambda X, Y: Y < 0.8)
            for j in range(6): pts.append((x + r.uniform(-rad * 0.7, rad * 0.7), y + r.uniform(-rad * 0.7, rad * 0.5)))
            if r.random() < 0.35:
                c.ellipsoid(x, y - rad, 1.6, 1.3, r.choice([(240, 120, 180), (250, 220, 90)]), spec=0.4)
    _spines(c, pts or [(cx, base - 10)], r, n=len(pts) * 2)
    c.ground(base, 12, 0.4)
    return c.image()

# ---------------------------------------------------------------- barrel cacti, varied
SPINE_COLS = [(240, 232, 200), (246, 214, 120), (196, 120, 80), (236, 236, 236)]
FRUIT_COLS = [(204, 34, 112), (236, 196, 60), (200, 40, 50), (226, 120, 40)]

def barrel_var(seed, w=60, h=80, fruit=None):
    """a barrel cactus, varied: its size and height (squat to tall), how
    many ribs, its spines' colour and thickness, its green, its fruit or
    flowers on the crown, and some leaning over"""
    r = random.Random(seed * 7907)
    sc = r.uniform(0.6, 1.25)
    rx = 14 * sc * r.uniform(0.85, 1.1); ry = rx * r.uniform(1.05, 1.9)        # squat to tall
    ribs = r.choice([8, 10, 12, 14, 16])
    col = r.choice(CACTUS_GREENS); col = tuple(max(0, min(255, int(v * r.uniform(0.9, 1.12)))) for v in col)
    spine = r.choice(SPINE_COLS); dense = r.uniform(0.6, 1.6)
    lean = r.choice([0, 0, 0, 1, -1, 1, -1]) * r.uniform(0.25, 0.5)   # (a round barrel must lean well over to look it)
    base = h - 3; cx = w / 2
    body = Canvas(w, h)
    cy = base - ry + 1
    body.ellipsoid(cx, cy, rx, ry, col, texture=0.08, seed=seed, spec=0.14, ribs=ribs // 2 + 2, clip=lambda X, Y: Y < 0.92)
    # spines along each rib's ridge on the side turned to us, thicker on the crown
    for k in range(ribs):
        th = -math.pi / 2 + (k + 0.5) * math.pi / ribs
        for j in range(int(9 * dense)):
            v = r.uniform(-0.85, 0.9)
            x = cx + rx * math.sin(th) * math.sqrt(max(0, 1 - v * v)); y = cy + ry * v
            s_ = 0.45 + 0.25 * (v < -0.4)
            body.ellipsoid(x + r.uniform(-0.4, 0.4), y, s_, s_, spine, spec=0.1)
    crown = cy - ry * 0.92
    kind = r.choice(['fruit', 'fruit', 'flowers', 'none'])
    if fruit is not None:   # (the bloom's: always its fruit, or none once eaten)
        kind = 'fruit' if fruit else 'none'
    if kind != 'none':
        fc = r.choice(FRUIT_COLS) if kind == 'fruit' else r.choice([(250, 210, 80), (240, 120, 170), (250, 160, 60)])
        n = r.randint(3, 6)
        ring = sorted(((r.uniform(0, 2 * math.pi)) for _ in range(n)), key=lambda a: math.sin(a))   # the far side first
        for k, a in enumerate(ring):
            fx = cx + math.cos(a) * rx * 0.42; fy = crown + 2.2 + math.sin(a) * 2.2   # round the crown, the near ones lower
            if kind == 'fruit':
                body.ellipsoid(fx, fy - 2.2, 1.9 * sc + 0.9, 2.5 * sc + 1.0, fc, spec=0.55, texture=0.05, seed=k)
                body.ellipsoid(fx, fy - 2.2 - (2.5 * sc + 1.0) * 0.85, 0.7, 0.5, (90, 120, 60), spec=0.1)   # its little scaly tip
            else:
                for p_ in range(5):
                    pa = p_ * 72 * math.pi / 180
                    body.ellipsoid(fx + math.cos(pa) * 1.6, fy - 2 + math.sin(pa) * 1.0, 1.4, 1.0, fc, spec=0.3)
                body.ellipsoid(fx, fy - 2, 0.8, 0.7, (230, 170, 40), spec=0.4)
    img = body.image()
    if lean:
        img = img.rotate(math.degrees(-lean), resample=Image.BICUBIC, center=(cx, base))
    out = Canvas(w, h)
    out.cast(cx + 4 + math.sin(lean) * ry, base, rx * 1.1, 3.0, 0.55); out.shadow(cx, base, rx * 1.05, 2.4, 0.5)
    sh = out.image(); sh.alpha_composite(img)
    return sh
