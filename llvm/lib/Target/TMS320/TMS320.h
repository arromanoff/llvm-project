//===-- TMS320.h - TMS320 target definitions ----------------*- C++ -*-===//
#ifndef LLVM_LIB_TARGET_TMS320_TMS320_H
#define LLVM_LIB_TARGET_TMS320_TMS320_H
#include "llvm/Support/Compiler.h"
#define GET_INSTRINFO_ENUM
#include "TMS320GenInstrInfo.inc"
#define GET_REGINFO_ENUM
#include "TMS320GenRegisterInfo.inc"
#endif
