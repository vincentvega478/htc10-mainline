# Hands out the sensor settings (sns.reg, only read) to the sensor processor: python3 snsreg-test.py SNS.REG SECONDS
import socket, struct, sys, time
exec(open(sys.path[0] + "/groups.py").read())
reg = open(sys.argv[1], "rb").read(); end = time.time() + float(sys.argv[2])
s = socket.socket(42, socket.SOCK_DGRAM); s.settimeout(1)
me = s.getsockname()[0]
s.sendto(struct.pack("<5I", 4, 271, 2, 0, 0), (me, 0xfffffffe))   # new server: service 271, version 2, instance 0
print("service up", me, flush=True); seen = {}
while time.time() < end:
    try: d, a = s.recvfrom(4096)
    except TimeoutError: continue
    if a[1] == 0xfffffffe or len(d) < 7: continue
    kind, txn, msg, ln = struct.unpack("<BHHH", d[:7])
    if kind: continue
    if msg == 4:
        gid = struct.unpack("<H", d[10:12])[0]; off, size = GROUPS.get(gid, (0, 0)); data = reg[off:off + size]
        ok = 0 if size and len(data) == size else 1; data = b"" if ok else data
        body = struct.pack("<BHH", 2, 2, ok) + struct.pack("<BHH", 3, 2, gid) + struct.pack("<BHH", 4, 2 + len(data), len(data)) + data
        s.sendto(struct.pack("<BHHH", 2, txn, msg, len(body)) + body, a)
        print("%.2f group %d: %s, %d bytes" % (time.time() % 1000, gid, "FAILED" if ok else "ok", len(data)), flush=True)
    else:
        print("node %d: other message %#x: %s (not answered)" % (a[0], msg, d[7:40].hex()), flush=True)
