//===-- TMS320Subtarget.cpp - TMS320 subtarget ---------------------------===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "TMS320Subtarget.h"
#include "MCTargetDesc/TMS320MCTargetDesc.h"

using namespace llvm;

#define DEBUG_TYPE "tms320-subtarget"
#define GET_SUBTARGETINFO_TARGET_DESC
#define GET_SUBTARGETINFO_CTOR
#include "TMS320GenSubtargetInfo.inc"

static StringRef normalizeCPU(StringRef CPU) {
  return CPU.empty() ? StringRef("generic") : CPU;
}

TMS320Subtarget::TMS320Subtarget(const Triple &TT, StringRef CPU, StringRef FS,
                                 const TargetMachine &TM)
    : TMS320GenSubtargetInfo(TT, normalizeCPU(CPU), normalizeCPU(CPU), FS),
      RI(), InstrInfo(*this, RI), FrameLowering(), TLInfo(TM, *this) {
  ParseSubtargetFeatures(normalizeCPU(CPU), normalizeCPU(CPU), FS);
}
