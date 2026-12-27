# Lists the services other processors of the phone offer (like qrtr-lookup): python3 qservices.py
import socket, struct
s = socket.socket(42, socket.SOCK_DGRAM); s.settimeout(2)
me = s.getsockname()[0]
s.sendto(struct.pack("<5I", 10, 0, 0, 0, 0), (me, 0xfffffffe))
n = 0
while True:
    try: d, a = s.recvfrom(64)
    except TimeoutError: print("end (timeout)"); break
    cmd, svc, inst, node, port = struct.unpack("<5I", d[:20])
    if cmd != 4: continue
    if not svc and not inst and not node: break
    print("node %d port %d service %d (%#x) version %d instance %d" % (node, port, svc, svc, inst & 0xff, inst >> 8)); n += 1
print(n, "services")
