//===-- TMS320FrameLowering.cpp - TMS320 frame info ----------------------===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "TMS320FrameLowering.h"
#include "llvm/Support/ErrorHandling.h"

using namespace llvm;

void TMS320FrameLowering::emitPrologue(MachineFunction &,
                                       MachineBasicBlock &) const {
  llvm_unreachable("TMS320 code generation is not implemented");
}

void TMS320FrameLowering::emitEpilogue(MachineFunction &,
                                       MachineBasicBlock &) const {
  llvm_unreachable("TMS320 code generation is not implemented");
}
