    .global _start
    .text
_start:
    MVK .S1 0x1234,A4
    MVK .S2 0x1234,B4
    ADD .L1 A1,A2,A3
    ADD .L2 B1,B2,B3
    ADD .L2X A1,B1,B2
    ADD .L1 A1,A2,A3
 || ADD .L2 B1,B2,B3
