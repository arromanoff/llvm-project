# TI reference provenance

Reproduced with native TI CGT 8.3.15, 2026-12-06. Commands are in the adjacent
C/assembly sources. No TI executable is required by lit; tests contain checked
bytes. `c674x-bnop.txt` distinguishes TI words from manual-derived boundaries.

Both C outputs are ELF32 little-endian ET_REL, EM_TI_C6000, with a 64-byte
`.text` section aligned to 32 bytes. There are debug relocations, but no
relocations against `.text`. Probe A symbols (value, size) are increment
(0,24), add_ints (24,12), add_floats (36,12). Probe B's sum is (0,48);
zero-size local labels include offsets 16,18,32. The `c6xabi` vendor's
file-scoped attributes contain Tag_ISA=8 (C6740) and tag 6=1, following the
separate TI vendor subsection. This is not a generic one-byte ISA detector.

TI `dis6x --all --hex` Probe A output, excluding trailing NOP padding:

```
00 01900fd9 MV.L1 A4,A3
04 000c16a0 || MV.S1X B3,A0
08 020c0264 LDW.D1T1 *+A3[0],A4
0c 00807362 BNOP.S2X A0,3
10 02102058 ADD.L1 1,A4,A4
14 020c0274 STW.D1T1 A4,*+A3[0]
18 000c1fd8 MV.L1X B3,A0
1c 02109078 ADD.L1X A4,B4,A4
20 0080b362 BNOP.S2X A0,5
24 000c1fd8 MV.L1X B3,A0
28 02109218 ADDSP.L1X A4,B4,A4
2c 0080b362 BNOP.S2X A0,5
```

Probe B's first packet (words, little-endian byte order in fixtures):
`a2460247 02000028 3010a121 269003a2 0cbc0c66 0c6e4c6e 62405c67 ee201003`.
TI reports compact MV/LDW/NOP/ADD, SPLOOP 1, SPKERNEL 5,0, MVC B4,ILC,
and a compact packet header at 0x1c. Its second packet starts with
`008ca362` (BNOP.S2 B3,5), followed by seven zero NOP words.
