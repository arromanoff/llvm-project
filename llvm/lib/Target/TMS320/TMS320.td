//===-- TMS320.td - C67x+ target description ---------------*- tablegen -*-===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.

include "llvm/Target/Target.td"
def FeatureC674x : SubtargetFeature<"c674x", "HasC674x", "true",
                                   "Enable C674x instruction extensions">;
def FeatureNoCompact : SubtargetFeature<"no-compact", "NoCompact", "true",
    "Assert that input contains only non-header 32-bit fetch packets">;
def HasC674x : Predicate<"Subtarget->hasC674x()">;
include "TMS320RegisterInfo.td"
include "TMS320InstrInfo.td"

defm : RemapAllTargetPseudoPointerOperands<GPR>;

class C67xProcessor<string Name> : Processor<Name, NoItineraries, []>;
def : C67xProcessor<"c672x">;
def : C67xProcessor<"c67x+">;
def : C67xProcessor<"generic">;
def : Processor<"c674x", NoItineraries, [FeatureC674x]>;
def : Processor<"c6740", NoItineraries, [FeatureC674x]>;

def TMS320 : Target {
  let InstructionSet = TMS320InstrInfo;
  let AssemblyWriters = [TMS320AsmWriter];
}
