//===-- TMS320InstPrinter.cpp - TMS320 instruction printer ---------------===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "TMS320InstPrinter.h"
#include "../TMS320.h"
#include "llvm/MC/MCAsmInfo.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/Format.h"
#include "llvm/Support/MathExtras.h"

using namespace llvm;

#define PRINT_ALIAS_INSTR
#include "TMS320GenAsmWriter.inc"

void TMS320InstPrinter::printRegName(raw_ostream &OS, MCRegister Reg) {
  OS << getRegisterName(Reg);
}

void TMS320InstPrinter::printOperand(const MCInst *MI, unsigned OpNo,
                                     raw_ostream &OS) {
  const MCOperand &Op = MI->getOperand(OpNo);
  if (Op.isReg())
    printRegName(OS, Op.getReg());
  else if (Op.isImm())
    OS << Op.getImm();
  else if (Op.isExpr())
    MAI.printExpr(OS, *Op.getExpr());
  else
    llvm_unreachable("unsupported TMS320 MC operand");
}

void TMS320InstPrinter::printOperand(const MCInst *MI, uint64_t Address,
                                     unsigned OpNo, raw_ostream &OS) {
  if (MI->getOpcode() == TMS320::B_S1_DISP ||
      MI->getOpcode() == TMS320::B_S2_DISP ||
      MI->getOpcode() == TMS320::B_S1_DISP_PRED ||
      MI->getOpcode() == TMS320::B_S2_DISP_PRED ||
      MI->getOpcode() == TMS320::BNOP_S1_DISP ||
      MI->getOpcode() == TMS320::BNOP_S2_DISP ||
      MI->getOpcode() == TMS320::BNOP_S1_DISP_PRED ||
      MI->getOpcode() == TMS320::BNOP_S2_DISP_PRED) {
    const int64_t Displacement =
        SignExtend64<21>(MI->getOperand(OpNo).getImm());
    const uint64_t Target = static_cast<uint32_t>(
        static_cast<int64_t>(Address & ~uint64_t(31)) + Displacement * 4);
    OS << format_hex(Target, 10);
    return;
  }
  printOperand(MI, OpNo, OS);
}

void TMS320InstPrinter::printConditionOperand(const MCInst *MI, int OpNo,
                                              raw_ostream &OS) {
  const MCOperand &Reg = MI->getOperand(OpNo);
  const bool IsZero = MI->getOperand(OpNo + 1).getImm();
  OS << '[';
  if (IsZero)
    OS << '!';
  printRegName(OS, Reg.getReg());
  OS << ']';
}

void TMS320InstPrinter::printHiddenOperand(const MCInst *, int,
                                           raw_ostream &) {}

void TMS320InstPrinter::printMoveHighOperand(const MCInst *MI, unsigned OpNo,
                                             raw_ostream &OS) {
  const uint64_t Value = static_cast<uint16_t>(MI->getOperand(OpNo).getImm());
  OS << format_hex(Value << 16, 10);
}

void TMS320InstPrinter::printInst(const MCInst *MI, uint64_t Address,
                                  StringRef Annot, const MCSubtargetInfo &,
                                  raw_ostream &OS) {
  if (!printAliasInstr(MI, Address, OS))
    printInstruction(MI, Address, OS);
  printAnnotation(OS, Annot);
}
