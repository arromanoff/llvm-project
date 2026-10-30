//===-- TMS320FrameLowering.h - TMS320 frame info --------------*- C++ -*-===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIB_TARGET_TMS320_TMS320FRAMELOWERING_H
#define LLVM_LIB_TARGET_TMS320_TMS320FRAMELOWERING_H

#include "llvm/CodeGen/TargetFrameLowering.h"

namespace llvm {
class TMS320FrameLowering final : public TargetFrameLowering {
public:
  TMS320FrameLowering()
      : TargetFrameLowering(StackGrowsDown, Align(8), 0, Align(8), false) {}

  void emitPrologue(MachineFunction &MF, MachineBasicBlock &MBB) const override;
  void emitEpilogue(MachineFunction &MF, MachineBasicBlock &MBB) const override;

protected:
  bool hasFPImpl(const MachineFunction &MF) const override { return false; }
};
} // namespace llvm

#endif
