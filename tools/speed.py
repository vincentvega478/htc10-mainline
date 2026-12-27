import socket,time,sys
def one(ip,m,secs):
    s=socket.create_connection((ip,9009),4); s.settimeout(4); s.send(m); n=0; t=time.time(); b=bytes(65536)
    try:
        while time.time()-t<secs: n+=len(s.recv(262144)) if m==b'u' else s.send(b)
    except OSError: pass
    e=time.time()-t; s.close(); time.sleep(.3); return n/e/1e6
ip,secs,k=sys.argv[1],float(sys.argv[2]),int(sys.argv[3])
print("to phone / from phone MB/s:","  ".join("%.1f / %.1f"%(one(ip,b'd',secs),one(ip,b'u',secs)) for _ in range(k)))
