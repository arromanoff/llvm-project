//===-- TMS320InstPrinter.h - TMS320 instruction printer -------*- C++ -*-===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIB_TARGET_TMS320_MCTARGETDESC_TMS320INSTPRINTER_H
#define LLVM_LIB_TARGET_TMS320_MCTARGETDESC_TMS320INSTPRINTER_H
#include "llvm/MC/MCInstPrinter.h"
namespace llvm {
class TMS320InstPrinter : public MCInstPrinter {
public:
  TMS320InstPrinter(const MCAsmInfo &MAI, const MCInstrInfo &MII,
                    const MCRegisterInfo &MRI)
      : MCInstPrinter(MAI, MII, MRI) {}
  void printRegName(raw_ostream &OS, MCRegister Reg) override;
  void printInst(const MCInst *MI, uint64_t Address, StringRef Annot,
                 const MCSubtargetInfo &STI, raw_ostream &OS) override;
  std::pair<const char *, uint64_t> getMnemonic(const MCInst &MI) const override;
  void printInstruction(const MCInst *MI, uint64_t Address, raw_ostream &OS);
  bool printAliasInstr(const MCInst *MI, uint64_t Address, raw_ostream &OS);
  static const char *getRegisterName(MCRegister Reg);
  void printCustomAliasOperand(const MCInst *MI, uint64_t Address,
                               unsigned OpIdx, unsigned PrintMethodIdx,
                               raw_ostream &OS);
  void printConditionOperand(const MCInst *MI, int OpNo, raw_ostream &OS);
  void printHiddenOperand(const MCInst *MI, int OpNo, raw_ostream &OS);
  void printMoveHighOperand(const MCInst *MI, unsigned OpNo, raw_ostream &OS);

private:
  void printOperand(const MCInst *MI, unsigned OpNo, raw_ostream &OS);
  void printOperand(const MCInst *MI, uint64_t Address, unsigned OpNo,
                    raw_ostream &OS);
};
} // namespace llvm
#endif
