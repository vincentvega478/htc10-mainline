import sys,struct,zlib,subprocess
b=open(sys.argv[1],"rb").read(); k=struct.unpack("<I",b[8:12])[0]; pg=4096; d=zlib.decompressobj(31); img=d.decompress(b[pg:pg+k]); t=d.unused_data; i=0;n=0
print("Image",len(img),"header text_offset/size",struct.unpack("<QQ",img[8:24]))
while t[i:i+4]==b"\xd0\x0d\xfe\xed":
    s=struct.unpack(">I",t[i+4:i+8])[0]; open(f"old{n}.dtb","wb").write(t[i:i+s])
    o=subprocess.run(["dtc","-q","-I","dtb","-O","dts",f"old{n}.dtb"],capture_output=True,text=True).stdout; open(f"old{n}.dts","w").write(o)
    print(n,s,[l.strip() for l in o.splitlines() if l.startswith("\t") and not l.startswith("\t\t") and any(x in l for x in("model","msm-id","board-id","pmic-id"))]); i+=s;n+=1
print("left",len(t)-i)
