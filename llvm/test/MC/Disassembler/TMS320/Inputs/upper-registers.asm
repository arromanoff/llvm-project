; C67x+ equivalents for the manual-derived upper-registers.txt vectors.
; Requires a TI toolchain supporting 67p (CGT 7.4.x or earlier).
    .text
    MVK .S1 -1,A16
    MVK .S2 1,B31
    ADD .L1X A16,B31,A30
    [B0] ADD .L2X B31,A16,B30
    ADDK .S1 1,A31
    MVKH .S2 0x12340000,B16
    ADD .D1 A16,A31,A30
    SHL .S2 B31,B16,B30
    MPY .M1X A16,B31,A30
    ADDU .L1 A16,A31,A31:A30
    ADDDP .L2 B17:B16,B31:B30,B29:B28
    ABSDP .S1 A31:A30,A17:A16
    RCPDP .S2 B17:B16,B31:B30
    LDW .D1 *A31[A16],A30
    STW .D2 B31,*B16++[1]
    LDW .D2T1 *+B14[100],A31
    B .S2 B31
    NOP 5
