# look.py: describes the test pictures: size, share of black, colour of the four quarters as a person sees them, and the outermost pixel lines
import glob,re,os
N={(200,60,60):'red',(60,60,200):'blue',(200,200,60):'yellow',(160,60,200):'violet',(0,0,0):'BLACK',(0,255,0):'green'}
nm=lambda c: min(((sum((a-b)**2 for a,b in zip(c,k)),v) for k,v in N.items()))
for f in sorted(glob.glob(os.path.dirname(os.path.abspath(__file__))+'/*.ppm'),key=lambda f:int(re.match(r'\d+',os.path.basename(f))[0])):
    d=open(f,'rb').read(); m=re.match(rb'P6\s+(\d+)\s+(\d+)\s+255\s',d); w,h=int(m[1]),int(m[2]); d=d[m.end():]
    px=lambda x,y: tuple(d[3*(y*w+x):3*(y*w+x)+3])
    q=[px(w//4,h//4),px(3*w//4,h//4),px(w//4,3*h//4),px(3*w//4,3*h//4)]
    s=[px(x,y) for y in range(5,h,h//60) for x in range(5,w,w//60)]; b=sum(c==(0,0,0) for c in s)/len(s)
    e={k:'/'.join(sorted({nm(px(*p))[1] for p in ps})) for k,ps in {'left':[(0,y) for y in range(50,h,97)],'right':[(w-1,y) for y in range(50,h,97)],'top':[(x,0) for x in range(50,w,97)],'bottom':[(x,h-1) for x in range(50,w,97)]}.items()}
    print('%-18s %dx%d black %3d%%  '%(os.path.basename(f)[:-4],w,h,100*b),' '.join('%s%s'%(nm(c)[1],'' if nm(c)[0]<300 else '~') for c in q),'  edges',e)
