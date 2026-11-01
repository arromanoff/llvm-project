//===-- TMS320.h - TMS320 target definitions ----------------*- C++ -*-===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifndef LLVM_LIB_TARGET_TMS320_TMS320_H
#define LLVM_LIB_TARGET_TMS320_TMS320_H
#include <cstdint>
#include "llvm/Support/Compiler.h"
#define GET_INSTRINFO_ENUM
#include "TMS320GenInstrInfo.inc"
#define GET_REGINFO_ENUM
#include "TMS320GenRegisterInfo.inc"
#endif
