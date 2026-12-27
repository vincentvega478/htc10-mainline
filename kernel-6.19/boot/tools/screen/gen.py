# Write the panel driver: the command tables come straight from the phone's own hardware description.
import re,os
b=os.path.expanduser('~/htc10-linux/'); s=open(b+'mainline/phone.dts').read(); i=s.index('htc,pme_tianma_hx8396c2_cmd {'); n=s[i:s.index('\n\t\t\t};',i)]
def dec(p):
    d=bytes.fromhex(re.search(r'%s = \[(.*?)\]'%re.escape(p),n,re.S).group(1)); o=[];k=0
    while k<len(d):
        l=int.from_bytes(d[k+5:k+7],'big'); assert d[k]==0x39; o.append((d[k+4],d[k+7:k+7+l])); k+=7+l
    return o
def table(name,c):
    r='static const struct pme_cmd %s[] = {\n'%name
    for w,d in c:
        x=['0x%02x'%v for v in d]; L=[', '.join(x[j:j+10]) for j in range(0,len(x),10)]
        r+='\tPME_CMD(%d, %s),\n'%(w,(',\n\t\t').join(L))
    return r+'};\n'
t=open(b+'mainline/screen/panel.c.in').read().replace('@ON@',table('pme_on_cmds',dec('qcom,mdss-dsi-on-command'))).replace('@OFF@',table('pme_off_cmds',dec('qcom,mdss-dsi-off-command')))
open(b+'src/mainline/drivers/gpu/drm/panel/panel-htc-pme-hx8396c2.c','w').write(t); print(t.count('PME_CMD(')-1,'commands written')
