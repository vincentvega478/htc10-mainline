# fat16.py IMAGE [OUTDIR]: list the files of a FAT16 image, and copy them out; reads only
import struct,sys,os
d=open(sys.argv[1],'rb').read(); bps,spc,res,nf,re=struct.unpack('<HBHBH',d[11:19]); spf=struct.unpack('<H',d[22:24])[0]
root=(res+nf*spf)*bps; data=root+re*32; fat=res*bps; cl=spc*bps
def chain(c,n=None):
    o=bytearray()
    while 2<=c<0xfff8:
        a=data+(c-2)*cl
        if a+cl>len(d): print('  cut off at the end of the image'); break
        o+=d[a:a+cl]; c=struct.unpack('<H',d[fat+c*2:fat+c*2+2])[0]
    return bytes(o if n is None else o[:n])
def walk(b,path):
    lfn=''
    for i in range(0,len(b),32):
        e=b[i:i+32]
        if len(e)<32 or e[0]==0: break
        if e[0]==0xe5: lfn=''; continue
        if e[11]==15: lfn=(e[1:11]+e[14:26]+e[28:32]).decode('utf-16le','replace').split('\0')[0]+lfn; continue
        nm=e[:8].decode('latin1').rstrip(); ex=e[8:11].decode('latin1').rstrip(); n=lfn or (nm+('.'+ex if ex else '')).lower(); lfn=''
        if e[11]&8 or nm in('.','..'): continue
        c,s=struct.unpack('<HI',e[26:32]); p=path+'/'+n
        if e[11]&16: walk(chain(c),p); continue
        x=chain(c,s); print(s,p,'' if len(x)==s else 'SHORT')
        if len(sys.argv)>2:
            q=os.path.join(sys.argv[2],os.path.normpath(p).lstrip('/')); assert '..' not in q.split('/'); os.makedirs(os.path.dirname(q),exist_ok=True); open(q,'wb').write(x)
walk(d[root:data],'')
