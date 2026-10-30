//===-- TMS320RegisterInfo.td - C67x+ registers -------------*- tablegen -*-===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.

class TMS320Reg<string Name, bits<16> Encoding> : Register<Name> {
  let Namespace = "TMS320";
  let HWEncoding = Encoding;
}

foreach I = 0-15 in {
  def A#I : TMS320Reg<"A"#I, I>;
  def B#I : TMS320Reg<"B"#I, !add(I, 16)>;
}

def GPR : RegisterClass<"TMS320", [i32], 32,
  (add (sequence "A%u", 0, 15), (sequence "B%u", 0, 15))>;
