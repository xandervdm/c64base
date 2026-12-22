#!/usr/bin/env python3
"""badsector.py IN.d64 OUT.d64 FILE N - make block N of FILE unreadable, to test what the
program does when a disk goes bad. The .d64 gets the 683 bytes of error information that
VICE understands; code 5 is 23 READ ERROR. VICE's fast mode (+drive8truedrive -trapdevice8)
just ends the file there and reports 00, OK; real 1541 emulation reports the error."""
import sys
spt=lambda t:21 if t<18 else 19 if t<25 else 18 if t<31 else 17
off=lambda t,s:(sum(spt(i) for i in range(1,t))+s)
d=bytearray(open(sys.argv[1],'rb').read()[:174848]); name=sys.argv[3].upper().encode()
t,s=18,1; st=None
while t:
    b=d[off(t,s)*256:off(t,s)*256+256]
    for e in range(0,256,32):
        if b[e+5:e+21].rstrip(b'\xa0')==name: st=(b[e+3],b[e+4])
    t,s=b[0],b[1]
t,s=st
for _ in range(int(sys.argv[4])): t,s=d[off(t,s)*256],d[off(t,s)*256+1]
err=bytearray([1]*683); err[off(t,s)]=5
open(sys.argv[2],'wb').write(d+err); print('bad sector',t,s)
