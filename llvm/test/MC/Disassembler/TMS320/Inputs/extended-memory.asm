    .text
    LDB .D1T2 *-A2[3],B4
    LDHU .D2T1 *--B2[B3],A4
    STB .D1T2 B4,*A2++[3]
    STH .D2T1 A4,*++B2[3]
    LDDW .D1T1 *+A2[3],A5:A4
    LDDW .D2T1 *B2++[B3],A5:A4
