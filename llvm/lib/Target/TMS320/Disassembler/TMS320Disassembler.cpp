//===-- TMS320Disassembler.cpp - C67x+ disassembler ----------------------===//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "MCTargetDesc/TMS320MCTargetDesc.h"
#include "TMS320.h"
#include "TargetInfo/TMS320TargetInfo.h"
#include "llvm/MC/MCDisassembler/MCDisassembler.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCSubtargetInfo.h"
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
    TMS320::A12, TMS320::A13, TMS320::A14, TMS320::A15,
    TMS320::A16, TMS320::A17, TMS320::A18, TMS320::A19,
    TMS320::A20, TMS320::A21, TMS320::A22, TMS320::A23,
    TMS320::A24, TMS320::A25, TMS320::A26, TMS320::A27,
    TMS320::A28, TMS320::A29, TMS320::A30, TMS320::A31};
static const unsigned BRegisterTable[] = {
    TMS320::B0,  TMS320::B1,  TMS320::B2,  TMS320::B3,
    TMS320::B4,  TMS320::B5,  TMS320::B6,  TMS320::B7,
    TMS320::B8,  TMS320::B9,  TMS320::B10, TMS320::B11,
    TMS320::B12, TMS320::B13, TMS320::B14, TMS320::B15,
    TMS320::B16, TMS320::B17, TMS320::B18, TMS320::B19,
    TMS320::B20, TMS320::B21, TMS320::B22, TMS320::B23,
    TMS320::B24, TMS320::B25, TMS320::B26, TMS320::B27,
    TMS320::B28, TMS320::B29, TMS320::B30, TMS320::B31};
static const unsigned ARegisterPairTable[] = {
    TMS320::A1_A0, TMS320::A3_A2, TMS320::A5_A4, TMS320::A7_A6,
    TMS320::A9_A8, TMS320::A11_A10, TMS320::A13_A12, TMS320::A15_A14,
    TMS320::A17_A16, TMS320::A19_A18, TMS320::A21_A20, TMS320::A23_A22,
    TMS320::A25_A24, TMS320::A27_A26, TMS320::A29_A28, TMS320::A31_A30};
static const unsigned BRegisterPairTable[] = {
    TMS320::B1_B0, TMS320::B3_B2, TMS320::B5_B4, TMS320::B7_B6,
    TMS320::B9_B8, TMS320::B11_B10, TMS320::B13_B12, TMS320::B15_B14,
    TMS320::B17_B16, TMS320::B19_B18, TMS320::B21_B20, TMS320::B23_B22,
    TMS320::B25_B24, TMS320::B27_B26, TMS320::B29_B28, TMS320::B31_B30};

static unsigned decodeRegister(bool SideB, unsigned Number) {
  return SideB ? BRegisterTable[Number] : ARegisterTable[Number];
}

static unsigned decodeRegisterPair(bool SideB, unsigned Number) {
  if ((Number & 1) || Number >= 32)
    return 0;
  return SideB ? BRegisterPairTable[Number >> 1]
               : ARegisterPairTable[Number >> 1];
}

struct Predicate {
  bool Enabled;
  unsigned Reg;
  unsigned IsZero;
};

static bool decodePredicate(uint32_t Word, Predicate &Pred, bool C674x) {
  const unsigned CReg = (Word >> 29) & 7;
  const unsigned Z = (Word >> 28) & 1;
  if (CReg == 0) {
    if (Z)
      return false;
    Pred = {false, 0, 0}; // Unconditional form.
    return true;
  }
  if (CReg > (C674x ? 6U : 5U))
    return false;
  static const unsigned PredicateRegisters[] = {
      TMS320::B0, TMS320::B1, TMS320::B2,
      TMS320::A1, TMS320::A2, TMS320::A0};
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
    PREDICATED(MVKH_S1, MVKH_S1_PRED);
    PREDICATED(MVKH_S2, MVKH_S2_PRED);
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
    PREDICATED(ADDSP_L1, ADDSP_L1_PRED);
    PREDICATED(ADDSP_L1X, ADDSP_L1X_PRED);
    PREDICATED(ADDSP_L2, ADDSP_L2_PRED);
    PREDICATED(ADDSP_L2X, ADDSP_L2X_PRED);
    PREDICATED(SUBSP_L1, SUBSP_L1_PRED);
    PREDICATED(SUBSP_L1X, SUBSP_L1X_PRED);
    PREDICATED(SUBSP_L2, SUBSP_L2_PRED);
    PREDICATED(SUBSP_L2X, SUBSP_L2X_PRED);
    PREDICATED(ADDDP_L1, ADDDP_L1_PRED);
    PREDICATED(ADDDP_L1X, ADDDP_L1X_PRED);
    PREDICATED(ADDDP_L2, ADDDP_L2_PRED);
    PREDICATED(ADDDP_L2X, ADDDP_L2X_PRED);
    PREDICATED(SUBDP_L1, SUBDP_L1_PRED);
    PREDICATED(SUBDP_L1X, SUBDP_L1X_PRED);
    PREDICATED(SUBDP_L2, SUBDP_L2_PRED);
    PREDICATED(SUBDP_L2X, SUBDP_L2X_PRED);
    PREDICATED(SUBDP_L1X_SRC1, SUBDP_L1X_SRC1_PRED);
    PREDICATED(SUBDP_L2X_SRC1, SUBDP_L2X_SRC1_PRED);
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
    PREDICATED(ABSSP_S1, ABSSP_S1_PRED);
    PREDICATED(ABSSP_S1X, ABSSP_S1X_PRED);
    PREDICATED(ABSSP_S2, ABSSP_S2_PRED);
    PREDICATED(ABSSP_S2X, ABSSP_S2X_PRED);
    PREDICATED(RCPSP_S1, RCPSP_S1_PRED);
    PREDICATED(RCPSP_S1X, RCPSP_S1X_PRED);
    PREDICATED(RCPSP_S2, RCPSP_S2_PRED);
    PREDICATED(RCPSP_S2X, RCPSP_S2X_PRED);
    PREDICATED(RSQRSP_S1, RSQRSP_S1_PRED);
    PREDICATED(RSQRSP_S1X, RSQRSP_S1X_PRED);
    PREDICATED(RSQRSP_S2, RSQRSP_S2_PRED);
    PREDICATED(RSQRSP_S2X, RSQRSP_S2X_PRED);
    PREDICATED(ABSDP_S1, ABSDP_S1_PRED);
    PREDICATED(ABSDP_S2, ABSDP_S2_PRED);
    PREDICATED(RCPDP_S1, RCPDP_S1_PRED);
    PREDICATED(RCPDP_S2, RCPDP_S2_PRED);
    PREDICATED(RSQRDP_S1, RSQRDP_S1_PRED);
    PREDICATED(RSQRDP_S2, RSQRDP_S2_PRED);
    PREDICATED(CLR_S1, CLR_S1_PRED);
    PREDICATED(CLR_S2, CLR_S2_PRED);
    PREDICATED(SET_S1, SET_S1_PRED);
    PREDICATED(SET_S2, SET_S2_PRED);
    PREDICATED(CLR_REG_S1, CLR_REG_S1_PRED);
    PREDICATED(CLR_REG_S1X, CLR_REG_S1X_PRED);
    PREDICATED(CLR_REG_S2, CLR_REG_S2_PRED);
    PREDICATED(CLR_REG_S2X, CLR_REG_S2X_PRED);
    PREDICATED(SET_REG_S1, SET_REG_S1_PRED);
    PREDICATED(SET_REG_S1X, SET_REG_S1X_PRED);
    PREDICATED(SET_REG_S2, SET_REG_S2_PRED);
    PREDICATED(SET_REG_S2X, SET_REG_S2X_PRED);
    PREDICATED(ADD2_S1, ADD2_S1_PRED);
    PREDICATED(ADD2_S1X, ADD2_S1X_PRED);
    PREDICATED(ADD2_S2, ADD2_S2_PRED);
    PREDICATED(ADD2_S2X, ADD2_S2X_PRED);
    PREDICATED(SUB2_S1, SUB2_S1_PRED);
    PREDICATED(SUB2_S1X, SUB2_S1X_PRED);
    PREDICATED(SUB2_S2, SUB2_S2_PRED);
    PREDICATED(SUB2_S2X, SUB2_S2X_PRED);
    PREDICATED(ADD_S1, ADD_S1_PRED);
    PREDICATED(ADD_S1X, ADD_S1X_PRED);
    PREDICATED(ADD_S2, ADD_S2_PRED);
    PREDICATED(ADD_S2X, ADD_S2X_PRED);
    PREDICATED(SUB_S1, SUB_S1_PRED);
    PREDICATED(SUB_S1X, SUB_S1X_PRED);
    PREDICATED(SUB_S2, SUB_S2_PRED);
    PREDICATED(SUB_S2X, SUB_S2X_PRED);
    PREDICATED(AND_S1, AND_S1_PRED);
    PREDICATED(AND_S1X, AND_S1X_PRED);
    PREDICATED(AND_S2, AND_S2_PRED);
    PREDICATED(AND_S2X, AND_S2X_PRED);
    PREDICATED(OR_S1, OR_S1_PRED);
    PREDICATED(OR_S1X, OR_S1X_PRED);
    PREDICATED(OR_S2, OR_S2_PRED);
    PREDICATED(OR_S2X, OR_S2X_PRED);
    PREDICATED(XOR_S1, XOR_S1_PRED);
    PREDICATED(XOR_S1X, XOR_S1X_PRED);
    PREDICATED(XOR_S2, XOR_S2_PRED);
    PREDICATED(XOR_S2X, XOR_S2X_PRED);
    PREDICATED(ADD_IMM_S1, ADD_IMM_S1_PRED);
    PREDICATED(ADD_IMM_S1X, ADD_IMM_S1X_PRED);
    PREDICATED(ADD_IMM_S2, ADD_IMM_S2_PRED);
    PREDICATED(ADD_IMM_S2X, ADD_IMM_S2X_PRED);
    PREDICATED(SUB_IMM_S1, SUB_IMM_S1_PRED);
    PREDICATED(SUB_IMM_S1X, SUB_IMM_S1X_PRED);
    PREDICATED(SUB_IMM_S2, SUB_IMM_S2_PRED);
    PREDICATED(SUB_IMM_S2X, SUB_IMM_S2X_PRED);
    PREDICATED(AND_IMM_S1, AND_IMM_S1_PRED);
    PREDICATED(AND_IMM_S1X, AND_IMM_S1X_PRED);
    PREDICATED(AND_IMM_S2, AND_IMM_S2_PRED);
    PREDICATED(AND_IMM_S2X, AND_IMM_S2X_PRED);
    PREDICATED(OR_IMM_S1, OR_IMM_S1_PRED);
    PREDICATED(OR_IMM_S1X, OR_IMM_S1X_PRED);
    PREDICATED(OR_IMM_S2, OR_IMM_S2_PRED);
    PREDICATED(OR_IMM_S2X, OR_IMM_S2X_PRED);
    PREDICATED(XOR_IMM_S1, XOR_IMM_S1_PRED);
    PREDICATED(XOR_IMM_S1X, XOR_IMM_S1X_PRED);
    PREDICATED(XOR_IMM_S2, XOR_IMM_S2_PRED);
    PREDICATED(XOR_IMM_S2X, XOR_IMM_S2X_PRED);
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
    PREDICATED(INTSP_L1, INTSP_L1_PRED);
    PREDICATED(INTSP_L1X, INTSP_L1X_PRED);
    PREDICATED(INTSP_L2, INTSP_L2_PRED);
    PREDICATED(INTSP_L2X, INTSP_L2X_PRED);
    PREDICATED(SPINT_L1, SPINT_L1_PRED);
    PREDICATED(SPINT_L1X, SPINT_L1X_PRED);
    PREDICATED(SPINT_L2, SPINT_L2_PRED);
    PREDICATED(SPINT_L2X, SPINT_L2X_PRED);
    PREDICATED(MV_L1, MV_L1_PRED);
    PREDICATED(MV_L1X, MV_L1X_PRED);
    PREDICATED(MV_L2, MV_L2_PRED);
    PREDICATED(MV_L2X, MV_L2X_PRED);
    PREDICATED(B_S2, B_S2_PRED);
    PREDICATED(B_S2X, B_S2X_PRED);
    PREDICATED(B_IRP, B_IRP_PRED);
    PREDICATED(B_NRP, B_NRP_PRED);
    PREDICATED(MPY_M1, MPY_M1_PRED);
    PREDICATED(MPY_M1X, MPY_M1X_PRED);
    PREDICATED(MPY_M2, MPY_M2_PRED);
    PREDICATED(MPY_M2X, MPY_M2X_PRED);
    PREDICATED(MPYH_M1, MPYH_M1_PRED);
    PREDICATED(MPYH_M1X, MPYH_M1X_PRED);
    PREDICATED(MPYH_M2, MPYH_M2_PRED);
    PREDICATED(MPYH_M2X, MPYH_M2X_PRED);
    PREDICATED(MPYHU_M1, MPYHU_M1_PRED);
    PREDICATED(MPYHU_M1X, MPYHU_M1X_PRED);
    PREDICATED(MPYHU_M2, MPYHU_M2_PRED);
    PREDICATED(MPYHU_M2X, MPYHU_M2X_PRED);
    PREDICATED(MPYU_M1, MPYU_M1_PRED);
    PREDICATED(MPYU_M1X, MPYU_M1X_PRED);
    PREDICATED(MPYU_M2, MPYU_M2_PRED);
    PREDICATED(MPYU_M2X, MPYU_M2X_PRED);
    PREDICATED(MPYSU_M1, MPYSU_M1_PRED);
    PREDICATED(MPYSU_M1X, MPYSU_M1X_PRED);
    PREDICATED(MPYSU_M2, MPYSU_M2_PRED);
    PREDICATED(MPYSU_M2X, MPYSU_M2X_PRED);
    PREDICATED(MPYUS_M1, MPYUS_M1_PRED);
    PREDICATED(MPYUS_M1X, MPYUS_M1X_PRED);
    PREDICATED(MPYUS_M2, MPYUS_M2_PRED);
    PREDICATED(MPYUS_M2X, MPYUS_M2X_PRED);
    PREDICATED(SMPY_M1, SMPY_M1_PRED);
    PREDICATED(SMPY_M1X, SMPY_M1X_PRED);
    PREDICATED(SMPY_M2, SMPY_M2_PRED);
    PREDICATED(SMPY_M2X, SMPY_M2X_PRED);
    PREDICATED(MPYLH_M1, MPYLH_M1_PRED);
    PREDICATED(MPYLH_M1X, MPYLH_M1X_PRED);
    PREDICATED(MPYLH_M2, MPYLH_M2_PRED);
    PREDICATED(MPYLH_M2X, MPYLH_M2X_PRED);
    PREDICATED(MPYHL_M1, MPYHL_M1_PRED);
    PREDICATED(MPYHL_M1X, MPYHL_M1X_PRED);
    PREDICATED(MPYHL_M2, MPYHL_M2_PRED);
    PREDICATED(MPYHL_M2X, MPYHL_M2X_PRED);
    PREDICATED(MPYHLU_M1, MPYHLU_M1_PRED);
    PREDICATED(MPYHLU_M1X, MPYHLU_M1X_PRED);
    PREDICATED(MPYHLU_M2, MPYHLU_M2_PRED);
    PREDICATED(MPYHLU_M2X, MPYHLU_M2X_PRED);
    PREDICATED(MPYHSLU_M1, MPYHSLU_M1_PRED);
    PREDICATED(MPYHSLU_M1X, MPYHSLU_M1X_PRED);
    PREDICATED(MPYHSLU_M2, MPYHSLU_M2_PRED);
    PREDICATED(MPYHSLU_M2X, MPYHSLU_M2X_PRED);
    PREDICATED(MPYHSU_M1, MPYHSU_M1_PRED);
    PREDICATED(MPYHSU_M1X, MPYHSU_M1X_PRED);
    PREDICATED(MPYHSU_M2, MPYHSU_M2_PRED);
    PREDICATED(MPYHSU_M2X, MPYHSU_M2X_PRED);
    PREDICATED(MPYHULS_M1, MPYHULS_M1_PRED);
    PREDICATED(MPYHULS_M1X, MPYHULS_M1X_PRED);
    PREDICATED(MPYHULS_M2, MPYHULS_M2_PRED);
    PREDICATED(MPYHULS_M2X, MPYHULS_M2X_PRED);
    PREDICATED(MPYHUS_M1, MPYHUS_M1_PRED);
    PREDICATED(MPYHUS_M1X, MPYHUS_M1X_PRED);
    PREDICATED(MPYHUS_M2, MPYHUS_M2_PRED);
    PREDICATED(MPYHUS_M2X, MPYHUS_M2X_PRED);
    PREDICATED(MPYLHU_M1, MPYLHU_M1_PRED);
    PREDICATED(MPYLHU_M1X, MPYLHU_M1X_PRED);
    PREDICATED(MPYLHU_M2, MPYLHU_M2_PRED);
    PREDICATED(MPYLHU_M2X, MPYLHU_M2X_PRED);
    PREDICATED(MPYLSHU_M1, MPYLSHU_M1_PRED);
    PREDICATED(MPYLSHU_M1X, MPYLSHU_M1X_PRED);
    PREDICATED(MPYLSHU_M2, MPYLSHU_M2_PRED);
    PREDICATED(MPYLSHU_M2X, MPYLSHU_M2X_PRED);
    PREDICATED(MPYLUHS_M1, MPYLUHS_M1_PRED);
    PREDICATED(MPYLUHS_M1X, MPYLUHS_M1X_PRED);
    PREDICATED(MPYLUHS_M2, MPYLUHS_M2_PRED);
    PREDICATED(MPYLUHS_M2X, MPYLUHS_M2X_PRED);
    PREDICATED(SMPYH_M1, SMPYH_M1_PRED);
    PREDICATED(SMPYH_M1X, SMPYH_M1X_PRED);
    PREDICATED(SMPYH_M2, SMPYH_M2_PRED);
    PREDICATED(SMPYH_M2X, SMPYH_M2X_PRED);
    PREDICATED(SMPYHL_M1, SMPYHL_M1_PRED);
    PREDICATED(SMPYHL_M1X, SMPYHL_M1X_PRED);
    PREDICATED(SMPYHL_M2, SMPYHL_M2_PRED);
    PREDICATED(SMPYHL_M2X, SMPYHL_M2X_PRED);
    PREDICATED(SMPYLH_M1, SMPYLH_M1_PRED);
    PREDICATED(SMPYLH_M1X, SMPYLH_M1X_PRED);
    PREDICATED(SMPYLH_M2, SMPYLH_M2_PRED);
    PREDICATED(SMPYLH_M2X, SMPYLH_M2X_PRED);
    PREDICATED(MPYI_M1, MPYI_M1_PRED);
    PREDICATED(MPYI_M1X, MPYI_M1X_PRED);
    PREDICATED(MPYI_M2, MPYI_M2_PRED);
    PREDICATED(MPYI_M2X, MPYI_M2X_PRED);
    PREDICATED(MPYID_M1, MPYID_M1_PRED);
    PREDICATED(MPYID_M1X, MPYID_M1X_PRED);
    PREDICATED(MPYID_M2, MPYID_M2_PRED);
    PREDICATED(MPYID_M2X, MPYID_M2X_PRED);
    PREDICATED(MPYSP_M1, MPYSP_M1_PRED);
    PREDICATED(MPYSP_M1X, MPYSP_M1X_PRED);
    PREDICATED(MPYSP_M2, MPYSP_M2_PRED);
    PREDICATED(MPYSP_M2X, MPYSP_M2X_PRED);
    PREDICATED(MPYSPDP_M1, MPYSPDP_M1_PRED);
    PREDICATED(MPYSPDP_M2, MPYSPDP_M2_PRED);
    PREDICATED(MPYSP2DP_M1, MPYSP2DP_M1_PRED);
    PREDICATED(MPYSP2DP_M2, MPYSP2DP_M2_PRED);
    PREDICATED(MPYDP_M1, MPYDP_M1_PRED);
    PREDICATED(MPYDP_M1X, MPYDP_M1X_PRED);
    PREDICATED(MPYDP_M2, MPYDP_M2_PRED);
    PREDICATED(MPYDP_M2X, MPYDP_M2X_PRED);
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
    PREDICATED(LDB_LONG_B14_T1, LDB_LONG_B14_T1_PRED);
    PREDICATED(LDB_LONG_B14_T2, LDB_LONG_B14_T2_PRED);
    PREDICATED(LDB_LONG_B15_T1, LDB_LONG_B15_T1_PRED);
    PREDICATED(LDB_LONG_B15_T2, LDB_LONG_B15_T2_PRED);
    PREDICATED(LDBU_LONG_B14_T1, LDBU_LONG_B14_T1_PRED);
    PREDICATED(LDBU_LONG_B14_T2, LDBU_LONG_B14_T2_PRED);
    PREDICATED(LDBU_LONG_B15_T1, LDBU_LONG_B15_T1_PRED);
    PREDICATED(LDBU_LONG_B15_T2, LDBU_LONG_B15_T2_PRED);
    PREDICATED(LDH_LONG_B14_T1, LDH_LONG_B14_T1_PRED);
    PREDICATED(LDH_LONG_B14_T2, LDH_LONG_B14_T2_PRED);
    PREDICATED(LDH_LONG_B15_T1, LDH_LONG_B15_T1_PRED);
    PREDICATED(LDH_LONG_B15_T2, LDH_LONG_B15_T2_PRED);
    PREDICATED(LDHU_LONG_B14_T1, LDHU_LONG_B14_T1_PRED);
    PREDICATED(LDHU_LONG_B14_T2, LDHU_LONG_B14_T2_PRED);
    PREDICATED(LDHU_LONG_B15_T1, LDHU_LONG_B15_T1_PRED);
    PREDICATED(LDHU_LONG_B15_T2, LDHU_LONG_B15_T2_PRED);
    PREDICATED(LDW_LONG_B14_T1, LDW_LONG_B14_T1_PRED);
    PREDICATED(LDW_LONG_B14_T2, LDW_LONG_B14_T2_PRED);
    PREDICATED(LDW_LONG_B15_T1, LDW_LONG_B15_T1_PRED);
    PREDICATED(LDW_LONG_B15_T2, LDW_LONG_B15_T2_PRED);
    PREDICATED(STB_LONG_B14_T1, STB_LONG_B14_T1_PRED);
    PREDICATED(STB_LONG_B14_T2, STB_LONG_B14_T2_PRED);
    PREDICATED(STB_LONG_B15_T1, STB_LONG_B15_T1_PRED);
    PREDICATED(STB_LONG_B15_T2, STB_LONG_B15_T2_PRED);
    PREDICATED(STH_LONG_B14_T1, STH_LONG_B14_T1_PRED);
    PREDICATED(STH_LONG_B14_T2, STH_LONG_B14_T2_PRED);
    PREDICATED(STH_LONG_B15_T1, STH_LONG_B15_T1_PRED);
    PREDICATED(STH_LONG_B15_T2, STH_LONG_B15_T2_PRED);
    PREDICATED(STW_LONG_B14_T1, STW_LONG_B14_T1_PRED);
    PREDICATED(STW_LONG_B14_T2, STW_LONG_B14_T2_PRED);
    PREDICATED(STW_LONG_B15_T1, STW_LONG_B15_T1_PRED);
    PREDICATED(STW_LONG_B15_T2, STW_LONG_B15_T2_PRED);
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

struct ExtraDecodeEntry {
  unsigned Opcode;
  uint32_t Mask, Value;
  bool Predicated, SideB;
  uint8_t DstKind, Src1Kind, Src2Kind, Src1Shift, Src2Shift;
  bool Src1Cross, Src2Cross;
};

#define GET_C6ExtraDecodeTable_IMPL
struct MemoryDecodeEntry {
  unsigned Opcode;
  uint32_t Mask, Value;
  bool Predicated, SideB, DataSideB, IsLoad, IsPair, UpdatesBase, RegisterOffset;
};
#define GET_C6MemoryDecodeTable_IMPL
namespace {
using namespace llvm::TMS320;
#include "TMS320GenDecodeInfo.inc"
}

// Kinds are declared beside the instruction operands in TMS320InstrFormats.td.
static bool addExtraOperand(MCInst &Inst, unsigned Kind, unsigned Field,
                            bool SideB) {
  switch (Kind) {
  case 0:
    return true;
  case 1:
    Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, Field)));
    return true;
  case 2:
  case 3: {
    if ((Field & 1) != (Kind == 3))
      return false;
    unsigned Reg = decodeRegisterPair(SideB, Field & ~1U);
    if (!Reg)
      return false;
    Inst.addOperand(MCOperand::createReg(Reg));
    return true;
  }
  case 4:
    Inst.addOperand(MCOperand::createImm(SignExtend64<5>(Field)));
    return true;
  case 6:
    if (Field >= 16)
      return false;
    [[fallthrough]];
  case 5:
    Inst.addOperand(MCOperand::createImm(Field));
    return true;
  default:
    llvm_unreachable("unknown C67x+ operand kind");
  }
}

static bool decodeExtraInstruction(MCInst &Inst, uint32_t Word, bool C674x) {
  Predicate Pred;
  if (!decodePredicate(Word, Pred, C674x))
    return false;

  // Preserve the existing canonical MV/NEG/NOT opcodes for their aliases.
  const unsigned LOp = (Word >> 5) & 0x7F;
  const unsigned Src1 = (Word >> 13) & 31;
  if ((Word & 0x1C) == 0x18 &&
      ((LOp == 2 && Src1 == 0) || (LOp == 6 && Src1 == 0) ||
       (LOp == 0x6E && Src1 == 31)))
    return false;
  if ((Word & 0x1FFC) == 0x940 && Src1 == 0)
    return false;

  for (const auto &Entry : C6ExtraDecodeTable) {
    if ((Word & Entry.Mask) != Entry.Value || Entry.Predicated != Pred.Enabled)
      continue;
    MCInst Decoded;
    if (Entry.Src1Kind == 3 && Src1 != (((Word >> 18) & 31) & ~1U))
      return false;
    Decoded.setOpcode(Entry.Opcode);
    if (!addExtraOperand(Decoded, Entry.DstKind, (Word >> 23) & 31, Entry.SideB))
      return false;
    if (Pred.Enabled) {
      Decoded.addOperand(MCOperand::createReg(Pred.Reg));
      Decoded.addOperand(MCOperand::createImm(Pred.IsZero));
    }
    if (!addExtraOperand(Decoded, Entry.Src1Kind,
                         (Word >> Entry.Src1Shift) & 31,
                         Entry.SideB ^ Entry.Src1Cross) ||
        !addExtraOperand(Decoded, Entry.Src2Kind,
                         (Word >> Entry.Src2Shift) & 31,
                         Entry.SideB ^ Entry.Src2Cross))
      return false;
    Decoded.addOperand(MCOperand::createImm(Word & 1));
    Inst = Decoded;
    return true;
  }
  return false;
}

static bool decodeExtraMemory(MCInst &Inst, uint32_t Word, bool C674x) {
  Predicate Pred;
  if (!decodePredicate(Word, Pred, C674x))
    return false;
  unsigned Mode = (Word >> 9) & 15;
  bool Side = (Word >> 7) & 1, DataSide = (Word >> 1) & 1;
  // Keep the established same-file opcode names.
  unsigned Op = (Word >> 4) & 7;
  if (Side == DataSide && !(Word & 0x100) &&
      (Mode == 1 || Mode == 5 || (Op >= 6 && Mode >= 8)))
    return false;
  for (const auto &E : C6MemoryDecodeTable) {
    if ((Word & E.Mask) != E.Value || E.Predicated != Pred.Enabled)
      continue;
    unsigned Data = E.IsPair ? decodeRegisterPair(DataSide, (Word >> 23) & 31)
                             : decodeRegister(DataSide, (Word >> 23) & 31);
    if (!Data)
      return false;
    unsigned Base = decodeRegister(Side, (Word >> 18) & 31);
    Inst.setOpcode(E.Opcode);
    if (E.IsLoad)
      Inst.addOperand(MCOperand::createReg(Data));
    if (E.UpdatesBase)
      Inst.addOperand(MCOperand::createReg(Base));
    if (Pred.Enabled) {
      Inst.addOperand(MCOperand::createReg(Pred.Reg));
      Inst.addOperand(MCOperand::createImm(Pred.IsZero));
    }
    if (!E.IsLoad)
      Inst.addOperand(MCOperand::createReg(Data));
    Inst.addOperand(MCOperand::createReg(Base));
    unsigned Offset = (Word >> 13) & 31;
    Inst.addOperand(E.RegisterOffset
                        ? MCOperand::createReg(decodeRegister(Side, Offset))
                        : MCOperand::createImm(Offset));
    Inst.addOperand(MCOperand::createImm(Word & 1));
    return true;
  }
  return false;
}

static bool decodeControlMove(MCInst &Inst, uint32_t Word, bool C674x) {
  bool Write = (Word & 0x3EFFE) == 0x3A2;
  if (!Write && (Word & 0x3FFFE) != 0x3E2)
    return false;
  Predicate Pred;
  if (!decodePredicate(Word, Pred, C674x))
    return false;
  unsigned Field = (Word >> (Write ? 23 : 18)) & 31;
  unsigned Control = 0;
  switch (Field) {
  case 0: Control = TMS320::AMR; break;
  case 1: Control = TMS320::CSR; break;
  case 2: Control = Write ? TMS320::ISR : TMS320::IFR; break;
  case 3: if (Write) Control = TMS320::ICR; break;
  case 4: Control = TMS320::IER; break;
  case 5: Control = TMS320::ISTP; break;
  case 6: Control = TMS320::IRP; break;
  case 7: Control = TMS320::NRP; break;
  case 16: if (!Write) Control = TMS320::PCE1; break;
  case 18: Control = TMS320::FADCR; break;
  case 19: Control = TMS320::FAUCR; break;
  case 20: Control = TMS320::FMCR; break;
  }
  if (!Control)
    return false;
  bool Cross = Write && (Word & 0x1000);
  unsigned Reg = decodeRegister(!Cross, (Word >> (Write ? 18 : 23)) & 31);
  Inst.setOpcode(Write ? (Pred.Enabled ? TMS320::MVC_WRITE_S2_PRED : TMS320::MVC_WRITE_S2)
                       : (Pred.Enabled ? TMS320::MVC_READ_S2_PRED : TMS320::MVC_READ_S2));
  if (Cross)
    Inst.setOpcode(Pred.Enabled ? TMS320::MVC_WRITE_S2X_PRED : TMS320::MVC_WRITE_S2X);
  Inst.addOperand(MCOperand::createReg(Write ? Control : Reg));
  if (Pred.Enabled) {
    Inst.addOperand(MCOperand::createReg(Pred.Reg));
    Inst.addOperand(MCOperand::createImm(Pred.IsZero));
  }
  Inst.addOperand(MCOperand::createReg(Write ? Reg : Control));
  Inst.addOperand(MCOperand::createImm(Word & 1));
  return true;
}

class TMS320Disassembler final : public MCDisassembler {
public:
  using DecodeStatus = MCDisassembler::DecodeStatus;
  TMS320Disassembler(const MCSubtargetInfo &STI, MCContext &Ctx)
      : MCDisassembler(STI, Ctx) {}

  DecodeStatus getInstruction(MCInst &Inst, uint64_t &Size,
                              ArrayRef<uint8_t> Bytes, uint64_t Address,
                              raw_ostream &Comments) const override {
    Inst.clear();
    Size = 0;
    if (Bytes.size() < 4)
      return Fail;
    Size = 4;
    const bool C674x = STI.getFeatureBits()[TMS320::FeatureC674x];
    if (C674x) {
      if (Address & 3)
        return Fail;
      // SPRUFE8B §3.10.2: inspect the enclosing packet's last word before
      // interpreting any instruction. A caller may supply a section suffix;
      // never read outside it, or guess from a plausible 32-bit opcode.
      unsigned HeaderOffset = 28 - (Address & 31);
      if (Bytes.size() >= HeaderOffset + 4) {
        if ((support::endian::read32le(Bytes.data() + HeaderOffset) >> 28) == 14) {
          Comments << "C674x compact header-based packets are unsupported";
          return Fail;
        }
      } else if (!STI.getFeatureBits()[TMS320::FeatureNoCompact]) {
        Comments << "C674x fetch-packet context unavailable; use +no-compact "
                    "only for independently verified non-header input";
        return Fail;
      }
    }
    const uint32_t Word = support::endian::read32le(Bytes.data());
    // SPRUFE8B §3.12 BNOP: displacement scst12/ucst3 and register/ucst3.
    const bool BNOPDisp = (Word & 0x1FFC) == 0x120;
    const bool BNOPReg = (Word & 0x0F830FFE) == 0x00800362;
    if (BNOPDisp || BNOPReg) {
      Predicate Pred;
      if (!C674x || !decodePredicate(Word, Pred, true))
        return Fail;
      bool SideB = Word & 2, Cross = Word & 0x1000;
      unsigned Opcode;
      if (BNOPDisp) {
        static const unsigned Opcodes[2][2] = {
            {TMS320::BNOP_S1_DISP, TMS320::BNOP_S1_DISP_PRED},
            {TMS320::BNOP_S2_DISP, TMS320::BNOP_S2_DISP_PRED}};
        Opcode = Opcodes[SideB][Pred.Enabled];
      } else {
        Opcode = Cross ? (Pred.Enabled ? TMS320::BNOP_S2X_PRED : TMS320::BNOP_S2X)
                       : (Pred.Enabled ? TMS320::BNOP_S2_PRED : TMS320::BNOP_S2);
      }
      Inst.setOpcode(Opcode);
      if (Pred.Enabled) {
        Inst.addOperand(MCOperand::createReg(Pred.Reg));
        Inst.addOperand(MCOperand::createImm(Pred.IsZero));
      }
      Inst.addOperand(
          BNOPDisp
              ? MCOperand::createImm(SignExtend64<12>((Word >> 16) & 0xFFF))
              : MCOperand::createReg(decodeRegister(!Cross, (Word >> 18) & 31)));
      Inst.addOperand(MCOperand::createImm((Word >> 13) & 7));
      Inst.addOperand(MCOperand::createImm(Word & 1));
      Inst.addOperand(MCOperand::createImm(5));
      return Success;
    }
    if (decodeExtraInstruction(Inst, Word, C674x) ||
        decodeExtraMemory(Inst, Word, C674x) ||
        decodeControlMove(Inst, Word, C674x))
      return Success;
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
    if ((Word & 0x7C) == 0x28) {
      Predicate Pred;
      if (!decodePredicate(Word, Pred, C674x))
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
    if ((Word & 0x7C) == 0x50) {
      Predicate Pred;
      if (!decodePredicate(Word, Pred, C674x))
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

    // MVKH and MVKLH share one encoding; decode their canonical machine
    // instruction as MVKH, retaining the destination's tied input.
    if ((Word & 0x7C) == 0x68) {
      Predicate Pred;
      if (!decodePredicate(Word, Pred, C674x))
        return Fail;
      const bool SideB = (Word >> 1) & 1;
      const unsigned Dst = (Word >> 23) & 0x1F;
      unsigned Opcode = SideB ? TMS320::MVKH_S2 : TMS320::MVKH_S1;
      if (Pred.Enabled)
        Opcode = getPredicatedOpcode(Opcode);
      Inst.setOpcode(Opcode);
      Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, Dst)));
      if (Pred.Enabled) {
        Inst.addOperand(MCOperand::createReg(Pred.Reg));
        Inst.addOperand(MCOperand::createImm(Pred.IsZero));
      }
      Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, Dst)));
      Inst.addOperand(MCOperand::createImm((Word >> 7) & 0xFFFF));
      Inst.addOperand(MCOperand::createImm(Word & 1));
      return Success;
    }

    // Basic .D-unit integer ADD/SUB/MV register forms.
    if ((Word & 0x7C) == 0x40) {
      Predicate Pred;
      if (!decodePredicate(Word, Pred, C674x))
        return Fail;
      const bool SideB = (Word >> 1) & 1;
      const unsigned Dst = (Word >> 23) & 0x1F;
      const unsigned Src1 = (Word >> 18) & 0x1F;
      const unsigned Src2 = (Word >> 13) & 0x1F;
      const unsigned Opfield = (Word >> 7) & 0x3F;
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

    // C67x+ single-precision multiplications that produce a double pair.
    if ((Word & 0x3C) == 0x30 && ((Word >> 11) & 1) == 0) {
      const unsigned MOpcode = (Word >> 6) & 0x1F;
      if (MOpcode == 0b10110 || MOpcode == 0b10111) {
        Predicate Pred;
        if (!decodePredicate(Word, Pred, C674x))
          return Fail;
        const bool SideB = (Word >> 1) & 1;
        const bool Cross = (Word >> 12) & 1;
        const unsigned Dst = (Word >> 23) & 0x1F;
        const unsigned Src2 = (Word >> 18) & 0x1F;
        const unsigned Src1 = (Word >> 13) & 0x1F;
        const bool Source2IsPair = MOpcode == 0b10110;
        if ((Dst & 1) || (Source2IsPair && (Src2 & 1)) || Cross)
          return Fail;
        unsigned Opcode;
        if (MOpcode == 0b10110)
          Opcode = SideB ? TMS320::MPYSPDP_M2 : TMS320::MPYSPDP_M1;
        else
          Opcode = SideB ? TMS320::MPYSP2DP_M2 : TMS320::MPYSP2DP_M1;
        if (Pred.Enabled)
          Opcode = getPredicatedOpcode(Opcode);
        Inst.setOpcode(Opcode);
        Inst.addOperand(MCOperand::createReg(decodeRegisterPair(SideB, Dst)));
        if (Pred.Enabled) {
          Inst.addOperand(MCOperand::createReg(Pred.Reg));
          Inst.addOperand(MCOperand::createImm(Pred.IsZero));
        }
        Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, Src1)));
        Inst.addOperand(Source2IsPair
                            ? MCOperand::createReg(decodeRegisterPair(SideB, Src2))
                            : MCOperand::createReg(decodeRegister(SideB, Src2)));
        Inst.addOperand(MCOperand::createImm(Word & 1));
        return Success;
      }
    }

    // Basic register/register .M-unit 16x16 multiply operations.
    if ((Word & 0x3C) == 0) {
      const unsigned MOpcode = (Word >> 7) & 0x1F;
      if (MOpcode == 0b11001 || MOpcode == 0b00001 ||
          MOpcode == 0b00111 || MOpcode == 0b11111 ||
          MOpcode == 0b11011 || MOpcode == 0b11101 ||
          MOpcode == 0b11010 || MOpcode == 0b10001 ||
          MOpcode == 0b01001 || MOpcode == 0b01111 ||
          MOpcode == 0b01011 || MOpcode == 0b00011 ||
          MOpcode == 0b01101 || MOpcode == 0b00101 ||
          MOpcode == 0b10111 || MOpcode == 0b10011 ||
          MOpcode == 0b10101 || MOpcode == 0b00010 ||
          MOpcode == 0b01010 || MOpcode == 0b10010 ||
          MOpcode == 0b00100 || MOpcode == 0b01000 || MOpcode == 0b01110 ||
          MOpcode == 0b11100) {
        Predicate Pred;
        if (!decodePredicate(Word, Pred, C674x))
          return Fail;
        const bool SideB = (Word >> 1) & 1;
        const bool Cross = (Word >> 12) & 1;
        const unsigned Dst = (Word >> 23) & 0x1F;
        const unsigned Src2 = (Word >> 18) & 0x1F;
        const unsigned Src1 = (Word >> 13) & 0x1F;
        const bool LongResult = MOpcode == 0b01000;
        const bool DoubleOperands = MOpcode == 0b01110;
        if (((LongResult || DoubleOperands) && (Dst & 1)) ||
            (DoubleOperands && ((Src1 & 1) || (Src2 & 1))))
          return Fail;
        unsigned Opcode;
#define SELECT_M(OP, MN)                                                       \
  case OP:                                                                     \
    Opcode = SideB ? (Cross ? TMS320::MN##_M2X : TMS320::MN##_M2)             \
                   : (Cross ? TMS320::MN##_M1X : TMS320::MN##_M1);            \
    break
        switch (MOpcode) {
          SELECT_M(0b11001, MPY);
          SELECT_M(0b00001, MPYH);
          SELECT_M(0b00111, MPYHU);
          SELECT_M(0b11111, MPYU);
          SELECT_M(0b11011, MPYSU);
          SELECT_M(0b11101, MPYUS);
          SELECT_M(0b11010, SMPY);
          SELECT_M(0b10001, MPYLH);
          SELECT_M(0b01001, MPYHL);
          SELECT_M(0b01111, MPYHLU);
          SELECT_M(0b01011, MPYHSLU);
          SELECT_M(0b00011, MPYHSU);
          SELECT_M(0b01101, MPYHULS);
          SELECT_M(0b00101, MPYHUS);
          SELECT_M(0b10111, MPYLHU);
          SELECT_M(0b10011, MPYLSHU);
          SELECT_M(0b10101, MPYLUHS);
          SELECT_M(0b00010, SMPYH);
          SELECT_M(0b01010, SMPYHL);
          SELECT_M(0b10010, SMPYLH);
          SELECT_M(0b11100, MPYSP);
        default:
          if (MOpcode == 0b00100)
            Opcode = SideB ? (Cross ? TMS320::MPYI_M2X : TMS320::MPYI_M2)
                           : (Cross ? TMS320::MPYI_M1X : TMS320::MPYI_M1);
          else if (MOpcode == 0b01000)
            Opcode = SideB ? (Cross ? TMS320::MPYID_M2X : TMS320::MPYID_M2)
                           : (Cross ? TMS320::MPYID_M1X : TMS320::MPYID_M1);
          else if (MOpcode == 0b01110)
            Opcode = SideB ? (Cross ? TMS320::MPYDP_M2X : TMS320::MPYDP_M2)
                           : (Cross ? TMS320::MPYDP_M1X : TMS320::MPYDP_M1);
          else
            return Fail;
        }
#undef SELECT_M
        if (Pred.Enabled)
          Opcode = getPredicatedOpcode(Opcode);
        Inst.setOpcode(Opcode);
        Inst.addOperand((LongResult || DoubleOperands)
                            ? MCOperand::createReg(decodeRegisterPair(SideB, Dst))
                            : MCOperand::createReg(decodeRegister(SideB, Dst)));
        if (Pred.Enabled) {
          Inst.addOperand(MCOperand::createReg(Pred.Reg));
          Inst.addOperand(MCOperand::createImm(Pred.IsZero));
        }
        if (DoubleOperands) {
          Inst.addOperand(MCOperand::createReg(decodeRegisterPair(SideB, Src1)));
          Inst.addOperand(MCOperand::createReg(
              decodeRegisterPair(SideB ^ Cross, Src2)));
          Inst.addOperand(MCOperand::createImm(Word & 1));
          return Success;
        }
        Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, Src1)));
        Inst.addOperand(MCOperand::createReg(decodeRegister(SideB ^ Cross, Src2)));
        Inst.addOperand(MCOperand::createImm(Word & 1));
        return Success;
      }
    }

    // Register-count .S-unit shifts. Immediate shift counts use separate
    // opfields and are added in the same decoder family separately.
    const unsigned SShiftOpcode = (Word >> 6) & 0x3F;
    if ((Word & 0x3C) == 0x20 &&
        (SShiftOpcode == 0b110011 || SShiftOpcode == 0b110111 ||
         SShiftOpcode == 0b100111 || SShiftOpcode == 0b110010 ||
         SShiftOpcode == 0b110110 || SShiftOpcode == 0b100110 ||
         SShiftOpcode == 0b000001 ||
         SShiftOpcode == 0b010001 || SShiftOpcode == 0b000111 ||
         SShiftOpcode == 0b010111 || SShiftOpcode == 0b011111 ||
         SShiftOpcode == 0b011011 || SShiftOpcode == 0b001011 ||
         SShiftOpcode == 0b000110 || SShiftOpcode == 0b010110 ||
         SShiftOpcode == 0b011110 || SShiftOpcode == 0b011010 ||
         SShiftOpcode == 0b001010 || SShiftOpcode == 0b111100 ||
         SShiftOpcode == 0b111101 || SShiftOpcode == 0b111110 ||
         SShiftOpcode == 0b111111 || SShiftOpcode == 0b111011 ||
         SShiftOpcode == 0b101100 || SShiftOpcode == 0b101101 ||
         SShiftOpcode == 0b101110)) {
      Predicate Pred;
      if (!decodePredicate(Word, Pred, C674x))
        return Fail;
      const bool SideB = (Word >> 1) & 1;
      const bool Cross = (Word >> 12) & 1;
      const unsigned Dst = (Word >> 23) & 0x1F;
      const unsigned Src2 = (Word >> 18) & 0x1F;
      const unsigned Src1 = (Word >> 13) & 0x1F;
      const bool ImmediateShift = SShiftOpcode == 0b110010 ||
                                  SShiftOpcode == 0b110110 ||
                                  SShiftOpcode == 0b100110;
      const bool SBinary = SShiftOpcode == 0b000001 ||
                           SShiftOpcode == 0b010001 ||
                           SShiftOpcode == 0b000111 ||
                           SShiftOpcode == 0b010111 ||
                           SShiftOpcode == 0b011111 ||
                           SShiftOpcode == 0b011011 ||
                           SShiftOpcode == 0b001011;
      const bool SBinaryImm = SShiftOpcode == 0b000110 ||
                              SShiftOpcode == 0b010110 ||
                              SShiftOpcode == 0b011110 ||
                              SShiftOpcode == 0b011010 ||
                              SShiftOpcode == 0b001010;
      const bool SUnary = SShiftOpcode == 0b111100 ||
                          SShiftOpcode == 0b111101 ||
                          SShiftOpcode == 0b111110;
      const bool SUnaryPair = SShiftOpcode == 0b101100 ||
                              SShiftOpcode == 0b101101 ||
                              SShiftOpcode == 0b101110;
      const bool SBitfieldReg = SShiftOpcode == 0b111111 ||
                                SShiftOpcode == 0b111011;
      // These unary DP instructions encode the high (odd) source register.
      if (SUnaryPair && (Cross || Src1 != 0 || (Dst & 1) || !(Src2 & 1)))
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
      case 0b000111:
        Opcode = SideB ? (Cross ? TMS320::ADD_S2X : TMS320::ADD_S2)
                       : (Cross ? TMS320::ADD_S1X : TMS320::ADD_S1);
        break;
      case 0b010111:
        Opcode = SideB ? (Cross ? TMS320::SUB_S2X : TMS320::SUB_S2)
                       : (Cross ? TMS320::SUB_S1X : TMS320::SUB_S1);
        break;
      case 0b011111:
        Opcode = SideB ? (Cross ? TMS320::AND_S2X : TMS320::AND_S2)
                       : (Cross ? TMS320::AND_S1X : TMS320::AND_S1);
        break;
      case 0b011011:
        Opcode = SideB ? (Cross ? TMS320::OR_S2X : TMS320::OR_S2)
                       : (Cross ? TMS320::OR_S1X : TMS320::OR_S1);
        break;
      case 0b001011:
        Opcode = SideB ? (Cross ? TMS320::XOR_S2X : TMS320::XOR_S2)
                       : (Cross ? TMS320::XOR_S1X : TMS320::XOR_S1);
        break;
      case 0b000110:
        Opcode = SideB ? (Cross ? TMS320::ADD_IMM_S2X : TMS320::ADD_IMM_S2)
                       : (Cross ? TMS320::ADD_IMM_S1X : TMS320::ADD_IMM_S1);
        break;
      case 0b010110:
        Opcode = SideB ? (Cross ? TMS320::SUB_IMM_S2X : TMS320::SUB_IMM_S2)
                       : (Cross ? TMS320::SUB_IMM_S1X : TMS320::SUB_IMM_S1);
        break;
      case 0b011110:
        Opcode = SideB ? (Cross ? TMS320::AND_IMM_S2X : TMS320::AND_IMM_S2)
                       : (Cross ? TMS320::AND_IMM_S1X : TMS320::AND_IMM_S1);
        break;
      case 0b011010:
        Opcode = SideB ? (Cross ? TMS320::OR_IMM_S2X : TMS320::OR_IMM_S2)
                       : (Cross ? TMS320::OR_IMM_S1X : TMS320::OR_IMM_S1);
        break;
      case 0b001010:
        Opcode = SideB ? (Cross ? TMS320::XOR_IMM_S2X : TMS320::XOR_IMM_S2)
                       : (Cross ? TMS320::XOR_IMM_S1X : TMS320::XOR_IMM_S1);
        break;
      case 0b111100:
        Opcode = SideB ? (Cross ? TMS320::ABSSP_S2X : TMS320::ABSSP_S2)
                       : (Cross ? TMS320::ABSSP_S1X : TMS320::ABSSP_S1);
        if (Src1 != 0)
          return Fail;
        break;
      case 0b111101:
        Opcode = SideB ? (Cross ? TMS320::RCPSP_S2X : TMS320::RCPSP_S2)
                       : (Cross ? TMS320::RCPSP_S1X : TMS320::RCPSP_S1);
        if (Src1 != 0)
          return Fail;
        break;
      case 0b111110:
        Opcode = SideB ? (Cross ? TMS320::RSQRSP_S2X : TMS320::RSQRSP_S2)
                       : (Cross ? TMS320::RSQRSP_S1X : TMS320::RSQRSP_S1);
        if (Src1 != 0)
          return Fail;
        break;
      case 0b101100:
        Opcode = SideB ? TMS320::ABSDP_S2 : TMS320::ABSDP_S1;
        break;
      case 0b101101:
        Opcode = SideB ? TMS320::RCPDP_S2 : TMS320::RCPDP_S1;
        break;
      case 0b101110:
        Opcode = SideB ? TMS320::RSQRDP_S2 : TMS320::RSQRDP_S1;
        break;
      case 0b111111:
        Opcode = SideB ? (Cross ? TMS320::CLR_REG_S2X : TMS320::CLR_REG_S2)
                       : (Cross ? TMS320::CLR_REG_S1X : TMS320::CLR_REG_S1);
        break;
      case 0b111011:
        Opcode = SideB ? (Cross ? TMS320::SET_REG_S2X : TMS320::SET_REG_S2)
                       : (Cross ? TMS320::SET_REG_S1X : TMS320::SET_REG_S1);
        break;
      default:
        return Fail;
      }
      if (Pred.Enabled)
        Opcode = getPredicatedOpcode(Opcode);
      if (Opcode == ~0U)
        return Fail;
      Inst.setOpcode(Opcode);
      Inst.addOperand(SUnaryPair
                          ? MCOperand::createReg(decodeRegisterPair(SideB, Dst))
                          : MCOperand::createReg(decodeRegister(SideB, Dst)));
      if (Pred.Enabled) {
        Inst.addOperand(MCOperand::createReg(Pred.Reg));
        Inst.addOperand(MCOperand::createImm(Pred.IsZero));
      }
      if (SBinary) {
        Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, Src1)));
        Inst.addOperand(MCOperand::createReg(decodeRegister(SideB ^ Cross, Src2)));
      } else if (SBinaryImm) {
        Inst.addOperand(MCOperand::createImm(
            SignExtend64<5>(Src1)));
        Inst.addOperand(MCOperand::createReg(decodeRegister(SideB ^ Cross, Src2)));
      } else if (SUnaryPair) {
        Inst.addOperand(MCOperand::createReg(decodeRegisterPair(SideB, Src2 - 1)));
      } else if (SUnary) {
        Inst.addOperand(MCOperand::createReg(decodeRegister(SideB ^ Cross, Src2)));
      } else if (SBitfieldReg) {
        Inst.addOperand(MCOperand::createReg(decodeRegister(SideB ^ Cross, Src2)));
        Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, Src1)));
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

    // Constant-range bitfield operations: EXTU, EXT, SET, CLR.
    if ((Word & 0x3C) == 0x08) {
      Predicate Pred;
      if (!decodePredicate(Word, Pred, C674x))
        return Fail;
      const unsigned Operation = (Word >> 6) & 3;
      const bool SideB = (Word >> 1) & 1;
      const unsigned Dst = (Word >> 23) & 0x1F;
      const unsigned Src = (Word >> 18) & 0x1F;
      static const unsigned Opcodes[4][2][2] = {
          {{TMS320::EXTU_S1, TMS320::EXTU_S1_PRED},
           {TMS320::EXTU_S2, TMS320::EXTU_S2_PRED}},
          {{TMS320::EXT_S1, TMS320::EXT_S1_PRED},
           {TMS320::EXT_S2, TMS320::EXT_S2_PRED}},
          {{TMS320::SET_S1, TMS320::SET_S1_PRED},
           {TMS320::SET_S2, TMS320::SET_S2_PRED}},
          {{TMS320::CLR_S1, TMS320::CLR_S1_PRED},
           {TMS320::CLR_S2, TMS320::CLR_S2_PRED}},
      };
      unsigned Opcode = Opcodes[Operation][SideB][Pred.Enabled];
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
      if (!decodePredicate(Word, Pred, C674x))
        return Fail;
      const unsigned Dst = (Word >> 23) & 0x1F;
      const unsigned Src2 = (Word >> 18) & 0x1F;
      const unsigned Src1 = (Word >> 13) & 0x1F;
      const unsigned Opfield = (Word >> 5) & 0x7F;
      const bool LongResult = Opfield == 0b0101011 ||
                              Opfield == 0b0101111 ||
                              Opfield == 0b0111111;
      const bool LongPairResult = Opfield == 0b0011000 ||
                                  Opfield == 0b0011001 ||
                                  Opfield == 0b0011101;
      const bool LongInput = Opfield == 0b1000000;
      const bool SideB = (Word >> 1) & 1;
      const bool Cross = (Word >> 12) & 1;
      const bool Parallel = Word & 1;
      if (((LongResult || LongPairResult) && (Dst & 1)) ||
          (LongPairResult && ((Src1 & 1) || (Src2 & 1))) ||
          (LongInput && (Src2 & 1)) ||
          (Opfield == 0b0000110 && Src1 != 0) ||
          (Opfield == 0b0011010 && Src1 != 0) ||
          (Opfield == 0b1100011 && Src1 != 0) ||
          (Opfield == 0b1001010 && Src1 != 0) ||
          (Opfield == 0b0001010 && Src1 != 0) ||
          (Opfield == 0b1101110 && Src1 != 31) ||
          (LongInput && (Src1 != 0 || Cross)) ||
          (Opfield == 0b0111111 && !Cross) ||
          (Opfield == 0b0011101 && !Cross))
        return Fail;
      unsigned Opcode;
      bool CrossSrc1 = false;
      switch (Opfield) {
      case 0b0000110: // NEG .L
      case 0b1101110: // NOT .L
      case 0b0011010: // ABS .L
      case 0b1100011: // NORM .L
      case 0b1001010: // INTSP .L
      case 0b0001010: // SPINT .L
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
        else if (Opfield == 0b1001010)
          Opcode = SideB ? (Cross ? TMS320::INTSP_L2X : TMS320::INTSP_L2)
                         : (Cross ? TMS320::INTSP_L1X : TMS320::INTSP_L1);
        else if (Opfield == 0b0001010)
          Opcode = SideB ? (Cross ? TMS320::SPINT_L2X : TMS320::SPINT_L2)
                         : (Cross ? TMS320::SPINT_L1X : TMS320::SPINT_L1);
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
      case 0b0010000:
        Opcode = SideB ? (Cross ? TMS320::ADDSP_L2X : TMS320::ADDSP_L2)
                       : (Cross ? TMS320::ADDSP_L1X : TMS320::ADDSP_L1);
        break;
      case 0b0010001:
        Opcode = SideB ? (Cross ? TMS320::SUBSP_L2X : TMS320::SUBSP_L2)
                       : (Cross ? TMS320::SUBSP_L1X : TMS320::SUBSP_L1);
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
      case 0b0011000:
        Opcode = SideB ? (Cross ? TMS320::ADDDP_L2X : TMS320::ADDDP_L2)
                       : (Cross ? TMS320::ADDDP_L1X : TMS320::ADDDP_L1);
        break;
      case 0b0011001:
        Opcode = SideB ? (Cross ? TMS320::SUBDP_L2X : TMS320::SUBDP_L2)
                       : (Cross ? TMS320::SUBDP_L1X : TMS320::SUBDP_L1);
        break;
      case 0b0011101:
        Opcode = SideB ? TMS320::SUBDP_L2X_SRC1 : TMS320::SUBDP_L1X_SRC1;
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
      if (LongPairResult) {
        Inst.addOperand(MCOperand::createReg(decodeRegisterPair(SideB, Dst)));
        if (Pred.Enabled) {
          Inst.addOperand(MCOperand::createReg(Pred.Reg));
          Inst.addOperand(MCOperand::createImm(Pred.IsZero));
        }
        if (Opfield == 0b0011101) {
          Inst.addOperand(MCOperand::createReg(
              decodeRegisterPair(SideB ^ Cross, Src1)));
          Inst.addOperand(MCOperand::createReg(
              decodeRegisterPair(SideB, Src2)));
        } else {
          Inst.addOperand(MCOperand::createReg(
              decodeRegisterPair(SideB, Src1)));
          Inst.addOperand(MCOperand::createReg(
              decodeRegisterPair(SideB ^ Cross, Src2)));
        }
        Inst.addOperand(MCOperand::createImm(Parallel));
        return Success;
      }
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

    // D2 long-immediate forms address data relative to B14 or B15. The base
    // pointer is encoded by bit 7 and represented as an implicit MIR use.
    if ((Word & 0x0C) == 0x0C) {
      const unsigned LongOpcode = (Word >> 4) & 7;
      const bool IsLoad = LongOpcode == 0b010 || LongOpcode == 0b001 ||
                          LongOpcode == 0b100 || LongOpcode == 0b000 ||
                          LongOpcode == 0b110;
      const bool IsStore = LongOpcode == 0b011 || LongOpcode == 0b101 ||
                           LongOpcode == 0b111;
      if (!IsLoad && !IsStore)
        return Fail;
      Predicate Pred;
      if (!decodePredicate(Word, Pred, C674x))
        return Fail;
      const bool DataSideB = (Word >> 1) & 1;
      const bool Base15 = (Word >> 7) & 1;
      const unsigned DataReg = (Word >> 23) & 0x1F;
      static const unsigned LoadOpcodes[5][2][2] = {
          {{TMS320::LDW_LONG_B14_T1, TMS320::LDW_LONG_B14_T2},
           {TMS320::LDW_LONG_B15_T1, TMS320::LDW_LONG_B15_T2}},
          {{TMS320::LDB_LONG_B14_T1, TMS320::LDB_LONG_B14_T2},
           {TMS320::LDB_LONG_B15_T1, TMS320::LDB_LONG_B15_T2}},
          {{TMS320::LDBU_LONG_B14_T1, TMS320::LDBU_LONG_B14_T2},
           {TMS320::LDBU_LONG_B15_T1, TMS320::LDBU_LONG_B15_T2}},
          {{TMS320::LDH_LONG_B14_T1, TMS320::LDH_LONG_B14_T2},
           {TMS320::LDH_LONG_B15_T1, TMS320::LDH_LONG_B15_T2}},
          {{TMS320::LDHU_LONG_B14_T1, TMS320::LDHU_LONG_B14_T2},
           {TMS320::LDHU_LONG_B15_T1, TMS320::LDHU_LONG_B15_T2}},
      };
      static const unsigned StoreOpcodes[3][2][2] = {
          {{TMS320::STW_LONG_B14_T1, TMS320::STW_LONG_B14_T2},
           {TMS320::STW_LONG_B15_T1, TMS320::STW_LONG_B15_T2}},
          {{TMS320::STB_LONG_B14_T1, TMS320::STB_LONG_B14_T2},
           {TMS320::STB_LONG_B15_T1, TMS320::STB_LONG_B15_T2}},
          {{TMS320::STH_LONG_B14_T1, TMS320::STH_LONG_B14_T2},
           {TMS320::STH_LONG_B15_T1, TMS320::STH_LONG_B15_T2}},
      };
      unsigned MemoryKind;
      switch (LongOpcode) {
      case 0b110: MemoryKind = 0; break; // LDW
      case 0b010: MemoryKind = 1; break; // LDB
      case 0b001: MemoryKind = 2; break; // LDBU
      case 0b100: MemoryKind = 3; break; // LDH
      case 0b000: MemoryKind = 4; break; // LDHU
      case 0b111: MemoryKind = 0; break; // STW
      case 0b011: MemoryKind = 1; break; // STB
      default: MemoryKind = 2; break;    // STH
      }
      unsigned Opcode = IsLoad
                            ? LoadOpcodes[MemoryKind][Base15][DataSideB]
                            : StoreOpcodes[MemoryKind][Base15][DataSideB];
      if (Pred.Enabled)
        Opcode = getPredicatedOpcode(Opcode);
      Inst.setOpcode(Opcode);
      if (IsLoad)
        Inst.addOperand(MCOperand::createReg(decodeRegister(DataSideB, DataReg)));
      if (Pred.Enabled) {
        Inst.addOperand(MCOperand::createReg(Pred.Reg));
        Inst.addOperand(MCOperand::createImm(Pred.IsZero));
      }
      if (IsStore)
        Inst.addOperand(MCOperand::createReg(decodeRegister(DataSideB, DataReg)));
      Inst.addOperand(MCOperand::createImm((Word >> 8) & 0x7FFF));
      Inst.addOperand(MCOperand::createImm(Word & 1));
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
      if (!decodePredicate(Word, Pred, C674x))
        return Fail;
      const bool SideB = (Word >> 7) & 1;
      const bool DataSideB = (Word >> 1) & 1;
      const unsigned DataReg = (Word >> 23) & 0x1F;
      const unsigned BaseReg = (Word >> 18) & 0x1F;
      const unsigned Offset = (Word >> 13) & 0x1F;
      const bool RegisterOffset = Mode == 5 || Mode >= 12;
      if (DataSideB != SideB)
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
      if (!decodePredicate(Word, Pred, C674x))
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
      if (!decodePredicate(Word, Pred, C674x))
        return Fail;
      const unsigned Src = (Word >> 18) & 0x1F;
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
      if (!decodePredicate(Word, Pred, C674x))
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
