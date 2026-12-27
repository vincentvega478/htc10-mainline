# same-picture.py NAME...: opens pages of Settings and the calculator once per driver variant and compares the pictures pixel by pixel (without the status bar). First variant = original.
# Variants: o original, n ours (/tmp/mesa-test), x ours with the old behaviour. Give at most 7 pages per run (about 25 s per variant)
import subprocess,sys,time,runpy,os,signal,glob
V=sys.argv[1].split(','); N=sys.argv[2:]; ENV=dict(o='',n='LD_LIBRARY_PATH=/tmp/mesa-test',x='LD_LIBRARY_PATH=/tmp/mesa-test FD_NO_LINK_FINALIZE=1')
su=lambda c,**k:subprocess.Popen(['su','user','-s','/bin/sh','-c','. /tmp/env.sh; '+c],stdout=subprocess.PIPE,stderr=subprocess.DEVNULL,**k)
def pids(c): return [int(d[6:]) for d in glob.glob('/proc/[0-9]*') if os.path.exists(d+'/comm') and open(d+'/comm').read().strip()==c]
def shot():
    b=su('exec grim -t ppm -').communicate()[0]; h=b.split(b'\n',3); w,_=map(int,h[1].split()); return w,h[3][w*3*170:]
def close(c):
    for p in pids(c): os.kill(p,signal.SIGTERM)
    time.sleep(.5)
P={}
for k,v in enumerate(V):
    close('gnome-control-c'); su('export A=1 %s; LD_PRELOAD=/tmp/sl-plain.so exec /usr/bin/gnome-control-center'%ENV[v]); time.sleep(3.2)
    lib=[l.split()[-1] for l in open('/proc/%d/maps'%pids('gnome-control-c')[0]) if 'libgallium' in l][0]; print('variant',v,lib,flush=True)
    m=runpy.run_path('/tmp/open-cost.py',run_name='m'); P[k,'list']=shot()
    for a in N: m['opening'](m['Y'][a],1.1); P[k,a]=shot(); m['back'](); time.sleep(.7)
    close('gnome-control-c')
for a in ['list']+N:
    w,o=P[0,a]
    for k,v in list(enumerate(V))[1:]:
        p=P[k,a][1]; d=[i for i in range(0,len(o),w*3) if o[i:i+w*3]!=p[i:i+w*3]]; n=0; big=0
        for i in d:
            for x,y in zip(o[i:i+w*3],p[i:i+w*3]):
                if x!=y: n+=1; big=max(big,abs(x-y))
        print('%-14s %s against %s: %s'%(a,v,V[0],'identical' if not d else '%d of %d values differ, by at most %d of 255, rows %d to %d'%(n,len(o),big,d[0]//(w*3)+170,d[-1]//(w*3)+170)),flush=True)
