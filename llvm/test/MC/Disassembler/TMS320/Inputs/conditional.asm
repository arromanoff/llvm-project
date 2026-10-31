    .global _start
    .text
_start:
    [B0] ADD .L1 A1,A2,A3
    [!A1] ADD .L1 A1,A2,A3
    [A2] MVK .S1 0x1234,A4
    [!B0] B .S2 B3
