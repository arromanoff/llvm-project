    .global _start
    .text
    OR .S1 -1,A1,A2
    OR .S2 -16,B1,B2
_start:
    MVK .S1 0x1234,A4
    MVK .S2 0x1234,B4
    ADD .L1 A1,A2,A3
    ADD .L2X A1,B1,B2
    ADD .L1 A1,A2,A3
 || ADD .L2 B1,B2,B3
    SUB .L1 A1,A2,A3
    SUB .L1X A1,B1,A3
    SUB .L1X B1,A1,A3
    AND .L1 A1,A2,A3
    OR .L2 B1,B2,B3
    XOR .L2 B1,B2,B3
    MV .L1 A1,A3
