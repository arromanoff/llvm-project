//===-- TMS320InstrInfo.td - C67x+ instructions ------------*- tablegen -*-===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.

class C6Inst<string Mnemonic> : Instruction {
  field bits<32> Inst;
  let Namespace = "TMS320";
  let DecoderNamespace = "TMS320";
  let Size = 4;
  let OutOperandList = (outs);
  let InOperandList = (ins);
  let AsmString = Mnemonic;
  let hasSideEffects = 0;
  let mayLoad = 0;
  let mayStore = 0;
}

def uimm4 : Operand<i32>;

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

// p=1 marks that the following instruction belongs to the same execute
// packet. Keep a distinct opcode so MCInst/MachineInstr consumers do not lose
// packet-boundary information when printing or transforming the instruction.
def NOP_P : C6Nop<1, "NOP $count ; p=1 (next instruction is parallel)">;

def TMS320InstrInfo : InstrInfo;
def TMS320AsmWriter : AsmWriter {
  string AsmWriterClassName = "InstPrinter";
}
