//===-- TMS320TargetMachine.h - TMS320 target machine ------------*- C++ -*-===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIB_TARGET_TMS320_TMS320TARGETMACHINE_H
#define LLVM_LIB_TARGET_TMS320_TMS320TARGETMACHINE_H

#include "TMS320Subtarget.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/CodeGen/TargetPassConfig.h"
#include "llvm/CodeGen/TargetLoweringObjectFileImpl.h"
#include "llvm/Target/TargetMachine.h"

namespace llvm {
class TMS320TargetMachine final : public TargetMachine {
  TMS320Subtarget Subtarget;
  mutable StringMap<std::unique_ptr<TMS320Subtarget>> Subtargets;
  std::unique_ptr<TargetLoweringObjectFileELF> ObjectFileLowering;

public:
  TMS320TargetMachine(const Target &T, const Triple &TT, StringRef CPU,
                      StringRef FS, const TargetOptions &Options,
                      std::optional<Reloc::Model> RM,
                      std::optional<CodeModel::Model> CM, CodeGenOptLevel OL,
                      bool JIT);
  const TargetSubtargetInfo *getSubtargetImpl(const Function &F) const override;
  TargetPassConfig *createPassConfig(PassManagerBase &PM) override;
  TargetLoweringObjectFile *getObjFileLowering() const override {
    return ObjectFileLowering.get();
  }
};
} // namespace llvm

#endif
