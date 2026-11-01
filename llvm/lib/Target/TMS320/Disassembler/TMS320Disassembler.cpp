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
static const unsigned ARegisterPairTable[] = {
    TMS320::A1_A0, TMS320::A3_A2, TMS320::A5_A4, TMS320::A7_A6,
    TMS320::A9_A8, TMS320::A11_A10, TMS320::A13_A12, TMS320::A15_A14};
static const unsigned BRegisterPairTable[] = {
    TMS320::B1_B0, TMS320::B3_B2, TMS320::B5_B4, TMS320::B7_B6,
    TMS320::B9_B8, TMS320::B11_B10, TMS320::B13_B12, TMS320::B15_B14};

static unsigned decodeRegister(bool SideB, unsigned Number) {
  return SideB ? BRegisterTable[Number] : ARegisterTable[Number];
}

static unsigned decodeRegisterPair(bool SideB, unsigned Number) {
  if ((Number & 1) || Number >= 16)
    return 0;
  return SideB ? BRegisterPairTable[Number >> 1]
               : ARegisterPairTable[Number >> 1];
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
    PREDICATED(ADDK_S1, ADDK_S1_PRED);
    PREDICATED(ADDK_S2, ADDK_S2_PRED);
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
    PREDICATED(ADDU_L1, ADDU_L1_PRED);
    PREDICATED(ADDU_L1X, ADDU_L1X_PRED);
    PREDICATED(ADDU_L2, ADDU_L2_PRED);
    PREDICATED(ADDU_L2X, ADDU_L2X_PRED);
    PREDICATED(SUBU_L1, SUBU_L1_PRED);
    PREDICATED(SUBU_L1X, SUBU_L1X_PRED);
    PREDICATED(SUBU_L2, SUBU_L2_PRED);
    PREDICATED(SUBU_L2X, SUBU_L2X_PRED);
    PREDICATED(SUBU_L1X_SRC1, SUBU_L1X_SRC1_PRED);
    PREDICATED(SUBU_L2X_SRC1, SUBU_L2X_SRC1_PRED);
    PREDICATED(CMPEQ_L1, CMPEQ_L1_PRED);
    PREDICATED(CMPEQ_L1X, CMPEQ_L1X_PRED);
    PREDICATED(CMPEQ_L2, CMPEQ_L2_PRED);
    PREDICATED(CMPEQ_L2X, CMPEQ_L2X_PRED);
    PREDICATED(CMPGT_L1, CMPGT_L1_PRED);
    PREDICATED(CMPGT_L1X, CMPGT_L1X_PRED);
    PREDICATED(CMPGT_L2, CMPGT_L2_PRED);
    PREDICATED(CMPGT_L2X, CMPGT_L2X_PRED);
    PREDICATED(CMPGTU_L1, CMPGTU_L1_PRED);
    PREDICATED(CMPGTU_L1X, CMPGTU_L1X_PRED);
    PREDICATED(CMPGTU_L2, CMPGTU_L2_PRED);
    PREDICATED(CMPGTU_L2X, CMPGTU_L2X_PRED);
    PREDICATED(CMPLT_L1, CMPLT_L1_PRED);
    PREDICATED(CMPLT_L1X, CMPLT_L1X_PRED);
    PREDICATED(CMPLT_L2, CMPLT_L2_PRED);
    PREDICATED(CMPLT_L2X, CMPLT_L2X_PRED);
    PREDICATED(CMPLTU_L1, CMPLTU_L1_PRED);
    PREDICATED(CMPLTU_L1X, CMPLTU_L1X_PRED);
    PREDICATED(CMPLTU_L2, CMPLTU_L2_PRED);
    PREDICATED(CMPLTU_L2X, CMPLTU_L2X_PRED);
    PREDICATED(LMBD_L1, LMBD_L1_PRED);
    PREDICATED(LMBD_L1X, LMBD_L1X_PRED);
    PREDICATED(LMBD_L2, LMBD_L2_PRED);
    PREDICATED(LMBD_L2X, LMBD_L2X_PRED);
    PREDICATED(SUBC_L1, SUBC_L1_PRED);
    PREDICATED(SUBC_L1X, SUBC_L1X_PRED);
    PREDICATED(SUBC_L2, SUBC_L2_PRED);
    PREDICATED(SUBC_L2X, SUBC_L2X_PRED);
    PREDICATED(SADD_L1, SADD_L1_PRED);
    PREDICATED(SADD_L1X, SADD_L1X_PRED);
    PREDICATED(SADD_L2, SADD_L2_PRED);
    PREDICATED(SADD_L2X, SADD_L2X_PRED);
    PREDICATED(SSUB_L1, SSUB_L1_PRED);
    PREDICATED(SSUB_L1X, SSUB_L1X_PRED);
    PREDICATED(SSUB_L2, SSUB_L2_PRED);
    PREDICATED(SSUB_L2X, SSUB_L2X_PRED);
    PREDICATED(SHL_S1, SHL_S1_PRED);
    PREDICATED(SHL_S1X, SHL_S1X_PRED);
    PREDICATED(SHL_S2, SHL_S2_PRED);
    PREDICATED(SHL_S2X, SHL_S2X_PRED);
    PREDICATED(SHR_S1, SHR_S1_PRED);
    PREDICATED(SHR_S1X, SHR_S1X_PRED);
    PREDICATED(SHR_S2, SHR_S2_PRED);
    PREDICATED(SHR_S2X, SHR_S2X_PRED);
    PREDICATED(SHRU_S1, SHRU_S1_PRED);
    PREDICATED(SHRU_S1X, SHRU_S1X_PRED);
    PREDICATED(SHRU_S2, SHRU_S2_PRED);
    PREDICATED(SHRU_S2X, SHRU_S2X_PRED);
    PREDICATED(SHL_IMM_S1, SHL_IMM_S1_PRED);
    PREDICATED(SHL_IMM_S1X, SHL_IMM_S1X_PRED);
    PREDICATED(SHL_IMM_S2, SHL_IMM_S2_PRED);
    PREDICATED(SHL_IMM_S2X, SHL_IMM_S2X_PRED);
    PREDICATED(SHR_IMM_S1, SHR_IMM_S1_PRED);
    PREDICATED(SHR_IMM_S1X, SHR_IMM_S1X_PRED);
    PREDICATED(SHR_IMM_S2, SHR_IMM_S2_PRED);
    PREDICATED(SHR_IMM_S2X, SHR_IMM_S2X_PRED);
    PREDICATED(SHRU_IMM_S1, SHRU_IMM_S1_PRED);
    PREDICATED(SHRU_IMM_S1X, SHRU_IMM_S1X_PRED);
    PREDICATED(SHRU_IMM_S2, SHRU_IMM_S2_PRED);
    PREDICATED(SHRU_IMM_S2X, SHRU_IMM_S2X_PRED);
    PREDICATED(CLR_S1, CLR_S1_PRED);
    PREDICATED(CLR_S2, CLR_S2_PRED);
    PREDICATED(SET_S1, SET_S1_PRED);
    PREDICATED(SET_S2, SET_S2_PRED);
    PREDICATED(ADD2_S1, ADD2_S1_PRED);
    PREDICATED(ADD2_S1X, ADD2_S1X_PRED);
    PREDICATED(ADD2_S2, ADD2_S2_PRED);
    PREDICATED(ADD2_S2X, ADD2_S2X_PRED);
    PREDICATED(SUB2_S1, SUB2_S1_PRED);
    PREDICATED(SUB2_S1X, SUB2_S1X_PRED);
    PREDICATED(SUB2_S2, SUB2_S2_PRED);
    PREDICATED(SUB2_S2X, SUB2_S2X_PRED);
    PREDICATED(NEG_L1, NEG_L1_PRED);
    PREDICATED(NEG_L1X, NEG_L1X_PRED);
    PREDICATED(NEG_L2, NEG_L2_PRED);
    PREDICATED(NEG_L2X, NEG_L2X_PRED);
    PREDICATED(NOT_L1, NOT_L1_PRED);
    PREDICATED(NOT_L1X, NOT_L1X_PRED);
    PREDICATED(NOT_L2, NOT_L2_PRED);
    PREDICATED(NOT_L2X, NOT_L2X_PRED);
    PREDICATED(ABS_L1, ABS_L1_PRED);
    PREDICATED(ABS_L1X, ABS_L1X_PRED);
    PREDICATED(ABS_L2, ABS_L2_PRED);
    PREDICATED(ABS_L2X, ABS_L2X_PRED);
    PREDICATED(NORM_L1, NORM_L1_PRED);
    PREDICATED(NORM_L1X, NORM_L1X_PRED);
    PREDICATED(NORM_L2, NORM_L2_PRED);
    PREDICATED(NORM_L2X, NORM_L2X_PRED);
    PREDICATED(SAT_L1, SAT_L1_PRED);
    PREDICATED(SAT_L2, SAT_L2_PRED);
    PREDICATED(MV_L1, MV_L1_PRED);
    PREDICATED(MV_L1X, MV_L1X_PRED);
    PREDICATED(MV_L2, MV_L2_PRED);
    PREDICATED(MV_L2X, MV_L2X_PRED);
    PREDICATED(B_S2, B_S2_PRED);
    PREDICATED(B_S2X, B_S2X_PRED);
    PREDICATED(B_IRP, B_IRP_PRED);
    PREDICATED(B_NRP, B_NRP_PRED);
    PREDICATED(ADD_D1, ADD_D1_PRED);
    PREDICATED(ADD_D2, ADD_D2_PRED);
    PREDICATED(SUB_D1, SUB_D1_PRED);
    PREDICATED(SUB_D2, SUB_D2_PRED);
    PREDICATED(ADDAB_D1, ADDAB_D1_PRED);
    PREDICATED(ADDAB_D2, ADDAB_D2_PRED);
    PREDICATED(ADDAD_D1, ADDAD_D1_PRED);
    PREDICATED(ADDAD_D2, ADDAD_D2_PRED);
    PREDICATED(ADDAH_D1, ADDAH_D1_PRED);
    PREDICATED(ADDAH_D2, ADDAH_D2_PRED);
    PREDICATED(ADDAW_D1, ADDAW_D1_PRED);
    PREDICATED(ADDAW_D2, ADDAW_D2_PRED);
    PREDICATED(SUBAB_D1, SUBAB_D1_PRED);
    PREDICATED(SUBAB_D2, SUBAB_D2_PRED);
    PREDICATED(SUBAH_D1, SUBAH_D1_PRED);
    PREDICATED(SUBAH_D2, SUBAH_D2_PRED);
    PREDICATED(SUBAW_D1, SUBAW_D1_PRED);
    PREDICATED(SUBAW_D2, SUBAW_D2_PRED);
    PREDICATED(MV_D1, MV_D1_PRED);
    PREDICATED(MV_D2, MV_D2_PRED);
    PREDICATED(B_S1_DISP, B_S1_DISP_PRED);
    PREDICATED(B_S2_DISP, B_S2_DISP_PRED);
    PREDICATED(LDW_D1, LDW_D1_PRED);
    PREDICATED(LDW_D2, LDW_D2_PRED);
    PREDICATED(LDW_D1_REG, LDW_D1_REG_PRED);
    PREDICATED(LDW_D2_REG, LDW_D2_REG_PRED);
    PREDICATED(STW_D1, STW_D1_PRED);
    PREDICATED(STW_D2, STW_D2_PRED);
    PREDICATED(STW_D1_REG, STW_D1_REG_PRED);
    PREDICATED(STW_D2_REG, STW_D2_REG_PRED);
    PREDICATED(LDB_D1, LDB_D1_PRED);
    PREDICATED(LDB_D2, LDB_D2_PRED);
    PREDICATED(LDB_D1_REG, LDB_D1_REG_PRED);
    PREDICATED(LDB_D2_REG, LDB_D2_REG_PRED);
    PREDICATED(LDBU_D1, LDBU_D1_PRED);
    PREDICATED(LDBU_D2, LDBU_D2_PRED);
    PREDICATED(LDBU_D1_REG, LDBU_D1_REG_PRED);
    PREDICATED(LDBU_D2_REG, LDBU_D2_REG_PRED);
    PREDICATED(LDH_D1, LDH_D1_PRED);
    PREDICATED(LDH_D2, LDH_D2_PRED);
    PREDICATED(LDH_D1_REG, LDH_D1_REG_PRED);
    PREDICATED(LDH_D2_REG, LDH_D2_REG_PRED);
    PREDICATED(LDHU_D1, LDHU_D1_PRED);
    PREDICATED(LDHU_D2, LDHU_D2_PRED);
    PREDICATED(LDHU_D1_REG, LDHU_D1_REG_PRED);
    PREDICATED(LDHU_D2_REG, LDHU_D2_REG_PRED);
    PREDICATED(STB_D1, STB_D1_PRED);
    PREDICATED(STB_D2, STB_D2_PRED);
    PREDICATED(STB_D1_REG, STB_D1_REG_PRED);
    PREDICATED(STB_D2_REG, STB_D2_REG_PRED);
    PREDICATED(STH_D1, STH_D1_PRED);
    PREDICATED(STH_D2, STH_D2_PRED);
    PREDICATED(STH_D1_REG, STH_D1_REG_PRED);
    PREDICATED(STH_D2_REG, STH_D2_REG_PRED);
    PREDICATED(LDW_PREDEC_D1, LDW_PREDEC_D1_PRED);
    PREDICATED(LDW_PREDEC_D2, LDW_PREDEC_D2_PRED);
    PREDICATED(LDW_PREINC_D1, LDW_PREINC_D1_PRED);
    PREDICATED(LDW_PREINC_D2, LDW_PREINC_D2_PRED);
    PREDICATED(LDW_POSTDEC_D1, LDW_POSTDEC_D1_PRED);
    PREDICATED(LDW_POSTDEC_D2, LDW_POSTDEC_D2_PRED);
    PREDICATED(LDW_POSTINC_D1, LDW_POSTINC_D1_PRED);
    PREDICATED(LDW_POSTINC_D2, LDW_POSTINC_D2_PRED);
    PREDICATED(LDW_PREDEC_REG_D1, LDW_PREDEC_REG_D1_PRED);
    PREDICATED(LDW_PREDEC_REG_D2, LDW_PREDEC_REG_D2_PRED);
    PREDICATED(LDW_PREINC_REG_D1, LDW_PREINC_REG_D1_PRED);
    PREDICATED(LDW_PREINC_REG_D2, LDW_PREINC_REG_D2_PRED);
    PREDICATED(LDW_POSTDEC_REG_D1, LDW_POSTDEC_REG_D1_PRED);
    PREDICATED(LDW_POSTDEC_REG_D2, LDW_POSTDEC_REG_D2_PRED);
    PREDICATED(LDW_POSTINC_REG_D1, LDW_POSTINC_REG_D1_PRED);
    PREDICATED(LDW_POSTINC_REG_D2, LDW_POSTINC_REG_D2_PRED);
    PREDICATED(STW_PREDEC_D1, STW_PREDEC_D1_PRED);
    PREDICATED(STW_PREDEC_D2, STW_PREDEC_D2_PRED);
    PREDICATED(STW_PREINC_D1, STW_PREINC_D1_PRED);
    PREDICATED(STW_PREINC_D2, STW_PREINC_D2_PRED);
    PREDICATED(STW_POSTDEC_D1, STW_POSTDEC_D1_PRED);
    PREDICATED(STW_POSTDEC_D2, STW_POSTDEC_D2_PRED);
    PREDICATED(STW_POSTINC_D1, STW_POSTINC_D1_PRED);
    PREDICATED(STW_POSTINC_D2, STW_POSTINC_D2_PRED);
    PREDICATED(STW_PREDEC_REG_D1, STW_PREDEC_REG_D1_PRED);
    PREDICATED(STW_PREDEC_REG_D2, STW_PREDEC_REG_D2_PRED);
    PREDICATED(STW_PREINC_REG_D1, STW_PREINC_REG_D1_PRED);
    PREDICATED(STW_PREINC_REG_D2, STW_PREINC_REG_D2_PRED);
    PREDICATED(STW_POSTDEC_REG_D1, STW_POSTDEC_REG_D1_PRED);
    PREDICATED(STW_POSTDEC_REG_D2, STW_POSTDEC_REG_D2_PRED);
    PREDICATED(STW_POSTINC_REG_D1, STW_POSTINC_REG_D1_PRED);
    PREDICATED(STW_POSTINC_REG_D2, STW_POSTINC_REG_D2_PRED);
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
    if ((Word & 0xFFFFFFFE) == 0x0001E000) {
      Inst.setOpcode((Word & 1) ? TMS320::IDLE_P : TMS320::IDLE);
      return Success;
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

    // ADDK is an in-place signed 16-bit add. Keep both the destination def and
    // tied input operand in MCInst/MIR.
    if ((Word & 0x7C) == 0x50 && ((Word >> 23) & 0x1F) < 16) {
      Predicate Pred;
      if (!decodePredicate(Word, Pred))
        return Fail;
      const bool SideB = (Word >> 1) & 1;
      const unsigned Dst = (Word >> 23) & 0x1F;
      unsigned Opcode = SideB ? TMS320::ADDK_S2 : TMS320::ADDK_S1;
      if (Pred.Enabled)
        Opcode = getPredicatedOpcode(Opcode);
      Inst.setOpcode(Opcode);
      Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, Dst)));
      if (Pred.Enabled) {
        Inst.addOperand(MCOperand::createReg(Pred.Reg));
        Inst.addOperand(MCOperand::createImm(Pred.IsZero));
      }
      Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, Dst)));
      Inst.addOperand(MCOperand::createImm(
          static_cast<int16_t>((Word >> 7) & 0xFFFF)));
      Inst.addOperand(MCOperand::createImm(Word & 1));
      return Success;
    }

    // Basic .D-unit integer ADD/SUB/MV register forms.
    if ((Word & 0x7C) == 0x40) {
      Predicate Pred;
      if (!decodePredicate(Word, Pred))
        return Fail;
      const bool SideB = (Word >> 1) & 1;
      const unsigned Dst = (Word >> 23) & 0x1F;
      const unsigned Src1 = (Word >> 18) & 0x1F;
      const unsigned Src2 = (Word >> 13) & 0x1F;
      const unsigned Opfield = (Word >> 7) & 0x3F;
      if (Dst >= 16 || Src2 >= 16 || Src1 >= 16)
        return Fail;
      unsigned Opcode;
      switch (Opfield) {
      case 0b010000:
        Opcode = SideB ? TMS320::ADD_D2 : TMS320::ADD_D1;
        break;
      case 0b010001:
        Opcode = SideB ? TMS320::SUB_D2 : TMS320::SUB_D1;
        break;
      case 0b110000:
        Opcode = SideB ? TMS320::ADDAB_D2 : TMS320::ADDAB_D1;
        break;
      case 0b111100:
        Opcode = SideB ? TMS320::ADDAD_D2 : TMS320::ADDAD_D1;
        break;
      case 0b110100:
        Opcode = SideB ? TMS320::ADDAH_D2 : TMS320::ADDAH_D1;
        break;
      case 0b111000:
        Opcode = SideB ? TMS320::ADDAW_D2 : TMS320::ADDAW_D1;
        break;
      case 0b110001:
        Opcode = SideB ? TMS320::SUBAB_D2 : TMS320::SUBAB_D1;
        break;
      case 0b110101:
        Opcode = SideB ? TMS320::SUBAH_D2 : TMS320::SUBAH_D1;
        break;
      case 0b111001:
        Opcode = SideB ? TMS320::SUBAW_D2 : TMS320::SUBAW_D1;
        break;
      case 0b010010:
        if (Src2 != 0)
          return Fail;
        Opcode = SideB ? TMS320::MV_D2 : TMS320::MV_D1;
        break;
      default:
        return Fail;
      }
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
      Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, Src1)));
      if (Opfield != 0b010010)
        Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, Src2)));
      Inst.addOperand(MCOperand::createImm(Word & 1));
      return Success;
    }

    // Register-count .S-unit shifts. Immediate shift counts use separate
    // opfields and are added in the same decoder family separately.
    const unsigned SShiftOpcode = (Word >> 6) & 0x3F;
    if ((Word & 0x3C) == 0x20 &&
        (SShiftOpcode == 0b110011 || SShiftOpcode == 0b110111 ||
         SShiftOpcode == 0b100111 || SShiftOpcode == 0b110010 ||
         SShiftOpcode == 0b110110 || SShiftOpcode == 0b100110 ||
         SShiftOpcode == 0b000001 ||
         SShiftOpcode == 0b010001)) {
      Predicate Pred;
      if (!decodePredicate(Word, Pred))
        return Fail;
      const bool SideB = (Word >> 1) & 1;
      const bool Cross = (Word >> 12) & 1;
      const unsigned Dst = (Word >> 23) & 0x1F;
      const unsigned Src2 = (Word >> 18) & 0x1F;
      const unsigned Src1 = (Word >> 13) & 0x1F;
      const bool ImmediateShift = SShiftOpcode == 0b110010 ||
                                  SShiftOpcode == 0b110110 ||
                                  SShiftOpcode == 0b100110;
      if (Dst >= 16 || Src2 >= 16 || (!ImmediateShift && Src1 >= 16))
        return Fail;
      unsigned Opcode;
      switch (SShiftOpcode) {
      case 0b110011:
        Opcode = SideB ? (Cross ? TMS320::SHL_S2X : TMS320::SHL_S2)
                       : (Cross ? TMS320::SHL_S1X : TMS320::SHL_S1);
        break;
      case 0b110010:
        Opcode = SideB ? (Cross ? TMS320::SHL_IMM_S2X : TMS320::SHL_IMM_S2)
                       : (Cross ? TMS320::SHL_IMM_S1X : TMS320::SHL_IMM_S1);
        break;
      case 0b110111:
        Opcode = SideB ? (Cross ? TMS320::SHR_S2X : TMS320::SHR_S2)
                       : (Cross ? TMS320::SHR_S1X : TMS320::SHR_S1);
        break;
      case 0b110110:
        Opcode = SideB ? (Cross ? TMS320::SHR_IMM_S2X : TMS320::SHR_IMM_S2)
                       : (Cross ? TMS320::SHR_IMM_S1X : TMS320::SHR_IMM_S1);
        break;
      case 0b100111:
        Opcode = SideB ? (Cross ? TMS320::SHRU_S2X : TMS320::SHRU_S2)
                       : (Cross ? TMS320::SHRU_S1X : TMS320::SHRU_S1);
        break;
      case 0b100110:
        Opcode = SideB ? (Cross ? TMS320::SHRU_IMM_S2X : TMS320::SHRU_IMM_S2)
                       : (Cross ? TMS320::SHRU_IMM_S1X : TMS320::SHRU_IMM_S1);
        break;
      case 0b000001:
        Opcode = SideB ? (Cross ? TMS320::ADD2_S2X : TMS320::ADD2_S2)
                       : (Cross ? TMS320::ADD2_S1X : TMS320::ADD2_S1);
        break;
      case 0b010001:
        Opcode = SideB ? (Cross ? TMS320::SUB2_S2X : TMS320::SUB2_S2)
                       : (Cross ? TMS320::SUB2_S1X : TMS320::SUB2_S1);
        break;
      default:
        return Fail;
      }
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
      if (SShiftOpcode == 0b000001 || SShiftOpcode == 0b010001) {
        Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, Src1)));
        Inst.addOperand(MCOperand::createReg(decodeRegister(SideB ^ Cross, Src2)));
      } else {
        Inst.addOperand(MCOperand::createReg(decodeRegister(SideB ^ Cross, Src2)));
        if (ImmediateShift)
          Inst.addOperand(MCOperand::createImm(Src1));
        else
          Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, Src1)));
      }
      Inst.addOperand(MCOperand::createImm(Word & 1));
      return Success;
    }

    // Constant-range CLR/SET bitfield operations.
    if ((Word & 0xFC) == 0xC8 || (Word & 0xFC) == 0x88) {
      Predicate Pred;
      if (!decodePredicate(Word, Pred))
        return Fail;
      const bool IsSet = (Word & 0xFC) == 0x88;
      const bool SideB = (Word >> 1) & 1;
      const unsigned Dst = (Word >> 23) & 0x1F;
      const unsigned Src = (Word >> 18) & 0x1F;
      if (Dst >= 16 || Src >= 16)
        return Fail;
      unsigned Opcode;
      if (IsSet)
        Opcode = SideB ? TMS320::SET_S2 : TMS320::SET_S1;
      else
        Opcode = SideB ? TMS320::CLR_S2 : TMS320::CLR_S1;
      if (Pred.Enabled)
        Opcode = getPredicatedOpcode(Opcode);
      Inst.setOpcode(Opcode);
      Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, Dst)));
      if (Pred.Enabled) {
        Inst.addOperand(MCOperand::createReg(Pred.Reg));
        Inst.addOperand(MCOperand::createImm(Pred.IsZero));
      }
      Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, Src)));
      Inst.addOperand(MCOperand::createImm((Word >> 13) & 0x1F));
      Inst.addOperand(MCOperand::createImm((Word >> 8) & 0x1F));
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
      const unsigned Opfield = (Word >> 5) & 0x7F;
      const bool LongResult = Opfield == 0b0101011 ||
                              Opfield == 0b0101111 ||
                              Opfield == 0b0111111;
      const bool LongInput = Opfield == 0b1000000;
      const bool IsUnary = Opfield == 0b0000110 || Opfield == 0b1101110 ||
                           Opfield == 0b0011010 || Opfield == 0b1100011;
      const bool SideB = (Word >> 1) & 1;
      const bool Cross = (Word >> 12) & 1;
      const bool Parallel = Word & 1;
      if (Dst >= 16 || (LongResult && (Dst & 1)) || Src2 >= 16 ||
          (LongInput && (Src2 & 1)) ||
          (!IsUnary && Src1 >= 16) ||
          (Opfield == 0b0000110 && Src1 != 0) ||
          (Opfield == 0b0011010 && Src1 != 0) ||
          (Opfield == 0b1100011 && Src1 != 0) ||
          (Opfield == 0b1101110 && Src1 != 31) ||
          (LongInput && (Src1 != 0 || Cross)) ||
          (Opfield == 0b0111111 && !Cross))
        return Fail;
      unsigned Opcode;
      bool CrossSrc1 = false;
      switch (Opfield) {
      case 0b0000110: // NEG .L
      case 0b1101110: // NOT .L
      case 0b0011010: // ABS .L
      case 0b1100011: // NORM .L
      case 0b1000000: // SAT .L
        if (Opfield == 0b0000110)
          Opcode = SideB ? (Cross ? TMS320::NEG_L2X : TMS320::NEG_L2)
                         : (Cross ? TMS320::NEG_L1X : TMS320::NEG_L1);
        else if (Opfield == 0b1101110)
          Opcode = SideB ? (Cross ? TMS320::NOT_L2X : TMS320::NOT_L2)
                         : (Cross ? TMS320::NOT_L1X : TMS320::NOT_L1);
        else if (Opfield == 0b0011010)
          Opcode = SideB ? (Cross ? TMS320::ABS_L2X : TMS320::ABS_L2)
                         : (Cross ? TMS320::ABS_L1X : TMS320::ABS_L1);
        else if (Opfield == 0b1100011)
          Opcode = SideB ? (Cross ? TMS320::NORM_L2X : TMS320::NORM_L2)
                         : (Cross ? TMS320::NORM_L1X : TMS320::NORM_L1);
        else
          Opcode = SideB ? TMS320::SAT_L2 : TMS320::SAT_L1;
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
        Inst.addOperand(LongInput
                            ? MCOperand::createReg(
                                  decodeRegisterPair(SideB ^ Cross, Src2))
                            : MCOperand::createReg(
                                  decodeRegister(SideB ^ Cross, Src2)));
        Inst.addOperand(MCOperand::createImm(Parallel));
        return Success;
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
      case 0b1010011:
        Opcode = SideB ? (Cross ? TMS320::CMPEQ_L2X : TMS320::CMPEQ_L2)
                       : (Cross ? TMS320::CMPEQ_L1X : TMS320::CMPEQ_L1);
        break;
      case 0b1000111:
        Opcode = SideB ? (Cross ? TMS320::CMPGT_L2X : TMS320::CMPGT_L2)
                       : (Cross ? TMS320::CMPGT_L1X : TMS320::CMPGT_L1);
        break;
      case 0b1001111:
        Opcode = SideB ? (Cross ? TMS320::CMPGTU_L2X : TMS320::CMPGTU_L2)
                       : (Cross ? TMS320::CMPGTU_L1X : TMS320::CMPGTU_L1);
        break;
      case 0b1010111:
        Opcode = SideB ? (Cross ? TMS320::CMPLT_L2X : TMS320::CMPLT_L2)
                       : (Cross ? TMS320::CMPLT_L1X : TMS320::CMPLT_L1);
        break;
      case 0b1011111:
        Opcode = SideB ? (Cross ? TMS320::CMPLTU_L2X : TMS320::CMPLTU_L2)
                       : (Cross ? TMS320::CMPLTU_L1X : TMS320::CMPLTU_L1);
        break;
      case 0b1101011:
        Opcode = SideB ? (Cross ? TMS320::LMBD_L2X : TMS320::LMBD_L2)
                       : (Cross ? TMS320::LMBD_L1X : TMS320::LMBD_L1);
        break;
      case 0b1001011:
        Opcode = SideB ? (Cross ? TMS320::SUBC_L2X : TMS320::SUBC_L2)
                       : (Cross ? TMS320::SUBC_L1X : TMS320::SUBC_L1);
        break;
      case 0b0010011:
        Opcode = SideB ? (Cross ? TMS320::SADD_L2X : TMS320::SADD_L2)
                       : (Cross ? TMS320::SADD_L1X : TMS320::SADD_L1);
        break;
      case 0b0001111:
        Opcode = SideB ? (Cross ? TMS320::SSUB_L2X : TMS320::SSUB_L2)
                       : (Cross ? TMS320::SSUB_L1X : TMS320::SSUB_L1);
        break;
      case 0b0101011:
        Opcode = SideB ? (Cross ? TMS320::ADDU_L2X : TMS320::ADDU_L2)
                       : (Cross ? TMS320::ADDU_L1X : TMS320::ADDU_L1);
        break;
      case 0b0101111:
        Opcode = SideB ? (Cross ? TMS320::SUBU_L2X : TMS320::SUBU_L2)
                       : (Cross ? TMS320::SUBU_L1X : TMS320::SUBU_L1);
        break;
      case 0b0111111:
        Opcode = SideB ? TMS320::SUBU_L2X_SRC1 : TMS320::SUBU_L1X_SRC1;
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
      if (LongResult) {
        Inst.addOperand(MCOperand::createReg(decodeRegisterPair(SideB, Dst)));
        if (Pred.Enabled) {
          Inst.addOperand(MCOperand::createReg(Pred.Reg));
          Inst.addOperand(MCOperand::createImm(Pred.IsZero));
        }
        if (Opfield == 0b0111111) {
          Inst.addOperand(MCOperand::createReg(
              decodeRegister(SideB ^ Cross, Src1)));
          Inst.addOperand(MCOperand::createReg(
              decodeRegister(SideB, Src2)));
        } else {
          Inst.addOperand(MCOperand::createReg(
              decodeRegister(SideB, Src1)));
          Inst.addOperand(MCOperand::createReg(
              decodeRegister(SideB ^ Cross, Src2)));
        }
        Inst.addOperand(MCOperand::createImm(Parallel));
        return Success;
      }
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

    // Loads and stores with a positive offset and no address-register update.
    // Mode 1 selects a 5-bit constant; mode 5 selects an offset register.
    const unsigned MemoryOpcode = (Word >> 2) & 0x1F;
    unsigned MemoryKind;
    bool IsLoad;
    bool KnownMemoryOpcode = true;
    switch (MemoryOpcode) {
    case 0b11001: // LDW
      MemoryKind = 0;
      IsLoad = true;
      break;
    case 0b01001: // LDB
      MemoryKind = 1;
      IsLoad = true;
      break;
    case 0b00101: // LDBU
      MemoryKind = 2;
      IsLoad = true;
      break;
    case 0b10001: // LDH
      MemoryKind = 3;
      IsLoad = true;
      break;
    case 0b00001: // LDHU
      MemoryKind = 4;
      IsLoad = true;
      break;
    case 0b11101: // STW
      MemoryKind = 0;
      IsLoad = false;
      break;
    case 0b01101: // STB
      MemoryKind = 1;
      IsLoad = false;
      break;
    case 0b10101: // STH
      MemoryKind = 2;
      IsLoad = false;
      break;
    default:
      KnownMemoryOpcode = false;
      MemoryKind = 0;
      IsLoad = false;
      break;
    }
    const unsigned Mode = (Word >> 9) & 0xF;
    const bool UpdatesBase = Mode >= 8;
    if (KnownMemoryOpcode &&
        (Mode == 1 || Mode == 5 || (MemoryKind == 0 && UpdatesBase)) &&
        ((Word >> 8) & 1) == 0) {
      Predicate Pred;
      if (!decodePredicate(Word, Pred))
        return Fail;
      const bool SideB = (Word >> 7) & 1;
      const bool DataSideB = (Word >> 1) & 1;
      const unsigned DataReg = (Word >> 23) & 0x1F;
      const unsigned BaseReg = (Word >> 18) & 0x1F;
      const unsigned Offset = (Word >> 13) & 0x1F;
      const bool RegisterOffset = Mode == 5 || Mode >= 12;
      if (DataSideB != SideB || DataReg >= 16 || BaseReg >= 16 ||
          (RegisterOffset && Offset >= 16))
        return Fail;

      static const unsigned LoadOpcodes[5][2][2] = {
          {{TMS320::LDW_D1, TMS320::LDW_D1_REG},
           {TMS320::LDW_D2, TMS320::LDW_D2_REG}},
          {{TMS320::LDB_D1, TMS320::LDB_D1_REG},
           {TMS320::LDB_D2, TMS320::LDB_D2_REG}},
          {{TMS320::LDBU_D1, TMS320::LDBU_D1_REG},
           {TMS320::LDBU_D2, TMS320::LDBU_D2_REG}},
          {{TMS320::LDH_D1, TMS320::LDH_D1_REG},
           {TMS320::LDH_D2, TMS320::LDH_D2_REG}},
          {{TMS320::LDHU_D1, TMS320::LDHU_D1_REG},
           {TMS320::LDHU_D2, TMS320::LDHU_D2_REG}},
      };
      static const unsigned StoreOpcodes[3][2][2] = {
          {{TMS320::STW_D1, TMS320::STW_D1_REG},
           {TMS320::STW_D2, TMS320::STW_D2_REG}},
          {{TMS320::STB_D1, TMS320::STB_D1_REG},
           {TMS320::STB_D2, TMS320::STB_D2_REG}},
          {{TMS320::STH_D1, TMS320::STH_D1_REG},
           {TMS320::STH_D2, TMS320::STH_D2_REG}},
      };
      static const unsigned UpdateLoadOpcodes[8][2] = {
          {TMS320::LDW_PREDEC_D1, TMS320::LDW_PREDEC_D2},
          {TMS320::LDW_PREINC_D1, TMS320::LDW_PREINC_D2},
          {TMS320::LDW_POSTDEC_D1, TMS320::LDW_POSTDEC_D2},
          {TMS320::LDW_POSTINC_D1, TMS320::LDW_POSTINC_D2},
          {TMS320::LDW_PREDEC_REG_D1, TMS320::LDW_PREDEC_REG_D2},
          {TMS320::LDW_PREINC_REG_D1, TMS320::LDW_PREINC_REG_D2},
          {TMS320::LDW_POSTDEC_REG_D1, TMS320::LDW_POSTDEC_REG_D2},
          {TMS320::LDW_POSTINC_REG_D1, TMS320::LDW_POSTINC_REG_D2},
      };
      static const unsigned UpdateStoreOpcodes[8][2] = {
          {TMS320::STW_PREDEC_D1, TMS320::STW_PREDEC_D2},
          {TMS320::STW_PREINC_D1, TMS320::STW_PREINC_D2},
          {TMS320::STW_POSTDEC_D1, TMS320::STW_POSTDEC_D2},
          {TMS320::STW_POSTINC_D1, TMS320::STW_POSTINC_D2},
          {TMS320::STW_PREDEC_REG_D1, TMS320::STW_PREDEC_REG_D2},
          {TMS320::STW_PREINC_REG_D1, TMS320::STW_PREINC_REG_D2},
          {TMS320::STW_POSTDEC_REG_D1, TMS320::STW_POSTDEC_REG_D2},
          {TMS320::STW_POSTINC_REG_D1, TMS320::STW_POSTINC_REG_D2},
      };
      const unsigned UpdateMode = Mode - 8;
      unsigned Opcode;
      if (UpdatesBase)
        Opcode = IsLoad ? UpdateLoadOpcodes[UpdateMode][SideB]
                        : UpdateStoreOpcodes[UpdateMode][SideB];
      else
        Opcode = IsLoad
                     ? LoadOpcodes[MemoryKind][SideB][RegisterOffset]
                     : StoreOpcodes[MemoryKind][SideB][RegisterOffset];
      if (Pred.Enabled)
        Opcode = getPredicatedOpcode(Opcode);
      if (Opcode == ~0U)
        return Fail;
      Inst.setOpcode(Opcode);
      if (IsLoad)
        Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, DataReg)));
      if (UpdatesBase)
        Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, BaseReg)));
      if (Pred.Enabled) {
        Inst.addOperand(MCOperand::createReg(Pred.Reg));
        Inst.addOperand(MCOperand::createImm(Pred.IsZero));
      }
      if (!IsLoad)
        Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, DataReg)));
      Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, BaseReg)));
      Inst.addOperand(RegisterOffset
                          ? MCOperand::createReg(decodeRegister(SideB, Offset))
                          : MCOperand::createImm(Offset));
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

    // Fixed-target interrupt-return branches. The target is architectural
    // state (IRP/NRP), so MC branch evaluation cannot produce an address.
    if ((Word & 0x0FFFFFFE) == 0x001800E2 ||
        (Word & 0x0FFFFFFE) == 0x001C00E2) {
      Predicate Pred;
      if (!decodePredicate(Word, Pred))
        return Fail;
      const bool IsNRP = (Word & 0x00040000) != 0;
      unsigned Opcode = IsNRP ? TMS320::B_NRP : TMS320::B_IRP;
      if (Pred.Enabled)
        Opcode = getPredicatedOpcode(Opcode);
      Inst.setOpcode(Opcode);
      if (Pred.Enabled) {
        Inst.addOperand(MCOperand::createReg(Pred.Reg));
        Inst.addOperand(MCOperand::createImm(Pred.IsZero));
      }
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
