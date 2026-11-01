    .text
    SHL .S1 A1,A2,A3
    SHL .S2X A1,B2,B3
    SHR .S1 A1,A2,A3
    SHRU .S2X A1,B2,B3
    SHL .S1 A1,3,A3
    SHR .S2 B1,4,B3
    SHRU .S1 A1,7,A3
    [B0] SHL .S1 A1,A2,A3
    [!A1] SHRU .S2X A1,B2,B3
