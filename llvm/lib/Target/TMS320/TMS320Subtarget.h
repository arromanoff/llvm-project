//===-- TMS320Subtarget.h - TMS320 subtarget -------------------*- C++ -*-===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIB_TARGET_TMS320_TMS320SUBTARGET_H
#define LLVM_LIB_TARGET_TMS320_TMS320SUBTARGET_H

#include "TMS320InstrInfo.h"
#include "TMS320FrameLowering.h"
#include "llvm/CodeGen/TargetSubtargetInfo.h"
#include "llvm/CodeGen/TargetLowering.h"

#define GET_SUBTARGETINFO_HEADER
#include "TMS320GenSubtargetInfo.inc"

namespace llvm {
class TMS320TargetMachine;
class TMS320TargetLowering final : public TargetLowering {
public:
  TMS320TargetLowering(const TargetMachine &TM, const TargetSubtargetInfo &STI)
      : TargetLowering(TM, STI) {
    setMinFunctionAlignment(Align(4));
  }
};

class TMS320Subtarget final : public TMS320GenSubtargetInfo {
  bool HasC674x = false;
  bool NoCompact = false;
  TMS320RegisterInfo RI;
  TMS320InstrInfo InstrInfo;
  TMS320FrameLowering FrameLowering;
  TMS320TargetLowering TLInfo;

public:
  bool hasC674x() const { return HasC674x; }
  TMS320Subtarget(const Triple &TT, StringRef CPU, StringRef FS,
                  const TargetMachine &TM);
  void ParseSubtargetFeatures(StringRef CPU, StringRef TuneCPU,
                              StringRef FS);
  const TMS320InstrInfo *getInstrInfo() const override { return &InstrInfo; }
  const TMS320RegisterInfo *getRegisterInfo() const override { return &RI; }
  const TargetFrameLowering *getFrameLowering() const override {
    return &FrameLowering;
  }
  const TargetLowering *getTargetLowering() const override { return &TLInfo; }
};
} // namespace llvm

#endif
