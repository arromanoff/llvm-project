//===-- TMS320TargetMachine.cpp - TMS320 target machine ------------------===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "TMS320TargetMachine.h"
#include "TargetInfo/TMS320TargetInfo.h"
#include "llvm/IR/Function.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Compiler.h"

using namespace llvm;

TMS320TargetMachine::TMS320TargetMachine(
    const Target &T, const Triple &TT, StringRef CPU, StringRef FS,
    const TargetOptions &Options, std::optional<Reloc::Model> RM,
    std::optional<CodeModel::Model> CM, CodeGenOptLevel OL, bool)
    : TargetMachine(T, TT.computeDataLayout(), TT, CPU, FS, Options),
      Subtarget(TT, CPU, FS, *this),
      ObjectFileLowering(std::make_unique<TargetLoweringObjectFileELF>()) {
  this->RM = RM.value_or(Reloc::Static);
  CMModel = CM.value_or(CodeModel::Small);
  OptLevel = OL;

  MRI.reset(T.createMCRegInfo(TT));
  MII.reset(T.createMCInstrInfo());
  STI.reset(T.createMCSubtargetInfo(TT, CPU, FS));
  if (MRI)
    AsmInfo.reset(T.createMCAsmInfo(*MRI, TT, this->Options.MCOptions));
}

const TargetSubtargetInfo *
TMS320TargetMachine::getSubtargetImpl(const Function &F) const {
  Attribute CPUAttr = F.getFnAttribute("target-cpu");
  Attribute FSAttr = F.getFnAttribute("target-features");
  if (!CPUAttr.isValid() && !FSAttr.isValid())
    return &Subtarget;
  StringRef CPU = CPUAttr.isValid() ? CPUAttr.getValueAsString() : getTargetCPU();
  StringRef FS =
      FSAttr.isValid() ? FSAttr.getValueAsString() : getTargetFeatureString();
  auto &ST = Subtargets[(CPU + ":" + FS).str()];
  if (!ST)
    ST = std::make_unique<TMS320Subtarget>(getTargetTriple(), CPU, FS, *this);
  return ST.get();
}

TargetPassConfig *
TMS320TargetMachine::createPassConfig(PassManagerBase &PM) {
  // A generic pass config permits MIR parsing/printing and explicitly
  // requested machine passes. No IR-to-machine code-generation pipeline is
  // provided by this analysis-only target.
  return new TargetPassConfig(*this, PM);
}

extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void
LLVMInitializeTMS320Target() {
  RegisterTargetMachine<TMS320TargetMachine> X(getTheTMS320Target());
}
