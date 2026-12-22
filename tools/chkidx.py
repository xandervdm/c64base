#!/usr/bin/env python3
"""chkidx.py TABLE.DBF INDEX.64X - check an index against its table: header,
every record exactly once, keys right, sorted. The file formats are described
in lib/dbf/dbf.h."""
import struct,sys
dbf=open(sys.argv[1],'rb').read(); idx=open(sys.argv[2],'rb').read()

# table header: number of records, header length, record length
n,hl,rl=struct.unpack('<IHH',dbf[4:12])
# index header: magic, records, date, field, key length, version, entries
magic,rc,y,m,d,fld,kl,res,ne=struct.unpack('<HHBBBBBBH',idx[:12])
print('version',res)
print('magic %x rc %d entries %d field %d filelen ok=%s'%(magic,rc,ne,fld,len(idx)==12+12*ne))

# the fields: offset in the record, length, type
offs=[];o=1;i=32
while dbf[i]!=0x0d:
    L=dbf[i+16]; offs.append((o,L,chr(dbf[i+11]))); o+=L; i+=32
off,L,t=offs[fld]
if t in 'NF' and L>10: off+=L-10; L=10         # numbers: the last 10 characters

def key(r):
    """The key record r should have (the same as Index::make_key in dbf.cpp)"""
    rec=dbf[hl+r*rl:hl+(r+1)*rl]
    s=rec[off:off+min(L,10)]
    if t in 'NF' and b'-' in s:                # negative: turned round (see dbf.h)
        return bytes(0x1f if c==45 else 0x3f-c for c in s).ljust(10,b' ')
    return bytes(c-32 if 97<=c<=122 else c for c in s).ljust(10,b' ')

ents=[(idx[12+12*k:22+12*k],struct.unpack('<H',idx[22+12*k:24+12*k])[0]) for k in range(ne)]
recs=sorted(e[1] for e in ents)
print('all records once:',recs==list(range(n)))
print('keys match records:',all(k==key(r) for k,r in ents))
print('sorted:',all(ents[i]<=ents[i+1] for i in range(ne-1)))
print('first',ents[0],'last',ents[-1])
