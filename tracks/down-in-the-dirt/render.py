"""Down in the Dirt - dirty tech house, 126 BPM, G#-Moll, 160 Takte.
Aufruf: python3 render.py <ausgabeordner>   (numpy scipy soundfile pyloudnorm numba pyworld mido, ffmpeg)"""
import sys, os, subprocess
import numpy as np, soundfile as sf, pyworld as pw, pyloudnorm as pyln, mido
from scipy.signal import butter, sosfilt, sosfiltfilt, fftconvolve, resample_poly
from scipy.ndimage import maximum_filter1d, uniform_filter1d
from numba import njit
OUT = sys.argv[1]; os.makedirs(OUT, exist_ok=True)
HERE = os.path.dirname(os.path.abspath(__file__))
SR = 48000; BPM = 126.; ST = 60/BPM/4; BARS = 160
SWING = .56                                   # jedes 2. Sechzehntel 14 ms spaeter
N = int((BARS*16*ST+3)*SR)
rng = np.random.default_rng(126)
hz = lambda m: 440*2**((m-69)/12)
db = lambda d: 10**(d/20)
def T(bar, step=0, swing=True):
    s = bar*16+step
    return s*ST + ((SWING-.5)*2*ST if swing and int(step) % 2 else 0)
def filt(x, f, kind, o=2): return sosfilt(butter(o, f, kind, fs=SR, output='sos'), x, axis=0)
def lp(x, f, o=2): return filt(x, f, 'low', o)
def hp(x, f, o=2): return filt(x, f, 'high', o)
def bp(x, a, b, o=2): return filt(x, [a, b], 'band', o)
def norm(x, p=1.): return x/np.abs(x).max()*p
def tt(d): return np.arange(int(d*SR))/SR
def fade(x, a=.002, b=.008):
    x = x.copy(); n = min(int(a*SR), len(x)//2); m = min(int(b*SR), len(x)//2)
    sh = (slice(None),)+(None,)*(x.ndim-1)
    if n: x[:n] *= np.linspace(0, 1, n)[sh]
    if m: x[-m:] *= np.linspace(1, 0, m)[sh]
    return x
stems = {k: np.zeros((N, 2), np.float32) for k in
         'kick clap hats perc sub bass stab hook vocals fx'.split()}
def put(s, x, t, g=1., pan=0.):
    i = int(round(t*SR))
    if x.ndim == 1: x = np.stack([x*np.cos((pan+1)*np.pi/4), x*np.sin((pan+1)*np.pi/4)], 1)*2**.5
    n = min(len(x), N-i)
    if n > 0: stems[s][i:i+n] += (x[:n]*g).astype(np.float32)

@njit(cache=True)
def svf(x, fc, q):                            # resonanter Tiefpass, zeitvariabel
    y = np.empty_like(x); a = b = 0.
    for i in range(len(x)):
        g = np.tan(np.pi*min(fc[i], 20000.)/48000.); k = 1/q
        a1 = 1/(1+g*(g+k)); v3 = x[i]-b
        v1 = a1*a+g*a1*v3; v2 = b+g*a1*a+g*g*a1*v3
        a = 2*v1-a; b = 2*v2-b; y[i] = v2
    return y

# ---------- Drums ----------
def kick():
    t = tt(.30); f = hz(32)*2**((30*np.exp(-t/.011)+7*np.exp(-t/.032))/12)
    x = np.sin(2*np.pi*np.cumsum(f)/SR)
    x = np.tanh(1.7*x)/np.tanh(1.7)*np.where(t < .10, 1, np.exp(-(t-.10)/.055))
    c = hp(rng.standard_normal(len(t)), 2500)*np.exp(-t/.004)*.10
    return fade(norm(x+c), .0003, .03)
def clap():
    t = tt(.32); n = rng.standard_normal((len(t), 2)); e = np.zeros(len(t))
    for d, g in ((0, .7), (.011, .8), (.023, 1)):
        e += g*(t >= d)*np.exp(-np.clip(t-d, 0, 9)/(.007 if d < .02 else .075))
    x = bp(n, 900, 7500)*e[:, None]
    x += (np.sin(2*np.pi*195*t)*np.exp(-t/.05)*.5)[:, None]
    return fade(norm(np.tanh(1.6*x)), .0002, .05)
def hat(d, a):
    t = tt(a); x = sum(np.sign(np.sin(2*np.pi*f*t+p)) for p, f in enumerate((3170, 4327, 5411, 6529, 8123, 9371)))
    return fade(norm(hp(x*.35+rng.standard_normal(len(t)), 7500, 3)*np.exp(-t/d)), .0003, .01)
def drumtone(f, d, bend=.25, nz=.15):
    t = tt(d*5); ph = np.cumsum(f*(1+bend*np.exp(-t/.018)))/SR
    x = np.sin(2*np.pi*ph)*np.exp(-t/d)+nz*bp(rng.standard_normal(len(t)), 1500, 6000)*np.exp(-t/.006)
    return fade(norm(np.tanh(1.5*x)), .0004, .01)
K, C = kick(), clap(); CH = [hat(.022, .1), hat(.03, .12)]; OH = hat(.11, .3); RD = hat(.22, .5)
SH = fade(norm(hp(rng.standard_normal(int(.07*SR)), 5500)*np.hanning(int(.07*SR))), .001, .01)
CONGA = [drumtone(hz(68), .07), drumtone(hz(63), .08), drumtone(hz(75), .04)]
RIM = drumtone(1700, .012, .1, .5); TOM = drumtone(hz(44), .13, .5, .1)

# ---------- Vocal: Silben schneiden, per WORLD auf Noten stimmen ----------
wav = OUT+'/_v.wav'
subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', HERE+'/vocal-raw.mp3', '-ar', str(SR), '-ac', '1', wav], check=True)
V, _ = sf.read(wav); os.remove(wav); V = hp(V, 90)
f0, tax = pw.harvest(V, SR, f0_floor=90, f0_ceil=600, frame_period=5.)
f0 = pw.stonemask(V, f0, tax, SR); SP = pw.cheaptrick(V, f0, tax, SR); AP = pw.d4c(V, f0, tax, SR)
SYL = dict(get=(.20, .40), down=(.41, .72), inn=(.71, .83), the=(.82, .95), dirt=(1.11, 1.41),
           wit=(1.42, 1.62), me=(1.60, 2.00), dirty=(2.58, 3.02), downn=(3.70, 4.10),
           ooh=(4.86, 5.85), aah=(6.50, 7.55))
def tune(name, m, dur, formant=1., slide=0., vib=0.):
    a, b = [int(v/.005) for v in SYL[name]]; n = int(dur/.005); L = b-a; at = min(16, L//2)
    if n <= L: idx = np.arange(n, dtype=float)
    else: idx = np.concatenate([np.arange(at), np.linspace(at, L-6, n-at)])
    ii = (a+idx).astype(int); sp = SP[ii].copy(); ap = AP[ii].copy(); src = f0[ii]
    if formant != 1:
        k = np.arange(sp.shape[1]); sp = np.array([np.interp(k/formant, k, r) for r in sp])
    tm = np.arange(n)*.005
    f = hz(m)*2**((slide*np.exp(-tm/.03)+vib*np.sin(2*np.pi*5.5*tm)*np.clip((tm-.15)/.2, 0, 1))/12)
    y = pw.synthesize(np.where(src > 0, f, 0.), sp.copy(order='C'), ap.copy(order='C'), SR, 5.)
    r = np.sqrt((y**2).mean()); return fade(np.tanh(y/r*.16*1.4)/1.4, .003, .025)
# Hook: 4 Takte, (Step, Silbe, Note, Laenge in 16teln, Anschliff)
HOOK = [
 [(0,'get',68,1.6,0),(2,'down',68,3.2,2),(6,'inn',66,1,0),(7,'the',66,1,0),(8,'dirt',63,2.6,1),(11,'wit',61,1,0),(12,'me',63,3.5,-2)],
 [(2,'ooh',68,1.3,0),(5,'ooh',66,1.3,0),(8,'ooh',63,2.4,0),(11,'ooh',61,1,0),(12,'ooh',59,1.6,0),(14,'ooh',56,2,0)],
 [(0,'get',68,1.6,0),(2,'down',71,3.2,2),(6,'inn',68,1,0),(7,'the',66,1,0),(8,'dirt',63,2.6,1),(11,'wit',61,1,0),(12,'me',63,3.5,-2)],
 [(2,'aah',63,1.3,0),(5,'aah',66,1.3,0),(8,'aah',68,2.6,0),(12,'dirty',63,3.8,3)]]
memo = {}
def vox(*a, **k):
    key = (a, tuple(k.items()))
    if key not in memo: memo[key] = tune(*a, **k)
    return memo[key]
def hook(bar, bars=range(4), g=1., low=False):
    for b in bars:
        for s, w, m, l, sl in HOOK[b % 4]:
            t = T(bar+b, s); d = l*ST
            put('hook', vox(w, m, d, 1., float(sl)), t, g)
            for dt, p in ((.011, -.8), (.017, .8)):      # Stereo-Dopplung
                put('hook', vox(w, m+(.09 if p > 0 else -.09), d, 1.04), t+dt, g*.27, p)
            if low: put('hook', np.tanh(3*vox(w, m-12, d, .86))*.4, t, g*.62)
def say(a, b, t, g=1.):
    x = V[int(a*SR):int(b*SR)]; x = x/np.sqrt((x**2).mean())*.15
    y = np.tanh(2.2*hp(x, 140))/2.0; put('vocals', fade(y, .005, .04), t, g)
def chop(name, m, t, l, g=1., pan=0., fm=1.): put('vocals', vox(name, m, l*ST, fm), t, g, pan)

# ---------- Bass ----------
def sub_n(m, d):
    t = tt(d); x = np.sin(2*np.pi*hz(m)*t); return fade(np.tanh(1.25*x)/np.tanh(1.25), .006, .025)
def bass_n(m, d, v):
    t = tt(d); f = hz(m+12); s = lambda q: 2*((f*q*t) % 1)-1
    x = s(1)+.8*s(1.006)+.5*np.sign(np.sin(2*np.pi*f*.5*t))+.7*np.sin(2*np.pi*f*t+(2.5+2*v)*np.sin(2*np.pi*f*2*t))
    fc = 240+(900+1500*v)*np.exp(-t/(.05+.04*v))
    y = np.tanh(2.6*svf(np.tanh(x), fc, 3.2)); y = np.tanh(1.5*(y+.35*np.abs(y)-.15))
    return fade(lp(hp(y, 130, 4), 6500)*np.exp(-t/.35), .003, .02)
BASS = [ # (Step, Note, Laenge, Akzent), zwei Takte; Kick-Schlaege bleiben frei
 [[(2,32,1,.4),(3,32,.8,.1),(6,32,1.7,.7),(10,32,1,.3),(11,35,.9,.8),(14,30,1.7,.5)],
  [(2,32,1,.4),(3,32,.8,.1),(6,32,1.7,.7),(9,37,.8,.9),(10,35,1.6,.4),(13,30,.8,.3),(14,32,1.7,.9)]],
 [[(2,32,1.8,.8),(5,32,.8,.2),(6,35,1.7,.6),(9,32,.8,.3),(10,32,1.6,1),(14,30,.9,.4),(15,31,.8,.7)],
  [(2,32,1.8,.8),(5,32,.8,.2),(6,37,1.7,1),(9,35,.8,.4),(10,32,1.6,.7),(13,42,.7,1),(14,30,1.7,.5)]]]
bcache = {}; midi = {'Hook': [], 'Bass': [], 'Drums': []}
def bass(bar, var=0, sub=True, mid=1.):
    for s, m, l, v in BASS[var][bar % 2]:
        t = T(bar, s); d = l*ST*.96
        if (m, l, v) not in bcache: bcache[m, l, v] = (sub_n(m, d), bass_n(m, d, v))
        a, b = bcache[m, l, v]
        if sub: put('sub', a, t); midi['Bass'].append((t, d, m, 100))
        if mid: put('bass', b, t, mid)
def stab(t, g=1., ms=(56, 63, 66, 71), d=.22):
    x = np.zeros((int(d*SR), 2)); u = tt(d)
    for m in ms:
        for c, dt in ((0, .997), (1, 1.003)): x[:, c] += 2*((hz(m)*dt*u) % 1)-1+.5*np.sin(2*np.pi*hz(m+12)*u)
    e = 350+2600*np.exp(-u/.05)
    for c in (0, 1): x[:, c] = svf(x[:, c].copy(), e, 1.6)
    put('stab', fade(np.tanh(hp(x, 220)*.5)*np.exp(-u/.09)[:, None], .002, .02), t, g)

# ---------- FX ----------
def riser(b0, bars, g=1.):
    d = bars*16*ST; n = int(d*SR); u = np.linspace(0, 1, n)
    x = np.stack([svf(rng.standard_normal(n), 300*2**(5.2*u), 2.) for _ in (0, 1)], 1)
    s = np.sin(2*np.pi*np.cumsum(hz(56)*2**(2*u))/SR)*.25
    put('fx', fade(hp(x*.25+s[:, None], 200)*(u**2)[:, None], .01, .01), T(b0), g)
def impact(b, g=1.):
    t = tt(3); x = lp(rng.standard_normal((len(t), 2)), 5000)*np.exp(-t/.7)[:, None]
    put('fx', fade(hp(x, 180)*.22, .001, .3), T(b), g)
def pad(b0, bars, g):
    d = bars*16*ST; t = tt(d); x = np.zeros((len(t), 2))
    for m in (56, 59, 63, 66):
        for c in (0, 1): x[:, c] += 2*((hz(m)*(1+(.003 if c else -.003))*t+rng.random()) % 1)-1
    u = np.linspace(0, 1, len(t))
    for c in (0, 1): x[:, c] = svf(x[:, c].copy(), 300*2**(3*u), 1.2)
    put('stab', fade(hp(x, 200)*.07, 1., .05), T(b0), g)

# ---------- Arrangement ----------
kicks = []
def drums(bar, k=1, cl=1, ch=1, oh=1, pc=1, rd=0, last=False):
    for q in range(4):
        if k and not (last and q == 3): kicks.append(T(bar, q*4)); put('kick', K, T(bar, q*4)); midi['Drums'].append((T(bar, q*4), .1, 36, 127))
        if cl and q % 2: put('clap', C, T(bar, q*4)); midi['Drums'].append((T(bar, q*4), .1, 39, 110))
        if oh: put('hats', OH, T(bar, q*4+2), .55, .1); midi['Drums'].append((T(bar, q*4+2), .1, 46, 100))
        if rd: put('hats', RD, T(bar, q*4), .22, -.2); put('hats', RD, T(bar, q*4+2), .30, -.2)
    if ch:
        for s in range(16):
            v = (.22, .30, .12, .34)[s % 4]*rng.uniform(.85, 1.1)
            put('hats', CH[s % 2], T(bar, s), v, -.25); put('hats', SH, T(bar, s)-.012 if s else T(bar), .16+.1*(s % 4 == 2), .4)
            midi['Drums'].append((T(bar, s), .05, 42, int(v*300)))
    if pc:
        for s, i, v, p in [(3,0,.5,.35),(6,1,.55,-.35),(7,2,.3,.5),(10,0,.4,.35),(13,1,.5,-.35),(14,2,.45,.5)]:
            if not (bar % 4 == 1 and s == 10): put('perc', CONGA[i], T(bar, s), v*rng.uniform(.85, 1.1), p)
        for s in ((5, 11) if bar % 2 else (5, 12, 15)): put('perc', RIM, T(bar, s), .3, -.55)
    if last:
        for s, p in ((12, -.3), (13, 0), (14, .3), (15, 0)): put('perc', TOM, T(bar, s), .75, p)
def hk(bar, *a, **k):
    hook(bar, *a, **k)
    for b in (a[0] if a else range(4)):
        for s, w, m, l, _ in HOOK[b % 4]: midi['Hook'].append((T(bar+b, s), l*ST*.95, m, 105))

for b in range(16):  drums(b, cl=b >= 4, oh=b >= 8, ch=b >= 4, pc=b >= 8, last=b == 15)
chop('dirty', 56, T(7, 12), 3.5, .8); chop('downn', 56, T(11, 12), 3, .8); chop('dirty', 56, T(15, 8), 3.5, .9)
impact(16)
for b in range(16, 32): drums(b, last=b in (23, 31)); bass(b, 0, mid=.7 if b < 24 else 1.)
for b in range(17, 32, 2):
    for s, m in ((2, 68), (5, 66), (8, 63)): chop('ooh', m, T(b, s), 1.2, .55, .3 if s % 2 else -.3)
for b in (19, 27): chop('downn', 56, T(b, 12), 3, .9)
for b in range(24, 32, 4): stab(T(b, 3), .7); stab(T(b, 6), .5)
# Mini-Break
for b in range(32, 40): drums(b, k=0, cl=b >= 36, oh=0, pc=0, ch=b >= 34)
hk(32, g=.8); hk(36, range(3), g=.9); pad(32, 8, .8); riser(35, 5)
say(13.90, 14.75, T(39, 8), 1.0)
# Drop 1
impact(40, 1.2)
for b in range(40, 72):
    drums(b, last=b in (47, 55, 63, 71)); bass(b, 0 if b < 56 else 1)
    if b >= 48:
        stab(T(b, 3), .8); stab(T(b, 6), .55)
        if b % 2: stab(T(b, 11), .7, (54, 61, 66, 69))
for b in range(40, 72, 4): hk(b, low=b >= 56)
# Zwischenteil
impact(72)
for b in range(72, 80): drums(b, oh=b >= 76, last=b == 79); bass(b, 1, mid=.8)
say(8.24, 13.45, T(72, 0), 1.0); say(8.24, 13.45, T(76, 0), 1.0); chop('dirty', 56, T(79, 4), 3.5, 1.)
# Break
hk(80, g=.75); hk(84, g=.85); hk(88, g=.9, low=True); pad(80, 16, 1.); impact(80)
for b in range(84, 92): drums(b, k=0, cl=0, oh=0, pc=0, ch=1)
for b in range(92, 95):
    hk(b, [0], g=.95)
    n = {92: 4, 93: 8, 94: 16}[b]
    for i in range(n): put('clap', C, T(b, i*16/n, False), .35+.4*((b-92)*16+i*16/n)/48)
riser(88, 7, 1.2); say(13.90, 14.75, T(95, 4), 1.1); chop('dirty', 56, T(95, 11), 4, 1.1)
# Drop 2
impact(96, 1.4)
for b in range(96, 128):
    drums(b, rd=b >= 104, last=b in (103, 111, 119, 127)); bass(b, 1 if b < 112 else b//4 % 2)
    stab(T(b, 3), .85); stab(T(b, 6), .55)
    if b % 2: stab(T(b, 11), .75, (54, 61, 66, 69))
for b in range(96, 128, 4): hk(b, low=True)
# Ausklang
impact(128)
for b in range(128, 144): drums(b, last=b in (135, 143)); bass(b, 0, sub=True, mid=.85 if b < 136 else .5)
for b in range(128, 136, 4): hk(b, [0, 1], g=.7)
for b in (131, 135, 139, 143): chop('dirty', 56, T(b, 8), 3.5, .85)
for b in range(144, 160): drums(b, pc=b < 152, oh=b < 156, cl=b < 156, ch=b < 158)
say(13.90, 14.75, T(151, 8), .8)

# ---------- Processing ----------
end = lambda b: int(T(b)*SR)
duck = np.ones(N, np.float32)
def make_duck(depth, hold, rel):
    g = np.ones(N, np.float32); n = int((hold+rel)*SR); u = np.arange(n)/SR
    c = 1-depth*np.where(u < hold, 1, .5+.5*np.cos(np.pi*np.clip((u-hold)/rel, 0, 1)))
    c[:48] = np.linspace(1, c[48], 48)
    for t in kicks:
        i = int(round(t*SR)); m = min(n, N-i); g[i:i+m] = np.minimum(g[i:i+m], c[:m])
    return g[:, None]
D_sub, D_bass, D_mus = make_duck(1, .13, .10), make_duck(.92, .09, .12), make_duck(.45, .05, .18)
def ir(d, lo, hi):
    n = int(d*3*SR); t = np.arange(n)/SR
    x = bp(rng.standard_normal((n, 2)), lo, hi)*np.exp(-t/(d/2.2))[:, None]; x = np.concatenate([np.zeros((960, 2)), x])
    return x/np.sqrt((x**2).sum(0))
def rev(x, i): return np.stack([fftconvolve(x[:, c], i[:, c])[:N] for c in (0, 1)], 1).astype(np.float32)
def delay(x, steps=3, fb=.5, n=6):
    m = bp(x.mean(1), 400, 4500); o = np.zeros((N, 2), np.float32); d = int(steps*ST*SR)
    for k in range(1, n+1): o[d*k:, k % 2] += m[:N-d*k]*fb**(k-1)
    return o
room, hall = ir(.5, 300, 9000), ir(2.4, 350, 7000)
def sat(x, d): return np.tanh(x*d)/d
S = stems
# Hook: im Break gefiltert auf, im Drop offen
auto = np.interp(np.arange(N), [end(32), end(39.5), end(40), end(80), end(94), end(96)], [0, 1, 1, .05, 1, 1])[:, None]
h = hp(S['hook'], 170); dark = lp(h, 900); h = dark*(1-auto)+h*auto
h = sat(h, 2.2)*1.5; h += .35*(bp(h, 2500, 6000)); wet = delay(h); brk = np.zeros((N, 1), np.float32)
for a, b in ((32, 40), (80, 96)): brk[end(a):end(b)] = 1
brk = uniform_filter1d(brk, 2400, axis=0)
S['hook'] = (h+wet*(.16+.2*brk)+rev(h*(.10+.35*brk), hall))*D_mus
v = hp(S['vocals'], 150); S['vocals'] = (v+delay(v)*.35+rev(v*.22, hall))*D_mus
S['clap'] = S['clap']+rev(S['clap']*.22, room)
S['perc'] = S['perc']+rev(S['perc']*.15, room)
S['hats'] = hp(S['hats'], 5000)*(.7+.3*D_mus)
S['sub'] = lp(S['sub'], 110, 2)*D_sub
b_ = S['bass']; w = hp(b_[:, 0], 500); cd = int(.009*SR)
S['bass'] = (b_+np.stack([np.roll(w, cd), -np.roll(w, cd)], 1)*.25)*D_bass
S['stab'] = (S['stab']+delay(S['stab'])*.35+rev(S['stab']*.2, hall))*D_mus
S['fx'] = (S['fx']+rev(S['fx']*.2, hall))*D_mus
LEVEL = dict(kick=-6.0, clap=-10.5, hats=-12.5, perc=-13.5, sub=-9.5, bass=-9, stab=-14.5, hook=-9, vocals=-9.5, fx=-14)  # Peak dBFS (99,95 %)
for k in S:
    x = S[k]; p = np.percentile(np.abs(x[np.abs(x) > 1e-4]), 99.95); S[k] = (x/p*db(LEVEL[k])).astype(np.float32)
mix = sum(S.values()).astype(np.float64)
L = int((T(BARS)+1.5)*SR); mix = mix[:L]
# Unter 150 Hz mono
mid, side = mix.mean(1), (mix[:, 0]-mix[:, 1])/2; side = hp(side, 150, 4); mix = np.stack([mid+side, mid-side], 1)
pre = mix*db(-6)/np.abs(mix).max()

def master(x, target):
    m = pyln.Meter(SR)
    def chain(g):
        y = x*g; y = np.where(np.abs(y) > .7, np.sign(y)*(.7+.3*np.tanh((np.abs(y)-.7)/.3)), y)      # Soft Clip
        pk = np.abs(resample_poly(y, 4, 1, axis=0)).max(1)[:len(y)*4].reshape(-1, 4).max(1)
        c = db(-.6); w = 144; need = np.minimum(1, c/np.maximum(pk, 1e-9))
        gr = -maximum_filter1d(-need, 2*w+1); r = np.exp(-1/(.06*SR)); gr = rel(gr, r)
        gr = np.minimum(uniform_filter1d(gr, w), 1); return y*gr[:, None]
    lo, hi = .5, 12.
    for _ in range(9):
        g = (lo*hi)**.5
        if m.integrated_loudness(chain(g)) < target: lo = g
        else: hi = g
    return chain((lo*hi)**.5)
@njit(cache=True)
def rel(g, r):
    o = g.copy()
    for i in range(1, len(g)): o[i] = min(g[i], 1-(1-o[i-1])*r)
    return o
M = master(pre, -8.0)
tp = np.abs(resample_poly(M, 8, 1, axis=0)).max()
if tp > db(-.3): M *= db(-.3)/tp
M = fade(M, .0005, .5)
sf.write(OUT+'/Down in the Dirt (Master).wav', M, SR, subtype='PCM_24')
sf.write(OUT+'/Down in the Dirt (Premaster -6 dBFS).wav', pre, SR, subtype='PCM_24')
os.makedirs(OUT+'/stems', exist_ok=True)
for k in S: sf.write(f'{OUT}/stems/{k}.flac', S[k][:L], SR, subtype='PCM_24')
mf = mido.MidiFile(ticks_per_beat=480)
t0 = mido.MidiTrack([mido.MetaMessage('set_tempo', tempo=mido.bpm2tempo(BPM))]); mf.tracks.append(t0)
for ch, (name, ev) in enumerate(midi.items()):
    tr = mido.MidiTrack([mido.MetaMessage('track_name', name=name)]); mf.tracks.append(tr); q = []
    for t, d, m, vel in ev: q += [(t, 1, m, vel), (t+d*.98, 0, m, 0)]
    last = 0
    for t, on, m, vel in sorted(q):
        tk = int(round(t*BPM/60*480)); c = 9 if name == 'Drums' else ch
        tr.append(mido.Message('note_on', note=m, velocity=min(vel, 127), time=max(0, tk-last), channel=c)); last = max(last, tk)
mf.save(HERE+'/Down in the Dirt.mid')

# ---------- Messung ----------
m = pyln.Meter(SR); I = m.integrated_loudness(M); tp = 20*np.log10(np.abs(resample_poly(M, 8, 1, axis=0)).max())
print(f'Laenge {len(M)/SR:.1f}s  LUFS-I {I:.2f}  TP {tp:.2f}  PLR {tp-I:.1f}')
P = lambda x: (x**2).mean(); tot = P(M)
for a, b in ((20, 95), (95, 350), (350, 2000), (2000, 5000), (5000, 8000), (8000, 16000)): print(a, b, round(10*np.log10(P(sosfiltfilt(butter(4, [a, b], 'band', fs=SR, output='sos'), M, axis=0))/tot), 1))
sd = (M[:, 0]-M[:, 1])/2; md = M.mean(1); lo_ = butter(4, 150, fs=SR, output='sos')
print('Side<150', round(10*np.log10(P(sosfiltfilt(lo_, sd))/P(sosfiltfilt(lo_, md))), 1))
for n, a, b in (('Intro',0,16),('Groove',16,32),('MiniBreak',32,40),('Drop1',40,72),('Zwischen',72,80),('Break',80,96),('Drop2',96,128),('Ausklang',128,144),('Outro',144,160)):
    r = slice(end(a), end(b)); print(n, 'LUFS', round(m.integrated_loudness(M[r]), 1), {k: round(10*np.log10(P(S[k][r])+1e-12), 0) for k in S})
