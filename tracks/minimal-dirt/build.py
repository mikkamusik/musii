"""Minimal Dirt - minimal/underground tech house, 126 BPM, G#-Moll.
python3 build.py <ausgabe>  -> Ableton-Live-12-Projekt (Loops + .als) und Vorschau-Mix."""
import copy, gzip, io, zipfile, xml.etree.ElementTree as ET
from sounds import *
BEAT = 60/BPM; PRJ = OUT+'/Minimal Dirt V4 Project'; SMP = PRJ+'/Samples/Imported'
os.makedirs(SMP, exist_ok=True); os.makedirs(PRJ+'/Ableton Project Info', exist_ok=True)
class Loop:
    """Nahtloser Loop: Ausklaenge laufen am Ende in den Anfang."""
    def __init__(s, bars): s.bars = bars; s.n = int(round(bars*4*BEAT*SR)); s.x = np.zeros((s.n, 2))
    def add(s, y, step, g=1., pan=0., shift=0.):
        if y.ndim == 1: y = np.stack([y*np.cos((pan+1)*np.pi/4), y*np.sin((pan+1)*np.pi/4)], 1)*2**.5
        i = int(round((step*ST+((SWING-.5)*2*ST if int(step) % 2 else 0)+shift)*SR))
        np.add.at(s.x, (np.arange(i, i+len(y)) % s.n), y*g); return s
def circ(f, x):                                 # Effekt zyklisch anwenden
    return f(np.concatenate([x, x, x]))[len(x):2*len(x)]
def dly(x, steps, fb, n, lo=350, hi=2800):
    m = circ(lambda z: bp(z, lo, hi), x.mean(1)); o = np.zeros_like(x)
    for k in range(1, n+1): o[:, k % 2] += np.roll(m, int(k*steps*ST*SR))*fb**(k-1)
    return o
def ir(d, lo, hi):
    n = int(d*3*SR); x = bp(rng.standard_normal((n, 2)), lo, hi)*np.exp(-np.arange(n)/SR/(d/2.2))[:, None]
    return x/np.sqrt((x**2).sum(0))
def rv(x, i, pre=.012):
    o = np.zeros_like(x); y = np.stack([fftconvolve(x[:, c], i[:, c]) for c in (0, 1)], 1)
    np.add.at(o, (np.arange(len(y))+int(pre*SR)) % len(x), y); return o
room, plate = ir(.35, 400, 7000), ir(1.8, 400, 5000)
def ducked(x, depth, hold, rel):
    u = (np.arange(len(x))/SR) % BEAT; g = 1-depth*np.where(u < hold, 1, .5+.5*np.cos(np.pi*np.clip((u-hold)/rel, 0, 1)))
    a = np.clip((BEAT-u)/.002, 0, 1); return x*(g*a+(1-depth)*(1-a))[:, None]

# ---- Klaenge: trocken, kurz, warm ----
def mkick():
    t = tt(.27); f = hz(32)*2**((30*np.exp(-t/.010)+9*np.exp(-t/.034))/12)
    x = np.tanh(2.1*np.sin(2*np.pi*np.cumsum(f)/SR))*np.where(t < .09, 1, np.exp(-(t-.09)/.045))
    x = fade(norm(x+.13*bp(rng.standard_normal(len(t)), 1800, 8000)*np.exp(-t/.0035)), .0002, .03)
    w = np.hanning(len(x)); return x-w*x.sum()/w.sum()                # DC-frei
def snap():
    t = tt(.16); x = bp(rng.standard_normal(len(t)), 1100, 5200)*(np.exp(-t/.035)+.6*np.exp(-np.abs(t-.009)/.003))
    return fade(norm(np.tanh(1.3*x)), .0003, .03)
KK, SN = mkick(), snap()
c1, c2 = hat(.014, .07), hat(.022, .09); oh = lp(hat(.06, .2), 12500); rd = lp(hat(.16, .42), 10500)
wood, wood2 = drumtone(820, .018, .05, .2), drumtone(1240, .013, .05, .2)
cgL, cgH, cgS = drumtone(hz(56), .075, .12, .1), drumtone(hz(63), .06, .12, .1), drumtone(hz(66), .025, .1, .35)
def glide(m, t, sl): return hz(m)*2**(sl*np.exp(-t/.035)/12)
def sub(m, l, sl=0.):                            # tiefer Sinus mit Gleiten, leicht gesaettigt
    t = tt(l*ST*.97); p = 2*np.pi*np.cumsum(glide(m, t, sl))/SR
    return fade(np.tanh(1.5*np.sin(p))/np.tanh(1.5), .006, .03)
def warm(m, l, v, sl=0.):                        # Reese + FM, dreckig, Filter macht pro Note auf
    t = tt(l*ST*.97); f = glide(m+12, t, sl); p = np.cumsum(f)/SR; saw = lambda q: 2*((p*q) % 1)-1
    x = saw(1)+.8*saw(1.007)+.6*np.sign(np.sin(np.pi*2*p*.5))+.8*np.sin(2*np.pi*p+2.2*np.sin(2*np.pi*p))
    y = svf(np.tanh(.9*x), 190+(550+1300*v)*np.exp(-t/(.06+.05*v)), 2.3)
    y = np.tanh(2.4*(y+.25*np.abs(y))); return fade(hp(y-y.mean(), 85)*(.6+.4*v), .004, .03)
def chord(ms, d=.16):
    t = tt(d); x = np.zeros((len(t), 2))
    for m in ms:
        for c in (0, 1): x[:, c] += 2*((hz(m)*(1.0025 if c else .9975)*t) % 1)-1
    for c in (0, 1): x[:, c] = svf(x[:, c].copy(), 260+1300*np.exp(-t/.04), 1.3)
    return fade(hp(x, 200)*np.exp(-t/.07)[:, None], .003, .04)

L = {}; NOTES = {}
def drum(name, bars, hits, g=1.): 
    l = Loop(bars)
    for b in range(bars):
        for h in hits(b): l.add(h[0], b*16+h[1], h[2]*rng.uniform(.93, 1.06), h[3] if len(h) > 3 else 0, h[4] if len(h) > 4 else 0)
    L[name] = l
L['Kick'] = Loop(1); [L['Kick'].add(KK, q*4) for q in range(4)]
L['Kick Fill'] = Loop(1); [L['Kick Fill'].add(KK, s, g) for s, g in ((0, 1), (4, 1), (8, 1), (11, .8))]
CLP = clap(); TL, TM, TH = [np.tanh(2*drumtone(hz(m), d, .35, .12))/np.tanh(2) for m, d in ((44, .10), (51, .08), (56, .07))]
GH = fade(bp(rng.standard_normal(int(.05*SR)), 1500, 6500)*np.exp(-tt(.05)/.014), .0005, .01); GH = norm(GH)
def claps(b):
    h = [(CLP, 4, 1), (CLP, 12, 1), (SN, 4, .6), (SN, 12, .6), (GH, 7, .28, .25), (GH, 9, .2, -.25)]
    return h+([(SN, 14, .35, .2), (GH, 15, .4, -.2)] if b % 4 == 3 else [])
drum('Clap', 4, claps); L['Clap'].x += .16*rv(L['Clap'].x, room)
def hats(b): return [(c1 if s % 4 != 2 else c2, s, (.55, .38, .85, .70)[s % 4]*(.5 if s in (5, 12) else 1), -.2) for s in range(16)]+([(c1, 15.5, .4, -.2)] if b % 2 else [])
drum('Hats', 4, hats)
drum('Shaker', 2, lambda b: [(SH, s, (.45, .7, 1, .8)[s % 4], .35, -.010) for s in range(16)])
OHL = lp(hat(.095, .22), 13500)
drum('Open Hat', 2, lambda b: [(OHL, q*4+2, 1, .1) for q in range(4)]+([(OHL, 15, .4, .1)] if b else []))
drum('Ride', 1, lambda b: [(rd, q*4+2, .9, -.3) for q in range(4)]+[(rd, q*4, .5, -.3) for q in range(4)])
P1 = {0: [(3, wood, .9, -.45), (6, wood2, .55, .45), (11, wood, .75, -.45), (14, wood2, .4, .45)], 1: [(1, wood2, .4, .45), (3, wood, .9, -.45), (9, wood2, .6, .45), (14, wood, .7, -.45), (15, wood2, .4, .45)]}
drum('Wood', 2, lambda b: [(y, s, g, p) for s, y, g, p in P1[b]])
P2 = {0: [(3, TL, .8, 0), (6, TH, .6, .25), (10, TM, .9, -.2), (13, cgH, .5, .3)], 1: [(3, TL, .8, 0), (7, TH, .7, .25), (10, TM, .7, -.2), (14, TL, .9, 0), (15, cgS, .6, .3)]}
P2[2] = P2[0]; P2[3] = P2[1]+[(11, TH, .6, .25), (13, TM, .8, -.2)]
drum('Conga', 4, lambda b: [(y, s, g, p) for s, y, g, p in P2[b]])
drum('Drum Fill', 1, lambda b: [(GH, 8, .5), (TH, 10, .7, .3), (TH, 11, .8, .3), (TM, 12, .9, -.2), (TM, 13, .8, -.2), (TL, 14, 1, 0), (TL, 15, .9, 0), (SN, 13, .5), (SN, 15, .8)])
for k in ('Wood', 'Conga', 'Drum Fill'): L[k].x += .12*rv(L[k].x, room)
# Bass: wenige Noten, viel Luft. A = Grundgroove, B = Variation
BA = [(2, 32, 1.8, .7), (6, 32, 1.9, .5, 3.), (10, 32, 1, .2), (11, 32, .9, .4), (13, 35, .9, .8), (14, 30, 1.9, .9, 5.),
      (18, 32, 1.8, .7), (22, 32, 1.9, .5, 3.), (26, 30, 1.8, .6), (29, 30, .9, .3), (30, 32, 1.9, 1., -2.)]
BB = BA[:7]+[(22, 37, 1.6, 1., -2.), (25, 35, .8, .5), (26, 32, 1.8, .7), (29, 30, .9, .4), (30, 30, 1.9, 1., 5.)]
for nm, pat in (('A', BA), ('B', BA+[(s+32, *q) for s, *q in BB])):
    bars = 2 if nm == 'A' else 4; s_, w_ = Loop(bars), Loop(bars)
    for s, m, l, v, *sl in pat: s_.add(sub(m, l, *sl), s); w_.add(warm(m, l, v, *sl), s)
    wd = w_.x.copy(); wd = circ(lambda z: hp(z, 450), wd); d9 = int(.011*SR)
    w_.x += np.stack([np.roll(wd[:, 0], d9), -np.roll(wd[:, 0], d9)], 1)*.3
    s_.x = ducked(s_.x, 1, .12, .10); w_.x = ducked(w_.x, .95, .08, .11); L['Sub '+nm] = s_; L['Bass '+nm] = w_; NOTES['Sub '+nm] = (bars, [p[:4] for p in pat])
# Vocal: natuerliche Lage (G#2-H2), kurze Silben, Dub-Delay
VA = [(2, 'down', 56, 1.8), (7, 'down', 56, .9), (8, 'down', 59, 2.4), (18, 'inn', 54, 1), (19, 'the', 54, 1), (20, 'dirt', 56, 2.6)]
VB = VA+[(34, 'down', 56, 1.8), (39, 'down', 56, .9), (40, 'down', 61, 1.6), (43, 'down', 59, 1.6), (50, 'inn', 54, 1), (51, 'the', 54, 1), (52, 'dirt', 51, 3)]
for nm, pat, bars in (('A', VA, 8),):          # nur einmal je 8 Takte
    l = Loop(bars)
    for s, w, m, d in pat:
        y = tune(w, m, d*ST, 1., .6 if w == 'dirt' else 0.); l.add(np.tanh(1.8*hp(y, 130))/1.6, s)
    x = l.x; l.x = x+dly(x, 3, .55, 7)*.38+rv(x, plate)*.10; L['Vox Hook '+nm] = l; NOTES['Vox Hook '+nm] = (bars, [(s, m, d, .8) for s, _, m, d in pat])
def cut(a, b):
    x = V[int(a*SR):int(b*SR)]; return fade(np.tanh(1.8*hp(x/np.sqrt((x**2).mean())*.15, 130))/1.6, .005, .04)
l = Loop(8); [l.add(cut(a, b), s) for a, b, s in ((8.22, 9.28, 2), (9.48, 10.50, 34), (10.82, 12.0, 66))]
l.x = l.x+dly(l.x, 3, .5, 6)*.3+rv(l.x, plate)*.14; L['Vox Talk'] = l
l = Loop(8); l.add(cut(13.88, 14.72), 10); l.x = l.x+dly(l.x, 3, .55, 7)*.4+rv(l.x, plate)*.15; L['Vox Whisper'] = l
l = Loop(8); l.add(cut(.14, 2.04), 0); l.x = l.x+dly(l.x, 3, .45, 5)*.25+rv(l.x, plate)*.10; L['Vox Satz'] = l   # ganzer Satz, ungeschnitten
# Dub-Akkord, Atmo, Uebergaenge
l = Loop(4); l.add(chord((56, 59, 63, 66)), 3); l.add(chord((56, 59, 63, 66)), 38, .6)
l.x = ducked(l.x+dly(l.x, 3, .62, 9)*.6+rv(l.x, plate)*.35, .4, .05, .2); L['Dub Chord'] = l
l = Loop(4); nz = circ(lambda z: bp(z, 500, 5000), rng.standard_normal((l.n, 2))); ck = (rng.random((l.n, 2)) < .00006)*rng.uniform(.5, 1, (l.n, 2))
l.x = nz*.05*(1+.4*np.sin(2*np.pi*np.arange(l.n)/l.n))[:, None]+circ(lambda z: bp(z, 900, 6000), ck*2.5); L['Vinyl'] = l
l = Loop(8); u = np.linspace(0, 1, l.n)
l.x = np.stack([svf(rng.standard_normal(l.n), 300*2**(4.3*u), 1.3) for _ in (0, 1)], 1)*(u**2.2)[:, None]; l.x = fade(hp(l.x, 250), .01, .02); L['Sweep Up'] = l
l = Loop(4); t = np.arange(l.n)/SR; l.x = fade(hp(lp(rng.standard_normal((l.n, 2)), 2600), 200)*np.exp(-t/1.1)[:, None], .002, .2); L['Sweep Down'] = l

# ---- Vocal-Melodie: gehaltene Stimme, durchgehend gebunden, 8 Takte ----
def sing(notes, bars, src='ooh', glide=.045, lift=0):
    n = int(bars*4*BEAT/.005); a, b = SYL[src]; a = int((a+.15)/.005); b = int((b-.18)/.005); w = b-a
    idx = np.arange(n) % (2*w); idx = a+np.where(idx < w, idx, 2*w-1-idx)          # Pendel durch den Vokal
    f = np.zeros(n); amp = np.zeros(n); tm = np.arange(n)*.005
    for i, (s, m, l) in enumerate(notes):
        i0, i1 = int(s*ST/.005), int((s+l)*ST/.005); f[i0:] = m+lift; amp[i0:i1] = 1
    f[f == 0] = notes[0][1]+lift; k = int(glide/.005); f = uniform_filter1d(f, 2*k+1, mode='nearest')
    f += .12*np.sin(2*np.pi*4.8*tm)+.05*uniform_filter1d(rng.standard_normal(n), 40)*6
    amp = uniform_filter1d(uniform_filter1d(amp, 23), 23)
    y = pw.synthesize(hz(f), SP[idx].copy(order='C'), AP[idx].copy(order='C'), SR, 5.)
    env = np.sqrt(uniform_filter1d(y**2, 4801))+1e-4; y = y/env*np.interp(np.arange(len(y))/SR, tm, amp)
    N_ = int(round(bars*4*BEAT*SR)); return np.pad(y, (0, max(0, N_-len(y))))[:N_]
MEL = [(4,63,4),(8,66,4),(12,68,12),(24,66,4),(28,63,10), (44,61,4),(48,63,4),(52,59,10),
       (68,63,4),(72,66,4),(76,71,10),(86,68,4),(90,66,10), (104,64,4),(108,63,4),(112,61,6),(118,63,8)]
o1, a1, o2 = sing(MEL, 8), sing(MEL, 8, 'aah'), sing(MEL, 8, 'ooh', lift=-12)
def st(x, l, r_): return np.stack([x*l, x*r_], 1)
m_ = st(o1, 1, 1)+st(np.roll(a1, int(.013*SR)), .45, .12)+st(np.roll(sing(MEL, 8, 'aah', lift=.08), int(.019*SR)), .12, .45)+st(o2, .28, .28)
m_ = circ(lambda z: lp(hp(np.tanh(.9*z), 220), 5200), m_)
l = Loop(8); l.x = ducked(m_+dly(m_, 3, .5, 7)*.42+rv(m_, plate)*.30, .35, .05, .2); L['Vox Melodie'] = l
NOTES['Vox Melodie'] = (8, [(s, m, d, .7) for s, m, d in MEL])
# ---- Atmosphaere: Chor aus derselben Stimme + warme Flaeche + Wind; G#m9 -> Emaj9 ----
hallA = ir(4.5, 250, 5500)
def atmo(bars):
    l = Loop(bars); h = l.n//(bars//4); x = np.zeros((l.n, 2)); u = np.arange(l.n)/SR
    for q in range(bars//4):
        ms = (56, 63, 66, 70) if q % 2 == 0 else (56, 59, 64, 66); g = np.zeros(l.n); g[q*h:(q+1)*h] = 1
        g = circ(lambda z: uniform_filter1d(z, int(1.2*SR)), g)
        for j, m in enumerate(ms):
            v = sing([(0, m, bars*16)], bars, 'aah' if j % 2 else 'ooh'); p = (-.6, .5, -.3, .7)[j]
            x += (v*g)[:, None]*np.array([1-p, 1+p])*.5
            for c in (0, 1): x[:, c] += .30*g*(2*((np.round(hz(m)*(1.002 if c else .998)*l.n/SR)/l.n*SR*u) % 1)-1)
    x = circ(lambda z: lp(hp(z, 190), 1500), x); w = circ(lambda z: bp(z, 350, 1800), rng.standard_normal((l.n, 2)))
    x = x*.6+rv(x, hallA)*1.0; x += w*.12*np.abs(x).max()*(.6+.4*np.sin(2*np.pi*np.arange(l.n)/l.n))[:, None]
    return x
l = Loop(8); at8 = atmo(8); l.x = ducked(at8, .45, .06, .25); L['Atmo'] = l
# ---- Break, 16 Takte: volles Vocal und Atmo gehen langsam auf ----
l = Loop(16); u = np.linspace(0, 1, l.n)
for a, b, s in ((8.22, 10.52, 0), (10.82, 13.65, 32), (.14, 2.04, 64), (8.22, 10.52, 96), (10.82, 13.65, 128), (.14, 2.04, 160), (.14, 2.04, 192), (.14, 2.04, 224)):
    l.add(cut(a, b), s)
x = l.x+dly(l.x, 3, .5, 5)*.32+rv(l.x, plate)*.30
for c in (0, 1): x[:, c] = svf(x[:, c].copy(), 260*2**(5.6*np.clip(u/.92, 0, 1)**1.25), 1.0)
l.x = fade(x*(.55+.45*u)[:, None], .01, .05); L['Vox Break'] = l
l = Loop(16); x = np.concatenate([at8, at8])[:l.n]; x = np.pad(x, ((0, l.n-len(x)), (0, 0)))
for c in (0, 1): x[:, c] = svf(x[:, c].copy(), 300*2**(3.2*u), .9)
l.x = ducked(fade(x*(.7+.3*u)[:, None], .3, .05), .45, .06, .25); L['Atmo Break'] = l
for k in ('Vox Satz', 'Vox Talk', 'Vox Whisper'): del L[k]

# Pegel je Loop (Peak dBFS)
G = {'Kick': -9, 'Kick Fill': -9, 'Clap': -11.5, 'Hats': -15.5, 'Shaker': -19, 'Open Hat': -13.5, 'Ride': -19, 'Wood': -17, 'Conga': -12.5, 'Drum Fill': -10.5,
     'Sub': -12.5, 'Bass': -11, 'Vox Hook': -11.5, 'Vox Melodie': -13, 'Vox Break': -7, 'Atmo': -18, 'Atmo Break': -13.5, 'Vox Talk': -10, 'Vox Satz': -9.5, 'Vox Whisper': -12, 'Dub Chord': -16.5, 'Vinyl': -32, 'Sweep Up': -18, 'Sweep Down': -19}
for k, l in L.items(): l.x -= l.x.mean(0); l.x *= db(G.get(k, G.get(k[:-2]))-5.2)/np.abs(l.x).max(); sf.write(f'{SMP}/{k}.wav', l.x, SR, subtype='PCM_24')

# ---- Arrangement: Spur -> (Takt von, bis, Loop); alle 8 Takte aendert sich genau etwas ----
A = {
 'KICK': [(0,31,'Kick'),(31,32,'Kick Fill'),(32,63,'Kick'),(63,64,'Kick Fill'),(64,87,'Kick'),(87,88,'Kick Fill'),(88,119,'Kick'),(119,120,'Kick Fill'),(120,160,'Kick')],
 'DRUM FILL': [(b, b+1, 'Drum Fill') for b in (23, 31, 47, 63, 87, 103, 119, 135)],
 'SHAKER': [(24,72,'Shaker'),(88,148,'Shaker')],
 'CLAP': [(16,72,'Clap'),(88,152,'Clap')],
 'HATS': [(8,76,'Hats'),(84,156,'Hats')],
 'OPEN HAT': [(24,72,'Open Hat'),(88,144,'Open Hat')],
 'RIDE': [(48,64,'Ride'),(104,128,'Ride')],
 'WOOD': [(4,76,'Wood'),(80,160,'Wood')],
 'TOMS': [(8,72,'Conga'),(92,148,'Conga')],
 'SUB': [(0,32,'Sub A'),(32,72,'Sub B'),(72,88,'Sub A'),(88,144,'Sub B'),(144,160,'Sub A')],
 'BASS': [(0,32,'Bass A'),(32,72,'Bass B'),(72,88,'Bass A'),(88,144,'Bass B'),(144,160,'Bass A')],
 'VOX MELODIE': [(32,48,'Vox Melodie'),(56,72,'Vox Melodie'),(88,112,'Vox Melodie'),(120,136,'Vox Melodie')],
 'VOX CHOPS': [(48,56,'Vox Hook A'),(112,120,'Vox Hook A')],
 'VOX BREAK': [(72,88,'Vox Break')],
 'ATMO': [(8,72,'Atmo'),(72,88,'Atmo Break'),(88,152,'Atmo')],
 'DUB CHORD': [(40,56,'Dub Chord'),(64,92,'Dub Chord'),(104,136,'Dub Chord')],
 'VINYL': [(0,160,'Vinyl')],
 'FX': [(24,32,'Sweep Up'),(32,36,'Sweep Down'),(72,76,'Sweep Down'),(80,88,'Sweep Up'),(88,92,'Sweep Down'),(136,140,'Sweep Down')]}
SEC = [(0,'INTRO'),(16,'GROOVE'),(32,'MELODIE 1'),(48,'GROOVE'),(56,'MELODIE 2'),(72,'BREAK - VOCAL FILTERT REIN'),(88,'DROP + MELODIE 3'),(112,'GROOVE'),(120,'MELODIE 4'),(136,'ABBAU'),(144,'OUTRO')]

# ---- Live-Set aus der eigenen Set-Vorlage ----
z = zipfile.ZipFile(HERE+'/../../mikkaner.als.zip'); root = ET.fromstring(gzip.decompress(z.read('mikkaner.als')))
ls = root.find('LiveSet'); trk = ls.find('Tracks'); old = list(trk)
tA, tM = old[0], [t for t in old if t.tag == 'MidiTrack'][0]
cA = copy.deepcopy(tA.find('.//ArrangerAutomation/Events/AudioClip')); cM = copy.deepcopy(tM.find('.//ArrangerAutomation/Events/MidiClip'))
for t in old: trk.remove(t)
nid = [int(ls.find('NextPointeeId').get('Value'))+100]; cid = [1000]
def setv(e, p, v): e.find(p).set('Value', str(v))
def mktrack(src, name, color):
    t = copy.deepcopy(src); cid[0] += 1; t.set('Id', str(cid[0])); mp = {}
    for e in t.iter():
        if e.get('Id') and (e.tag.endswith('Target') or e.tag == 'Pointee' or e.tag.startswith('ControllerTargets')):
            nid[0] += 1; mp[e.get('Id')] = str(nid[0]); e.set('Id', str(nid[0]))
    for e in t.iter('PointeeId'): e.set('Value', mp.get(e.get('Value'), e.get('Value')))
    for ev in t.findall('.//ArrangerAutomation/Events'):
        for c in list(ev): ev.remove(c)
    setv(t, 'Name/EffectiveName', name); setv(t, 'Name/UserName', name); setv(t, 'Name/Annotation', ''); setv(t, 'Color', color)
    trk.append(t); return t
def place(t, c0, name, a, b, bars, color):
    c = copy.deepcopy(c0); cid[0] += 1; c.set('Id', str(cid[0])); c.set('Time', str(a*4)); n = bars*4
    for p, v in {'CurrentStart': a*4, 'CurrentEnd': b*4, 'Loop/LoopStart': 0, 'Loop/LoopEnd': n, 'Loop/StartRelative': 0, 'Loop/LoopOn': 'true',
                 'Loop/OutMarker': n, 'Loop/HiddenLoopStart': 0, 'Loop/HiddenLoopEnd': n, 'Name': name, 'Annotation': '', 'Color': color,
                 'ScrollerTimePreserver/RightTime': n}.items(): setv(c, p, v)
    t.find('.//ArrangerAutomation/Events').append(c); return c
for i, (tn, clips) in enumerate(A.items()):
    col = (i*5+1) % 70; t = mktrack(tA, f'{i+1:02d} {tn}', col)
    for a, b, k in clips:
        l = L[k]; c = place(t, cA, k, a, b, l.bars, col); f = f'Samples/Imported/{k}.wav'; r = c.find('SampleRef')
        for p, v in {'FileRef/RelativePath': f, 'FileRef/Path': '/Users/mikkamusik/Desktop/Minimal Dirt V4 Project/'+f, 'FileRef/OriginalFileSize': os.path.getsize(f'{PRJ}/{f}'),
                     'FileRef/OriginalCrc': 0, 'DefaultDuration': l.n, 'DefaultSampleRate': SR}.items(): setv(r, p, v)
        w = c.findall('WarpMarkers/WarpMarker')[1]; w.set('SecTime', repr(l.bars*4*BEAT)); w.set('BeatTime', str(l.bars*4))
def midiclip(t, name, a, b, col):
    bars, pat = NOTES[name]; c = place(t, cM, name+' MIDI', a, b, bars, col); kt = c.find('Notes/KeyTracks')
    for e in list(kt): kt.remove(e)
    i = 0
    for ki, m in enumerate(sorted({p[1] for p in pat})):
        k = ET.SubElement(kt, 'KeyTrack', Id=str(ki)); ns = ET.SubElement(k, 'Notes')
        for s, mm, l, v in pat:
            if mm == m:
                i += 1; ET.SubElement(ns, 'MidiNoteEvent', Time=repr(s/4+((SWING-.5)/2 if s % 2 else 0)), Duration=repr(l*.95/4), Velocity=str(int(70+50*v)),
                                      VelocityDeviation='0', OffVelocity='64', Probability='1', IsEnabled='true', NoteId=str(i))
        ET.SubElement(k, 'MidiKey', Value=str(m))
    g = c.find('Notes/NoteIdGenerator/NextId')
    if g is not None: g.set('Value', str(i+1))
for tn, src in (('MIDI SUB+BASS', 'SUB'), ('MIDI VOX MELODIE', 'VOX MELODIE')):
    t = mktrack(tM, tn, 60); [midiclip(t, k, a, b, 60) for a, b, k in A[src]]
ls.find('NextPointeeId').set('Value', str(nid[0]+100))
tp = ls.find('MainTrack').find('.//Tempo'); setv(tp, 'Manual', 126); pid = tp.find('AutomationTarget').get('Id')
for e in ls.find('MainTrack').iter('AutomationEnvelope'):
    if e.find('EnvelopeTarget/PointeeId').get('Value') == pid: [f.set('Value', '126') for f in e.iter('FloatEvent')]
lo = ls.find('Locators/Locators'); l0 = copy.deepcopy(lo[0]); [lo.remove(x) for x in list(lo)]
for i, (b, n) in enumerate(SEC):
    x = copy.deepcopy(l0); x.set('Id', str(i)); setv(x, 'Time', b*4); setv(x, 'Name', n); setv(x, 'IsSongStart', 'true' if not i else 'false'); lo.append(x)
buf = io.BytesIO(); ET.ElementTree(root).write(buf, encoding='UTF-8', xml_declaration=True)
open(PRJ+'/Minimal Dirt V4.als', 'wb').write(gzip.compress(buf.getvalue()))

# ---- Vorschau: liest das fertige .als zurueck und mischt genau dessen Clips ----
r = ET.fromstring(gzip.decompress(open(PRJ+'/Minimal Dirt V4.als', 'rb').read())); n = int(BARS*4*BEAT*SR); mix = np.zeros((n, 2)); cnt = 0
ids = [e.get('Id') for e in r.iter() if e.get('Id') and (e.tag.endswith('Target') or e.tag == 'Pointee')]; assert len(ids) == len(set(ids)), 'doppelte IDs'
assert int(r.find('LiveSet/NextPointeeId').get('Value')) > max(map(int, ids))
cache = {}
for c in r.iter('AudioClip'):
    p = c.find('SampleRef/FileRef/RelativePath').get('Value'); y = cache.setdefault(p, sf.read(PRJ+'/'+p)[0]); cnt += 1
    a, b = [int(round(float(c.find(q).get('Value'))*BEAT*SR)) for q in ('CurrentStart', 'CurrentEnd')]; b = min(b, n); mix[a:b] += y[np.arange(b-a) % len(y)]
print('Clips', cnt, 'Spuren', len(r.find('LiveSet/Tracks')), 'Mix-Peak dBFS', round(20*np.log10(np.abs(mix).max()), 1))
m = pyln.Meter(SR); PRE = mix.copy()
@njit(cache=True)
def rel(g, r):
    o = g.copy()
    for i in range(1, len(g)): o[i] = min(g[i], 1-(1-o[i-1])*r)
    return o
def mst(g):
    y = mix*g; q = np.abs(y); y = np.where(q > .7, np.sign(y)*(.7+.5*np.tanh((q-.7)/.5)), y)
    pk = np.abs(resample_poly(y, 4, 1, axis=0)).max(1).reshape(-1, 4).max(1); w = 144
    gr = -maximum_filter1d(-np.minimum(1, db(-1.1)/np.maximum(pk, 1e-9)), 2*w+1); return y*uniform_filter1d(rel(gr, np.exp(-1/(.06*SR))), w)[:, None]
lo_, hi_ = .5, 10
for _ in range(7):
    g = (lo_*hi_)**.5; lo_, hi_ = (g, hi_) if m.integrated_loudness(mst(g)) < -8.5 else (lo_, g)
M = mst(g); tpk = np.abs(resample_poly(M, 4, 1, axis=0)).max(); M *= min(1, db(-1)/tpk); M = fade(M, .0005, .05)
sf.write(OUT+'/preview.wav', M, SR, subtype='PCM_24')
P = lambda x: (x**2).mean(); I = m.integrated_loudness(M); print('LUFS', round(I, 2), 'TP', round(20*np.log10(np.abs(resample_poly(M, 4, 1, axis=0)).max()), 2), 'DC', M.mean(0), 'gain', g)
print({f'{a}-{b}': round(10*np.log10(P(sosfilt(butter(4, [a, b], 'band', fs=SR, output='sos'), M, axis=0))/P(M)), 1) for a, b in ((20,95),(95,350),(350,2000),(2000,5000),(5000,8000),(8000,16000))})
print([(s, round(m.integrated_loudness(M[int(b*4*BEAT*SR):int((SEC+[(160, '')])[i+1][0]*4*BEAT*SR)]), 1)) for i, (b, s) in enumerate(SEC)])
