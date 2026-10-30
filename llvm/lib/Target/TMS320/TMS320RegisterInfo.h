//===-- TMS320RegisterInfo.h - TMS320 register info ------------*- C++ -*-===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIB_TARGET_TMS320_TMS320REGISTERINFO_H
#define LLVM_LIB_TARGET_TMS320_TMS320REGISTERINFO_H

#include "TMS320.h"
#include "llvm/CodeGen/TargetRegisterInfo.h"

#define GET_REGINFO_HEADER
#include "TMS320GenRegisterInfo.inc"

namespace llvm {
class TMS320RegisterInfo final : public TMS320GenRegisterInfo {
public:
  TMS320RegisterInfo();
  const MCPhysReg *getCalleeSavedRegs(const MachineFunction *MF) const override;
  BitVector getReservedRegs(const MachineFunction &MF) const override;
  bool eliminateFrameIndex(MachineBasicBlock::iterator II, int SPAdj,
                           unsigned FIOperandNum,
                           RegScavenger *RS = nullptr) const override;
  Register getFrameRegister(const MachineFunction &MF) const override;
};
} // namespace llvm

#endif
