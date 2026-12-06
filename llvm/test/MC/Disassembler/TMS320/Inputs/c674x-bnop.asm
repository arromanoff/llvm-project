; TI CGT 8.3.15:
; asm6x --silicon_version=6740 --abi=eabi --no_compress c674x-bnop.asm -o c674x-bnop.o
; dis6x --all --hex c674x-bnop.o
        .text
start:
        BNOP .S1 start,0
        NOP 5
 [B0]   BNOP .S2 start,1
        NOP 5
 [!B1]  BNOP .S1 start,2
        NOP 5
 [B2]   BNOP .S2 B31,3
        NOP 5
 [!A1]  BNOP .S2X A31,4
        NOP 5
 [A2]   BNOP .S2 B3,5
 [A0]   BNOP .S2X A0,6
 [!A0]  BNOP .S2 start,7
