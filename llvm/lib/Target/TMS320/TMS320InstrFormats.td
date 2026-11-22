//===-- TMS320InstrFormats.td - Additional C67x+ forms ------*- tablegen -*-===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

include "llvm/TableGen/SearchableTable.td"

// Operand kinds shared with the table-driven decoder: absent, scalar, even
// pair, odd (high-half) pair, signed constant, unsigned constant, unsigned cst4.
class C6OperandKind<int K, DAGOperand Op> {
  bits<8> Kind = K;
  DAGOperand Operand = Op;
}
def C6None : C6OperandKind<0, GPR>;
def C6Reg : C6OperandKind<1, GPR>;
def C6Pair : C6OperandKind<2, GPRPair>;
def C6HighPair : C6OperandKind<3, GPRPair>;
def C6Signed : C6OperandKind<4, simm5>;
def C6Unsigned : C6OperandKind<5, uimm5>;
def C6Unsigned4 : C6OperandKind<6, uimm4>;

// Keep decoding metadata next to operand declarations. No instruction selector
// or encoder is needed by this analysis-only target.
class C6ExtraInst<string Asm, int Mask, int Value, bit Pred, bit Side,
                  C6OperandKind Dst, C6OperandKind Src1,
                  C6OperandKind Src2, int Shift1, int Shift2,
                  bit Cross1, bit Cross2> : C6Inst<Asm> {
  Instruction Opcode = !cast<Instruction>(NAME);
  bits<32> DecodeMask = Mask;
  bits<32> DecodeValue = Value;
  bit Predicated = Pred;
  bit SideB = Side;
  bits<8> DstKind = Dst.Kind;
  bits<8> Src1Kind = Src1.Kind;
  bits<8> Src2Kind = Src2.Kind;
  bits<8> Src1Shift = Shift1;
  bits<8> Src2Shift = Shift2;
  bit Src1Cross = Cross1;
  bit Src2Cross = Cross2;
  let OutOperandList = (outs Dst.Operand:$dst);
  dag Sources = !if(!eq(Src2.Kind, 0), (ins Src1.Operand:$src1, uimm1:$p),
                   (ins Src1.Operand:$src1, Src2.Operand:$src2, uimm1:$p));
  let InOperandList = !if(Pred,
      !con((ins condReg:$cond, condZero:$z), Sources), Sources);
}

multiclass C6ExtraForms<string Mnemonic, string Unit, int Mask, int Value,
                       C6OperandKind Dst, C6OperandKind Src1,
                       C6OperandKind Src2, int Shift1 = 13, int Shift2 = 18,
                       int CrossOperand = 2> {
  foreach Side = 0-1 in {
    foreach Cross = !if(!eq(CrossOperand, 0), [0], [0, 1]) in {
      foreach Pred = 0-1 in {
        def "_"#Unit#!add(Side, 1)#!if(Cross, "X", "")#
            !if(Pred, "_PRED", "") : C6ExtraInst<
            !if(Pred, "$cond$z ", "")#Mnemonic#"."#Unit#!add(Side, 1)#
            !if(Cross, "X", "")#" $src1,"#
            !if(!eq(Src2.Kind, 0), "", "$src2,")#"$dst ; p=$p",
            !or(Mask, 0x1002), !or(Value, !shl(Cross, 12), !shl(Side, 1)),
            Pred, Side, Dst, Src1, Src2, Shift1, Shift2,
            !and(Cross, !eq(CrossOperand, 1)),
            !and(Cross, !eq(CrossOperand, 2))>;
      }
    }
  }
}

// .L immediate and 40-bit forms (SPRU733A instruction operand/opfield tables).
defm ADD_IMM : C6ExtraForms<"ADD", "L", 0xffc, 0x58, C6Reg, C6Signed, C6Reg>;
defm SUB_IMM : C6ExtraForms<"SUB", "L", 0xffc, 0xd8, C6Reg, C6Signed, C6Reg>;
defm AND_IMM : C6ExtraForms<"AND", "L", 0xffc, 0xf58, C6Reg, C6Signed, C6Reg>;
defm OR_IMM : C6ExtraForms<"OR", "L", 0xffc, 0xfd8, C6Reg, C6Signed, C6Reg>;
defm XOR_IMM : C6ExtraForms<"XOR", "L", 0xffc, 0xdd8, C6Reg, C6Signed, C6Reg>;
defm CMPEQ_IMM : C6ExtraForms<"CMPEQ", "L", 0xffc, 0xa58, C6Reg, C6Signed, C6Reg>;
defm CMPGT_IMM : C6ExtraForms<"CMPGT", "L", 0xffc, 0x8d8, C6Reg, C6Signed, C6Reg>;
defm CMPGTU_IMM : C6ExtraForms<"CMPGTU", "L", 0xffc, 0x9d8, C6Reg, C6Unsigned4, C6Reg>;
defm CMPLT_IMM : C6ExtraForms<"CMPLT", "L", 0xffc, 0xad8, C6Reg, C6Signed, C6Reg>;
defm CMPLTU_IMM : C6ExtraForms<"CMPLTU", "L", 0xffc, 0xbd8, C6Reg, C6Unsigned4, C6Reg>;
defm LMBD_IMM : C6ExtraForms<"LMBD", "L", 0xffc, 0xd58, C6Reg, C6Unsigned, C6Reg>;
defm SADD_IMM : C6ExtraForms<"SADD", "L", 0xffc, 0x258, C6Reg, C6Signed, C6Reg>;
defm SSUB_IMM : C6ExtraForms<"SSUB", "L", 0xffc, 0x1d8, C6Reg, C6Signed, C6Reg>;
defm SSUB_SRC1 : C6ExtraForms<"SSUB", "L", 0xffc, 0x3f8, C6Reg, C6Reg, C6Reg, 13, 18, 1>;
defm ADD_LONG : C6ExtraForms<"ADD", "L", 0xffc, 0x478, C6Pair, C6Reg, C6Reg>;
defm ADD_LONG_SRC : C6ExtraForms<"ADD", "L", 0xffc, 0x438, C6Pair, C6Reg, C6Pair, 13, 18, 1>;
defm ADD_LONG_IMM : C6ExtraForms<"ADD", "L", 0xffc, 0x418, C6Pair, C6Signed, C6Pair, 13, 18, 0>;
defm ADDU_LONG_SRC : C6ExtraForms<"ADDU", "L", 0xffc, 0x538, C6Pair, C6Reg, C6Pair, 13, 18, 1>;
defm SUB_LONG : C6ExtraForms<"SUB", "L", 0xffc, 0x4f8, C6Pair, C6Reg, C6Reg>;
defm SUB_LONG_SRC1 : C6ExtraForms<"SUB", "L", 0xffc, 0x6f8, C6Pair, C6Reg, C6Reg, 13, 18, 1>;
defm SUB_LONG_IMM : C6ExtraForms<"SUB", "L", 0xffc, 0x498, C6Pair, C6Signed, C6Pair, 13, 18, 0>;
defm SADD_LONG : C6ExtraForms<"SADD", "L", 0xffc, 0x638, C6Pair, C6Reg, C6Pair, 13, 18, 1>;
defm SADD_LONG_IMM : C6ExtraForms<"SADD", "L", 0xffc, 0x618, C6Pair, C6Signed, C6Pair, 13, 18, 0>;
defm SSUB_LONG_IMM : C6ExtraForms<"SSUB", "L", 0xffc, 0x598, C6Pair, C6Signed, C6Pair, 13, 18, 0>;
defm ABS_LONG : C6ExtraForms<"ABS", "L", 0x3effc, 0x718, C6Pair, C6Pair, C6None, 18, 13, 0>;
defm NORM_LONG : C6ExtraForms<"NORM", "L", 0x3effc, 0xc18, C6Reg, C6Pair, C6None, 18, 13, 0>;

multiclass C6LongCompare<string Mnemonic, int Op> {
  defm "_LONG" : C6ExtraForms<Mnemonic, "L", 0xffc, !or(!shl(Op, 5), 0x18),
      C6Reg, C6Reg, C6Pair, 13, 18, 1>;
  defm "_LONG_IMM" : C6ExtraForms<Mnemonic, "L", 0xffc, !or(!shl(!sub(Op, 1), 5), 0x18),
      C6Reg, !if(!or(!eq(Mnemonic, "CMPGTU"), !eq(Mnemonic, "CMPLTU")),
                 C6Unsigned4, C6Signed), C6Pair, 13, 18, 0>;
}
defm CMPEQ : C6LongCompare<"CMPEQ", 0b1010001>;
defm CMPGT : C6LongCompare<"CMPGT", 0b1000101>;
defm CMPGTU : C6LongCompare<"CMPGTU", 0b1001101>;
defm CMPLT : C6LongCompare<"CMPLT", 0b1010101>;
defm CMPLTU : C6LongCompare<"CMPLTU", 0b1011101>;

// .D unsigned immediates; assembly operand order is src2, src1, dst.
multiclass C6DImmediate<string Mnemonic, int Op> {
  defm "" : C6ExtraForms<Mnemonic, "D", 0xffc, !or(!shl(Op, 7), 0x40),
      C6Reg, C6Reg, C6Unsigned, 18, 13, 0>;
}
defm ADD_IMM : C6DImmediate<"ADD", 0b010010>;
defm SUB_IMM : C6DImmediate<"SUB", 0b010011>;
defm ADDAB_IMM : C6DImmediate<"ADDAB", 0b110010>;
defm ADDAD_IMM : C6DImmediate<"ADDAD", 0b111101>;
defm ADDAH_IMM : C6DImmediate<"ADDAH", 0b110110>;
defm ADDAW_IMM : C6DImmediate<"ADDAW", 0b111010>;
defm SUBAB_IMM : C6DImmediate<"SUBAB", 0b110011>;
defm SUBAH_IMM : C6DImmediate<"SUBAH", 0b110111>;
defm SUBAW_IMM : C6DImmediate<"SUBAW", 0b111011>;

// .M immediate multiply forms.
defm MPY_IMM : C6ExtraForms<"MPY", "M", 0xffc, 0xc00, C6Reg, C6Signed, C6Reg>;
defm MPYSU_IMM : C6ExtraForms<"MPYSU", "M", 0xffc, 0xf00, C6Reg, C6Signed, C6Reg>;
defm MPYI_IMM : C6ExtraForms<"MPYI", "M", 0xffc, 0x300, C6Reg, C6Signed, C6Reg>;
defm MPYID_IMM : C6ExtraForms<"MPYID", "M", 0xffc, 0x600, C6Pair, C6Signed, C6Reg>;

// Floating conversions: unary DP sources are encoded by their high half.
defm DPINT : C6ExtraForms<"DPINT", "L", 0xffc, 0x118, C6Reg, C6HighPair, C6None, 18, 13, 0>;
defm DPSP : C6ExtraForms<"DPSP", "L", 0xffc, 0x138, C6Reg, C6HighPair, C6None, 18, 13, 0>;
defm DPTRUNC : C6ExtraForms<"DPTRUNC", "L", 0xffc, 0x38, C6Reg, C6HighPair, C6None, 18, 13, 0>;
defm INTDP : C6ExtraForms<"INTDP", "L", 0x3effc, 0x738, C6Pair, C6Reg, C6None, 18, 13, 1>;
defm INTDPU : C6ExtraForms<"INTDPU", "L", 0x3effc, 0x778, C6Pair, C6Reg, C6None, 18, 13, 1>;
defm INTSPU : C6ExtraForms<"INTSPU", "L", 0x3effc, 0x938, C6Reg, C6Reg, C6None, 18, 13, 1>;
defm SPTRUNC : C6ExtraForms<"SPTRUNC", "L", 0x3effc, 0x178, C6Reg, C6Reg, C6None, 18, 13, 1>;
defm SPDP : C6ExtraForms<"SPDP", "S", 0x3effc, 0xa0, C6Pair, C6Reg, C6None, 18, 13, 1>;

defm CMPEQSP : C6ExtraForms<"CMPEQSP", "S", 0xffc, 0xe20, C6Reg, C6Reg, C6Reg>;
defm CMPGTSP : C6ExtraForms<"CMPGTSP", "S", 0xffc, 0xe60, C6Reg, C6Reg, C6Reg>;
defm CMPLTSP : C6ExtraForms<"CMPLTSP", "S", 0xffc, 0xea0, C6Reg, C6Reg, C6Reg>;
defm CMPEQDP : C6ExtraForms<"CMPEQDP", "S", 0xffc, 0xa20, C6Reg, C6Pair, C6Pair>;
defm CMPGTDP : C6ExtraForms<"CMPGTDP", "S", 0xffc, 0xa60, C6Reg, C6Pair, C6Pair>;
defm CMPLTDP : C6ExtraForms<"CMPLTDP", "S", 0xffc, 0xaa0, C6Reg, C6Pair, C6Pair>;

// C67x+ .S floating arithmetic uses the .L-format instruction word.
defm ADDSP : C6ExtraForms<"ADDSP", "S", 0xffc, 0xe18, C6Reg, C6Reg, C6Reg>;
defm ADDDP : C6ExtraForms<"ADDDP", "S", 0xffc, 0xe58, C6Pair, C6Pair, C6Pair>;
defm SUBSP : C6ExtraForms<"SUBSP", "S", 0xffc, 0xe38, C6Reg, C6Reg, C6Reg>;
defm SUBDP : C6ExtraForms<"SUBDP", "S", 0xffc, 0xe78, C6Pair, C6Pair, C6Pair>;
// Reverse encodings are exposed in semantic source order.
defm SUBSP_REV : C6ExtraForms<"SUBSP", "S", 0xffc, 0xeb8, C6Reg, C6Reg, C6Reg, 18, 13, 1>;
defm SUBDP_REV : C6ExtraForms<"SUBDP", "S", 0xffc, 0xef8, C6Pair, C6Pair, C6Pair, 18, 13, 1>;
defm SUBSP_SRC1 : C6ExtraForms<"SUBSP", "L", 0xffc, 0x2b8, C6Reg, C6Reg, C6Reg, 13, 18, 1>;

// Bitfields and saturating/40-bit shifts.
defm EXT : C6BitfieldConstForms<"EXT", 0b010010>;
defm EXTU : C6BitfieldConstForms<"EXTU", 0b000010>;
defm EXT_REG : C6ExtraForms<"EXT", "S", 0xffc, 0xbe0, C6Reg, C6Reg, C6Reg, 18, 13, 1>;
defm EXTU_REG : C6ExtraForms<"EXTU", "S", 0xffc, 0xae0, C6Reg, C6Reg, C6Reg, 18, 13, 1>;
defm SSHL : C6ExtraForms<"SSHL", "S", 0xffc, 0x8e0, C6Reg, C6Reg, C6Reg, 18, 13, 1>;
defm SSHL_IMM : C6ExtraForms<"SSHL", "S", 0xffc, 0x8a0, C6Reg, C6Reg, C6Unsigned, 18, 13, 1>;
multiclass C6LongShift<string Mnemonic, int Op> {
  defm "_LONG" : C6ExtraForms<Mnemonic, "S", 0xffc, !or(!shl(Op, 6), 0x20),
      C6Pair, C6Pair, C6Reg, 18, 13, 0>;
  defm "_LONG_IMM" : C6ExtraForms<Mnemonic, "S", 0xffc, !or(!shl(!sub(Op, 1), 6), 0x20),
      C6Pair, C6Pair, C6Unsigned, 18, 13, 0>;
}
defm SHL : C6LongShift<"SHL", 0b110001>;
defm SHR : C6LongShift<"SHR", 0b110101>;
defm SHRU : C6LongShift<"SHRU", 0b100101>;
defm SHL_WIDE : C6ExtraForms<"SHL", "S", 0xffc, 0x4e0, C6Pair, C6Reg, C6Reg, 18, 13, 1>;
defm SHL_WIDE_IMM : C6ExtraForms<"SHL", "S", 0xffc, 0x4a0, C6Pair, C6Reg, C6Unsigned, 18, 13, 1>;

def C6ExtraDecodeTable : GenericTable {
  let FilterClass = "C6ExtraInst";
  let CppTypeName = "ExtraDecodeEntry";
  let Fields = ["Opcode", "DecodeMask", "DecodeValue", "Predicated", "SideB",
                "DstKind", "Src1Kind", "Src2Kind", "Src1Shift", "Src2Shift",
                "Src1Cross", "Src2Cross"];
}

// All basic load/store address modes. Existing opcode names remain canonical
// for the previously supported same-file forms; this table fills the gaps.
class C6MemoryInst<string Mnemonic, int Op, bit Load, bit Pair, int Mode,
                   bit Side, bit DataSide, bit Pred> : C6Inst<""> {
  Instruction Opcode = !cast<Instruction>(NAME);
  bits<32> DecodeMask = 0x1FFE;
  bits<32> DecodeValue = !or(!shl(Mode, 9), !shl(Pair, 8),
                           !shl(Side, 7), !shl(Op, 4), 4,
                           !shl(DataSide, 1));
  bit Predicated = Pred;
  bit SideB = Side;
  bit DataSideB = DataSide;
  bit IsLoad = Load;
  bit IsPair = Pair;
  bit UpdatesBase = !ge(Mode, 8);
  bit RegisterOffset = !ne(!and(Mode, 4), 0);
  DAGOperand DataRC = !if(Pair, GPRPair, GPR);
  DAGOperand OffsetOp = !if(RegisterOffset, GPR, uimm5);
  let OutOperandList = !con(!if(Load, (outs DataRC:$data), (outs)),
                            !if(UpdatesBase, (outs GPR:$base_wb), (outs)));
  let InOperandList = !con(
      !if(Pred, (ins condReg:$cond, condZero:$z), (ins)),
      !if(Load, (ins), (ins DataRC:$data)),
      (ins GPR:$base, OffsetOp:$offset, uimm1:$p));
  let Constraints = !if(UpdatesBase, "$base_wb = $base", "");
  string Address = !cond(
      !eq(!and(Mode, 11), 0): "*-$base[$offset]",
      !eq(!and(Mode, 11), 1): "*+$base[$offset]",
      !eq(!and(Mode, 11), 8): "*--$base[$offset]",
      !eq(!and(Mode, 11), 9): "*++$base[$offset]",
      !eq(!and(Mode, 11), 10): "*$base--[$offset]",
      true: "*$base++[$offset]");
  let AsmString = !if(Pred, "$cond$z ", "")#Mnemonic#".D"#!add(Side, 1)#
      "T"#!add(DataSide, 1)#" "#!if(Load, Address#",$data", "$data,"#Address)#
      " ; p=$p";
  let mayLoad = Load;
  let mayStore = !not(Load);
  let Uses = [AMR];
}

multiclass C6MemoryForms<string Mnemonic, int Op, bit Load, bit Pair = 0> {
  foreach Mode = [0, 1, 4, 5, 8, 9, 10, 11, 12, 13, 14, 15] in {
    foreach Side = 0-1 in {
      foreach DataSide = 0-1 in {
        foreach Pred = 0-1 in {
          def "_MODE"#Mode#"_D"#!add(Side, 1)#"T"#!add(DataSide, 1)#
              !if(Pred, "_PRED", "") :
              C6MemoryInst<Mnemonic, Op, Load, Pair, Mode, Side, DataSide, Pred>;
        }
      }
    }
  }
}
defm LDB : C6MemoryForms<"LDB", 2, 1>;
defm LDBU : C6MemoryForms<"LDBU", 1, 1>;
defm LDH : C6MemoryForms<"LDH", 4, 1>;
defm LDHU : C6MemoryForms<"LDHU", 0, 1>;
defm LDW : C6MemoryForms<"LDW", 6, 1>;
defm LDDW : C6MemoryForms<"LDDW", 6, 1, 1>;
defm STB : C6MemoryForms<"STB", 3, 0>;
defm STH : C6MemoryForms<"STH", 5, 0>;
defm STW : C6MemoryForms<"STW", 7, 0>;

def C6MemoryDecodeTable : GenericTable {
  let FilterClass = "C6MemoryInst";
  let CppTypeName = "MemoryDecodeEntry";
  let Fields = ["Opcode", "DecodeMask", "DecodeValue", "Predicated", "SideB",
                "DataSideB", "IsLoad", "IsPair", "UpdatesBase", "RegisterOffset"];
}

foreach Write = 0-1 in {
  foreach Pred = 0-1 in {
    def "MVC_"#!if(Write, "WRITE", "READ")#"_S2"#
        !if(Pred, "_PRED", "") : C6Inst<
        !if(Pred, "$cond$z ", "")#"MVC.S2 $src,$dst ; p=$p"> {
      let OutOperandList = !if(Write, (outs ControlRegs:$dst), (outs GPR:$dst));
      let InOperandList = !con(
          !if(Pred, (ins condReg:$cond, condZero:$z), (ins)),
          !if(Write, (ins GPR:$src, uimm1:$p),
                     (ins ControlRegs:$src, uimm1:$p)));
      // Control writes can affect other state (e.g. ISR/ICR update IFR).
      let hasSideEffects = 1;
    }
  }
}

foreach Pred = 0-1 in {
  def "MVC_WRITE_S2X"#!if(Pred, "_PRED", "") : C6Inst<
      !if(Pred, "$cond$z ", "")#"MVC.S2X $src,$dst ; p=$p"> {
    let OutOperandList = (outs ControlRegs:$dst);
    let InOperandList = !con(
        !if(Pred, (ins condReg:$cond, condZero:$z), (ins)),
        (ins GPR:$src, uimm1:$p));
    let hasSideEffects = 1;
  }
}
