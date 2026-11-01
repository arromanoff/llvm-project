    .global _start
    .text
_start:
    B .S2 B3
    B .S2X A3
    B .S2 IRP
    B .S2 NRP
    [B0] B .S2 IRP
    [!A1] B .S2 NRP
