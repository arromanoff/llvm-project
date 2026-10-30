//===-- TMS320.td - C67x+ target description ---------------*- tablegen -*-===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.

include "llvm/Target/Target.td"
include "TMS320RegisterInfo.td"
include "TMS320InstrInfo.td"

defm : RemapAllTargetPseudoPointerOperands<GPR>;

class C67xProcessor<string Name> : Processor<Name, NoItineraries, []>;
def : C67xProcessor<"c672x">;
def : C67xProcessor<"c67x+">;
def : C67xProcessor<"generic">;

def TMS320 : Target {
  let InstructionSet = TMS320InstrInfo;
  let AssemblyWriters = [TMS320AsmWriter];
}
