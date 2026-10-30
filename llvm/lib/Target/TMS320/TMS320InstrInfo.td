//===-- TMS320InstrInfo.td - C67x+ instructions ------------*- tablegen -*-===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.

class C6Inst<bits<32> Encoding, string Mnemonic> : Instruction {
  field bits<32> Inst;
  let Namespace = "TMS320";
  let DecoderNamespace = "TMS320";
  let Size = 4;
  let Inst = Encoding;
  let OutOperandList = (outs);
  let InOperandList = (ins);
  let AsmString = Mnemonic;
  let hasSideEffects = 0;
  let mayLoad = 0;
  let mayStore = 0;
}

// C67x+ NOP has the fixed encoding 0x00008000. The assembler's optional
// scheduling count (e.g. "NOP 5") is not encoded in the instruction word.
def NOP : C6Inst<0x00008000, "NOP"> {
}

def TMS320InstrInfo : InstrInfo;
def TMS320AsmWriter : AsmWriter {
  string AsmWriterClassName = "InstPrinter";
}
