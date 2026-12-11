"""Figuras de datos y paneles de cobertura de las adquisiciones del ESR-7."""
from pathlib import Path
import numpy as np
import pandas as pd
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.colors import TwoSlopeNorm
from matplotlib.lines import Line2D
from matplotlib.ticker import FuncFormatter
from reanalizar import ROOT, CODES, MODES, PORTS, LINES, samples

FOLDER=ROOT/'figuras'
COL={'PWM':'#26465E','RCFMFD':'#B44723','RLL':'#00796F','Fondo':'#A4A9AC'}
STYLE={'PWM':'-','RCFMFD':'-','RLL':'-','Fondo':'-'}
NAMES={'PWM':'PWM convencional','RCFMFD':'RCFMFD','RLL':'RCFRPPMFD con RLL','Fondo':'Fondo'}
plt.rcParams.update({'font.size':9.2,'axes.labelsize':9.2,'axes.titlesize':10,
 'axes.spines.top':False,'axes.spines.right':False,'axes.labelcolor':'#243943',
 'axes.edgecolor':'#82919A','xtick.color':'#32454F','ytick.color':'#32454F',
 'legend.frameon':False,'pdf.fonttype':42,'savefig.facecolor':'white'})

def comma(x,pos=None):
    return f'{x:g}'.replace('.',',')

def put_legend(fig,keys,bottom=.0):
    objs=[Line2D([],[],color=COL[c],lw=2,label=NAMES[c]) for c in keys]
    fig.legend(handles=objs,loc='lower center',bbox_to_anchor=(.5,bottom),
               ncol=len(keys),handlelength=1.8,columnspacing=1.4)

def bins(f,l,count,log=False):
    edges=(np.geomspace if log else np.linspace)(f[0],f[-1],count+1)
    edges[-1]=np.nextafter(f[-1],np.inf)
    idx=np.searchsorted(f,edges)
    out=[j+int(np.argmax(l[j:k])) for j,k in zip(idx[:-1],idx[1:]) if k>j]
    return f[out]/1e6,l[out]

def save(fig,name):
    fig.savefig(FOLDER/(name+'.pdf'),bbox_inches='tight',pad_inches=.055)
    fig.savefig(FOLDER/(name+'.png'),dpi=205,bbox_inches='tight',pad_inches=.055)
    plt.close(fig)

def pks_conducted(scans):
    fig,axes=plt.subplots(4,2,figsize=(7.5,8.8),sharex=True,sharey=True)
    fig.subplots_adjust(hspace=.40,wspace=.13,bottom=.11,top=.97,left=.11,right=.98)
    for r,(mode,port) in enumerate((m,p) for m in MODES for p in PORTS):
        s=samples(scans,'Conducidas',mode,port)
        for j,line in enumerate(LINES):
            ax=axes[r,j]
            k=('Conducidas','Fondo','','','',-1,-1,line,'Fondo')
            f,y,_=scans[k]; ax.plot(*bins(f,y,195,True),color=COL['Fondo'],lw=.65)
            for c in CODES[:2]:
                f,y,_=s[c][(line,)];ax.plot(*bins(f,y,195,True),color=COL[c],lw=.95,alpha=.93)
            ax.set(xscale='log',xlim=(.15,30),ylim=(10,88));ax.grid(axis='y',color='#DDE3E5',lw=.55)
            ax.set_title(f'{mode} · {port} · {line}',loc='left',weight='bold')
            ax.set_xticks([.15,.5,1,2,5,10,30],labels=['0,15','0,5','1','2','5','10','30'])
            ax.set_yticks([20,40,60,80]);ax.minorticks_off()
            if r==3: ax.set_xlabel('Frecuencia (MHz)')
    fig.text(.014,.54,'Tensión de perturbación PK (dBµV)',rotation=90,va='center')
    put_legend(fig,['PWM','RCFMFD','Fondo'])
    save(fig,'conducidas_por_conductor')

def pks_radiated(scans):
    fig,axs=plt.subplots(2,2,figsize=(7.7,5.9))
    fig.subplots_adjust(hspace=.58,wspace=.2,bottom=.16,top=.95,left=.11,right=.99)
    configs=[('Elevador','Bicónica',CODES),('Reductor','Log',CODES),
             ('Elevador','Log',('PWM','RCFMFD')),('Elevador','Log',('PWM','RLL'))]
    for ax,(mode,a,cs) in zip(axs.flat,configs):
        s=samples(scans,'Radiadas',mode,antenna=a)
        gs=set.intersection(*(set(s[c]) for c in cs))
        for c in cs:
            f=s[c][next(iter(gs))][0];env=np.max([s[c][g][1] for g in gs],axis=0)
            ax.plot(*bins(f,env,280),color=COL[c],lw=.85,alpha=.91)
        ax.set_title(f'{mode} · {("bicónica" if a=="Bicónica" else "log-periódica")}\n{len(gs)} geometrías comunes',loc='left',weight='bold',fontsize=9.7)
        ax.set_ylim(20,98);ax.set_yticks([20,40,60,80]);ax.set_xlim(f[0]/1e6,f[-1]/1e6)
        ax.set_xticks([30,75,125,175,200] if a=='Bicónica' else [200,400,600,800,1000])
        ax.grid(axis='y',color='#DDE3E5',lw=.55)
        ax.set_xlabel('Frecuencia (MHz)')
    fig.text(.012,.55,'Campo eléctrico PK (dBµV/m)',rotation=90,va='center')
    put_legend(fig,CODES)
    save(fig,'radiadas_geometrias_comunes')

def qp_matriz(fin):
    block=fin.query("antena=='Bicónica' and pol=='V' and 35000000<=f_Hz<=40000000")
    geo=block.groupby(['metodo','giro','altura']).nivel.max()
    fig,axs=plt.subplots(1,3,figsize=(8,2.95),sharey=True)
    fig.subplots_adjust(wspace=.14,left=.075,right=.985,top=.77,bottom=.23)
    cmap=plt.get_cmap('RdBu_r').copy();cmap.set_bad('#EFF1F1')
    for ax,c in zip(axs,CODES):
        mat=np.array([[geo.get((c,g,h),np.nan) for g in (0,90,180,270)] for h in (4,3,2,1)])
        ax.imshow(mat,cmap=cmap,norm=TwoSlopeNorm(vmin=44,vcenter=50,vmax=56),aspect='auto')
        for (y,x),v in np.ndenumerate(mat):
            t='–' if np.isnan(v) else f'{v:.1f}'.replace('.',',')
            ax.text(x,y,t,ha='center',va='center',fontsize=8.5,
                    weight='bold' if v>50 else 'normal',color='white' if v>53.8 or v<46.4 else '#152D39')
        ax.set_xticks(range(4),labels=['0°','90°','180°','270°'])
        ax.set_yticks(range(4),labels=['4','3','2','1']);ax.set_title(NAMES[c],fontsize=9.4,weight='bold',pad=7)
        for sp in ax.spines.values(): sp.set_visible(False)
        ax.tick_params(length=0)
    axs[0].set_ylabel('Altura (m)');fig.text(.5,.07,'Giro de la tornamesa',ha='center')
    save(fig,'radiadas_35_40')

def caso_712(scans,fin):
    k=('Radiadas','Elevador','','Log','V',90,2,'','RCFMFD');f,y,_=scans[k]
    subset=(f>=704e6)&(f<=715e6)
    q=fin.query("modo=='Elevador' and antena=='Log' and metodo=='RCFMFD' and pol=='V' and giro==90 and altura==2 and 704e6<=f_Hz<=715e6")
    fig,ax=plt.subplots(figsize=(7.5,3.25));fig.subplots_adjust(bottom=.2)
    ax.plot(f[subset]/1e6,y[subset],color=COL['PWM'],lw=1.15,label='Exploración PK')
    ax.scatter(q.f_Hz/1e6,q.nivel,s=42,marker='D',color=COL['RCFMFD'],zorder=5,label='Lectura final QP')
    ax.axhline(57,color='#58616A',ls='--',lw=1,label='Referencia QP a 3 m')
    ax.annotate('89,65 dBµV/m',xy=(712.12,89.65),xytext=(710.4,94),ha='right',fontsize=9,
                arrowprops={'arrowstyle':'-','color':COL['RCFMFD']})
    ax.set(xlim=(704,715),ylim=(28,100),ylabel='Campo eléctrico (dBµV/m)',xlabel='Frecuencia (MHz)')
    ax.grid(axis='y',lw=.55,color='#DDE3E5');ax.legend(loc='upper left',fontsize=8.5)
    save(fig,'radiadas_detalle_712')
    
def plot_all(manifest,scans,fin,summary,detail,main,paired,extreme):
    FOLDER.mkdir(exist_ok=True)
    pks_conducted(scans);pks_radiated(scans);qp_matriz(main);caso_712(scans,main)
