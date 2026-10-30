//===-- TMS320InstrInfo.cpp - TMS320 instruction info --------------------===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "TMS320InstrInfo.h"
#include "TMS320Subtarget.h"

using namespace llvm;

#define GET_INSTRINFO_CTOR_DTOR
#include "TMS320GenInstrInfo.inc"

TMS320InstrInfo::TMS320InstrInfo(const TMS320Subtarget &STI,
                                 const TMS320RegisterInfo &TRI)
    : TMS320GenInstrInfo(STI, TRI) {}
