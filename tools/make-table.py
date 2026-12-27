#!/usr/bin/python3 -I
"""Fixed voltage: only speeds that need at most 905 mV; nothing here changes the voltage.
make-table.py REPORT OUT.dtsi [max_slow_MHz max_fast_MHz]: speeds and voltages for 6.19 from HTC's own report (volts-htc.sh).
Voltage = the highest that the cores or the shared cache need by HTC's fused (open-loop) values, never below today's 905 mV."""
import os, re, sys
SLOW=[307200,422400,480000,556800,652800,729600,844800,960000,1036800,1113600,1190400,1228800,1324800,1401600,1478400,1593600]
FAST=[307200,403200,480000,556800,652800,729600,806400,883200,940800,1036800,1113600,1190400,1248000,1324800,1401600,1478400,1555200,1632000,1708800,1785600,1824000,1920000,1996800,2073600,2150400]
CBF=[307200,384000,460800,537600,595200,672000,748800,825600,902400,979200,1056000,1132800,1190400,1228800,1305600,1382400,1459200,1536000,1593600]
FLOOR=LIMIT=905000   # what the bootloader sets and what stays
def upstream(name):
    t=open(os.path.expanduser('~/htc10-linux/')+'src/mainline/arch/arm64/boot/dts/qcom/msm8996.dtsi').read()
    b=t.split(name+': opp-table')[1].split('\n\t};')[0]; r={}
    for m in re.finditer(r'opp-hz = /bits/ 64 <(\d+)>;.*?opp-peak-kBps = <(\d+)>',b,re.S): r[int(m[1])//1000]=int(m[2])
    return r
rep={}; cur=None
for l in open(sys.argv[1]):
    m=re.match(r'== (\S+) corners (\d+) bin (\d+)',l)
    if m: cur=m[1]; assert int(m[3])==0,'not speed bin 0'; rep[cur]=[]; continue
    if l.startswith('=='): cur=None
    if cur and re.match(r'\d+( \d+){4}$',l.strip()): rep[cur].append(list(map(int,l.split())))
def pick(n):
    c=[v for v in rep.values() if len(v)==n]; assert len(c)==1,(n,len(c)); assert [x[0] for x in c[0]]==list(range(1,n+1)); return c[0]
def volts(rows,freqs):
    r={}; last=0
    for x,f in zip(rows,freqs):
        ol,ce=x[1],x[2]; assert 400000<=ol<=ce<=1200000,(f,ol,ce); assert ol>=last,('voltage falls with speed',f); last=ol; r[f]=ol
    return r
vs,vf,vc=volts(pick(16),SLOW),volts(pick(25),FAST),volts(pick(19),CBF)
cbfok=[f for f in CBF if vc[f]<=FLOOR]; top=max(cbfok); assert top>=748800,top
cap=[int(float(a)*1000) for a in sys.argv[3:5]] or [SLOW[-1],FAST[-1]]
out=['/* Made by src/cpuspeed/make-table.py from HTC\'s own voltages for this one phone. Do not use on another phone. */']
for name,v,up,mx,cpus in (('slow',vs,upstream('cluster0_opp'),cap[0],(0,1)),('fast',vf,upstream('cluster1_opp'),cap[1],(2,3))):
    out.append('/ {\n\thtc_%s_opp: opp-table-htc-%s {\n\t\tcompatible = "operating-points-v2";\n\t\topp-shared;'%(name,name)); prev=0
    for f,u in v.items():
        want=max(FLOOR,u); want=(want+4999)//5000*5000
        if f>mx or want>LIMIT: continue
        bw=min(up.get(f,307200),top); assert want>=prev; prev=want
        out.append('\t\topp-%d {\n\t\t\topp-hz = /bits/ 64 <%d>;\n\t\t\topp-peak-kBps = <%d>;\n\t\t\tclock-latency-ns = <200000>;\n\t\t};'%(f*1000,f*1000,bw)); print('%s %7.1f MHz: needs %d mV, gets %d mV, cache %d MHz'%(name,f/1000,u//1000,want//1000,bw//1000))
    out.append('\t};\n};')
    for c in cpus: out.append('&cpu%d {\n\toperating-points-v2 = <&htc_%s_opp>;\n};'%(c,name))
open(sys.argv[2],'w').write('\n'.join(out)+'\n'); print('cache limit at 905 mV: %d MHz'%(top//1000))
