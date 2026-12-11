"""Recalcula los resultados de la tesis directamente desde los .DAT del ESR-7.
Uso desde el proyecto: python analisis/reanalizar.py [ruta/al/original.zip]
Requiere Python 3.10+, NumPy, pandas y Matplotlib (para las figuras).
"""
from pathlib import Path, PurePosixPath
from zipfile import ZipFile
import itertools
import re
import sys

import numpy as np
import pandas as pd

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'datos'
CODES = ('PWM', 'RCFMFD', 'RLL')
KEYS = ['dominio','modo','puerto','antena','pol','giro','altura','linea']
GEO = ['pol','giro','altura']
MODES = ('Elevador','Reductor')
PORTS = ('25 V','15 V')
LINES = ('L1','N')
REGIONS = {'Bicónica':(35,40),'Log':(704,715)}
RAW = ROOT / 'datos' / 'originales_esr7.zip'

def labels(path):
    parts = PurePosixPath(path.upper()).parts
    name = parts[-1]
    cond = parts[1]=='CONDUCIDAS'
    ambient = 'AMBIENTE' in name or 'PISO' in name
    mode = 'Fondo' if ambient else ('Elevador' if 'ELEVADOR' in (name if cond else parts[1]) else 'Reductor')
    ref = name if cond else parts[-2]
    code = 'Fondo' if ambient else ('PWM' if 'BASE' in ref else 'RCFMFD' if re.search(r'COD\s*1',ref) else 'RLL')
    record = dict(dominio='Conducidas' if cond else 'Radiadas',modo=mode,metodo=code,
                  puerto='',antena='',pol='',giro=-1,altura=-1,linea='')
    if cond:
        record.update(puerto='' if ambient else ('15 V' if '15V' in name else '25 V'),
                      linea='L1' if 'L1' in name else 'N')
    else:
        record.update(antena='Bicónica' if parts[2]=='BICONICA' else 'Log',pol=parts[-2][0])
        if not ambient:
            m = re.search(r'(\d+)\s*GRADOS?\s+(VERTICAL|HORIZONTAL)\s+(\d+)',name)
            assert m and m[2][0] == record['pol'], path
            record.update(giro=int(m[1]),altura=int(m[3]))
    return record

def read_files(archive):
    entries, spectra, finals = [], {}, []
    with ZipFile(archive) as z:
        for path in sorted(x for x in z.namelist() if x.lower().endswith('.dat')):
            lines = z.read(path).decode('latin1').splitlines()
            groups = [i for i,x in enumerate(lines) if x.startswith('TRACE ') and x.endswith(':') and 'BLANK' not in lines[i+1]]
            hdr = {}
            for row in lines[:groups[0]]:
                fields=row.split(';')
                if len(fields)>1: hdr[fields[0]]=fields[1:-1] if fields[0]=='Transducer' else fields[1]
            m=labels(path)
            k = tuple(m[x] for x in KEYS)+ (m['metodo'],)
            trans=';'.join(filter(None,hdr['Transducer']))
            ok = m['dominio']=='Conducidas' or ('3m'+m['pol']).lower() in trans.lower()
            final='FINAL:' in lines[groups[0]]
            modes=[lines[i+1].split(';')[1] for i in groups]
            detectors={int(lines[i].split()[1].rstrip(':')):lines[i+2].split(';')[1] for i in groups}
            counts=[i for i,x in enumerate(lines) if x.startswith('Values;')]
            row = dict(**m,ruta=path,tipo='Final' if final else 'PK',fecha=hdr['Date'],
                       correccion=trans,elegible=ok,unidad=hdr['y-Unit'],modo_traza=modes[0],
                       barridos_configurados=int(hdr['Scan Count']),rbw_Hz=float(hdr['RBW']),
                       paso_Hz=float(hdr['Step']),tiempo_punto_s=float(hdr['Meas Time']),
                       atenuacion_RF_dB=float(hdr['RF Att']),preamp_dB=float(hdr['Preamp']))
            if final:
                assert len(counts)==1
                n=int(lines[counts[0]].split(';')[1])
                vals=lines[counts[0]+1:]
                assert n==len(vals)
                t=float(next(x for x in lines if x.startswith('Final Meas Time;')).split(';')[1])
                for v in vals:
                    tr,f,l,mar,con,*_=v.split(';')
                    det={'QUASI PEAK':'QP','AVERAGE':'AV'}[detectors[int(tr)]]
                    f=int(float(f)); l=float(l); mar=float(mar)
                    limit=(79 if det=='QP' else 66) if f<500000 else (73 if det=='QP' else 60)
                    if m['dominio']=='Radiadas': limit=50 if f<=230000000 else 57
                    assert abs(l-mar-limit)<0.016, (path,l,mar,limit)
                    if con: assert con==m['linea']
                    finals.append(dict(**m,elegible=ok,fecha=hdr['Date'],detector=det,
                                       f_Hz=f,nivel=l,limite=limit,exceso=mar,ruta=path))
                row.update(puntos=n,tiempo_final_s=t)
            else:
                traces=[]
                for p in counts:
                    n=int(lines[p].split(';')[1])
                    data=[x.split(';',2)[:2] for x in lines[p+1:p+1+n]]
                    traces.append(np.asarray(data,dtype='float64'))
                assert all(d=='MAX PEAK' for d in detectors.values())
                assert all(np.array_equal(traces[0],s) for s in traces[1:])
                assert k not in spectra
                f,l=traces[0].T
                assert np.all(np.diff(f)>0)
                spectra[k]=(f,l,row)
                row.update(puntos=len(f),tiempo_final_s=np.nan)
            entries.append(row)
    return pd.DataFrame(entries),spectra,pd.DataFrame(finals)

def pct(delta):
    return 100*np.expm1(delta*np.log(10)/20)

def samples(spectra,domain,mode,port='',antenna=''):
    sets={}
    for k,(f,x,m) in spectra.items():
        if (m['dominio'],m['modo'],m['puerto'],m['antena'])!=(domain,mode,port,antenna) or not m['elegible']: continue
        geom=(m['pol'],m['giro'],m['altura']) if antenna else (m['linea'],)
        sets.setdefault(m['metodo'],{})[geom]=(f,x,m)
    return sets

def pk_comparison(scans):
    rows=[]; clusters=[]
    for domain,mode,p,a in ([('Conducidas',m,p,'') for m in MODES for p in PORTS]+
                            [('Radiadas','Elevador','','Bicónica'),('Radiadas','Elevador','','Log'),('Radiadas','Reductor','','Log')]):
        S=samples(scans,domain,mode,p,a)
        shared=set.intersection(*(set(S[c]) for c in CODES))
        for code in CODES[1:]:
            common=set(S['PWM']) & set(S[code])
            samplesets=[('por par',common)] if not a else [('por par',common),('común a tres',shared)]
            if a=='Bicónica': samplesets=[('común a tres',shared),('por par',common)]
            for label,G in samplesets:
                if not G: continue
                metrics=[]; vec=[]; near=[]; tails=[]
                for g in sorted(G):
                    f,b,bm=S['PWM'][g]; f2,x,xm=S[code][g]
                    assert np.array_equal(f,f2)
                    delta=x-b
                    if a: low,high=REGIONS[a]
                    else: low,high=(4,6) if p=='25 V' else (2,3)
                    win=(f>=low*1e6)&(f<=high*1e6)
                    dpk=x[win].max()-b[win].max()
                    dp95=np.percentile(x,95)-np.percentile(b,95)
                    med=np.median(delta)
                    metrics.append(dict(dominio=domain,modo=mode,puerto=p,antena=a,metodo=code,
                              conjunto=label,geometria=' '.join(map(str,g)),fecha_PWM=bm['fecha'],fecha_metodo=xm['fecha'],
                              misma_fecha=bm['fecha']==xm['fecha'],n=len(f),mediana_dB=med,porcentaje=pct(med),
                              diferencia_P95_dB=dp95,banda_picos_MHz=f'{low}–{high}',delta_max_banda_dB=dpk,
                              max_PWM=float(b[win].max()),f_max_PWM_Hz=f[win][b[win].argmax()],
                              max_metodo=float(x[win].max()),f_max_metodo_Hz=f[win][x[win].argmax()]))
                    vec.append(delta);near.append(dpk);tails.append(dp95)
                clusters.extend(metrics)
                d=np.concatenate(vec); med=np.median(d)
                rows.append(dict(dominio=domain,modo=mode,puerto=p,antena=a,metodo=code,conjunto=label,
                            unidades=len(G),pares=len(d),mediana_dB=med,porcentaje=pct(med),
                            P95_delta_dB=float(np.percentile(d,95)),mediana_dif_P95_niveles_dB=np.median(tails),
                            mediana_delta_max_banda_dB=np.median(near)))
    return pd.DataFrame(rows),pd.DataFrame(clusters)

def sensitivity(scans):
    rows=[]
    for mode,port in itertools.product(MODES,PORTS):
        S=samples(scans,'Conducidas',mode,port)
        result={}
        for line in LINES:
            f,b,_=S['PWM'][(line,)]; f2,x,_=S['RCFMFD'][(line,)]
            fb,noise,_=scans[('Conducidas','Fondo','','','',-1,-1,line,'Fondo')]
            assert np.array_equal(f,fb) and np.array_equal(f,f2)
            for label,mask in [('Fondo + 6 dB',(b>=noise+6)&(x>=noise+6)),('0,15–0,50 MHz',f<.5e6),('0,50–5 MHz',(f>=.5e6)&(f<5e6)),('5–30 MHz',f>=5e6)]:
                result.setdefault(label,[]).append((x-b)[mask])
        for label,v in result.items():
            a=np.concatenate(v);med=np.median(a)
            rows.append(dict(modo=mode,puerto=port,criterio=label,n=len(a),mediana_dB=med,porcentaje=pct(med)))
    S=samples(scans,'Radiadas','Elevador',antenna='Bicónica')
    fb,noise,_=scans[('Radiadas','Fondo','','Bicónica','H',-1,-1,'','Fondo')]
    for c in CODES[1:]:
        vals=[]
        for g in sorted(set(S['PWM'])&set(S[c])):
            if g[0]!='H': continue
            f,b,_=S['PWM'][g];f2,x,_=S[c][g]
            assert np.array_equal(f,fb) and np.array_equal(f,f2)
            mask=(b>=noise+6)&(x>=noise+6);vals.append((x-b)[mask])
        a=np.concatenate(vals);med=np.median(a)
        rows.append(dict(modo='Elevador',puerto='Bicónica H · '+c,criterio='Fondo + 6 dB',n=len(a),mediana_dB=med,porcentaje=pct(med)))
    return pd.DataFrame(rows)

def final_analysis(fin,scans):
    groups=KEYS+['detector','f_Hz']
    # If two final readings shared the same key, we would need to justify a pooling rule.
    assert not fin.duplicated(groups+['metodo']).any()
    eligible=fin[fin.elegible].copy()
    sets={}
    for mode,a in [('Elevador','Bicónica'),('Elevador','Log'),('Reductor','Log')]:
        ss=samples(scans,'Radiadas',mode,antenna=a)
        sets[mode,a]=set.intersection(*(set(ss[c]) for c in CODES))
    geom=lambda r:(r.pol,r.giro,r.altura)
    israd=eligible.dominio.eq('Radiadas')
    isb=eligible.antena.eq('Bicónica')
    matchgeo=eligible.apply(lambda r:geom(r) in sets.get((r.modo,r.antena),set()),axis=1)
    # Use the same 23 biconical geometries for all three methods, also in peak tables.
    main=eligible[(~isb | matchgeo) & (israd | eligible.metodo.ne('RLL'))].copy()
    main['PK_mismo_punto']=np.nan
    for key,df in main.groupby(KEYS+['metodo'],sort=False):
        if key not in scans: continue
        f,x,meta=scans[key]
        df=df.loc[df.fecha.eq(meta['fecha'])]
        if df.empty: continue
        idx=np.searchsorted(f,df.f_Hz)
        assert np.all(f[idx]==df.f_Hz)
        main.loc[df.index,'PK_mismo_punto']=x[idx]
    main['final_menos_PK']=main.nivel-main.PK_mismo_punto
    piv=main.pivot(index=groups,columns='metodo',values='nivel').reset_index()
    paired=[]
    for c in CODES[1:]:
        z=piv.dropna(subset=['PWM',c]).copy()
        z['metodo_comparado']=c; z['nivel_metodo']=z[c]; z['delta_dB']=z[c]-z.PWM
        paired.append(z[groups+['PWM','metodo_comparado','nivel_metodo','delta_dB']])
    paired=pd.concat(paired,ignore_index=True)
    fechas=main[groups+['metodo','fecha']]
    paired=paired.merge(fechas[fechas.metodo.eq('PWM')].drop(columns='metodo').rename(columns={'fecha':'fecha_PWM'}),on=groups,validate='many_to_one')
    paired=paired.merge(fechas.rename(columns={'metodo':'metodo_comparado','fecha':'fecha_metodo'}),on=groups+['metodo_comparado'],validate='one_to_one')
    paired['misma_fecha']=paired.fecha_PWM.eq(paired.fecha_metodo)
    return main,paired

def run(archive):
    OUT.mkdir(exist_ok=True)
    manifest,scans,fin=read_files(archive)
    summary,detail=pk_comparison(scans)
    main,paired=final_analysis(fin,scans)
    buckets=['dominio','modo','puerto','antena','metodo','detector']
    extreme=main.loc[main.groupby(buckets).exceso.idxmax()].copy()
    counts=main.groupby(buckets).exceso.agg(n='size',sobre=lambda x:(x>0).sum()).reset_index()
    extreme=extreme.merge(counts,on=buckets)
    both=manifest[manifest.tipo.eq('Final')].set_index(KEYS+['metodo'])
    cover=[]
    for mode,a in [('Elevador','Bicónica'),('Elevador','Log'),('Reductor','Log')]:
        S=samples(scans,'Radiadas',mode,antenna=a)
        for c,pol,giro,h in itertools.product(CODES,('H','V'),(0,90,180,270),(1,2,3,4)):
            k=('Radiadas',mode,'',a,pol,giro,h,'',c)
            yes=k in scans
            cover.append(dict(modo=mode,antena=a,metodo=c,pol=pol,giro=giro,altura=h,
                              recorrido=True,PK_exportado=yes,final_exportado=k in both.index,
                              n_lecturas_finales=int(both.loc[k,'puntos']) if k in both.index else 0,
                              PK_elegible=(pol,giro,h) in S[c],
                              geometria_comun_tres=all((pol,giro,h) in S[m] for m in CODES)))
    for title,table in [('inventario_DAT',manifest),('lecturas_finales_originales',fin),
        ('cobertura',pd.DataFrame(cover)),('resumen_PK',summary),('detalle_PK',detail),('sensibilidad_fondo_bandas',sensitivity(scans)),
        ('finales_analisis',main),('pares_finales',paired),('extremos_finales',extreme)]:
        if 'dominio' in table and 'metodo' in table:
            table=table.copy()
            table['condicion']=np.select(
                [table.modo.eq('Fondo'),table.dominio.eq('Conducidas') & table.metodo.eq('RLL')],
                ['Fondo','Registro diagnóstico con limitación de corriente'],
                default='Campaña de comparación')
        table.to_csv(OUT/(title+'.csv'),index=False,float_format='%.7f')
    return manifest,scans,fin,summary,detail,main,paired,extreme

if __name__=='__main__':
    results=run(Path(sys.argv[1]) if len(sys.argv)>1 else RAW)
    from figuras import plot_all
    plot_all(*results)
