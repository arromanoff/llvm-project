//===-- TMS320InstPrinter.cpp - TMS320 instruction printer ---------------===//
#include "TMS320InstPrinter.h"
#include "../TMS320.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/Support/Format.h"

using namespace llvm;

#define PRINT_ALIAS_INSTR
#include "TMS320GenAsmWriter.inc"

void TMS320InstPrinter::printRegName(raw_ostream &OS, MCRegister Reg) {
  OS << getRegisterName(Reg);
}

void TMS320InstPrinter::printInst(const MCInst *MI, uint64_t Address,
                                  StringRef Annot, const MCSubtargetInfo &,
                                  raw_ostream &OS) {
  if (!printAliasInstr(MI, Address, OS))
    printInstruction(MI, Address, OS);
  printAnnotation(OS, Annot);
}
