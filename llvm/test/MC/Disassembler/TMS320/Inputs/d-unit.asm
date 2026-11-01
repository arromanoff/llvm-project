    .text
    ADD .D1 A1,A2,A3
    ADD .D2 B1,B2,B3
    SUB .D1 A1,A2,A3
    SUB .D2 B1,B2,B3
    MV .D1 A1,A3
    MV .D2 B1,B3
    [B0] ADD .D1 A1,A2,A3
    [!A1] SUB .D2 B1,B2,B3
