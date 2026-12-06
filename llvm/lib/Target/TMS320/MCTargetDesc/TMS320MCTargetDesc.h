//===-- TMS320MCTargetDesc.h - TMS320 target descriptions ------*- C++ -*-===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIB_TARGET_TMS320_MCTARGETDESC_TMS320MCTARGETDESC_H
#define LLVM_LIB_TARGET_TMS320_MCTARGETDESC_TMS320MCTARGETDESC_H

#include "llvm/Support/DataTypes.h"
#include "llvm/ADT/StringRef.h"

#define GET_SUBTARGETINFO_ENUM
#include "TMS320GenSubtargetInfo.inc"

namespace llvm {
class MCInstrInfo;
class MCRegisterInfo;
class MCSubtargetInfo;
class Triple;
MCInstrInfo *createTMS320MCInstrInfo();
MCRegisterInfo *createTMS320MCRegisterInfo(const Triple &TT);
MCSubtargetInfo *createTMS320MCSubtargetInfo(const Triple &TT, StringRef CPU,
                                             StringRef FS);
} // namespace llvm

#endif
