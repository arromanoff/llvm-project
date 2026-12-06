//===-- TMS320InstrInfo.td - C67x+ instructions ------------*- tablegen -*-===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

class C6Inst<string Mnemonic> : Instruction {
  field bits<32> Inst;
  let Namespace = "TMS320";
  let DecoderNamespace = "TMS320";
  let Size = 4;
  let OutOperandList = (outs);
  let InOperandList = (ins);
  let AsmString = Mnemonic;
  // Functional-unit reservation in an execute packet (SPRU733A §3.7.1).
  // All canonical unit spellings include the unit side, even for cross paths.
  let TSFlags{3-0} = !cond(!ne(!find(Mnemonic, ".L1"), -1): 1,
                           !ne(!find(Mnemonic, ".L2"), -1): 2,
                           !ne(!find(Mnemonic, ".S1"), -1): 3,
                           !ne(!find(Mnemonic, ".S2"), -1): 4,
                           !ne(!find(Mnemonic, ".M1"), -1): 5,
                           !ne(!find(Mnemonic, ".M2"), -1): 6,
                           !ne(!find(Mnemonic, ".D1"), -1): 7,
                           !ne(!find(Mnemonic, ".D2"), -1): 8,
                           true: 0);
  let hasSideEffects = 0;
  let mayLoad = 0;
  let mayStore = 0;
}

def uimm4 : Operand<i32>;
def brtarget : Operand<OtherVT> {
  let OperandType = "OPERAND_PCREL";
}
// Structural lifter events, never assembled or selected. ISSUE carries the
// encoded branch word and its sampled MC operands. Commits refer to its PC.
let isPseudo = 1, hasSideEffects = 1, Size = 0 in {
  def C6_PACKET : C6Inst<""> {
    let InOperandList = (ins i32imm:$section, i32imm:$addr, i32imm:$words, i32imm:$cycles);
  }
  def C6_ISSUE : C6Inst<""> {
    let InOperandList = (ins i32imm:$word, variable_ops);
  }
  let isTerminator = 1, isBranch = 1 in {
    let InOperandList = (ins i32imm:$issue, brtarget:$target) in {
      let isBarrier = 1 in def C6_COMMIT : C6Inst<"">;
      def C6_COMMIT_COND : C6Inst<"">;
    }
    let isIndirectBranch = 1, InOperandList = (ins i32imm:$issue) in {
      let isBarrier = 1 in def C6_EXIT : C6Inst<"">;
      def C6_EXIT_COND : C6Inst<"">;
    }
  }
}
def uimm1 : Operand<i32>;
def uimm3 : Operand<i32>;
def uimm5 : Operand<i32>;
def uimm15 : Operand<i32>;
def simm5 : Operand<i32>;
def uimm16 : Operand<i32>;
def uimm16hi : Operand<i32> {
  let PrintMethod = "printMoveHighOperand";
}
def simm16 : Operand<i32>;
def condReg : Operand<i32> {
  let PrintMethod = "printConditionOperand";
  let MIOperandInfo = (ops GPR);
}
def condZero : Operand<i32> {
  let PrintMethod = "printHiddenOperand";
}

class C6Nop<bit Parallel, string Mnemonic> : C6Inst<Mnemonic> {
  bits<4> count;
  let InOperandList = (ins uimm4:$count);
  let Inst{31-17} = 0;
  let Inst{16-13} = count;
  let Inst{12-1} = 0;
  let Inst{0} = Parallel;
}

// The encoded count is count-1; the field accepts 0..8 (one through nine
// cycles). The packet p-bit is preserved as a distinct opcode.
def NOP : C6Nop<0, "NOP $count">;
def IDLE : C6Inst<"IDLE"> {
  let Inst = 0x0001E000;
  let hasSideEffects = 1;
}
def IDLE_P : C6Inst<"IDLE ; p=1"> {
  let Inst = 0x0001E001;
  let hasSideEffects = 1;
}

// p=1 marks that the following instruction belongs to the same execute
// packet. Keep a distinct opcode so MCInst/MachineInstr consumers do not lose
// packet-boundary information when printing or transforming the instruction.
def NOP_P : C6Nop<1, "NOP $count ; p=1 (next instruction is parallel)">;

class C6MVK<bit Side, string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> dst;
  bits<16> imm;
  bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins simm16:$imm, uimm1:$p);
  let Inst{31-28} = 0;
  let Inst{27-23} = dst;
  let Inst{22-7} = imm;
  let Inst{6} = 0;
  let Inst{5-2} = 0b1010;
  let Inst{1} = Side;
  let Inst{0} = p;
}

def MVK_S1 : C6MVK<0, "MVK.S1 $imm,$dst ; p=$p">;
def MVK_S2 : C6MVK<1, "MVK.S2 $imm,$dst ; p=$p">;

class C6PredMVK<bit Side, string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg;
  bits<1> z;
  bits<5> dst;
  bits<16> imm;
  bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, simm16:$imm,
                           uimm1:$p);
  let Inst{31-29} = creg;
  let Inst{28} = z;
  let Inst{27-23} = dst;
  let Inst{22-7} = imm;
  let Inst{6} = 0;
  let Inst{5-2} = 0b1010;
  let Inst{1} = Side;
  let Inst{0} = p;
}

def MVK_S1_PRED : C6PredMVK<0, "$cond$z MVK.S1 $imm,$dst ; p=$p">;
def MVK_S2_PRED : C6PredMVK<1, "$cond$z MVK.S2 $imm,$dst ; p=$p">;

class C6ADDK<bit Side, string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> dst;
  bits<16> imm;
  bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins GPR:$dst_in, simm16:$imm, uimm1:$p);
  let Constraints = "$dst = $dst_in";
  let Inst{31-28} = 0;
  let Inst{27-23} = dst;
  let Inst{22-7} = imm;
  let Inst{6-2} = 0b10100;
  let Inst{1} = Side;
  let Inst{0} = p;
}

class C6PredADDK<bit Side, string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg;
  bits<1> z;
  bits<5> dst;
  bits<16> imm;
  bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$dst_in,
                           simm16:$imm, uimm1:$p);
  let Constraints = "$dst = $dst_in";
  let Inst{31-29} = creg;
  let Inst{28} = z;
  let Inst{27-23} = dst;
  let Inst{22-7} = imm;
  let Inst{6-2} = 0b10100;
  let Inst{1} = Side;
  let Inst{0} = p;
}

def ADDK_S1 : C6ADDK<0, "ADDK.S1 $imm,$dst ; p=$p">;
def ADDK_S2 : C6ADDK<1, "ADDK.S2 $imm,$dst ; p=$p">;
def ADDK_S1_PRED : C6PredADDK<0, "$cond$z ADDK.S1 $imm,$dst ; p=$p">;
def ADDK_S2_PRED : C6PredADDK<1, "$cond$z ADDK.S2 $imm,$dst ; p=$p">;

class C6MOVKH<bit Side, string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> dst; bits<16> imm; bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins GPR:$dst_in, uimm16hi:$imm, uimm1:$p);
  let Constraints = "$dst = $dst_in";
  let Inst{31-28} = 0;
  let Inst{27-23} = dst;
  let Inst{22-7} = imm;
  let Inst{6-2} = 0b11010;
  let Inst{1} = Side;
  let Inst{0} = p;
}

class C6PredMOVKH<bit Side, string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg; bits<1> z; bits<5> dst; bits<16> imm; bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$dst_in,
                           uimm16hi:$imm, uimm1:$p);
  let Constraints = "$dst = $dst_in";
  let Inst{31-29} = creg; let Inst{28} = z;
  let Inst{27-23} = dst; let Inst{22-7} = imm;
  let Inst{6-2} = 0b11010;
  let Inst{1} = Side; let Inst{0} = p;
}

def MVKH_S1 : C6MOVKH<0, "MVKH.S1 $imm,$dst ; p=$p">;
def MVKH_S2 : C6MOVKH<1, "MVKH.S2 $imm,$dst ; p=$p">;
def MVKH_S1_PRED : C6PredMOVKH<0,
    "$cond$z MVKH.S1 $imm,$dst ; p=$p">;
def MVKH_S2_PRED : C6PredMOVKH<1,
    "$cond$z MVKH.S2 $imm,$dst ; p=$p">;

class C6Binary<bit Side, bit Cross, bits<7> Opcode, string Mnemonic>
    : C6Inst<Mnemonic> {
  bits<5> dst;
  bits<5> src1;
  bits<5> src2;
  bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins GPR:$src1, GPR:$src2, uimm1:$p);
  let Inst{31-28} = 0;
  let Inst{27-23} = dst;
  let Inst{22-18} = src2;
  let Inst{17-13} = src1;
  let Inst{12} = Cross;
  let Inst{11-5} = Opcode;
  let Inst{4-2} = 0b110;
  let Inst{1} = Side;
  let Inst{0} = p;
}

def ADD_L1 : C6Binary<0, 0, 0b0000011, "ADD.L1 $src1,$src2,$dst ; p=$p">;
def ADD_L1X : C6Binary<0, 1, 0b0000011, "ADD.L1X $src1,$src2,$dst ; p=$p">;
def ADD_L2 : C6Binary<1, 0, 0b0000011, "ADD.L2 $src1,$src2,$dst ; p=$p">;
def ADD_L2X : C6Binary<1, 1, 0b0000011, "ADD.L2X $src1,$src2,$dst ; p=$p">;

def SUB_L1 : C6Binary<0, 0, 0b0000111, "SUB.L1 $src1,$src2,$dst ; p=$p">;
def SUB_L1X : C6Binary<0, 1, 0b0000111, "SUB.L1X $src1,$src2,$dst ; p=$p">;
def SUB_L2 : C6Binary<1, 0, 0b0000111, "SUB.L2 $src1,$src2,$dst ; p=$p">;
def SUB_L2X : C6Binary<1, 1, 0b0000111, "SUB.L2X $src1,$src2,$dst ; p=$p">;
def SUB_L1X_SRC1 : C6Binary<0, 1, 0b0010111,
                            "SUB.L1X $src1,$src2,$dst ; p=$p">;
def SUB_L2X_SRC1 : C6Binary<1, 1, 0b0010111,
                            "SUB.L2X $src1,$src2,$dst ; p=$p">;

def AND_L1 : C6Binary<0, 0, 0b1111011, "AND.L1 $src1,$src2,$dst ; p=$p">;
def AND_L1X : C6Binary<0, 1, 0b1111011, "AND.L1X $src1,$src2,$dst ; p=$p">;
def AND_L2 : C6Binary<1, 0, 0b1111011, "AND.L2 $src1,$src2,$dst ; p=$p">;
def AND_L2X : C6Binary<1, 1, 0b1111011, "AND.L2X $src1,$src2,$dst ; p=$p">;
def OR_L1 : C6Binary<0, 0, 0b1111111, "OR.L1 $src1,$src2,$dst ; p=$p">;
def OR_L1X : C6Binary<0, 1, 0b1111111, "OR.L1X $src1,$src2,$dst ; p=$p">;
def OR_L2 : C6Binary<1, 0, 0b1111111, "OR.L2 $src1,$src2,$dst ; p=$p">;
def OR_L2X : C6Binary<1, 1, 0b1111111, "OR.L2X $src1,$src2,$dst ; p=$p">;
def XOR_L1 : C6Binary<0, 0, 0b1101111, "XOR.L1 $src1,$src2,$dst ; p=$p">;
def XOR_L1X : C6Binary<0, 1, 0b1101111, "XOR.L1X $src1,$src2,$dst ; p=$p">;
def XOR_L2 : C6Binary<1, 0, 0b1101111, "XOR.L2 $src1,$src2,$dst ; p=$p">;
def XOR_L2X : C6Binary<1, 1, 0b1101111, "XOR.L2X $src1,$src2,$dst ; p=$p">;

class C6PredBinary<bit Side, bit Cross, bits<7> Opcode,
                   string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg;
  bits<1> z;
  bits<5> dst;
  bits<5> src1;
  bits<5> src2;
  bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src1,
                           GPR:$src2, uimm1:$p);
  let Inst{31-29} = creg;
  let Inst{28} = z;
  let Inst{27-23} = dst;
  let Inst{22-18} = src2;
  let Inst{17-13} = src1;
  let Inst{12} = Cross;
  let Inst{11-5} = Opcode;
  let Inst{4-2} = 0b110;
  let Inst{1} = Side;
  let Inst{0} = p;
}

def ADD_L1_PRED : C6PredBinary<0, 0, 0b0000011,
    "$cond$z ADD.L1 $src1,$src2,$dst ; p=$p">;
def ADD_L1X_PRED : C6PredBinary<0, 1, 0b0000011,
    "$cond$z ADD.L1X $src1,$src2,$dst ; p=$p">;
def ADD_L2_PRED : C6PredBinary<1, 0, 0b0000011,
    "$cond$z ADD.L2 $src1,$src2,$dst ; p=$p">;
def ADD_L2X_PRED : C6PredBinary<1, 1, 0b0000011,
    "$cond$z ADD.L2X $src1,$src2,$dst ; p=$p">;
def SUB_L1_PRED : C6PredBinary<0, 0, 0b0000111,
    "$cond$z SUB.L1 $src1,$src2,$dst ; p=$p">;
def SUB_L1X_PRED : C6PredBinary<0, 1, 0b0000111,
    "$cond$z SUB.L1X $src1,$src2,$dst ; p=$p">;
def SUB_L2_PRED : C6PredBinary<1, 0, 0b0000111,
    "$cond$z SUB.L2 $src1,$src2,$dst ; p=$p">;
def SUB_L2X_PRED : C6PredBinary<1, 1, 0b0000111,
    "$cond$z SUB.L2X $src1,$src2,$dst ; p=$p">;
def SUB_L1X_SRC1_PRED : C6PredBinary<0, 1, 0b0010111,
    "$cond$z SUB.L1X $src1,$src2,$dst ; p=$p">;
def SUB_L2X_SRC1_PRED : C6PredBinary<1, 1, 0b0010111,
    "$cond$z SUB.L2X $src1,$src2,$dst ; p=$p">;
def AND_L1_PRED : C6PredBinary<0, 0, 0b1111011,
    "$cond$z AND.L1 $src1,$src2,$dst ; p=$p">;
def AND_L1X_PRED : C6PredBinary<0, 1, 0b1111011,
    "$cond$z AND.L1X $src1,$src2,$dst ; p=$p">;
def AND_L2_PRED : C6PredBinary<1, 0, 0b1111011,
    "$cond$z AND.L2 $src1,$src2,$dst ; p=$p">;
def AND_L2X_PRED : C6PredBinary<1, 1, 0b1111011,
    "$cond$z AND.L2X $src1,$src2,$dst ; p=$p">;
def OR_L1_PRED : C6PredBinary<0, 0, 0b1111111,
    "$cond$z OR.L1 $src1,$src2,$dst ; p=$p">;
def OR_L1X_PRED : C6PredBinary<0, 1, 0b1111111,
    "$cond$z OR.L1X $src1,$src2,$dst ; p=$p">;
def OR_L2_PRED : C6PredBinary<1, 0, 0b1111111,
    "$cond$z OR.L2 $src1,$src2,$dst ; p=$p">;
def OR_L2X_PRED : C6PredBinary<1, 1, 0b1111111,
    "$cond$z OR.L2X $src1,$src2,$dst ; p=$p">;
def XOR_L1_PRED : C6PredBinary<0, 0, 0b1101111,
    "$cond$z XOR.L1 $src1,$src2,$dst ; p=$p">;
def XOR_L1X_PRED : C6PredBinary<0, 1, 0b1101111,
    "$cond$z XOR.L1X $src1,$src2,$dst ; p=$p">;
def XOR_L2_PRED : C6PredBinary<1, 0, 0b1101111,
    "$cond$z XOR.L2 $src1,$src2,$dst ; p=$p">;
def XOR_L2X_PRED : C6PredBinary<1, 1, 0b1101111,
    "$cond$z XOR.L2X $src1,$src2,$dst ; p=$p">;

multiclass C6CompareForms<string Mnemonic, bits<7> Opcode> {
  def _L1 : C6Binary<0, 0, Opcode,
      !strconcat(Mnemonic, ".L1 $src1,$src2,$dst ; p=$p")>;
  def _L1X : C6Binary<0, 1, Opcode,
      !strconcat(Mnemonic, ".L1X $src1,$src2,$dst ; p=$p")>;
  def _L2 : C6Binary<1, 0, Opcode,
      !strconcat(Mnemonic, ".L2 $src1,$src2,$dst ; p=$p")>;
  def _L2X : C6Binary<1, 1, Opcode,
      !strconcat(Mnemonic, ".L2X $src1,$src2,$dst ; p=$p")>;
  def _L1_PRED : C6PredBinary<0, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".L1 $src1,$src2,$dst ; p=$p")>;
  def _L1X_PRED : C6PredBinary<0, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".L1X $src1,$src2,$dst ; p=$p")>;
  def _L2_PRED : C6PredBinary<1, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".L2 $src1,$src2,$dst ; p=$p")>;
  def _L2X_PRED : C6PredBinary<1, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".L2X $src1,$src2,$dst ; p=$p")>;
}

class C6LongAdd<bit Side, bit Cross, string Mnemonic>
    : C6Inst<Mnemonic> {
  bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
  let OutOperandList = (outs GPRPair:$dst);
  let InOperandList = (ins GPR:$src1, GPR:$src2, uimm1:$p);
  let Inst{31-28} = 0;
  let Inst{27-23} = dst;
  let Inst{22-18} = src2;
  let Inst{17-13} = src1;
  let Inst{12} = Cross;
  let Inst{11-5} = 0b0101011;
  let Inst{4-2} = 0b110;
  let Inst{1} = Side;
  let Inst{0} = p;
}

class C6PredLongAdd<bit Side, bit Cross, string Mnemonic>
    : C6Inst<Mnemonic> {
  bits<3> creg; bits<1> z; bits<5> dst; bits<5> src1;
  bits<5> src2; bits<1> p;
  let OutOperandList = (outs GPRPair:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src1,
                           GPR:$src2, uimm1:$p);
  let Inst{31-29} = creg;
  let Inst{28} = z;
  let Inst{27-23} = dst;
  let Inst{22-18} = src2;
  let Inst{17-13} = src1;
  let Inst{12} = Cross;
  let Inst{11-5} = 0b0101011;
  let Inst{4-2} = 0b110;
  let Inst{1} = Side;
  let Inst{0} = p;
}

multiclass C6LongAddForms {
  def _L1 : C6LongAdd<0, 0, "ADDU.L1 $src1,$src2,$dst ; p=$p">;
  def _L1X : C6LongAdd<0, 1, "ADDU.L1X $src1,$src2,$dst ; p=$p">;
  def _L2 : C6LongAdd<1, 0, "ADDU.L2 $src1,$src2,$dst ; p=$p">;
  def _L2X : C6LongAdd<1, 1, "ADDU.L2X $src1,$src2,$dst ; p=$p">;
  def _L1_PRED : C6PredLongAdd<0, 0,
      "$cond$z ADDU.L1 $src1,$src2,$dst ; p=$p">;
  def _L1X_PRED : C6PredLongAdd<0, 1,
      "$cond$z ADDU.L1X $src1,$src2,$dst ; p=$p">;
  def _L2_PRED : C6PredLongAdd<1, 0,
      "$cond$z ADDU.L2 $src1,$src2,$dst ; p=$p">;
  def _L2X_PRED : C6PredLongAdd<1, 1,
      "$cond$z ADDU.L2X $src1,$src2,$dst ; p=$p">;
}

defm ADDU : C6LongAddForms;

class C6LongSub<bit Side, bit Cross, bit CrossSrc1,
                string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
  let OutOperandList = (outs GPRPair:$dst);
  let InOperandList = (ins GPR:$src1, GPR:$src2, uimm1:$p);
  let Inst{31-28} = 0;
  let Inst{27-23} = dst;
  let Inst{22-18} = src2;
  let Inst{17-13} = src1;
  let Inst{12} = Cross;
  let Inst{11-5} = !if(CrossSrc1, 0b0111111, 0b0101111);
  let Inst{4-2} = 0b110;
  let Inst{1} = Side;
  let Inst{0} = p;
}

class C6PredLongSub<bit Side, bit Cross, bit CrossSrc1,
                    string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg; bits<1> z; bits<5> dst; bits<5> src1;
  bits<5> src2; bits<1> p;
  let OutOperandList = (outs GPRPair:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src1,
                           GPR:$src2, uimm1:$p);
  let Inst{31-29} = creg;
  let Inst{28} = z;
  let Inst{27-23} = dst;
  let Inst{22-18} = src2;
  let Inst{17-13} = src1;
  let Inst{12} = Cross;
  let Inst{11-5} = !if(CrossSrc1, 0b0111111, 0b0101111);
  let Inst{4-2} = 0b110;
  let Inst{1} = Side;
  let Inst{0} = p;
}

multiclass C6LongSubForms {
  def _L1 : C6LongSub<0, 0, 0, "SUBU.L1 $src1,$src2,$dst ; p=$p">;
  def _L1X : C6LongSub<0, 1, 0, "SUBU.L1X $src1,$src2,$dst ; p=$p">;
  def _L2 : C6LongSub<1, 0, 0, "SUBU.L2 $src1,$src2,$dst ; p=$p">;
  def _L2X : C6LongSub<1, 1, 0, "SUBU.L2X $src1,$src2,$dst ; p=$p">;
  def _L1X_SRC1 : C6LongSub<0, 1, 1,
      "SUBU.L1X $src1,$src2,$dst ; p=$p">;
  def _L2X_SRC1 : C6LongSub<1, 1, 1,
      "SUBU.L2X $src1,$src2,$dst ; p=$p">;
  def _L1_PRED : C6PredLongSub<0, 0, 0,
      "$cond$z SUBU.L1 $src1,$src2,$dst ; p=$p">;
  def _L1X_PRED : C6PredLongSub<0, 1, 0,
      "$cond$z SUBU.L1X $src1,$src2,$dst ; p=$p">;
  def _L2_PRED : C6PredLongSub<1, 0, 0,
      "$cond$z SUBU.L2 $src1,$src2,$dst ; p=$p">;
  def _L2X_PRED : C6PredLongSub<1, 1, 0,
      "$cond$z SUBU.L2X $src1,$src2,$dst ; p=$p">;
  def _L1X_SRC1_PRED : C6PredLongSub<0, 1, 1,
      "$cond$z SUBU.L1X $src1,$src2,$dst ; p=$p">;
  def _L2X_SRC1_PRED : C6PredLongSub<1, 1, 1,
      "$cond$z SUBU.L2X $src1,$src2,$dst ; p=$p">;
}

defm SUBU : C6LongSubForms;

class C6LongPairBinary<bit Side, bit Cross, bits<7> Opcode,
                       string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
  let OutOperandList = (outs GPRPair:$dst);
  let InOperandList = (ins GPRPair:$src1, GPRPair:$src2, uimm1:$p);
  let Inst{31-28} = 0; let Inst{27-23} = dst;
  let Inst{22-18} = src2; let Inst{17-13} = src1;
  let Inst{12} = Cross; let Inst{11-5} = Opcode;
  let Inst{4-2} = 0b110; let Inst{1} = Side; let Inst{0} = p;
}

class C6PredLongPairBinary<bit Side, bit Cross, bits<7> Opcode,
                           string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg; bits<1> z; bits<5> dst; bits<5> src1;
  bits<5> src2; bits<1> p;
  let OutOperandList = (outs GPRPair:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, GPRPair:$src1,
                           GPRPair:$src2, uimm1:$p);
  let Inst{31-29} = creg; let Inst{28} = z;
  let Inst{27-23} = dst; let Inst{22-18} = src2;
  let Inst{17-13} = src1; let Inst{12} = Cross;
  let Inst{11-5} = Opcode; let Inst{4-2} = 0b110;
  let Inst{1} = Side; let Inst{0} = p;
}

multiclass C6LongPairAddForms<string Mnemonic, bits<7> Opcode> {
  def _L1 : C6LongPairBinary<0, 0, Opcode,
      !strconcat(Mnemonic, ".L1 $src1,$src2,$dst ; p=$p")>;
  def _L1X : C6LongPairBinary<0, 1, Opcode,
      !strconcat(Mnemonic, ".L1X $src1,$src2,$dst ; p=$p")>;
  def _L2 : C6LongPairBinary<1, 0, Opcode,
      !strconcat(Mnemonic, ".L2 $src1,$src2,$dst ; p=$p")>;
  def _L2X : C6LongPairBinary<1, 1, Opcode,
      !strconcat(Mnemonic, ".L2X $src1,$src2,$dst ; p=$p")>;
  def _L1_PRED : C6PredLongPairBinary<0, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".L1 $src1,$src2,$dst ; p=$p")>;
  def _L1X_PRED : C6PredLongPairBinary<0, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".L1X $src1,$src2,$dst ; p=$p")>;
  def _L2_PRED : C6PredLongPairBinary<1, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".L2 $src1,$src2,$dst ; p=$p")>;
  def _L2X_PRED : C6PredLongPairBinary<1, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".L2X $src1,$src2,$dst ; p=$p")>;
}

multiclass C6LongPairSubForms {
  def _L1 : C6LongPairBinary<0, 0, 0b0011001,
      "SUBDP.L1 $src1,$src2,$dst ; p=$p">;
  def _L1X : C6LongPairBinary<0, 1, 0b0011001,
      "SUBDP.L1X $src1,$src2,$dst ; p=$p">;
  def _L2 : C6LongPairBinary<1, 0, 0b0011001,
      "SUBDP.L2 $src1,$src2,$dst ; p=$p">;
  def _L2X : C6LongPairBinary<1, 1, 0b0011001,
      "SUBDP.L2X $src1,$src2,$dst ; p=$p">;
  def _L1X_SRC1 : C6LongPairBinary<0, 1, 0b0011101,
      "SUBDP.L1X $src1,$src2,$dst ; p=$p">;
  def _L2X_SRC1 : C6LongPairBinary<1, 1, 0b0011101,
      "SUBDP.L2X $src1,$src2,$dst ; p=$p">;
  def _L1_PRED : C6PredLongPairBinary<0, 0, 0b0011001,
      "$cond$z SUBDP.L1 $src1,$src2,$dst ; p=$p">;
  def _L1X_PRED : C6PredLongPairBinary<0, 1, 0b0011001,
      "$cond$z SUBDP.L1X $src1,$src2,$dst ; p=$p">;
  def _L2_PRED : C6PredLongPairBinary<1, 0, 0b0011001,
      "$cond$z SUBDP.L2 $src1,$src2,$dst ; p=$p">;
  def _L2X_PRED : C6PredLongPairBinary<1, 1, 0b0011001,
      "$cond$z SUBDP.L2X $src1,$src2,$dst ; p=$p">;
  def _L1X_SRC1_PRED : C6PredLongPairBinary<0, 1, 0b0011101,
      "$cond$z SUBDP.L1X $src1,$src2,$dst ; p=$p">;
  def _L2X_SRC1_PRED : C6PredLongPairBinary<1, 1, 0b0011101,
      "$cond$z SUBDP.L2X $src1,$src2,$dst ; p=$p">;
}

defm ADDDP : C6LongPairAddForms<"ADDDP", 0b0011000>;
defm SUBDP : C6LongPairSubForms;

defm CMPEQ : C6CompareForms<"CMPEQ", 0b1010011>;
defm CMPGT : C6CompareForms<"CMPGT", 0b1000111>;
defm CMPGTU : C6CompareForms<"CMPGTU", 0b1001111>;
defm CMPLT : C6CompareForms<"CMPLT", 0b1010111>;
defm CMPLTU : C6CompareForms<"CMPLTU", 0b1011111>;
defm ADDSP : C6CompareForms<"ADDSP", 0b0010000>;
defm SUBSP : C6CompareForms<"SUBSP", 0b0010001>;

multiclass C6IntegerBinaryForms<string Mnemonic, bits<7> Opcode> {
  def _L1 : C6Binary<0, 0, Opcode,
      !strconcat(Mnemonic, ".L1 $src1,$src2,$dst ; p=$p")>;
  def _L1X : C6Binary<0, 1, Opcode,
      !strconcat(Mnemonic, ".L1X $src1,$src2,$dst ; p=$p")>;
  def _L2 : C6Binary<1, 0, Opcode,
      !strconcat(Mnemonic, ".L2 $src1,$src2,$dst ; p=$p")>;
  def _L2X : C6Binary<1, 1, Opcode,
      !strconcat(Mnemonic, ".L2X $src1,$src2,$dst ; p=$p")>;
  def _L1_PRED : C6PredBinary<0, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".L1 $src1,$src2,$dst ; p=$p")>;
  def _L1X_PRED : C6PredBinary<0, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".L1X $src1,$src2,$dst ; p=$p")>;
  def _L2_PRED : C6PredBinary<1, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".L2 $src1,$src2,$dst ; p=$p")>;
  def _L2X_PRED : C6PredBinary<1, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".L2X $src1,$src2,$dst ; p=$p")>;
}

defm LMBD : C6IntegerBinaryForms<"LMBD", 0b1101011>;
defm SUBC : C6IntegerBinaryForms<"SUBC", 0b1001011>;
defm SADD : C6IntegerBinaryForms<"SADD", 0b0010011>;
defm SSUB : C6IntegerBinaryForms<"SSUB", 0b0001111>;

multiclass C6DBinaryForms<string Mnemonic, bits<6> Opcode> {
  def _D1 : C6Inst<!strconcat(Mnemonic, ".D1 $src1,$src2,$dst ; p=$p")> {
    bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins GPR:$src1, GPR:$src2, uimm1:$p);
    let Inst{31-28} = 0;
    let Inst{27-23} = dst;
    let Inst{22-18} = src1;
    let Inst{17-13} = src2;
    let Inst{12-7} = Opcode;
    let Inst{6} = 1;
    let Inst{5-2} = 0;
    let Inst{1} = 0;
    let Inst{0} = p;
  }
  def _D2 : C6Inst<!strconcat(Mnemonic, ".D2 $src1,$src2,$dst ; p=$p")> {
    bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins GPR:$src1, GPR:$src2, uimm1:$p);
    let Inst{31-28} = 0;
    let Inst{27-23} = dst;
    let Inst{22-18} = src1;
    let Inst{17-13} = src2;
    let Inst{12-7} = Opcode;
    let Inst{6} = 1;
    let Inst{5-2} = 0;
    let Inst{1} = 1;
    let Inst{0} = p;
  }
  def _D1_PRED : C6Inst<!strconcat("$cond$z ", Mnemonic,
                                  ".D1 $src1,$src2,$dst ; p=$p")> {
    bits<3> creg; bits<1> z; bits<5> dst; bits<5> src1;
    bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src1,
                             GPR:$src2, uimm1:$p);
    let Inst{31-29} = creg;
    let Inst{28} = z;
    let Inst{27-23} = dst;
    let Inst{22-18} = src1;
    let Inst{17-13} = src2;
    let Inst{12-7} = Opcode;
    let Inst{6} = 1;
    let Inst{5-2} = 0;
    let Inst{1} = 0;
    let Inst{0} = p;
  }
  def _D2_PRED : C6Inst<!strconcat("$cond$z ", Mnemonic,
                                  ".D2 $src1,$src2,$dst ; p=$p")> {
    bits<3> creg; bits<1> z; bits<5> dst; bits<5> src1;
    bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src1,
                             GPR:$src2, uimm1:$p);
    let Inst{31-29} = creg;
    let Inst{28} = z;
    let Inst{27-23} = dst;
    let Inst{22-18} = src1;
    let Inst{17-13} = src2;
    let Inst{12-7} = Opcode;
    let Inst{6} = 1;
    let Inst{5-2} = 0;
    let Inst{1} = 1;
    let Inst{0} = p;
  }
}

defm ADD : C6DBinaryForms<"ADD", 0b010000>;
defm SUB : C6DBinaryForms<"SUB", 0b010001>;
defm ADDAB : C6DBinaryForms<"ADDAB", 0b110000>;
defm ADDAD : C6DBinaryForms<"ADDAD", 0b111100>;
defm ADDAH : C6DBinaryForms<"ADDAH", 0b110100>;
defm ADDAW : C6DBinaryForms<"ADDAW", 0b111000>;
defm SUBAB : C6DBinaryForms<"SUBAB", 0b110001>;
defm SUBAH : C6DBinaryForms<"SUBAH", 0b110101>;
defm SUBAW : C6DBinaryForms<"SUBAW", 0b111001>;

class C6DMove<bit Side, string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> dst; bits<5> src; bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins GPR:$src, uimm1:$p);
  let Inst{31-28} = 0;
  let Inst{27-23} = dst;
  let Inst{22-18} = src;
  let Inst{17-13} = 0;
  let Inst{12-7} = 0b010010;
  let Inst{6} = 1;
  let Inst{5-2} = 0;
  let Inst{1} = Side;
  let Inst{0} = p;
}

class C6PredDMove<bit Side, string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg; bits<1> z; bits<5> dst; bits<5> src; bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src, uimm1:$p);
  let Inst{31-29} = creg;
  let Inst{28} = z;
  let Inst{27-23} = dst;
  let Inst{22-18} = src;
  let Inst{17-13} = 0;
  let Inst{12-7} = 0b010010;
  let Inst{6} = 1;
  let Inst{5-2} = 0;
  let Inst{1} = Side;
  let Inst{0} = p;
}

def MV_D1 : C6DMove<0, "MV.D1 $src,$dst ; p=$p">;
def MV_D2 : C6DMove<1, "MV.D2 $src,$dst ; p=$p">;
def MV_D1_PRED : C6PredDMove<0, "$cond$z MV.D1 $src,$dst ; p=$p">;
def MV_D2_PRED : C6PredDMove<1, "$cond$z MV.D2 $src,$dst ; p=$p">;

class C6UnaryL<bit Side, bit Cross, bits<5> Src1Field, bits<7> Opcode,
               string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> dst;
  bits<5> src;
  bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins GPR:$src, uimm1:$p);
  let Inst{31-28} = 0;
  let Inst{27-23} = dst;
  let Inst{22-18} = src;
  let Inst{17-13} = Src1Field;
  let Inst{12} = Cross;
  let Inst{11-5} = Opcode;
  let Inst{4-2} = 0b110;
  let Inst{1} = Side;
  let Inst{0} = p;
}

class C6PredUnaryL<bit Side, bit Cross, bits<5> Src1Field, bits<7> Opcode,
                   string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg;
  bits<1> z;
  bits<5> dst;
  bits<5> src;
  bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src, uimm1:$p);
  let Inst{31-29} = creg;
  let Inst{28} = z;
  let Inst{27-23} = dst;
  let Inst{22-18} = src;
  let Inst{17-13} = Src1Field;
  let Inst{12} = Cross;
  let Inst{11-5} = Opcode;
  let Inst{4-2} = 0b110;
  let Inst{1} = Side;
  let Inst{0} = p;
}

multiclass C6UnaryLForms<string Mnemonic, bits<5> Src1Field,
                         bits<7> Opcode> {
  def _L1 : C6UnaryL<0, 0, Src1Field, Opcode,
      !strconcat(Mnemonic, ".L1 $src,$dst ; p=$p")>;
  def _L1X : C6UnaryL<0, 1, Src1Field, Opcode,
      !strconcat(Mnemonic, ".L1X $src,$dst ; p=$p")>;
  def _L2 : C6UnaryL<1, 0, Src1Field, Opcode,
      !strconcat(Mnemonic, ".L2 $src,$dst ; p=$p")>;
  def _L2X : C6UnaryL<1, 1, Src1Field, Opcode,
      !strconcat(Mnemonic, ".L2X $src,$dst ; p=$p")>;
  def _L1_PRED : C6PredUnaryL<0, 0, Src1Field, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".L1 $src,$dst ; p=$p")>;
  def _L1X_PRED : C6PredUnaryL<0, 1, Src1Field, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".L1X $src,$dst ; p=$p")>;
  def _L2_PRED : C6PredUnaryL<1, 0, Src1Field, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".L2 $src,$dst ; p=$p")>;
  def _L2X_PRED : C6PredUnaryL<1, 1, Src1Field, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".L2X $src,$dst ; p=$p")>;
}

defm NEG : C6UnaryLForms<"NEG", 0, 0b0000110>;
defm NOT : C6UnaryLForms<"NOT", 31, 0b1101110>;
defm ABS : C6UnaryLForms<"ABS", 0, 0b0011010>;
defm NORM : C6UnaryLForms<"NORM", 0, 0b1100011>;
defm INTSP : C6UnaryLForms<"INTSP", 0, 0b1001010>;
defm SPINT : C6UnaryLForms<"SPINT", 0, 0b0001010>;

class C6UnaryLong<bit Side, bit Cross, string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> dst; bits<5> src; bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins GPRPair:$src, uimm1:$p);
  let Inst{31-28} = 0;
  let Inst{27-23} = dst;
  let Inst{22-18} = src;
  let Inst{17-13} = 0;
  let Inst{12} = Cross;
  let Inst{11-5} = 0b1000000;
  let Inst{4-2} = 0b110;
  let Inst{1} = Side;
  let Inst{0} = p;
}

class C6PredUnaryLong<bit Side, bit Cross,
                      string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg; bits<1> z; bits<5> dst; bits<5> src; bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, GPRPair:$src,
                           uimm1:$p);
  let Inst{31-29} = creg;
  let Inst{28} = z;
  let Inst{27-23} = dst;
  let Inst{22-18} = src;
  let Inst{17-13} = 0;
  let Inst{12} = Cross;
  let Inst{11-5} = 0b1000000;
  let Inst{4-2} = 0b110;
  let Inst{1} = Side;
  let Inst{0} = p;
}

multiclass C6UnaryLongForms<string Mnemonic> {
  def _L1 : C6UnaryLong<0, 0, !strconcat(Mnemonic, ".L1 $src,$dst ; p=$p")>;
  def _L2 : C6UnaryLong<1, 0, !strconcat(Mnemonic, ".L2 $src,$dst ; p=$p")>;
  def _L1_PRED : C6PredUnaryLong<0, 0,
      !strconcat("$cond$z ", Mnemonic, ".L1 $src,$dst ; p=$p")>;
  def _L2_PRED : C6PredUnaryLong<1, 0,
      !strconcat("$cond$z ", Mnemonic, ".L2 $src,$dst ; p=$p")>;
}

defm SAT : C6UnaryLongForms<"SAT">;

class C6MoveL<bit Side, bit Cross, string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> dst;
  bits<5> src;
  bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins GPR:$src, uimm1:$p);
  let Inst{31-28} = 0;
  let Inst{27-23} = dst;
  let Inst{22-18} = src;
  let Inst{17-13} = 0;
  let Inst{12} = Cross;
  let Inst{11-5} = 0b0000010;
  let Inst{4-2} = 0b110;
  let Inst{1} = Side;
  let Inst{0} = p;
  let isMoveReg = 1;
  let isAsCheapAsAMove = 1;
}

def MV_L1 : C6MoveL<0, 0, "MV.L1 $src,$dst ; p=$p">;
def MV_L1X : C6MoveL<0, 1, "MV.L1X $src,$dst ; p=$p">;
def MV_L2 : C6MoveL<1, 0, "MV.L2 $src,$dst ; p=$p">;
def MV_L2X : C6MoveL<1, 1, "MV.L2X $src,$dst ; p=$p">;

class C6PredMoveL<bit Side, bit Cross, string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg;
  bits<1> z;
  bits<5> dst;
  bits<5> src;
  bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src, uimm1:$p);
  let Inst{31-29} = creg;
  let Inst{28} = z;
  let Inst{27-23} = dst;
  let Inst{22-18} = src;
  let Inst{17-13} = 0;
  let Inst{12} = Cross;
  let Inst{11-5} = 0b0000010;
  let Inst{4-2} = 0b110;
  let Inst{1} = Side;
  let Inst{0} = p;
}

def MV_L1_PRED : C6PredMoveL<0, 0, "$cond$z MV.L1 $src,$dst ; p=$p">;
def MV_L1X_PRED : C6PredMoveL<0, 1, "$cond$z MV.L1X $src,$dst ; p=$p">;
def MV_L2_PRED : C6PredMoveL<1, 0, "$cond$z MV.L2 $src,$dst ; p=$p">;
def MV_L2X_PRED : C6PredMoveL<1, 1, "$cond$z MV.L2X $src,$dst ; p=$p">;

class C6PredSShift<bit Side, bit Cross, bits<6> Opcode,
                   string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg; bits<1> z; bits<5> dst; bits<5> src1; bits<5> src2;
  bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src2,
                           GPR:$src1, uimm1:$p);
  let Inst{31-29} = creg;
  let Inst{28} = z;
  let Inst{27-23} = dst;
  let Inst{22-18} = src2;
  let Inst{17-13} = src1;
  let Inst{12} = Cross;
  let Inst{11-6} = Opcode;
  let Inst{5-2} = 0b1000;
  let Inst{1} = Side;
  let Inst{0} = p;
}

multiclass C6SShiftForms<string Mnemonic, bits<6> Opcode> {
  def _S1 : C6Inst<!strconcat(Mnemonic, ".S1 $src2,$src1,$dst ; p=$p")> {
    bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins GPR:$src2, GPR:$src1, uimm1:$p);
    let Inst{31-28} = 0;
    let Inst{27-23} = dst;
    let Inst{22-18} = src2;
    let Inst{17-13} = src1;
    let Inst{12} = 0;
    let Inst{11-6} = Opcode;
    let Inst{5-2} = 0b1000;
    let Inst{1} = 0;
    let Inst{0} = p;
  }
  def _S1X : C6Inst<!strconcat(Mnemonic, ".S1X $src2,$src1,$dst ; p=$p")> {
    bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins GPR:$src2, GPR:$src1, uimm1:$p);
    let Inst{31-28} = 0;
    let Inst{27-23} = dst;
    let Inst{22-18} = src2;
    let Inst{17-13} = src1;
    let Inst{12} = 1;
    let Inst{11-6} = Opcode;
    let Inst{5-2} = 0b1000;
    let Inst{1} = 0;
    let Inst{0} = p;
  }
  def _S2 : C6Inst<!strconcat(Mnemonic, ".S2 $src2,$src1,$dst ; p=$p")> {
    bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins GPR:$src2, GPR:$src1, uimm1:$p);
    let Inst{31-28} = 0;
    let Inst{27-23} = dst;
    let Inst{22-18} = src2;
    let Inst{17-13} = src1;
    let Inst{12} = 0;
    let Inst{11-6} = Opcode;
    let Inst{5-2} = 0b1000;
    let Inst{1} = 1;
    let Inst{0} = p;
  }
  def _S2X : C6Inst<!strconcat(Mnemonic, ".S2X $src2,$src1,$dst ; p=$p")> {
    bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins GPR:$src2, GPR:$src1, uimm1:$p);
    let Inst{31-28} = 0;
    let Inst{27-23} = dst;
    let Inst{22-18} = src2;
    let Inst{17-13} = src1;
    let Inst{12} = 1;
    let Inst{11-6} = Opcode;
    let Inst{5-2} = 0b1000;
    let Inst{1} = 1;
    let Inst{0} = p;
  }
  def _S1_PRED : C6PredSShift<0, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".S1 $src2,$src1,$dst ; p=$p")>;
  def _S1X_PRED : C6PredSShift<0, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".S1X $src2,$src1,$dst ; p=$p")>;
  def _S2_PRED : C6PredSShift<1, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".S2 $src2,$src1,$dst ; p=$p")>;
  def _S2X_PRED : C6PredSShift<1, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".S2X $src2,$src1,$dst ; p=$p")>;
}

defm SHL : C6SShiftForms<"SHL", 0b110011>;
defm SHR : C6SShiftForms<"SHR", 0b110111>;
defm SHRU : C6SShiftForms<"SHRU", 0b100111>;

class C6SShiftImm<bit Side, bit Cross, bits<6> Opcode,
                  string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins GPR:$src2, uimm5:$src1, uimm1:$p);
  let Inst{31-28} = 0; let Inst{27-23} = dst;
  let Inst{22-18} = src2; let Inst{17-13} = src1;
  let Inst{12} = Cross; let Inst{11-6} = Opcode;
  let Inst{5-2} = 0b1000; let Inst{1} = Side; let Inst{0} = p;
}

class C6PredSShiftImm<bit Side, bit Cross, bits<6> Opcode,
                      string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg; bits<1> z; bits<5> dst; bits<5> src1; bits<5> src2;
  bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src2,
                           uimm5:$src1, uimm1:$p);
  let Inst{31-29} = creg; let Inst{28} = z;
  let Inst{27-23} = dst; let Inst{22-18} = src2;
  let Inst{17-13} = src1; let Inst{12} = Cross;
  let Inst{11-6} = Opcode; let Inst{5-2} = 0b1000;
  let Inst{1} = Side; let Inst{0} = p;
}

multiclass C6SShiftImmForms<string Mnemonic, bits<6> Opcode> {
  def _S1 : C6SShiftImm<0, 0, Opcode,
      !strconcat(Mnemonic, ".S1 $src2,$src1,$dst ; p=$p")>;
  def _S1X : C6SShiftImm<0, 1, Opcode,
      !strconcat(Mnemonic, ".S1X $src2,$src1,$dst ; p=$p")>;
  def _S2 : C6SShiftImm<1, 0, Opcode,
      !strconcat(Mnemonic, ".S2 $src2,$src1,$dst ; p=$p")>;
  def _S2X : C6SShiftImm<1, 1, Opcode,
      !strconcat(Mnemonic, ".S2X $src2,$src1,$dst ; p=$p")>;
  def _S1_PRED : C6PredSShiftImm<0, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".S1 $src2,$src1,$dst ; p=$p")>;
  def _S1X_PRED : C6PredSShiftImm<0, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".S1X $src2,$src1,$dst ; p=$p")>;
  def _S2_PRED : C6PredSShiftImm<1, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".S2 $src2,$src1,$dst ; p=$p")>;
  def _S2X_PRED : C6PredSShiftImm<1, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".S2X $src2,$src1,$dst ; p=$p")>;
}

defm SHL_IMM : C6SShiftImmForms<"SHL", 0b110010>;
defm SHR_IMM : C6SShiftImmForms<"SHR", 0b110110>;
defm SHRU_IMM : C6SShiftImmForms<"SHRU", 0b100110>;

multiclass C6BitfieldConstForms<string Mnemonic, bits<6> Opcode> {
  def _S1 : C6Inst<!strconcat(Mnemonic,
      ".S1 $src,$csta,$cstb,$dst ; p=$p")> {
    bits<5> dst; bits<5> src; bits<5> csta; bits<5> cstb; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins GPR:$src, uimm5:$csta, uimm5:$cstb, uimm1:$p);
    let Inst{31-28} = 0; let Inst{27-23} = dst;
    let Inst{22-18} = src; let Inst{17-13} = csta; let Inst{12-8} = cstb;
    let Inst{7-2} = Opcode; let Inst{1} = 0; let Inst{0} = p;
  }
  def _S2 : C6Inst<!strconcat(Mnemonic,
      ".S2 $src,$csta,$cstb,$dst ; p=$p")> {
    bits<5> dst; bits<5> src; bits<5> csta; bits<5> cstb; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins GPR:$src, uimm5:$csta, uimm5:$cstb, uimm1:$p);
    let Inst{31-28} = 0; let Inst{27-23} = dst;
    let Inst{22-18} = src; let Inst{17-13} = csta; let Inst{12-8} = cstb;
    let Inst{7-2} = Opcode; let Inst{1} = 1; let Inst{0} = p;
  }
  def _S1_PRED : C6Inst<!strconcat("$cond$z ", Mnemonic,
      ".S1 $src,$csta,$cstb,$dst ; p=$p")> {
    bits<3> creg; bits<1> z; bits<5> dst; bits<5> src;
    bits<5> csta; bits<5> cstb; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src,
                             uimm5:$csta, uimm5:$cstb, uimm1:$p);
    let Inst{31-29} = creg; let Inst{28} = z;
    let Inst{27-23} = dst; let Inst{22-18} = src;
    let Inst{17-13} = csta; let Inst{12-8} = cstb;
    let Inst{7-2} = Opcode; let Inst{1} = 0; let Inst{0} = p;
  }
  def _S2_PRED : C6Inst<!strconcat("$cond$z ", Mnemonic,
      ".S2 $src,$csta,$cstb,$dst ; p=$p")> {
    bits<3> creg; bits<1> z; bits<5> dst; bits<5> src;
    bits<5> csta; bits<5> cstb; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src,
                             uimm5:$csta, uimm5:$cstb, uimm1:$p);
    let Inst{31-29} = creg; let Inst{28} = z;
    let Inst{27-23} = dst; let Inst{22-18} = src;
    let Inst{17-13} = csta; let Inst{12-8} = cstb;
    let Inst{7-2} = Opcode; let Inst{1} = 1; let Inst{0} = p;
  }
}

defm CLR : C6BitfieldConstForms<"CLR", 0b110010>;
defm SET : C6BitfieldConstForms<"SET", 0b100010>;

class C6PredBitfieldReg<bit Side, bit Cross, bits<6> Opcode,
                       string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg; bits<1> z; bits<5> dst; bits<5> src1;
  bits<5> src2; bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src2,
                           GPR:$src1, uimm1:$p);
  let Inst{31-29} = creg; let Inst{28} = z;
  let Inst{27-23} = dst; let Inst{22-18} = src2;
  let Inst{17-13} = src1; let Inst{12} = Cross;
  let Inst{11-6} = Opcode; let Inst{5-2} = 0b1000;
  let Inst{1} = Side; let Inst{0} = p;
}

multiclass C6BitfieldRegForms<string Mnemonic, bits<6> Opcode> {
  def _S1 : C6Inst<!strconcat(Mnemonic, ".S1 $src2,$src1,$dst ; p=$p")> {
    bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins GPR:$src2, GPR:$src1, uimm1:$p);
    let Inst{31-28} = 0; let Inst{27-23} = dst;
    let Inst{22-18} = src2; let Inst{17-13} = src1;
    let Inst{12} = 0; let Inst{11-6} = Opcode;
    let Inst{5-2} = 0b1000; let Inst{1} = 0; let Inst{0} = p;
  }
  def _S1X : C6Inst<!strconcat(Mnemonic, ".S1X $src2,$src1,$dst ; p=$p")> {
    bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins GPR:$src2, GPR:$src1, uimm1:$p);
    let Inst{31-28} = 0; let Inst{27-23} = dst;
    let Inst{22-18} = src2; let Inst{17-13} = src1;
    let Inst{12} = 1; let Inst{11-6} = Opcode;
    let Inst{5-2} = 0b1000; let Inst{1} = 0; let Inst{0} = p;
  }
  def _S2 : C6Inst<!strconcat(Mnemonic, ".S2 $src2,$src1,$dst ; p=$p")> {
    bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins GPR:$src2, GPR:$src1, uimm1:$p);
    let Inst{31-28} = 0; let Inst{27-23} = dst;
    let Inst{22-18} = src2; let Inst{17-13} = src1;
    let Inst{12} = 0; let Inst{11-6} = Opcode;
    let Inst{5-2} = 0b1000; let Inst{1} = 1; let Inst{0} = p;
  }
  def _S2X : C6Inst<!strconcat(Mnemonic, ".S2X $src2,$src1,$dst ; p=$p")> {
    bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins GPR:$src2, GPR:$src1, uimm1:$p);
    let Inst{31-28} = 0; let Inst{27-23} = dst;
    let Inst{22-18} = src2; let Inst{17-13} = src1;
    let Inst{12} = 1; let Inst{11-6} = Opcode;
    let Inst{5-2} = 0b1000; let Inst{1} = 1; let Inst{0} = p;
  }
  def _S1_PRED : C6PredBitfieldReg<0, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".S1 $src2,$src1,$dst ; p=$p")>;
  def _S1X_PRED : C6PredBitfieldReg<0, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".S1X $src2,$src1,$dst ; p=$p")>;
  def _S2_PRED : C6PredBitfieldReg<1, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".S2 $src2,$src1,$dst ; p=$p")>;
  def _S2X_PRED : C6PredBitfieldReg<1, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".S2X $src2,$src1,$dst ; p=$p")>;
}

defm CLR_REG : C6BitfieldRegForms<"CLR", 0b111111>;
defm SET_REG : C6BitfieldRegForms<"SET", 0b111011>;

multiclass C6SPackedBinaryForms<string Mnemonic, bits<6> Opcode> {
  def _S1 : C6Inst<!strconcat(Mnemonic, ".S1 $src1,$src2,$dst ; p=$p")> {
    bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins GPR:$src1, GPR:$src2, uimm1:$p);
    let Inst{31-28} = 0; let Inst{27-23} = dst;
    let Inst{22-18} = src2; let Inst{17-13} = src1;
    let Inst{12} = 0; let Inst{11-6} = Opcode;
    let Inst{5-2} = 0b1000; let Inst{1} = 0; let Inst{0} = p;
  }
  def _S1X : C6Inst<!strconcat(Mnemonic, ".S1X $src1,$src2,$dst ; p=$p")> {
    bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins GPR:$src1, GPR:$src2, uimm1:$p);
    let Inst{31-28} = 0; let Inst{27-23} = dst;
    let Inst{22-18} = src2; let Inst{17-13} = src1;
    let Inst{12} = 1; let Inst{11-6} = Opcode;
    let Inst{5-2} = 0b1000; let Inst{1} = 0; let Inst{0} = p;
  }
  def _S2 : C6Inst<!strconcat(Mnemonic, ".S2 $src1,$src2,$dst ; p=$p")> {
    bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins GPR:$src1, GPR:$src2, uimm1:$p);
    let Inst{31-28} = 0; let Inst{27-23} = dst;
    let Inst{22-18} = src2; let Inst{17-13} = src1;
    let Inst{12} = 0; let Inst{11-6} = Opcode;
    let Inst{5-2} = 0b1000; let Inst{1} = 1; let Inst{0} = p;
  }
  def _S2X : C6Inst<!strconcat(Mnemonic, ".S2X $src1,$src2,$dst ; p=$p")> {
    bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins GPR:$src1, GPR:$src2, uimm1:$p);
    let Inst{31-28} = 0; let Inst{27-23} = dst;
    let Inst{22-18} = src2; let Inst{17-13} = src1;
    let Inst{12} = 1; let Inst{11-6} = Opcode;
    let Inst{5-2} = 0b1000; let Inst{1} = 1; let Inst{0} = p;
  }
  def _S1_PRED : C6Inst<!strconcat("$cond$z ", Mnemonic,
                                  ".S1 $src1,$src2,$dst ; p=$p")> {
    bits<3> creg; bits<1> z; bits<5> dst; bits<5> src1;
    bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src1,
                             GPR:$src2, uimm1:$p);
    let Inst{31-29} = creg; let Inst{28} = z;
    let Inst{27-23} = dst; let Inst{22-18} = src2;
    let Inst{17-13} = src1; let Inst{12} = 0;
    let Inst{11-6} = Opcode; let Inst{5-2} = 0b1000;
    let Inst{1} = 0; let Inst{0} = p;
  }
  def _S1X_PRED : C6Inst<!strconcat("$cond$z ", Mnemonic,
                                   ".S1X $src1,$src2,$dst ; p=$p")> {
    bits<3> creg; bits<1> z; bits<5> dst; bits<5> src1;
    bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src1,
                             GPR:$src2, uimm1:$p);
    let Inst{31-29} = creg; let Inst{28} = z;
    let Inst{27-23} = dst; let Inst{22-18} = src2;
    let Inst{17-13} = src1; let Inst{12} = 1;
    let Inst{11-6} = Opcode; let Inst{5-2} = 0b1000;
    let Inst{1} = 0; let Inst{0} = p;
  }
  def _S2_PRED : C6Inst<!strconcat("$cond$z ", Mnemonic,
                                  ".S2 $src1,$src2,$dst ; p=$p")> {
    bits<3> creg; bits<1> z; bits<5> dst; bits<5> src1;
    bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src1,
                             GPR:$src2, uimm1:$p);
    let Inst{31-29} = creg; let Inst{28} = z;
    let Inst{27-23} = dst; let Inst{22-18} = src2;
    let Inst{17-13} = src1; let Inst{12} = 0;
    let Inst{11-6} = Opcode; let Inst{5-2} = 0b1000;
    let Inst{1} = 1; let Inst{0} = p;
  }
  def _S2X_PRED : C6Inst<!strconcat("$cond$z ", Mnemonic,
                                   ".S2X $src1,$src2,$dst ; p=$p")> {
    bits<3> creg; bits<1> z; bits<5> dst; bits<5> src1;
    bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src1,
                             GPR:$src2, uimm1:$p);
    let Inst{31-29} = creg; let Inst{28} = z;
    let Inst{27-23} = dst; let Inst{22-18} = src2;
    let Inst{17-13} = src1; let Inst{12} = 1;
    let Inst{11-6} = Opcode; let Inst{5-2} = 0b1000;
    let Inst{1} = 1; let Inst{0} = p;
  }
}

defm ADD2 : C6SPackedBinaryForms<"ADD2", 0b000001>;
defm SUB2 : C6SPackedBinaryForms<"SUB2", 0b010001>;
defm ADD : C6SPackedBinaryForms<"ADD", 0b000111>;
defm SUB : C6SPackedBinaryForms<"SUB", 0b010111>;
defm AND : C6SPackedBinaryForms<"AND", 0b011111>;
defm OR : C6SPackedBinaryForms<"OR", 0b011011>;
defm XOR : C6SPackedBinaryForms<"XOR", 0b001011>;

class C6SUnary<bit Side, bit Cross, bits<6> Opcode,
               string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> dst; bits<5> src; bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins GPR:$src, uimm1:$p);
  let Inst{31-28} = 0; let Inst{27-23} = dst;
  let Inst{22-18} = src; let Inst{17-13} = 0;
  let Inst{12} = Cross; let Inst{11-6} = Opcode;
  let Inst{5-2} = 0b1000; let Inst{1} = Side; let Inst{0} = p;
}

class C6PredSUnary<bit Side, bit Cross, bits<6> Opcode,
                   string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg; bits<1> z; bits<5> dst; bits<5> src; bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src, uimm1:$p);
  let Inst{31-29} = creg; let Inst{28} = z;
  let Inst{27-23} = dst; let Inst{22-18} = src;
  let Inst{17-13} = 0; let Inst{12} = Cross;
  let Inst{11-6} = Opcode; let Inst{5-2} = 0b1000;
  let Inst{1} = Side; let Inst{0} = p;
}

multiclass C6SUnaryForms<string Mnemonic, bits<6> Opcode> {
  def _S1 : C6SUnary<0, 0, Opcode, !strconcat(Mnemonic, ".S1 $src,$dst ; p=$p")>;
  def _S1X : C6SUnary<0, 1, Opcode, !strconcat(Mnemonic, ".S1X $src,$dst ; p=$p")>;
  def _S2 : C6SUnary<1, 0, Opcode, !strconcat(Mnemonic, ".S2 $src,$dst ; p=$p")>;
  def _S2X : C6SUnary<1, 1, Opcode, !strconcat(Mnemonic, ".S2X $src,$dst ; p=$p")>;
  def _S1_PRED : C6PredSUnary<0, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".S1 $src,$dst ; p=$p")>;
  def _S1X_PRED : C6PredSUnary<0, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".S1X $src,$dst ; p=$p")>;
  def _S2_PRED : C6PredSUnary<1, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".S2 $src,$dst ; p=$p")>;
  def _S2X_PRED : C6PredSUnary<1, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".S2X $src,$dst ; p=$p")>;
}

defm ABSSP : C6SUnaryForms<"ABSSP", 0b111100>;
defm RCPSP : C6SUnaryForms<"RCPSP", 0b111101>;
defm RSQRSP : C6SUnaryForms<"RSQRSP", 0b111110>;

class C6SUnaryPair<bit Side, bits<6> Opcode,
                    string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> dst; bits<5> src; bits<1> p;
  let OutOperandList = (outs GPRPair:$dst);
  let InOperandList = (ins GPRPair:$src, uimm1:$p);
  let Inst{31-28} = 0; let Inst{27-23} = dst;
  // The source field names the high half of the pair.
  let Inst{22-19} = src{4-1}; let Inst{18} = 1;
  let Inst{17-13} = 0;
  let Inst{12} = 0; let Inst{11-6} = Opcode;
  let Inst{5-2} = 0b1000; let Inst{1} = Side; let Inst{0} = p;
}

class C6PredSUnaryPair<bit Side, bits<6> Opcode,
                       string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg; bits<1> z; bits<5> dst; bits<5> src; bits<1> p;
  let OutOperandList = (outs GPRPair:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, GPRPair:$src,
                           uimm1:$p);
  let Inst{31-29} = creg; let Inst{28} = z;
  let Inst{27-23} = dst;
  let Inst{22-19} = src{4-1}; let Inst{18} = 1;
  let Inst{17-13} = 0; let Inst{12} = 0;
  let Inst{11-6} = Opcode; let Inst{5-2} = 0b1000;
  let Inst{1} = Side; let Inst{0} = p;
}

multiclass C6SUnaryPairForms<string Mnemonic, bits<6> Opcode> {
  def _S1 : C6SUnaryPair<0, Opcode,
      !strconcat(Mnemonic, ".S1 $src,$dst ; p=$p")>;
  def _S2 : C6SUnaryPair<1, Opcode,
      !strconcat(Mnemonic, ".S2 $src,$dst ; p=$p")>;
  def _S1_PRED : C6PredSUnaryPair<0, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".S1 $src,$dst ; p=$p")>;
  def _S2_PRED : C6PredSUnaryPair<1, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".S2 $src,$dst ; p=$p")>;
}

defm ABSDP : C6SUnaryPairForms<"ABSDP", 0b101100>;
defm RCPDP : C6SUnaryPairForms<"RCPDP", 0b101101>;
defm RSQRDP : C6SUnaryPairForms<"RSQRDP", 0b101110>;

class C6SBinaryImm<bit Side, bit Cross, bit Signed, bits<6> Opcode,
                   string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = !if(Signed,
      (ins simm5:$src1, GPR:$src2, uimm1:$p),
      (ins uimm5:$src1, GPR:$src2, uimm1:$p));
  let Inst{31-28} = 0; let Inst{27-23} = dst;
  let Inst{22-18} = src2; let Inst{17-13} = src1;
  let Inst{12} = Cross; let Inst{11-6} = Opcode;
  let Inst{5-2} = 0b1000; let Inst{1} = Side; let Inst{0} = p;
}

class C6PredSBinaryImm<bit Side, bit Cross, bit Signed,
                       bits<6> Opcode, string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg; bits<1> z; bits<5> dst; bits<5> src1; bits<5> src2;
  bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = !if(Signed,
      (ins condReg:$cond, condZero:$z, simm5:$src1, GPR:$src2, uimm1:$p),
      (ins condReg:$cond, condZero:$z, uimm5:$src1, GPR:$src2, uimm1:$p));
  let Inst{31-29} = creg; let Inst{28} = z;
  let Inst{27-23} = dst; let Inst{22-18} = src2;
  let Inst{17-13} = src1; let Inst{12} = Cross;
  let Inst{11-6} = Opcode; let Inst{5-2} = 0b1000;
  let Inst{1} = Side; let Inst{0} = p;
}

multiclass C6SBinaryImmForms<string Mnemonic, bit Signed,
                            bits<6> Opcode> {
  def _S1 : C6SBinaryImm<0, 0, Signed, Opcode,
      !strconcat(Mnemonic, ".S1 $src1,$src2,$dst ; p=$p")>;
  def _S1X : C6SBinaryImm<0, 1, Signed, Opcode,
      !strconcat(Mnemonic, ".S1X $src1,$src2,$dst ; p=$p")>;
  def _S2 : C6SBinaryImm<1, 0, Signed, Opcode,
      !strconcat(Mnemonic, ".S2 $src1,$src2,$dst ; p=$p")>;
  def _S2X : C6SBinaryImm<1, 1, Signed, Opcode,
      !strconcat(Mnemonic, ".S2X $src1,$src2,$dst ; p=$p")>;
  def _S1_PRED : C6PredSBinaryImm<0, 0, Signed, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".S1 $src1,$src2,$dst ; p=$p")>;
  def _S1X_PRED : C6PredSBinaryImm<0, 1, Signed, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".S1X $src1,$src2,$dst ; p=$p")>;
  def _S2_PRED : C6PredSBinaryImm<1, 0, Signed, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".S2 $src1,$src2,$dst ; p=$p")>;
  def _S2X_PRED : C6PredSBinaryImm<1, 1, Signed, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".S2X $src1,$src2,$dst ; p=$p")>;
}

defm ADD_IMM : C6SBinaryImmForms<"ADD", 1, 0b000110>;
defm SUB_IMM : C6SBinaryImmForms<"SUB", 1, 0b010110>;
defm AND_IMM : C6SBinaryImmForms<"AND", 1, 0b011110>;
defm OR_IMM : C6SBinaryImmForms<"OR", 1, 0b011010>;
defm XOR_IMM : C6SBinaryImmForms<"XOR", 1, 0b001010>;

class C6PredMBinary<bit Side, bit Cross, bits<5> Opcode,
                    string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg; bits<1> z; bits<5> dst; bits<5> src1;
  bits<5> src2; bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src1,
                           GPR:$src2, uimm1:$p);
  let Inst{31-29} = creg; let Inst{28} = z;
  let Inst{27-23} = dst; let Inst{22-18} = src2;
  let Inst{17-13} = src1; let Inst{12} = Cross;
  let Inst{11-7} = Opcode; let Inst{6-2} = 0;
  let Inst{1} = Side; let Inst{0} = p;
}

multiclass C6MBinaryForms<string Mnemonic, bits<5> Opcode> {
  def _M1 : C6Inst<!strconcat(Mnemonic, ".M1 $src1,$src2,$dst ; p=$p")> {
    bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins GPR:$src1, GPR:$src2, uimm1:$p);
    let Inst{31-28} = 0; let Inst{27-23} = dst;
    let Inst{22-18} = src2; let Inst{17-13} = src1;
    let Inst{12} = 0; let Inst{11-7} = Opcode;
    let Inst{6-2} = 0; let Inst{1} = 0; let Inst{0} = p;
  }
  def _M1X : C6Inst<!strconcat(Mnemonic, ".M1X $src1,$src2,$dst ; p=$p")> {
    bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins GPR:$src1, GPR:$src2, uimm1:$p);
    let Inst{31-28} = 0; let Inst{27-23} = dst;
    let Inst{22-18} = src2; let Inst{17-13} = src1;
    let Inst{12} = 1; let Inst{11-7} = Opcode;
    let Inst{6-2} = 0; let Inst{1} = 0; let Inst{0} = p;
  }
  def _M2 : C6Inst<!strconcat(Mnemonic, ".M2 $src1,$src2,$dst ; p=$p")> {
    bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins GPR:$src1, GPR:$src2, uimm1:$p);
    let Inst{31-28} = 0; let Inst{27-23} = dst;
    let Inst{22-18} = src2; let Inst{17-13} = src1;
    let Inst{12} = 0; let Inst{11-7} = Opcode;
    let Inst{6-2} = 0; let Inst{1} = 1; let Inst{0} = p;
  }
  def _M2X : C6Inst<!strconcat(Mnemonic, ".M2X $src1,$src2,$dst ; p=$p")> {
    bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
    let OutOperandList = (outs GPR:$dst);
    let InOperandList = (ins GPR:$src1, GPR:$src2, uimm1:$p);
    let Inst{31-28} = 0; let Inst{27-23} = dst;
    let Inst{22-18} = src2; let Inst{17-13} = src1;
    let Inst{12} = 1; let Inst{11-7} = Opcode;
    let Inst{6-2} = 0; let Inst{1} = 1; let Inst{0} = p;
  }
  def _M1_PRED : C6PredMBinary<0, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".M1 $src1,$src2,$dst ; p=$p")>;
  def _M1X_PRED : C6PredMBinary<0, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".M1X $src1,$src2,$dst ; p=$p")>;
  def _M2_PRED : C6PredMBinary<1, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".M2 $src1,$src2,$dst ; p=$p")>;
  def _M2X_PRED : C6PredMBinary<1, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic, ".M2X $src1,$src2,$dst ; p=$p")>;
}

defm MPY : C6MBinaryForms<"MPY", 0b11001>;
defm MPYH : C6MBinaryForms<"MPYH", 0b00001>;
defm MPYHU : C6MBinaryForms<"MPYHU", 0b00111>;
defm MPYU : C6MBinaryForms<"MPYU", 0b11111>;
defm MPYSU : C6MBinaryForms<"MPYSU", 0b11011>;
defm MPYUS : C6MBinaryForms<"MPYUS", 0b11101>;
defm SMPY : C6MBinaryForms<"SMPY", 0b11010>;
defm MPYLH : C6MBinaryForms<"MPYLH", 0b10001>;
defm MPYHL : C6MBinaryForms<"MPYHL", 0b01001>;
defm MPYHLU : C6MBinaryForms<"MPYHLU", 0b01111>;
defm MPYHSLU : C6MBinaryForms<"MPYHSLU", 0b01011>;
defm MPYHSU : C6MBinaryForms<"MPYHSU", 0b00011>;
defm MPYHULS : C6MBinaryForms<"MPYHULS", 0b01101>;
defm MPYHUS : C6MBinaryForms<"MPYHUS", 0b00101>;
defm MPYLHU : C6MBinaryForms<"MPYLHU", 0b10111>;
defm MPYLSHU : C6MBinaryForms<"MPYLSHU", 0b10011>;
defm MPYLUHS : C6MBinaryForms<"MPYLUHS", 0b10101>;
defm SMPYH : C6MBinaryForms<"SMPYH", 0b00010>;
defm SMPYHL : C6MBinaryForms<"SMPYHL", 0b01010>;
defm SMPYLH : C6MBinaryForms<"SMPYLH", 0b10010>;
defm MPYI : C6MBinaryForms<"MPYI", 0b00100>;

class C6LongMBinary<bit Side, bit Cross, string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
  let OutOperandList = (outs GPRPair:$dst);
  let InOperandList = (ins GPR:$src1, GPR:$src2, uimm1:$p);
  let Inst{31-28} = 0;
  let Inst{27-23} = dst;
  let Inst{22-18} = src2;
  let Inst{17-13} = src1;
  let Inst{12} = Cross;
  let Inst{11-7} = 0b01000;
  let Inst{6-2} = 0;
  let Inst{1} = Side;
  let Inst{0} = p;
}

class C6PredLongMBinary<bit Side, bit Cross,
                        string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg; bits<1> z; bits<5> dst; bits<5> src1;
  bits<5> src2; bits<1> p;
  let OutOperandList = (outs GPRPair:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src1,
                           GPR:$src2, uimm1:$p);
  let Inst{31-29} = creg; let Inst{28} = z;
  let Inst{27-23} = dst; let Inst{22-18} = src2;
  let Inst{17-13} = src1; let Inst{12} = Cross;
  let Inst{11-7} = 0b01000; let Inst{6-2} = 0;
  let Inst{1} = Side; let Inst{0} = p;
}

multiclass C6LongMBinaryForms<string Mnemonic> {
  def _M1 : C6LongMBinary<0, 0,
      !strconcat(Mnemonic, ".M1 $src1,$src2,$dst ; p=$p")>;
  def _M1X : C6LongMBinary<0, 1,
      !strconcat(Mnemonic, ".M1X $src1,$src2,$dst ; p=$p")>;
  def _M2 : C6LongMBinary<1, 0,
      !strconcat(Mnemonic, ".M2 $src1,$src2,$dst ; p=$p")>;
  def _M2X : C6LongMBinary<1, 1,
      !strconcat(Mnemonic, ".M2X $src1,$src2,$dst ; p=$p")>;
  def _M1_PRED : C6PredLongMBinary<0, 0,
      !strconcat("$cond$z ", Mnemonic, ".M1 $src1,$src2,$dst ; p=$p")>;
  def _M1X_PRED : C6PredLongMBinary<0, 1,
      !strconcat("$cond$z ", Mnemonic, ".M1X $src1,$src2,$dst ; p=$p")>;
  def _M2_PRED : C6PredLongMBinary<1, 0,
      !strconcat("$cond$z ", Mnemonic, ".M2 $src1,$src2,$dst ; p=$p")>;
  def _M2X_PRED : C6PredLongMBinary<1, 1,
      !strconcat("$cond$z ", Mnemonic, ".M2X $src1,$src2,$dst ; p=$p")>;
}

defm MPYID : C6LongMBinaryForms<"MPYID">;
defm MPYSP : C6MBinaryForms<"MPYSP", 0b11100>;

class C6MPYSPDP<bit Side, string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
  let OutOperandList = (outs GPRPair:$dst);
  let InOperandList = (ins GPR:$src1, GPRPair:$src2, uimm1:$p);
  let Inst{31-28} = 0; let Inst{27-23} = dst;
  let Inst{22-18} = src2; let Inst{17-13} = src1;
  let Inst{12} = 0; let Inst{11} = 0; let Inst{10-6} = 0b10110;
  let Inst{5-2} = 0b1100; let Inst{1} = Side; let Inst{0} = p;
}

class C6PredMPYSPDP<bit Side, string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg; bits<1> z; bits<5> dst; bits<5> src1;
  bits<5> src2; bits<1> p;
  let OutOperandList = (outs GPRPair:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src1,
                           GPRPair:$src2, uimm1:$p);
  let Inst{31-29} = creg; let Inst{28} = z;
  let Inst{27-23} = dst; let Inst{22-18} = src2;
  let Inst{17-13} = src1; let Inst{12} = 0; let Inst{11} = 0;
  let Inst{10-6} = 0b10110; let Inst{5-2} = 0b1100;
  let Inst{1} = Side; let Inst{0} = p;
}

class C6MPYSP2DP<bit Side, string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
  let OutOperandList = (outs GPRPair:$dst);
  let InOperandList = (ins GPR:$src1, GPR:$src2, uimm1:$p);
  let Inst{31-28} = 0; let Inst{27-23} = dst;
  let Inst{22-18} = src2; let Inst{17-13} = src1;
  let Inst{12} = 0; let Inst{11} = 0; let Inst{10-6} = 0b10111;
  let Inst{5-2} = 0b1100; let Inst{1} = Side; let Inst{0} = p;
}

class C6PredMPYSP2DP<bit Side, string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg; bits<1> z; bits<5> dst; bits<5> src1;
  bits<5> src2; bits<1> p;
  let OutOperandList = (outs GPRPair:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src1,
                           GPR:$src2, uimm1:$p);
  let Inst{31-29} = creg; let Inst{28} = z;
  let Inst{27-23} = dst; let Inst{22-18} = src2;
  let Inst{17-13} = src1; let Inst{12} = 0; let Inst{11} = 0;
  let Inst{10-6} = 0b10111; let Inst{5-2} = 0b1100;
  let Inst{1} = Side; let Inst{0} = p;
}

def MPYSPDP_M1 : C6MPYSPDP<0, "MPYSPDP.M1 $src1,$src2,$dst ; p=$p">;
def MPYSPDP_M2 : C6MPYSPDP<1, "MPYSPDP.M2 $src1,$src2,$dst ; p=$p">;
def MPYSPDP_M1_PRED : C6PredMPYSPDP<0,
    "$cond$z MPYSPDP.M1 $src1,$src2,$dst ; p=$p">;
def MPYSPDP_M2_PRED : C6PredMPYSPDP<1,
    "$cond$z MPYSPDP.M2 $src1,$src2,$dst ; p=$p">;
def MPYSP2DP_M1 : C6MPYSP2DP<0,
    "MPYSP2DP.M1 $src1,$src2,$dst ; p=$p">;
def MPYSP2DP_M2 : C6MPYSP2DP<1,
    "MPYSP2DP.M2 $src1,$src2,$dst ; p=$p">;
def MPYSP2DP_M1_PRED : C6PredMPYSP2DP<0,
    "$cond$z MPYSP2DP.M1 $src1,$src2,$dst ; p=$p">;
def MPYSP2DP_M2_PRED : C6PredMPYSP2DP<1,
    "$cond$z MPYSP2DP.M2 $src1,$src2,$dst ; p=$p">;

class C6MPYDP<bit Side, bit Cross, string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> dst; bits<5> src1; bits<5> src2; bits<1> p;
  let OutOperandList = (outs GPRPair:$dst);
  let InOperandList = (ins GPRPair:$src1, GPRPair:$src2, uimm1:$p);
  let Inst{31-28} = 0; let Inst{27-23} = dst;
  let Inst{22-18} = src2; let Inst{17-13} = src1;
  let Inst{12} = Cross; let Inst{11} = 0;
  let Inst{10-6} = 0b11100; let Inst{5-2} = 0;
  let Inst{1} = Side; let Inst{0} = p;
}

class C6PredMPYDP<bit Side, bit Cross, string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg; bits<1> z; bits<5> dst; bits<5> src1;
  bits<5> src2; bits<1> p;
  let OutOperandList = (outs GPRPair:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, GPRPair:$src1,
                           GPRPair:$src2, uimm1:$p);
  let Inst{31-29} = creg; let Inst{28} = z;
  let Inst{27-23} = dst; let Inst{22-18} = src2;
  let Inst{17-13} = src1; let Inst{12} = Cross; let Inst{11} = 0;
  let Inst{10-6} = 0b11100; let Inst{5-2} = 0;
  let Inst{1} = Side; let Inst{0} = p;
}

def MPYDP_M1 : C6MPYDP<0, 0, "MPYDP.M1 $src1,$src2,$dst ; p=$p">;
def MPYDP_M1X : C6MPYDP<0, 1, "MPYDP.M1X $src1,$src2,$dst ; p=$p">;
def MPYDP_M2 : C6MPYDP<1, 0, "MPYDP.M2 $src1,$src2,$dst ; p=$p">;
def MPYDP_M2X : C6MPYDP<1, 1, "MPYDP.M2X $src1,$src2,$dst ; p=$p">;
def MPYDP_M1_PRED : C6PredMPYDP<0, 0,
    "$cond$z MPYDP.M1 $src1,$src2,$dst ; p=$p">;
def MPYDP_M1X_PRED : C6PredMPYDP<0, 1,
    "$cond$z MPYDP.M1X $src1,$src2,$dst ; p=$p">;
def MPYDP_M2_PRED : C6PredMPYDP<1, 0,
    "$cond$z MPYDP.M2 $src1,$src2,$dst ; p=$p">;
def MPYDP_M2X_PRED : C6PredMPYDP<1, 1,
    "$cond$z MPYDP.M2X $src1,$src2,$dst ; p=$p">;

class C6Branch<bit Cross, string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> src;
  bits<1> p;
  bits<3> delay = 5;
  let InOperandList = (ins GPR:$src, uimm1:$p, uimm3:$delay);
  let Inst{31-28} = 0;
  let Inst{27-23} = 0;
  let Inst{22-18} = src;
  let Inst{17-13} = 0;
  let Inst{12} = Cross;
  let Inst{11-6} = 0b001101;
  let Inst{5-2} = 0b1000;
  let Inst{1} = 1;
  let Inst{0} = p;
  let isBranch = 1;
  let isIndirectBranch = 1;
  let isTerminator = 1;
  let isBarrier = 0;
  let hasDelaySlot = 1;
}

// Register branches have five delay-slot cycles on C67x+. hasDelaySlot records
// branch status in the descriptor; the printer also calls out the full count.
let isBarrier = 1 in {
def B_S2 : C6Branch<0, "B.S2 $src ; p=$p, delay-slots=$delay">;
def B_S2X : C6Branch<1, "B.S2X $src ; p=$p, delay-slots=$delay">;
}

class C6BranchDisp<string Mnemonic> : C6Inst<Mnemonic> {
  bits<21> target;
  bits<1> p;
  bits<3> delay = 5;
  let InOperandList = (ins uimm1:$p, uimm3:$delay, brtarget:$target);
  let Inst{31-28} = 0;
  let Inst{27-7} = target;
  let Inst{6-2} = 0b00100;
  let Inst{1} = 0;
  let Inst{0} = p;
  let isBranch = 1;
  let isTerminator = 1;
  let isBarrier = 1;
  let hasDelaySlot = 1;
}

class C6PredBranchDisp<string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg;
  bits<1> z;
  bits<21> target;
  bits<1> p;
  bits<3> delay = 5;
  let InOperandList = (ins condReg:$cond, condZero:$z, uimm1:$p,
                           uimm3:$delay, brtarget:$target);
  let Inst{31-29} = creg;
  let Inst{28} = z;
  let Inst{27-7} = target;
  let Inst{6-2} = 0b00100;
  let Inst{1} = 0;
  let Inst{0} = p;
  let isBranch = 1;
  let isTerminator = 1;
  let hasDelaySlot = 1;
}

def B_S1_DISP : C6BranchDisp<"B.S1 $target ; p=$p, delay-slots=$delay">;
def B_S2_DISP : C6BranchDisp<"B.S2 $target ; p=$p, delay-slots=$delay"> {
  let Inst{1} = 1;
}
def B_S1_DISP_PRED : C6PredBranchDisp<
    "$cond$z B.S1 $target ; p=$p, delay-slots=$delay">;
def B_S2_DISP_PRED : C6PredBranchDisp<
    "$cond$z B.S2 $target ; p=$p, delay-slots=$delay"> {
  let Inst{1} = 1;
}

// SPRUFE8B §3.12, pp. 165-169. These opcodes describe non-header packets
// only. The count is independent of the architectural five-cycle delay.
class C6BNOP<bit Reg, bit Pred, string Unit> : C6Inst<
    !if(Pred, "$cond$z ", "")#"BNOP."#Unit#
    " $target,$count ; p=$p, delay-slots=$delay"> {
  dag Sources = (ins !if(Reg, GPR, brtarget):$target,
                     uimm3:$count, uimm1:$p, uimm3:$delay);
  let InOperandList = !if(Pred,
      !con((ins condReg:$cond, condZero:$z), Sources), Sources);
  let Predicates = [HasC674x];
  let isBranch = 1;
  let isIndirectBranch = Reg;
  let isTerminator = 1;
  let isBarrier = !not(Pred);
  let hasDelaySlot = 1;
  let hasSideEffects = 1;
  // Displacement BNOP is unitless in hardware, even when printed with .S.
  let TSFlags{3-0} = !if(Reg, 4, 0);
}
foreach Pred = 0-1 in {
  def BNOP_S1_DISP#!if(Pred, "_PRED", "") : C6BNOP<0, Pred, "S1">;
  def BNOP_S2_DISP#!if(Pred, "_PRED", "") : C6BNOP<0, Pred, "S2">;
  def BNOP_S2#!if(Pred, "_PRED", "") : C6BNOP<1, Pred, "S2">;
  def BNOP_S2X#!if(Pred, "_PRED", "") : C6BNOP<1, Pred, "S2X">;
}

class C6SystemBranch<bit IsNRP, string Mnemonic> : C6Inst<Mnemonic> {
  let Uses = !if(IsNRP, [NRP], [IRP]);
  bits<1> p;
  bits<3> delay = 5;
  let InOperandList = (ins uimm1:$p, uimm3:$delay);
  let Inst{31-28} = 0;
  let Inst{27-13} = !if(IsNRP, 0b000000011100000, 0b000000011000000);
  let Inst{12-2} = 0b00000111000;
  let Inst{1} = 1;
  let Inst{0} = p;
  let isBranch = 1;
  let isIndirectBranch = 1;
  let isTerminator = 1;
  let isBarrier = 1;
  let hasDelaySlot = 1;
}

class C6PredSystemBranch<bit IsNRP, string Mnemonic> : C6Inst<Mnemonic> {
  let Uses = !if(IsNRP, [NRP], [IRP]);
  bits<3> creg;
  bits<1> z;
  bits<1> p;
  bits<3> delay = 5;
  let InOperandList = (ins condReg:$cond, condZero:$z, uimm1:$p,
                           uimm3:$delay);
  let Inst{31-29} = creg;
  let Inst{28} = z;
  let Inst{27-13} = !if(IsNRP, 0b000000011100000, 0b000000011000000);
  let Inst{12-2} = 0b00000111000;
  let Inst{1} = 1;
  let Inst{0} = p;
  let isBranch = 1;
  let isIndirectBranch = 1;
  let isTerminator = 1;
  let hasDelaySlot = 1;
}

def B_IRP : C6SystemBranch<0, "B.S2 IRP ; p=$p, delay-slots=$delay">;
def B_NRP : C6SystemBranch<1, "B.S2 NRP ; p=$p, delay-slots=$delay">;
def B_IRP_PRED : C6PredSystemBranch<
    0, "$cond$z B.S2 IRP ; p=$p, delay-slots=$delay">;
def B_NRP_PRED : C6PredSystemBranch<
    1, "$cond$z B.S2 NRP ; p=$p, delay-slots=$delay">;

class C6LoadMem<bit Side, bit RegisterOffset, bits<5> Opcode,
                string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> dst;
  bits<5> base;
  bits<5> offset;
  bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = !if(RegisterOffset,
      (ins GPR:$base, GPR:$offset, uimm1:$p),
      (ins GPR:$base, uimm5:$offset, uimm1:$p));
  let Inst{31-28} = 0;
  let Inst{27-23} = dst;
  let Inst{22-18} = base;
  let Inst{17-13} = offset;
  let Inst{12-9} = !if(RegisterOffset, 0b0101, 0b0001);
  let Inst{8} = 0;
  let Inst{7} = Side;
  let Inst{6-2} = Opcode;
  let Inst{1} = 0;
  let Inst{0} = p;
  let mayLoad = 1;
}

class C6StoreMem<bit Side, bit RegisterOffset, bits<5> Opcode,
                 string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> src;
  bits<5> base;
  bits<5> offset;
  bits<1> p;
  let InOperandList = !if(RegisterOffset,
      (ins GPR:$src, GPR:$base, GPR:$offset, uimm1:$p),
      (ins GPR:$src, GPR:$base, uimm5:$offset, uimm1:$p));
  let Inst{31-28} = 0;
  let Inst{27-23} = src;
  let Inst{22-18} = base;
  let Inst{17-13} = offset;
  let Inst{12-9} = !if(RegisterOffset, 0b0101, 0b0001);
  let Inst{8} = 0;
  let Inst{7} = Side;
  let Inst{6-2} = Opcode;
  let Inst{1} = Side;
  let Inst{0} = p;
  let mayStore = 1;
}

class C6PredLoadMem<bit Side, bit RegisterOffset, bits<5> Opcode,
                    string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg;
  bits<1> z;
  bits<5> dst;
  bits<5> base;
  bits<5> offset;
  bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = !if(RegisterOffset,
      (ins condReg:$cond, condZero:$z, GPR:$base, GPR:$offset, uimm1:$p),
      (ins condReg:$cond, condZero:$z, GPR:$base, uimm5:$offset, uimm1:$p));
  let Inst{31-29} = creg;
  let Inst{28} = z;
  let Inst{27-23} = dst;
  let Inst{22-18} = base;
  let Inst{17-13} = offset;
  let Inst{12-9} = !if(RegisterOffset, 0b0101, 0b0001);
  let Inst{8} = 0;
  let Inst{7} = Side;
  let Inst{6-2} = Opcode;
  let Inst{1} = 0;
  let Inst{0} = p;
  let mayLoad = 1;
}

class C6PredStoreMem<bit Side, bit RegisterOffset, bits<5> Opcode,
                     string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg;
  bits<1> z;
  bits<5> src;
  bits<5> base;
  bits<5> offset;
  bits<1> p;
  let InOperandList = !if(RegisterOffset,
      (ins condReg:$cond, condZero:$z, GPR:$src, GPR:$base, GPR:$offset,
           uimm1:$p),
      (ins condReg:$cond, condZero:$z, GPR:$src, GPR:$base, uimm5:$offset,
           uimm1:$p));
  let Inst{31-29} = creg;
  let Inst{28} = z;
  let Inst{27-23} = src;
  let Inst{22-18} = base;
  let Inst{17-13} = offset;
  let Inst{12-9} = !if(RegisterOffset, 0b0101, 0b0001);
  let Inst{8} = 0;
  let Inst{7} = Side;
  let Inst{6-2} = Opcode;
  let Inst{1} = Side;
  let Inst{0} = p;
  let mayStore = 1;
}

class C6LongLoad<bit DataSide, bit Base15, bits<3> Opcode,
                 string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> dst; bits<15> offset; bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins uimm15:$offset, uimm1:$p);
  let Inst{31-28} = 0;
  let Inst{27-23} = dst;
  let Inst{22-8} = offset;
  let Inst{7} = Base15;
  let Inst{6-4} = Opcode;
  let Inst{3-2} = 0b11;
  let Inst{1} = DataSide;
  let Inst{0} = p;
  let Uses = !if(Base15, [B15], [B14]);
  let mayLoad = 1;
}

class C6PredLongLoad<bit DataSide, bit Base15, bits<3> Opcode,
                     string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg; bits<1> z; bits<5> dst; bits<15> offset; bits<1> p;
  let OutOperandList = (outs GPR:$dst);
  let InOperandList = (ins condReg:$cond, condZero:$z, uimm15:$offset,
                           uimm1:$p);
  let Inst{31-29} = creg;
  let Inst{28} = z;
  let Inst{27-23} = dst;
  let Inst{22-8} = offset;
  let Inst{7} = Base15;
  let Inst{6-4} = Opcode;
  let Inst{3-2} = 0b11;
  let Inst{1} = DataSide;
  let Inst{0} = p;
  let Uses = !if(Base15, [B15], [B14]);
  let mayLoad = 1;
}

class C6LongStore<bit DataSide, bit Base15, bits<3> Opcode,
                  string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> src; bits<15> offset; bits<1> p;
  let InOperandList = (ins GPR:$src, uimm15:$offset, uimm1:$p);
  let Inst{31-28} = 0;
  let Inst{27-23} = src;
  let Inst{22-8} = offset;
  let Inst{7} = Base15;
  let Inst{6-4} = Opcode;
  let Inst{3-2} = 0b11;
  let Inst{1} = DataSide;
  let Inst{0} = p;
  let Uses = !if(Base15, [B15], [B14]);
  let mayStore = 1;
}

class C6PredLongStore<bit DataSide, bit Base15, bits<3> Opcode,
                      string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg; bits<1> z; bits<5> src; bits<15> offset; bits<1> p;
  let InOperandList = (ins condReg:$cond, condZero:$z, GPR:$src,
                           uimm15:$offset, uimm1:$p);
  let Inst{31-29} = creg;
  let Inst{28} = z;
  let Inst{27-23} = src;
  let Inst{22-8} = offset;
  let Inst{7} = Base15;
  let Inst{6-4} = Opcode;
  let Inst{3-2} = 0b11;
  let Inst{1} = DataSide;
  let Inst{0} = p;
  let Uses = !if(Base15, [B15], [B14]);
  let mayStore = 1;
}

multiclass C6LongLoadForms<string Mnemonic, bits<3> Opcode> {
  def _B14_T1 : C6LongLoad<0, 0, Opcode,
      !strconcat(Mnemonic, ".D2 *+B14[$offset],$dst ; p=$p")>;
  def _B14_T2 : C6LongLoad<1, 0, Opcode,
      !strconcat(Mnemonic, ".D2 *+B14[$offset],$dst ; p=$p")>;
  def _B15_T1 : C6LongLoad<0, 1, Opcode,
      !strconcat(Mnemonic, ".D2 *+B15[$offset],$dst ; p=$p")>;
  def _B15_T2 : C6LongLoad<1, 1, Opcode,
      !strconcat(Mnemonic, ".D2 *+B15[$offset],$dst ; p=$p")>;
  def _B14_T1_PRED : C6PredLongLoad<0, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".D2 *+B14[$offset],$dst ; p=$p")>;
  def _B14_T2_PRED : C6PredLongLoad<1, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".D2 *+B14[$offset],$dst ; p=$p")>;
  def _B15_T1_PRED : C6PredLongLoad<0, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".D2 *+B15[$offset],$dst ; p=$p")>;
  def _B15_T2_PRED : C6PredLongLoad<1, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".D2 *+B15[$offset],$dst ; p=$p")>;
}

multiclass C6LongStoreForms<string Mnemonic, bits<3> Opcode> {
  def _B14_T1 : C6LongStore<0, 0, Opcode,
      !strconcat(Mnemonic, ".D2 $src,*+B14[$offset] ; p=$p")>;
  def _B14_T2 : C6LongStore<1, 0, Opcode,
      !strconcat(Mnemonic, ".D2 $src,*+B14[$offset] ; p=$p")>;
  def _B15_T1 : C6LongStore<0, 1, Opcode,
      !strconcat(Mnemonic, ".D2 $src,*+B15[$offset] ; p=$p")>;
  def _B15_T2 : C6LongStore<1, 1, Opcode,
      !strconcat(Mnemonic, ".D2 $src,*+B15[$offset] ; p=$p")>;
  def _B14_T1_PRED : C6PredLongStore<0, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".D2 $src,*+B14[$offset] ; p=$p")>;
  def _B14_T2_PRED : C6PredLongStore<1, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".D2 $src,*+B14[$offset] ; p=$p")>;
  def _B15_T1_PRED : C6PredLongStore<0, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".D2 $src,*+B15[$offset] ; p=$p")>;
  def _B15_T2_PRED : C6PredLongStore<1, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".D2 $src,*+B15[$offset] ; p=$p")>;
}

defm LDB_LONG : C6LongLoadForms<"LDB", 0b010>;
defm LDBU_LONG : C6LongLoadForms<"LDBU", 0b001>;
defm LDH_LONG : C6LongLoadForms<"LDH", 0b100>;
defm LDHU_LONG : C6LongLoadForms<"LDHU", 0b000>;
defm LDW_LONG : C6LongLoadForms<"LDW", 0b110>;
defm STB_LONG : C6LongStoreForms<"STB", 0b011>;
defm STH_LONG : C6LongStoreForms<"STH", 0b101>;
defm STW_LONG : C6LongStoreForms<"STW", 0b111>;

class C6UpdateLoadWord<bit Side, bit RegisterOffset, bits<4> Mode,
                       string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> dst;
  bits<5> base_wb;
  bits<5> base;
  bits<5> offset;
  bits<1> p;
  let OutOperandList = (outs GPR:$dst, GPR:$base_wb);
  let InOperandList = !if(RegisterOffset,
      (ins GPR:$base, GPR:$offset, uimm1:$p),
      (ins GPR:$base, uimm5:$offset, uimm1:$p));
  let Constraints = "$base_wb = $base";
  let Inst{31-28} = 0;
  let Inst{27-23} = dst;
  let Inst{22-18} = base_wb;
  let Inst{17-13} = offset;
  let Inst{12-9} = Mode;
  let Inst{8} = 0;
  let Inst{7} = Side;
  let Inst{6-2} = 0b11001;
  let Inst{1} = 0;
  let Inst{0} = p;
  let mayLoad = 1;
}

class C6UpdateStoreWord<bit Side, bit RegisterOffset, bits<4> Mode,
                        string Mnemonic> : C6Inst<Mnemonic> {
  bits<5> src;
  bits<5> base_wb;
  bits<5> base;
  bits<5> offset;
  bits<1> p;
  let OutOperandList = (outs GPR:$base_wb);
  let InOperandList = !if(RegisterOffset,
      (ins GPR:$src, GPR:$base, GPR:$offset, uimm1:$p),
      (ins GPR:$src, GPR:$base, uimm5:$offset, uimm1:$p));
  let Constraints = "$base_wb = $base";
  let Inst{31-28} = 0;
  let Inst{27-23} = src;
  let Inst{22-18} = base_wb;
  let Inst{17-13} = offset;
  let Inst{12-9} = Mode;
  let Inst{8} = 0;
  let Inst{7} = Side;
  let Inst{6-2} = 0b11101;
  let Inst{1} = Side;
  let Inst{0} = p;
  let mayStore = 1;
}

class C6PredUpdateLoadWord<bit Side, bit RegisterOffset, bits<4> Mode,
                           string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg;
  bits<1> z;
  bits<5> dst;
  bits<5> base_wb;
  bits<5> base;
  bits<5> offset;
  bits<1> p;
  let OutOperandList = (outs GPR:$dst, GPR:$base_wb);
  let InOperandList = !if(RegisterOffset,
      (ins condReg:$cond, condZero:$z, GPR:$base, GPR:$offset, uimm1:$p),
      (ins condReg:$cond, condZero:$z, GPR:$base, uimm5:$offset, uimm1:$p));
  let Constraints = "$base_wb = $base";
  let Inst{31-29} = creg;
  let Inst{28} = z;
  let Inst{27-23} = dst;
  let Inst{22-18} = base_wb;
  let Inst{17-13} = offset;
  let Inst{12-9} = Mode;
  let Inst{8} = 0;
  let Inst{7} = Side;
  let Inst{6-2} = 0b11001;
  let Inst{1} = 0;
  let Inst{0} = p;
  let mayLoad = 1;
}

class C6PredUpdateStoreWord<bit Side, bit RegisterOffset, bits<4> Mode,
                            string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg;
  bits<1> z;
  bits<5> src;
  bits<5> base_wb;
  bits<5> base;
  bits<5> offset;
  bits<1> p;
  let OutOperandList = (outs GPR:$base_wb);
  let InOperandList = !if(RegisterOffset,
      (ins condReg:$cond, condZero:$z, GPR:$src, GPR:$base, GPR:$offset,
           uimm1:$p),
      (ins condReg:$cond, condZero:$z, GPR:$src, GPR:$base, uimm5:$offset,
           uimm1:$p));
  let Constraints = "$base_wb = $base";
  let Inst{31-29} = creg;
  let Inst{28} = z;
  let Inst{27-23} = src;
  let Inst{22-18} = base_wb;
  let Inst{17-13} = offset;
  let Inst{12-9} = Mode;
  let Inst{8} = 0;
  let Inst{7} = Side;
  let Inst{6-2} = 0b11101;
  let Inst{1} = Side;
  let Inst{0} = p;
  let mayStore = 1;
}

multiclass C6UpdateWordMode<bits<4> Mode, bit RegisterOffset,
                            string Addressing> {
  def _D1 : C6UpdateLoadWord<0, RegisterOffset, Mode,
      !strconcat("LDW.D1 ", Addressing, ",$dst ; p=$p")>;
  def _D2 : C6UpdateLoadWord<1, RegisterOffset, Mode,
      !strconcat("LDW.D2 ", Addressing, ",$dst ; p=$p")>;
  def _D1_PRED : C6PredUpdateLoadWord<0, RegisterOffset, Mode,
      !strconcat("$cond$z LDW.D1 ", Addressing, ",$dst ; p=$p")>;
  def _D2_PRED : C6PredUpdateLoadWord<1, RegisterOffset, Mode,
      !strconcat("$cond$z LDW.D2 ", Addressing, ",$dst ; p=$p")>;
}

multiclass C6UpdateStoreMode<bits<4> Mode, bit RegisterOffset,
                             string Addressing> {
  def _D1 : C6UpdateStoreWord<0, RegisterOffset, Mode,
      !strconcat("STW.D1 $src,", Addressing, " ; p=$p")>;
  def _D2 : C6UpdateStoreWord<1, RegisterOffset, Mode,
      !strconcat("STW.D2 $src,", Addressing, " ; p=$p")>;
  def _D1_PRED : C6PredUpdateStoreWord<0, RegisterOffset, Mode,
      !strconcat("$cond$z STW.D1 $src,", Addressing, " ; p=$p")>;
  def _D2_PRED : C6PredUpdateStoreWord<1, RegisterOffset, Mode,
      !strconcat("$cond$z STW.D2 $src,", Addressing, " ; p=$p")>;
}

defm LDW_PREDEC : C6UpdateWordMode<0b1000, 0, "*--$base[$offset]">;
defm LDW_PREINC : C6UpdateWordMode<0b1001, 0, "*++$base[$offset]">;
defm LDW_POSTDEC : C6UpdateWordMode<0b1010, 0, "*$base--[$offset]">;
defm LDW_POSTINC : C6UpdateWordMode<0b1011, 0, "*$base++[$offset]">;
defm LDW_PREDEC_REG : C6UpdateWordMode<0b1100, 1, "*--$base[$offset]">;
defm LDW_PREINC_REG : C6UpdateWordMode<0b1101, 1, "*++$base[$offset]">;
defm LDW_POSTDEC_REG : C6UpdateWordMode<0b1110, 1, "*$base--[$offset]">;
defm LDW_POSTINC_REG : C6UpdateWordMode<0b1111, 1, "*$base++[$offset]">;
defm STW_PREDEC : C6UpdateStoreMode<0b1000, 0, "*--$base[$offset]">;
defm STW_PREINC : C6UpdateStoreMode<0b1001, 0, "*++$base[$offset]">;
defm STW_POSTDEC : C6UpdateStoreMode<0b1010, 0, "*$base--[$offset]">;
defm STW_POSTINC : C6UpdateStoreMode<0b1011, 0, "*$base++[$offset]">;
defm STW_PREDEC_REG : C6UpdateStoreMode<0b1100, 1, "*--$base[$offset]">;
defm STW_PREINC_REG : C6UpdateStoreMode<0b1101, 1, "*++$base[$offset]">;
defm STW_POSTDEC_REG : C6UpdateStoreMode<0b1110, 1, "*$base--[$offset]">;
defm STW_POSTINC_REG : C6UpdateStoreMode<0b1111, 1, "*$base++[$offset]">;

multiclass C6LoadMemForms<string Mnemonic, bits<5> Opcode> {
  def _D1 : C6LoadMem<0, 0, Opcode,
      !strconcat(Mnemonic, ".D1 *+$base[$offset],$dst ; p=$p")>;
  def _D2 : C6LoadMem<1, 0, Opcode,
      !strconcat(Mnemonic, ".D2 *+$base[$offset],$dst ; p=$p")>;
  def _D1_REG : C6LoadMem<0, 1, Opcode,
      !strconcat(Mnemonic, ".D1 *+$base[$offset],$dst ; p=$p")>;
  def _D2_REG : C6LoadMem<1, 1, Opcode,
      !strconcat(Mnemonic, ".D2 *+$base[$offset],$dst ; p=$p")>;
  def _D1_PRED : C6PredLoadMem<0, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".D1 *+$base[$offset],$dst ; p=$p")>;
  def _D2_PRED : C6PredLoadMem<1, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".D2 *+$base[$offset],$dst ; p=$p")>;
  def _D1_REG_PRED : C6PredLoadMem<0, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".D1 *+$base[$offset],$dst ; p=$p")>;
  def _D2_REG_PRED : C6PredLoadMem<1, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".D2 *+$base[$offset],$dst ; p=$p")>;
}

multiclass C6StoreMemForms<string Mnemonic, bits<5> Opcode> {
  def _D1 : C6StoreMem<0, 0, Opcode,
      !strconcat(Mnemonic, ".D1 $src,*+$base[$offset] ; p=$p")>;
  def _D2 : C6StoreMem<1, 0, Opcode,
      !strconcat(Mnemonic, ".D2 $src,*+$base[$offset] ; p=$p")>;
  def _D1_REG : C6StoreMem<0, 1, Opcode,
      !strconcat(Mnemonic, ".D1 $src,*+$base[$offset] ; p=$p")>;
  def _D2_REG : C6StoreMem<1, 1, Opcode,
      !strconcat(Mnemonic, ".D2 $src,*+$base[$offset] ; p=$p")>;
  def _D1_PRED : C6PredStoreMem<0, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".D1 $src,*+$base[$offset] ; p=$p")>;
  def _D2_PRED : C6PredStoreMem<1, 0, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".D2 $src,*+$base[$offset] ; p=$p")>;
  def _D1_REG_PRED : C6PredStoreMem<0, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".D1 $src,*+$base[$offset] ; p=$p")>;
  def _D2_REG_PRED : C6PredStoreMem<1, 1, Opcode,
      !strconcat("$cond$z ", Mnemonic,
                 ".D2 $src,*+$base[$offset] ; p=$p")>;
}

defm LDW : C6LoadMemForms<"LDW", 0b11001>;
defm LDB : C6LoadMemForms<"LDB", 0b01001>;
defm LDBU : C6LoadMemForms<"LDBU", 0b00101>;
defm LDH : C6LoadMemForms<"LDH", 0b10001>;
defm LDHU : C6LoadMemForms<"LDHU", 0b00001>;
defm STW : C6StoreMemForms<"STW", 0b11101>;
defm STB : C6StoreMemForms<"STB", 0b01101>;
defm STH : C6StoreMemForms<"STH", 0b10101>;

class C6PredBranch<bit Cross, string Mnemonic> : C6Inst<Mnemonic> {
  bits<3> creg;
  bits<1> z;
  bits<5> src;
  bits<1> p;
  bits<3> delay = 5;
  let InOperandList =
      (ins condReg:$cond, condZero:$z, GPR:$src, uimm1:$p, uimm3:$delay);
  let Inst{31-29} = creg;
  let Inst{28} = z;
  let Inst{27-23} = 0;
  let Inst{22-18} = src;
  let Inst{17-13} = 0;
  let Inst{12} = Cross;
  let Inst{11-6} = 0b001101;
  let Inst{5-2} = 0b1000;
  let Inst{1} = 1;
  let Inst{0} = p;
  let isBranch = 1;
  let isIndirectBranch = 1;
  let isTerminator = 1;
  let isBarrier = 1;
  let hasDelaySlot = 1;
}

def B_S2_PRED : C6PredBranch<0,
    "$cond$z B.S2 $src ; p=$p, delay-slots=$delay">;
def B_S2X_PRED : C6PredBranch<1,
    "$cond$z B.S2X $src ; p=$p, delay-slots=$delay">;

include "TMS320InstrFormats.td"

def TMS320InstrInfo : InstrInfo;
def TMS320AsmWriter : AsmWriter {
  string AsmWriterClassName = "InstPrinter";
}
