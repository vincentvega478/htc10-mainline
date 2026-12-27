# Run commands in the boot test's USB shell: phone-sh.py 'cmd'
import socket,sys,time,re,os
s=socket.create_connection((os.environ.get('PHONE','172.16.42.1'),23),timeout=8); s.settimeout(1); out=b''
def rx(t,until=None):
    global out; end=time.time()+t; b=b''
    while time.time()<end:
        try: d=s.recv(65536)
        except socket.timeout: continue
        if not d: break
        i=0; c=b''
        while i<len(d):
            if d[i]==255 and i+2<len(d):
                if d[i+1] in (251,253): s.sendall(bytes([255,254 if d[i+1]==251 else 252,d[i+2]]))
                i+=3
            else: c+=d[i:i+1]; i+=1
        b+=c
        if until and until in b: break
    return b
rx(1.5); s.sendall(b"stty -echo; PS1=''\n"); rx(1)
s.sendall(sys.argv[1].encode()+b"\necho __EN''D__\n"); r=rx(int(sys.argv[2]) if len(sys.argv)>2 else 20,b'__END__')
print(r.decode(errors='replace').replace('\r','').split('__END__')[0].strip())
