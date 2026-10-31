    .text
    LDW .D1 *+A4[3],A1
    LDW .D2 *+B6[7],B2
    LDW .D1 *+A4[A1],A1
    LDW .D2 *+B6[B1],B2
    STW .D1 A2,*+A3[5]
    STW .D2 B4,*+B5[9]
    STW .D1 A2,*+A3[A1]
    STW .D2 B4,*+B5[B1]
    LDB .D1 *+A4[3],A1
    LDBU .D2 *+B6[7],B2
    LDH .D1 *+A4[3],A1
    LDHU .D2 *+B6[7],B2
    STB .D1 A2,*+A3[5]
    STH .D2 B4,*+B5[9]
    LDB .D1 *+A4[A1],A1
    LDBU .D2 *+B6[B1],B2
    LDH .D1 *+A4[A1],A1
    LDHU .D2 *+B6[B1],B2
    STB .D1 A2,*+A3[A1]
    STH .D2 B4,*+B5[B1]
    [B0] LDBU .D2 *+B6[B1],B2
    LDW .D1 *--A4[1],A1
    LDW .D1 *++A4[2],A1
    LDW .D1 *A4--[3],A1
    LDW .D1 *A4++[4],A1
    LDW .D1 *--A4[A1],A1
    LDW .D1 *++A4[A1],A1
    LDW .D1 *A4--[A1],A1
    LDW .D1 *A4++[A1],A1
    STW .D1 A2,*--A3[1]
    STW .D1 A2,*++A3[2]
    STW .D1 A2,*A3--[3]
    STW .D1 A2,*A3++[4]
    STW .D1 A2,*--A3[A1]
    STW .D1 A2,*++A3[A1]
    STW .D1 A2,*A3--[A1]
    STW .D1 A2,*A3++[A1]
    [B0] LDW .D1 *++A4[2],A1
    [!B1] STW .D1 A2,*A3++[A1]
    NOP 5
