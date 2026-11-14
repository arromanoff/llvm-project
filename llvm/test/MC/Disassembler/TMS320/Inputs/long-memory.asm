    .text
    LDW .D2 *+B14[100],A1
    LDB .D2 *+B15[255],B2
    LDHU .D2 *+B14[120],A3
    STB .D2 A4,*+B15[250]
    STH .D2 B5,*+B14[80]
    STW .D2 A6,*+B15[64]
    [B0] LDW .D2 *+B14[100],A1
