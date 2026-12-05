#!/usr/bin/env python3
"""Per-cycle summary of a neo65-run.sh log: radio commands and events from
the firmware UART trace, plus macOS encryption failures and give-ups in
that cycle window. Usage: neo65-trace-summary.py LOG.run"""
import re,sys
L=open(sys.argv[1]).read().splitlines()
def ts(l):
    h,m,s=l[:12].split(':');return int(h)*3600+int(m)*60+float(s)
soak=[];traces={};cur=None
enc=[ts(l) for l in L if 'status=634' in l and 'encryptionStatusChangedCb' in l]
giveup=[ts(l) for l in L if 'Will not retry' in l]
for l in L:
    if ' fw SOAK cycle=' in l:
        c=int(re.search(r'cycle=(\d+)',l).group(1));soak.append((c,ts(l),l.split('fw ')[1]))
    m=re.search(r'TRACE begin cycle=(\d+)',l)
    if m: cur=int(m.group(1));traces[cur]=[];continue
    if ' fw TRACE end' in l: cur=None;continue
    if cur is not None and ' fw TRACE ' in l:
        traces[cur]+=l.split(' fw TRACE ')[1].split()
prev=None
for c,t,txt in soak:
    start=(prev+0.3) if prev else t-30
    e=[round(x-start,2) for x in enc if start<=x<=t]
    g=[round(x-start,2) for x in giveup if start<=x<=t]
    ev=traces.get(c,[])
    sel=[]
    for x in ev:
        m=re.match(r'(\d+)([A-Z])(.*)',x);ms,d,b=m.groups()
        if d=='T' and b.startswith('A6'): sel.append(f"{ms}:{ {'11':'USB','31':'BT1','53':'INQ','51':'PAIR'}.get(b[2:4],b[2:4])}")
        if d=='D': sel.append(f"{ms}:D{b[:2]}")
        if d=='R' and b.startswith('5B'): sel.append(f"{ms}:<{b[2:4]}")
        if len(sel)>14: break
    print(f"c{c:<2} {txt.split(' pass')[0][len(f'cycle={c} '):]:<20} enc634={e} giveup={g}\n     {' '.join(sel)}")
    prev=t
