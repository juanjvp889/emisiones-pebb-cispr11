from pathlib import Path
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from scipy.signal import welch

root = Path(__file__).resolve().parent
samples = 1_000_000
fs = 1_000_000
length = 16384
navy, teal, copper = "#213d60", "#007d73", "#b55320"
def advance(state):
    return ((state << 1) | (((state >> 19) ^ (state >> 16)) & 1)) & 0xFFFFF

def signal(method):
    out = np.zeros(samples, dtype=float)
    t = 0
    r, p = 0xABCDE, 0x54321
    period, active, end = 100, 20, True
    while t < samples:
        start = t + (period-active if end else 0)
        out[start:min(start+active,samples)] = 1
        t += period
        if method == "fixed":
            continue
        r = advance(r)
        period = 90 + r % 21
        if method == "frequency":
            active = period - (80*period+50)//100
        else:
            p = advance(p)
            active = (20*period+50)//100
            end = bool(p & 1)
    return out

spectra = []
for method in ("fixed","frequency","rll"):
    sig = signal(method)
    f, s = welch(sig,fs,window="hann",nperseg=length,noverlap=length//2,
                 detrend="constant",scaling="density",average="mean")
    spectra.append(s)
    print(method, "mean=",sig.mean(), "integrated PSD=",np.sum(s)*(f[1]-f[0]))
f = f/1000.
ref = spectra[0][(f>=8)&(f<=12)].max()
db = [10*np.log10(np.maximum(s/ref,1e-14)) for s in spectra]
plt.rcParams.update({"font.family":"DejaVu Sans","font.size":10,
                     "axes.spines.top":False,"axes.spines.right":False,"axes.edgecolor":"#859098"})
fig, ax = plt.subplots(1,2,figsize=(9.8,4.1),gridspec_kw={"width_ratios":[1.4,1]})
fig.subplots_adjust(left=.085,right=.975,top=.72,bottom=.17,wspace=.22)
for i,(a,(lo,hi),ttl) in enumerate(zip(ax,[(5,45),(8,12)],["(a)  Fundamental y primeros armónicos","(b)  Entorno de la fundamental"])):
    for j in (1,2,0):
        a.plot(f,db[j],color=(navy,teal,copper)[j],lw=(1.05,1.42,1.32)[j],
               linestyle=("--","-","-")[j],label=("PWM convencional","RCFMFD","RCFRPPMFD con RLL")[j],zorder=(4,2,3)[j])
    a.set_xlim(lo,hi); a.set_ylim(-45,3)
    a.set_xticks([5,10,15,20,25,30,35,40,45] if i==0 else [8,9,10,11,12])
    a.set_yticks([-40,-30,-20,-10,0])
    a.set_xlabel("Frecuencia (kHz)")
    a.grid(axis="y",color="#e1e6e8",lw=.7)
    a.set_title(ttl,loc="left",fontsize=11,weight="bold",pad=8,color="#263b46")
ax[0].set_ylabel("Densidad espectral relativa (dB)")
handles,labels=ax[0].get_legend_handles_labels()
fig.legend([handles[i] for i in [2,0,1]],[labels[i] for i in [2,0,1]],
           loc="upper left",bbox_to_anchor=(.075,.967),ncol=3,frameon=False,fontsize=10.8)
fig.savefig(root/"espectro_logico_pebb.png",dpi=300,bbox_inches="tight",pad_inches=.11,facecolor="white")
