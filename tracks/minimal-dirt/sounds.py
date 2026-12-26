"""Klangbausteine: Filter, Drums, Vocal-Tuning."""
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
