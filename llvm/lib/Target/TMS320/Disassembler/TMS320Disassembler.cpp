//===-- TMS320Disassembler.cpp - C67x+ disassembler ----------------------===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "MCTargetDesc/TMS320MCTargetDesc.h"
#include "TMS320.h"
#include "TargetInfo/TMS320TargetInfo.h"
#include "llvm/MC/MCDisassembler/MCDisassembler.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Compiler.h"
#include "llvm/Support/Endian.h"
#include "llvm/Support/MathExtras.h"

using namespace llvm;

namespace {
static const unsigned ARegisterTable[] = {
    TMS320::A0,  TMS320::A1,  TMS320::A2,  TMS320::A3,
    TMS320::A4,  TMS320::A5,  TMS320::A6,  TMS320::A7,
    TMS320::A8,  TMS320::A9,  TMS320::A10, TMS320::A11,
    TMS320::A12, TMS320::A13, TMS320::A14, TMS320::A15};
static const unsigned BRegisterTable[] = {
    TMS320::B0,  TMS320::B1,  TMS320::B2,  TMS320::B3,
    TMS320::B4,  TMS320::B5,  TMS320::B6,  TMS320::B7,
    TMS320::B8,  TMS320::B9,  TMS320::B10, TMS320::B11,
    TMS320::B12, TMS320::B13, TMS320::B14, TMS320::B15};

static unsigned decodeRegister(bool SideB, unsigned Number) {
  return SideB ? BRegisterTable[Number] : ARegisterTable[Number];
}

struct Predicate {
  bool Enabled;
  unsigned Reg;
  unsigned IsZero;
};

static bool decodePredicate(uint32_t Word, Predicate &Pred) {
  const unsigned CReg = (Word >> 29) & 7;
  const unsigned Z = (Word >> 28) & 1;
  if (CReg == 0) {
    if (Z)
      return false;
    Pred = {false, 0, 0}; // Unconditional form.
    return true;
  }
  if (CReg > 5)
    return false;
  static const unsigned PredicateRegisters[] = {
      TMS320::B0, TMS320::B1, TMS320::B2, TMS320::A1, TMS320::A2};
  Pred = {true, PredicateRegisters[CReg - 1], Z};
  return true;
}

static unsigned getPredicatedOpcode(unsigned Opcode) {
#define PREDICATED(U, P)                                                       \
  case TMS320::U:                                                              \
    return TMS320::P
  switch (Opcode) {
    PREDICATED(MVK_S1, MVK_S1_PRED);
    PREDICATED(MVK_S2, MVK_S2_PRED);
    PREDICATED(ADD_L1, ADD_L1_PRED);
    PREDICATED(ADD_L1X, ADD_L1X_PRED);
    PREDICATED(ADD_L2, ADD_L2_PRED);
    PREDICATED(ADD_L2X, ADD_L2X_PRED);
    PREDICATED(SUB_L1, SUB_L1_PRED);
    PREDICATED(SUB_L1X, SUB_L1X_PRED);
    PREDICATED(SUB_L2, SUB_L2_PRED);
    PREDICATED(SUB_L2X, SUB_L2X_PRED);
    PREDICATED(SUB_L1X_SRC1, SUB_L1X_SRC1_PRED);
    PREDICATED(SUB_L2X_SRC1, SUB_L2X_SRC1_PRED);
    PREDICATED(AND_L1, AND_L1_PRED);
    PREDICATED(AND_L1X, AND_L1X_PRED);
    PREDICATED(AND_L2, AND_L2_PRED);
    PREDICATED(AND_L2X, AND_L2X_PRED);
    PREDICATED(OR_L1, OR_L1_PRED);
    PREDICATED(OR_L1X, OR_L1X_PRED);
    PREDICATED(OR_L2, OR_L2_PRED);
    PREDICATED(OR_L2X, OR_L2X_PRED);
    PREDICATED(XOR_L1, XOR_L1_PRED);
    PREDICATED(XOR_L1X, XOR_L1X_PRED);
    PREDICATED(XOR_L2, XOR_L2_PRED);
    PREDICATED(XOR_L2X, XOR_L2X_PRED);
    PREDICATED(MV_L1, MV_L1_PRED);
    PREDICATED(MV_L1X, MV_L1X_PRED);
    PREDICATED(MV_L2, MV_L2_PRED);
    PREDICATED(MV_L2X, MV_L2X_PRED);
    PREDICATED(B_S2, B_S2_PRED);
    PREDICATED(B_S2X, B_S2X_PRED);
    PREDICATED(B_S1_DISP, B_S1_DISP_PRED);
    PREDICATED(B_S2_DISP, B_S2_DISP_PRED);
    PREDICATED(LDW_D1, LDW_D1_PRED);
    PREDICATED(LDW_D2, LDW_D2_PRED);
    PREDICATED(STW_D1, STW_D1_PRED);
    PREDICATED(STW_D2, STW_D2_PRED);
  default:
    return ~0U;
  }
#undef PREDICATED
}

class TMS320Disassembler final : public MCDisassembler {
public:
  using DecodeStatus = MCDisassembler::DecodeStatus;
  TMS320Disassembler(const MCSubtargetInfo &STI, MCContext &Ctx)
      : MCDisassembler(STI, Ctx) {}

  DecodeStatus getInstruction(MCInst &Inst, uint64_t &Size,
                              ArrayRef<uint8_t> Bytes, uint64_t,
                              raw_ostream &) const override {
    Size = 0;
    if (Bytes.size() < 4)
      return Fail;
    const uint32_t Word = support::endian::read32le(Bytes.data());
    Size = 4;
    // No-unit NOP: count-1 is bits 16:13, p is bit 0, and all other bits are
    // reserved. C67x+ supports counts of one through nine cycles.
    if ((Word & 0xFFFE1FFE) == 0) {
      const unsigned EncodedCount = (Word >> 13) & 0xF;
      if (EncodedCount <= 8) {
        Inst.setOpcode((Word & 1) ? TMS320::NOP_P : TMS320::NOP);
        Inst.addOperand(MCOperand::createImm(EncodedCount + 1));
        return Success;
      }
    }

    // MVK .S1/.S2, signed 16-bit immediate.
    if ((Word & 0x7C) == 0x28 && ((Word >> 23) & 0x1F) < 16) {
      Predicate Pred;
      if (!decodePredicate(Word, Pred))
        return Fail;
      const bool SideB = (Word >> 1) & 1;
      unsigned Opcode = SideB ? TMS320::MVK_S2 : TMS320::MVK_S1;
      if (Pred.Enabled)
        Opcode = getPredicatedOpcode(Opcode);
      Inst.setOpcode(Opcode);
      Inst.addOperand(MCOperand::createReg(
          decodeRegister(SideB, (Word >> 23) & 0x1F)));
      if (Pred.Enabled) {
        Inst.addOperand(MCOperand::createReg(Pred.Reg));
        Inst.addOperand(MCOperand::createImm(Pred.IsZero));
      }
      Inst.addOperand(MCOperand::createImm(
          static_cast<int16_t>((Word >> 7) & 0xFFFF)));
      Inst.addOperand(MCOperand::createImm(Word & 1));
      return Success;
    }

    // Register-register .L operations share the same operand layout. The
    // opfield identifies ADD/SUB/AND/OR/XOR; SUB also has an encoding with
    // src1, rather than src2, on the cross path.
    if ((Word & 0x1C) == 0x18) {
      Predicate Pred;
      if (!decodePredicate(Word, Pred))
        return Fail;
      const unsigned Dst = (Word >> 23) & 0x1F;
      const unsigned Src2 = (Word >> 18) & 0x1F;
      const unsigned Src1 = (Word >> 13) & 0x1F;
      if (Dst >= 16 || Src1 >= 16 || Src2 >= 16)
        return Fail;
      const bool SideB = (Word >> 1) & 1;
      const bool Cross = (Word >> 12) & 1;
      const bool Parallel = Word & 1;
      const unsigned Opfield = (Word >> 5) & 0x7F;
      unsigned Opcode;
      bool CrossSrc1 = false;
      switch (Opfield) {
      case 0b0000010: // MV .L
        if (Src1 != 0)
          return Fail;
        Opcode = SideB ? (Cross ? TMS320::MV_L2X : TMS320::MV_L2)
                       : (Cross ? TMS320::MV_L1X : TMS320::MV_L1);
        if (Pred.Enabled)
          Opcode = getPredicatedOpcode(Opcode);
        if (Opcode == ~0U)
          return Fail;
        Inst.setOpcode(Opcode);
        Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, Dst)));
        if (Pred.Enabled) {
          Inst.addOperand(MCOperand::createReg(Pred.Reg));
          Inst.addOperand(MCOperand::createImm(Pred.IsZero));
        }
        Inst.addOperand(MCOperand::createReg(
            decodeRegister(SideB ^ Cross, Src2)));
        Inst.addOperand(MCOperand::createImm(Parallel));
        return Success;
      case 0b0000011:
        Opcode = SideB ? (Cross ? TMS320::ADD_L2X : TMS320::ADD_L2)
                       : (Cross ? TMS320::ADD_L1X : TMS320::ADD_L1);
        break;
      case 0b0000111:
        Opcode = SideB ? (Cross ? TMS320::SUB_L2X : TMS320::SUB_L2)
                       : (Cross ? TMS320::SUB_L1X : TMS320::SUB_L1);
        break;
      case 0b0010111:
        CrossSrc1 = true;
        Opcode = SideB ? TMS320::SUB_L2X_SRC1 : TMS320::SUB_L1X_SRC1;
        break;
      case 0b1111011:
        Opcode = SideB ? (Cross ? TMS320::AND_L2X : TMS320::AND_L2)
                       : (Cross ? TMS320::AND_L1X : TMS320::AND_L1);
        break;
      case 0b1111111:
        Opcode = SideB ? (Cross ? TMS320::OR_L2X : TMS320::OR_L2)
                       : (Cross ? TMS320::OR_L1X : TMS320::OR_L1);
        break;
      case 0b1101111:
        Opcode = SideB ? (Cross ? TMS320::XOR_L2X : TMS320::XOR_L2)
                       : (Cross ? TMS320::XOR_L1X : TMS320::XOR_L1);
        break;
      default:
        return Fail;
      }
      if (Pred.Enabled) {
        Opcode = getPredicatedOpcode(Opcode);
        if (Opcode == ~0U)
          return Fail;
      }
      Inst.setOpcode(Opcode);
      Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, Dst)));
      if (Pred.Enabled) {
        Inst.addOperand(MCOperand::createReg(Pred.Reg));
        Inst.addOperand(MCOperand::createImm(Pred.IsZero));
      }
      Inst.addOperand(MCOperand::createReg(
          decodeRegister(SideB ^ (Cross && CrossSrc1), Src1)));
      Inst.addOperand(MCOperand::createReg(
          decodeRegister(SideB ^ (Cross && !CrossSrc1), Src2)));
      Inst.addOperand(MCOperand::createImm(Parallel));
      return Success;
    }

    // LDW/STW with a positive unsigned 5-bit constant word offset and no
    // address-register update. This first slice supports the matching T1/T2
    // data path; register offsets and the other address modes are not decoded.
    const unsigned MemoryOpcode = (Word >> 2) & 0x1F;
    if ((MemoryOpcode == 0b11001 || MemoryOpcode == 0b11101) &&
        ((Word >> 9) & 0xF) == 1 && ((Word >> 8) & 1) == 0) {
      Predicate Pred;
      if (!decodePredicate(Word, Pred))
        return Fail;
      const bool SideB = (Word >> 7) & 1;
      const bool DataSideB = (Word >> 1) & 1;
      const unsigned DataReg = (Word >> 23) & 0x1F;
      const unsigned BaseReg = (Word >> 18) & 0x1F;
      if (DataSideB != SideB || DataReg >= 16 || BaseReg >= 16)
        return Fail;

      const bool IsLoad = MemoryOpcode == 0b11001;
      unsigned Opcode;
      if (IsLoad)
        Opcode = SideB ? TMS320::LDW_D2 : TMS320::LDW_D1;
      else
        Opcode = SideB ? TMS320::STW_D2 : TMS320::STW_D1;
      if (Pred.Enabled)
        Opcode = getPredicatedOpcode(Opcode);
      if (Opcode == ~0U)
        return Fail;
      Inst.setOpcode(Opcode);
      if (IsLoad)
        Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, DataReg)));
      if (Pred.Enabled) {
        Inst.addOperand(MCOperand::createReg(Pred.Reg));
        Inst.addOperand(MCOperand::createImm(Pred.IsZero));
      }
      if (!IsLoad)
        Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, DataReg)));
      Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, BaseReg)));
      Inst.addOperand(MCOperand::createImm((Word >> 13) & 0x1F));
      Inst.addOperand(MCOperand::createImm(Word & 1));
      return Success;
    }

    // Direct displacement branch. Keep the signed cst21 in word units; the
    // MC instruction analysis resolves it from the fetch-packet base.
    if ((Word & 0x7C) == 0x10) {
      Predicate Pred;
      if (!decodePredicate(Word, Pred))
        return Fail;
      const bool SideB = (Word >> 1) & 1;
      unsigned Opcode = SideB ? TMS320::B_S2_DISP : TMS320::B_S1_DISP;
      if (Pred.Enabled)
        Opcode = getPredicatedOpcode(Opcode);
      Inst.setOpcode(Opcode);
      if (Pred.Enabled) {
        Inst.addOperand(MCOperand::createReg(Pred.Reg));
        Inst.addOperand(MCOperand::createImm(Pred.IsZero));
      }
      Inst.addOperand(MCOperand::createImm(Word & 1));
      Inst.addOperand(MCOperand::createImm(5));
      Inst.addOperand(MCOperand::createImm(
          SignExtend64<21>((Word >> 7) & 0x1FFFFF)));
      return Success;
    }

    // Register branch on .S2. Preserve the source, p-bit, and five-cycle
    // delay-slot count for MachineInstr/MIR consumers.
    if ((Word & 0x0F83EFFE) == 0x362) {
      Predicate Pred;
      if (!decodePredicate(Word, Pred))
        return Fail;
      const unsigned Src = (Word >> 18) & 0x1F;
      if (Src >= 16)
        return Fail;
      const bool Cross = (Word >> 12) & 1;
      unsigned Opcode = Cross ? TMS320::B_S2X : TMS320::B_S2;
      if (Pred.Enabled)
        Opcode = getPredicatedOpcode(Opcode);
      Inst.setOpcode(Opcode);
      if (Pred.Enabled) {
        Inst.addOperand(MCOperand::createReg(Pred.Reg));
        Inst.addOperand(MCOperand::createImm(Pred.IsZero));
      }
      Inst.addOperand(MCOperand::createReg(decodeRegister(!Cross, Src)));
      Inst.addOperand(MCOperand::createImm(Word & 1));
      Inst.addOperand(MCOperand::createImm(5));
      return Success;
    }

    return Fail;
  }
};

MCDisassembler *createTMS320Disassembler(const Target &,
                                         const MCSubtargetInfo &STI,
                                         MCContext &Ctx) {
  return new TMS320Disassembler(STI, Ctx);
}
} // namespace

extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void
LLVMInitializeTMS320Disassembler() {
  TargetRegistry::RegisterMCDisassembler(getTheTMS320Target(),
                                         createTMS320Disassembler);
}
