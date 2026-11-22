//===-- TMS320RegisterInfo.td - C67x+ registers -------------*- tablegen -*-===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.

class TMS320Reg<string Name, bits<16> Encoding> : Register<Name> {
  let Namespace = "TMS320";
  let HWEncoding = Encoding;
}

foreach I = 0-31 in {
  def A#I : TMS320Reg<"A"#I, I>;
  def B#I : TMS320Reg<"B"#I, !add(I, 32)>;
}

let Namespace = "TMS320" in {
  def sub_lo : SubRegIndex<32>;
  def sub_hi : SubRegIndex<32>;
}

class TMS320PairReg<bits<16> Encoding, string Name,
                    Register Lo, Register Hi>
    : RegisterWithSubRegs<Name, [Lo, Hi]> {
  let Namespace = "TMS320";
  let HWEncoding = Encoding;
  let SubRegIndices = [sub_lo, sub_hi];
}

def A1_A0 : TMS320PairReg<0, "A1:A0", A0, A1>;
def A3_A2 : TMS320PairReg<2, "A3:A2", A2, A3>;
def A5_A4 : TMS320PairReg<4, "A5:A4", A4, A5>;
def A7_A6 : TMS320PairReg<6, "A7:A6", A6, A7>;
def A9_A8 : TMS320PairReg<8, "A9:A8", A8, A9>;
def A11_A10 : TMS320PairReg<10, "A11:A10", A10, A11>;
def A13_A12 : TMS320PairReg<12, "A13:A12", A12, A13>;
def A15_A14 : TMS320PairReg<14, "A15:A14", A14, A15>;
def B1_B0 : TMS320PairReg<0, "B1:B0", B0, B1>;
def B3_B2 : TMS320PairReg<2, "B3:B2", B2, B3>;
def B5_B4 : TMS320PairReg<4, "B5:B4", B4, B5>;
def B7_B6 : TMS320PairReg<6, "B7:B6", B6, B7>;
def B9_B8 : TMS320PairReg<8, "B9:B8", B8, B9>;
def B11_B10 : TMS320PairReg<10, "B11:B10", B10, B11>;
def B13_B12 : TMS320PairReg<12, "B13:B12", B12, B13>;
def B15_B14 : TMS320PairReg<14, "B15:B14", B14, B15>;

foreach I = 8-15 in {
  def A#!add(!mul(I, 2), 1)#_A#!mul(I, 2) :
      TMS320PairReg<!mul(I, 2),
          "A"#!add(!mul(I, 2), 1)#":A"#!mul(I, 2),
          !cast<Register>("A"#!mul(I, 2)),
          !cast<Register>("A"#!add(!mul(I, 2), 1))>;
  def B#!add(!mul(I, 2), 1)#_B#!mul(I, 2) :
      TMS320PairReg<!mul(I, 2),
          "B"#!add(!mul(I, 2), 1)#":B"#!mul(I, 2),
          !cast<Register>("B"#!mul(I, 2)),
          !cast<Register>("B"#!add(!mul(I, 2), 1))>;
}

def GPR : RegisterClass<"TMS320", [i32], 32,
  (add (sequence "A%u", 0, 31), (sequence "B%u", 0, 31))>;

def GPRPair : RegisterClass<"TMS320", [i64], 64,
  (add A1_A0, A3_A2, A5_A4, A7_A6, A9_A8, A11_A10, A13_A12, A15_A14,
       B1_B0, B3_B2, B5_B4, B7_B6, B9_B8, B11_B10, B13_B12, B15_B14,
       A17_A16, A19_A18, A21_A20, A23_A22, A25_A24, A27_A26, A29_A28,
       A31_A30, B17_B16, B19_B18, B21_B20, B23_B22, B25_B24, B27_B26,
       B29_B28, B31_B30)>;

def AMR : TMS320Reg<"AMR", 0>;
def CSR : TMS320Reg<"CSR", 1>;
def IFR : TMS320Reg<"IFR", 2>;
def ISR : TMS320Reg<"ISR", 2>;
def ICR : TMS320Reg<"ICR", 3>;
def IER : TMS320Reg<"IER", 4>;
def ISTP : TMS320Reg<"ISTP", 5>;
def IRP : TMS320Reg<"IRP", 6>;
def NRP : TMS320Reg<"NRP", 7>;
def PCE1 : TMS320Reg<"PCE1", 16>;
def FADCR : TMS320Reg<"FADCR", 18>;
def FAUCR : TMS320Reg<"FAUCR", 19>;
def FMCR : TMS320Reg<"FMCR", 20>;
def ControlRegs : RegisterClass<"TMS320", [i32], 32,
    (add AMR, CSR, IFR, ISR, ICR, IER, ISTP, IRP, NRP, PCE1,
         FADCR, FAUCR, FMCR)> {
  let isAllocatable = 0;
}
