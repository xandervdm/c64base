#!/usr/bin/env python3
# Convert readable text into a VICE monitor keybuf command with PETSCII codes.
# {name} tokens: RET SRET DOWN UP LEFT RIGHT HOME CLR DEL STOP F1..F8
import sys
T={'RET':0x0d,'SRET':0x8d,'DOWN':0x11,'UP':0x91,'LEFT':0x9d,'RIGHT':0x1d,'HOME':0x13,'CLR':0x93,'DEL':0x14,'STOP':0x03,
   'F1':0x85,'F2':0x89,'F3':0x86,'F4':0x8a,'F5':0x87,'F6':0x8b,'F7':0x88,'F8':0x8c}
s=sys.argv[1]; out=[]; i=0
# letters: unshifted ones have PETSCII codes 0x41-0x5a, shifted ones 0xc1-0xda
while i<len(s):
    if s[i]=='{':
        j=s.index('}',i); out.append(T[s[i+1:j]]); i=j+1; continue
    c=s[i]; i+=1
    if 'a'<=c<='z': out.append(ord(c)-32)
    elif 'A'<=c<='Z': out.append(ord(c)+0x80)
    else: out.append(ord(c))
print('keybuf '+''.join('\\x%02x'%b for b in out))
