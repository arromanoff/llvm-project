//===-- TMS320MCTargetDesc.cpp - TMS320 target descriptions ---------------===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "TMS320MCTargetDesc.h"
#include "../TMS320.h"
#include "TMS320InstPrinter.h"
#include "TargetInfo/TMS320TargetInfo.h"
#include "llvm/MC/MCAsmInfo.h"
#include "llvm/MC/MCAsmInfoELF.h"
#include "llvm/MC/MCInstrAnalysis.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCInstrInfo.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Compiler.h"
#include "llvm/Support/MathExtras.h"

using namespace llvm;

#define GET_INSTRINFO_MC_DESC
#include "TMS320GenInstrInfo.inc"
#define GET_REGINFO_MC_DESC
#include "TMS320GenRegisterInfo.inc"
#define GET_SUBTARGETINFO_MC_DESC
#include "TMS320GenSubtargetInfo.inc"

MCInstrInfo *llvm::createTMS320MCInstrInfo() {
  auto *X = new MCInstrInfo();
  InitTMS320MCInstrInfo(X);
  return X;
}

MCRegisterInfo *llvm::createTMS320MCRegisterInfo(const Triple &) {
  auto *X = new MCRegisterInfo();
  InitTMS320MCRegisterInfo(X, TMS320::A0);
  return X;
}

MCSubtargetInfo *llvm::createTMS320MCSubtargetInfo(const Triple &TT,
                                                   StringRef CPU,
                                                   StringRef FS) {
  if (CPU.empty())
    CPU = "generic";
  return createTMS320MCSubtargetInfoImpl(TT, CPU, CPU, FS);
}

namespace {
class TMS320MCInstrAnalysis final : public MCInstrAnalysis {
public:
  explicit TMS320MCInstrAnalysis(const MCInstrInfo *Info)
      : MCInstrAnalysis(Info) {}

  bool isConditionalBranch(const MCInst &Inst) const override {
    if (Inst.getOpcode() == TMS320::B_S2_PRED ||
        Inst.getOpcode() == TMS320::B_S2X_PRED ||
        Inst.getOpcode() == TMS320::B_IRP_PRED ||
        Inst.getOpcode() == TMS320::B_NRP_PRED ||
        Inst.getOpcode() == TMS320::BNOP_S2_PRED ||
        Inst.getOpcode() == TMS320::BNOP_S2X_PRED)
      return true;
    return MCInstrAnalysis::isConditionalBranch(Inst);
  }

  bool isUnconditionalBranch(const MCInst &Inst) const override {
    if (Inst.getOpcode() == TMS320::B_S2 ||
        Inst.getOpcode() == TMS320::B_S2X ||
        Inst.getOpcode() == TMS320::B_IRP ||
        Inst.getOpcode() == TMS320::B_NRP ||
        Inst.getOpcode() == TMS320::BNOP_S2 ||
        Inst.getOpcode() == TMS320::BNOP_S2X)
      return true;
    return MCInstrAnalysis::isUnconditionalBranch(Inst);
  }

  bool evaluateBranch(const MCInst &Inst, uint64_t Address, uint64_t,
                      uint64_t &Target) const override {
    unsigned ImmOp;
    switch (Inst.getOpcode()) {
    case TMS320::BNOP_S1_DISP:
    case TMS320::BNOP_S2_DISP:
      ImmOp = 0;
      break;
    case TMS320::BNOP_S1_DISP_PRED:
    case TMS320::BNOP_S2_DISP_PRED:
      ImmOp = 2;
      break;
    case TMS320::B_S1_DISP:
    case TMS320::B_S2_DISP:
      ImmOp = 2;
      break;
    case TMS320::B_S1_DISP_PRED:
    case TMS320::B_S2_DISP_PRED:
      ImmOp = 4;
      break;
    default:
      return false;
    }

    const int64_t Displacement =
        SignExtend64<21>(Inst.getOperand(ImmOp).getImm());
    const uint64_t PCE1 = Address & ~uint64_t(31);
    Target = static_cast<uint32_t>(static_cast<int64_t>(PCE1) +
                                   Displacement * 4);
    return true;
  }
};

MCInstrAnalysis *createTMS320MCInstrAnalysis(const MCInstrInfo *Info) {
  return new TMS320MCInstrAnalysis(Info);
}

class TMS320MCAsmInfo final : public MCAsmInfoELF {
public:
  explicit TMS320MCAsmInfo(const MCTargetOptions &Options)
      : MCAsmInfoELF(Options) {
    CodePointerSize = 4;
    CalleeSaveStackSlotSize = 4;
    MinInstAlignment = 4;
    CommentString = ";";
    AlignmentIsInBytes = true;
    UsesELFSectionDirectiveForBSS = true;
  }
};

MCAsmInfo *createTMS320MCAsmInfo(const MCRegisterInfo &, const Triple &,
                                 const MCTargetOptions &Options) {
  return new TMS320MCAsmInfo(Options);
}

MCInstPrinter *createTMS320MCInstPrinter(const Triple &, unsigned,
                                         const MCAsmInfo &MAI,
                                         const MCInstrInfo &MII,
                                         const MCRegisterInfo &MRI) {
  return new TMS320InstPrinter(MAI, MII, MRI);
}
} // namespace

extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void
LLVMInitializeTMS320TargetMC() {
  Target &T = getTheTMS320Target();
  TargetRegistry::RegisterMCAsmInfo(T, createTMS320MCAsmInfo);
  TargetRegistry::RegisterMCInstrInfo(T, createTMS320MCInstrInfo);
  TargetRegistry::RegisterMCInstrAnalysis(T, createTMS320MCInstrAnalysis);
  TargetRegistry::RegisterMCRegInfo(T, createTMS320MCRegisterInfo);
  TargetRegistry::RegisterMCSubtargetInfo(T, createTMS320MCSubtargetInfo);
  TargetRegistry::RegisterMCInstPrinter(T, createTMS320MCInstPrinter);
}
