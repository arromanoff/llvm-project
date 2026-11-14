    .text
    CLR .S1 A1,3,8,A2
    SET .S1 A1,3,8,A2
    [B0] CLR .S2 B1,2,7,B2
    [!A1] SET .S2 B1,2,7,B2
    CLR .S1 A1,A2,A3
    SET .S1 A1,A2,A3
    [B0] CLR .S2 B1,B2,B3
    [!A1] SET .S2 B1,B2,B3
