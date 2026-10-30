//===-- TMS320InstrInfo.h - TMS320 instruction info ------------*- C++ -*-===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIB_TARGET_TMS320_TMS320INSTRINFO_H
#define LLVM_LIB_TARGET_TMS320_TMS320INSTRINFO_H

#include "TMS320RegisterInfo.h"
#include "llvm/CodeGen/TargetInstrInfo.h"

#define GET_INSTRINFO_HEADER
#include "TMS320GenInstrInfo.inc"

namespace llvm {
class TMS320Subtarget;
class TMS320InstrInfo final : public TMS320GenInstrInfo {
public:
  TMS320InstrInfo(const TMS320Subtarget &STI, const TMS320RegisterInfo &TRI);
};
} // namespace llvm

#endif
