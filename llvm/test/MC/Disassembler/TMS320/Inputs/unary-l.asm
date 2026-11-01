    .text
    NEG .L1 A1,A3
    NEG .L2X A1,B3
    NOT .L1 A1,A3
    NOT .L2X A1,B3
    ABS .L1 A1,A3
    NORM .L2 B1,B3
    [B0] NEG .L1 A1,A3
    [!A1] NOT .L2X A1,B3
