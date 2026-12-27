# raw2png.py in.raw out.png : 1440x2560 RGBA dump to a half-size PNG
import sys,zlib,struct
W,H=1440,2560; d=open(sys.argv[1],'rb').read(W*H*4); assert len(d)==W*H*4
def line(y):
    r=d[y*W*4:(y+1)*W*4]; o=bytearray(W//2*3)
    for k in range(3): o[k::3]=r[k::8]
    return b'\0'+bytes(o)
c=lambda t,b: struct.pack('>I',len(b))+t+b+struct.pack('>I',zlib.crc32(t+b))
open(sys.argv[2],'wb').write(b'\x89PNG\r\n\x1a\n'+c(b'IHDR',struct.pack('>IIBBBBB',W//2,H//2,8,2,0,0,0))+c(b'IDAT',zlib.compress(b''.join(map(line,range(0,H,2))),6))+c(b'IEND',b''))
