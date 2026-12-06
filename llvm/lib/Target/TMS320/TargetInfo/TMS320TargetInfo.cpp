//===-- TMS320TargetInfo.cpp - TMS320 target information -----------------===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
#include "TMS320TargetInfo.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Compiler.h"

using namespace llvm;

Target &llvm::getTheTMS320Target() {
  static Target TheTMS320Target;
  return TheTMS320Target;
}

extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void
LLVMInitializeTMS320TargetInfo() {
  RegisterTarget<Triple::c6000> X(getTheTMS320Target(), "c6000",
                                 "TMS320C6000 (C67x+ and C674x subsets)", "TMS320");
}
