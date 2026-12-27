# frames.py LOG: from a WAYLAND_DEBUG=client log, for the last taps: when the program got the go-ahead for a picture (done) and when it handed it over (commit), in ms after lifting the finger
import re,sys
L=[]
for l in open(sys.argv[1],errors='replace'):
    m=re.match(r'\[(\d+):(\d+):([\d.]+)\]\s*(\{[^}]*\})?\s*(->)?\s*(.*)',l)
    if m: L.append((int(m[1])*3600+int(m[2])*60+float(m[3]),bool(m[5]),m[6]))
ups=[i for i,x in enumerate(L) if '.up(' in x[2] and 'wl_touch' in x[2]]; main=None
for x in L:
    if 'get_toplevel(' in x[2]: break
cb=set()
for n,i in enumerate(ups[-int(sys.argv[2]):]):
    t0=L[i][0]; e=t0+.6; out=[]; surf=None; cb=set()
    for t,o,s in L[i:]:
        if t>e: break
        m=re.match(r'(wl_surface#\d+)\.frame\(new id (wl_callback#\d+)\)',s)
        if o and m: cb.add(m[2])
        m=re.match(r'(wl_callback#\d+)\.done\((\d+)\)',s)
        if m and m[1] in cb: out.append('d%.0f'%((t-t0)*1000)); cb.discard(m[1])
        if o and re.match(r'wl_surface#\d+\.commit',s): out.append('C%.0f'%((t-t0)*1000))
    print('tap',n+1,' '.join(out))
