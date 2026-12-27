# swipe-back.py PAGE: Settings must be open on its list, size 3.5. Opens PAGE, swipes with one finger in several ways and says for each whether the page went back (compares small screenshots)
import runpy,sys,time,subprocess,struct,os
m=runpy.run_path('/tmp/open-cost.py',run_name='m'); ev,f,MX,MY,Y,back=[m[k] for k in ('ev','f','MX','MY','Y','back')]; n=[int(time.time())%20000+30000]
def swipe(x0,y0,x1,y1,ms,hold=0):
    n[0]+=1; p=lambda x,y:(min(max(int(x),0),1439)*MX//1440,min(max(int(y),0),2559)*MY//2560); k=max(3,int(ms/8)); X,Z=p(x0,y0)
    ev(f,(3,47,0),(3,57,n[0]),(3,53,X),(3,54,Z),(3,58,60),(1,330,1),(3,0,X),(3,1,Z)); time.sleep(.012)
    for i in range(1,k+1):
        X,Z=p(x0+(x1-x0)*i/k,y0+(y1-y0)*i/k); ev(f,(3,53,X),(3,54,Z),(3,0,X),(3,1,Z)); time.sleep(.008)
    time.sleep(hold); ev(f,(3,47,0),(3,57,-1),(1,330,0))
def shot(): return subprocess.run(['su','user','-s','/bin/sh','-c','. /tmp/env.sh; grim -t ppm -s 0.05 -'],capture_output=True).stdout[-26000:]
def diff(a,b): return sum(abs(x-y) for x,y in zip(a,b))/max(1,len(a))
if __name__=='__main__':
    P=sys.argv[1]; lst=shot(); m['opening'](Y[P],.7); page=shot(); print('list and page differ by %.1f'%diff(lst,page))
    T=[('from the left edge, fast',2,1300,1000,1300,120),('from the left edge, slow',2,1300,1100,1300,450),('from 60 px in, fast',60,1300,1100,1300,120),('from the middle, fast',400,1300,1300,1300,120),('from the middle, slow',300,1300,1350,1300,450),('in the empty lower part',300,2350,1350,2350,200),('title bar',300,190,1300,190,200)]
    for name,*a in T:
        swipe(*a); time.sleep(.75); s=shot(); d1,d2=diff(s,lst),diff(s,page); g=d1<d2; print('%-28s %s (like list %.1f, like page %.1f)'%(name,'went back' if g else 'NOTHING',d1,d2))
        if g: m['opening'](Y[P],.7)
