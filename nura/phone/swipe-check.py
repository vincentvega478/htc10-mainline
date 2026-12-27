# swipe-check.py 1|2 (use python3 -u): Settings must be open on its list, size 3.5. What must NOT go back (scrolling, at an angle, aborted), and subpages: one level per swipe
import runpy,time,subprocess,sys
m=runpy.run_path('/tmp/swipe-back.py',run_name='m'); o=m['m']; swipe,shot,diff,Y,op,back,cnt=m['swipe'],m['shot'],m['diff'],m['Y'],o['opening'],o['back'],o['cnt']
pic=lambda n:subprocess.run(['su','user','-s','/bin/sh','-c','. /tmp/env.sh; grim -s 0.25 /tmp/s/%s.png'%n])
lst=shot(); where=lambda p=None:(lambda s:'list' if diff(s,lst)<2 else ('unchanged page' if p and diff(s,p)<.5 else 'page, changed'))(shot())
p=None
def t(name,want,*a,wait=.8,q=None):
    k=cnt(); t0=time.time(); swipe(*a); d=time.time()-t0; n=cnt()-k; time.sleep(wait); w=where(q or p); print('%-34s %-15s %s (%d pictures in %.2f s)'%(name,w,'ok' if w in want else 'WRONG',n,d)); return w
if sys.argv[1]=='1':
    op(Y['Multitasking'],.8); p=shot()
    t('scroll up',['page, changed'],700,1900,700,900,200); t('scroll down',['page, changed','unchanged page'],700,900,700,2000,200,wait=1.2)
    p=shot(); t('scroll at an angle',['page, changed'],600,1900,900,1000,200); t('scroll back at an angle',['page, changed','unchanged page'],600,900,900,2000,200,wait=1.2)
    p=shot(); t('short swipe, held, aborted',['unchanged page'],100,1300,420,1300,250,.35); t('swipe left',['unchanged page'],1300,1300,200,1300,200)
    t('swipe back, slow',['list'],150,1300,1300,1300,500)
else:
    op(Y['Displays'],.8); p=shot(); o['opening'](1297,.8); sub=shot(); print('subpage open:',diff(p,sub)>1); pic('sub'); swipe(150,2300,1300,2300,250); time.sleep(.8); s=shot(); print('one swipe from the subpage: %s'%('back on Displays, ok' if diff(s,p)<1 else 'list: WRONG' if diff(s,lst)<2 else 'WRONG'))
    t('second swipe',['list'],150,1300,1300,1300,250); op(Y['Sound'],.8); pic('sound')
