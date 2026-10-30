//===-- TMS320RegisterInfo.cpp - TMS320 register info --------------------===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "TMS320RegisterInfo.h"
#include "TMS320FrameLowering.h"
#include "llvm/CodeGen/TargetSubtargetInfo.h"

using namespace llvm;

#define GET_REGINFO_TARGET_DESC
#include "TMS320GenRegisterInfo.inc"

TMS320RegisterInfo::TMS320RegisterInfo() : TMS320GenRegisterInfo(TMS320::B15) {}

const MCPhysReg *
TMS320RegisterInfo::getCalleeSavedRegs(const MachineFunction *) const {
  static const MCPhysReg CalleeSavedRegs[] = {0};
  return CalleeSavedRegs;
}

BitVector TMS320RegisterInfo::getReservedRegs(const MachineFunction &) const {
  return BitVector(getNumRegs());
}

bool TMS320RegisterInfo::eliminateFrameIndex(MachineBasicBlock::iterator, int,
                                             unsigned,
                                             RegScavenger *) const {
  return false;
}

Register TMS320RegisterInfo::getFrameRegister(const MachineFunction &) const {
  return TMS320::B15;
}
