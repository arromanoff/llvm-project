    .global _start
    .text
_start:
    B .S1 target
    NOP 5
target:
    B .S2 _start
    NOP 5
