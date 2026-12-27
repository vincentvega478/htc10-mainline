# Compare HTC's working registers with 6.19's snapshot, block by block.
import re,os
b=os.path.expanduser('~/htc10-linux/mainline/screen/')
def blocks(f,pat):
    d={};cur=None
    for l in open(b+f):
        m=re.match(pat,l)
        if m: cur=m.group(1).strip(); d[cur]={}; continue
        m=re.match(r'0x([0-9a-f]+)\s*: ((?:[0-9a-f]{8} ?)+)',l)
        if m and cur:
            for i,w in enumerate(m.group(2).split()): d[cur][int(m.group(1),16)+4*i]=int(w,16)
    return d
import sys
H=blocks('htc-regs2.txt',r'== (.*)'); N=blocks(sys.argv[1] if len(sys.argv)>1 else 'kms1.txt',r'=+(\w+)=+$')
def cmp(name,h,n,shift=0,size=0x300,base=0):
    a=H.get(h,{}); c=N.get(n,{}); print('##',name,len(a),len(c))
    for o in range(0,size,4):
        x=a.get(base+o); y=c.get(o-shift)
        if x is None or y is None or x==y: continue
        print('  +%03x htc %08x  new %08x'%(o,x,y))
k=[x for x in H if x.startswith('dsi0_phy')][0]; print('HTC blocks',list(H)); 
cmp('dsi0 ctrl','dsi0_ctrl 0 300','dsi0_ctrl',4); cmp('dsi1 ctrl','dsi1_ctrl 0 300','dsi1_ctrl',4)
lo=min(H['mdp 1000 460']); 
for nm,h,n,s in [('top','mdp 1000 460','top',0x460),('ctl0','mdp 2000 64','ctl_0',0x64),('ctl1','mdp 2200 64','ctl_1',0x64),('lm0','mdp 45000 40','lm_0',0x40),('lm1','mdp 46000 40','lm_1',0x40),('pp0','mdp 71000 e0','pingpong_0',0xe0),('pp1','mdp 71800 e0','pingpong_1',0xe0),('intf1','mdp 6b800 40','intf_1',0x40),('intf2','mdp 6c000 40','intf_2',0x40)]:
    cmp(nm,h,n,0,s,min(H[h]) if H.get(h) else 0)
for d in '01':
    P=H['dsi%s_phy 0 588'%d]
    cmp('dsi%s phy cmn'%d,'dsi%s_phy 0 588'%d,'dsi%s_phy'%d,0,0x100); cmp('dsi%s phy lanes'%d,'dsi%s_phy 0 588'%d,'dsi%s_lane'%d,0,0x300,0x100)
