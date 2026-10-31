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

    // MVK .S1/.S2, signed 16-bit immediate. The p-bit is carried as an
    // operand so packet continuation survives conversion to MachineInstr.
    if ((Word & 0xF000007C) == 0x28 && ((Word >> 23) & 0x1F) < 16) {
      const bool SideB = (Word >> 1) & 1;
      Inst.setOpcode(SideB ? TMS320::MVK_S2 : TMS320::MVK_S1);
      Inst.addOperand(MCOperand::createReg(
          decodeRegister(SideB, (Word >> 23) & 0x1F)));
      Inst.addOperand(MCOperand::createImm(
          static_cast<int16_t>((Word >> 7) & 0xFFFF)));
      Inst.addOperand(MCOperand::createImm(Word & 1));
      return Success;
    }

    // Register-register .L operations share the same operand layout. The
    // opfield identifies ADD/SUB/AND/OR/XOR; SUB also has an encoding with
    // src1, rather than src2, on the cross path.
    if ((Word & 0xF000001C) == 0x18) {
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
        Inst.setOpcode(SideB ? (Cross ? TMS320::MV_L2X : TMS320::MV_L2)
                             : (Cross ? TMS320::MV_L1X : TMS320::MV_L1));
        Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, Dst)));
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
      Inst.setOpcode(Opcode);
      Inst.addOperand(MCOperand::createReg(decodeRegister(SideB, Dst)));
      Inst.addOperand(MCOperand::createReg(
          decodeRegister(SideB ^ (Cross && CrossSrc1), Src1)));
      Inst.addOperand(MCOperand::createReg(
          decodeRegister(SideB ^ (Cross && !CrossSrc1), Src2)));
      Inst.addOperand(MCOperand::createImm(Parallel));
      return Success;
    }

    // Register branch on .S2. Preserve the source, p-bit, and fixed five-cycle
    // delay-slot count for MachineInstr/MIR consumers.
    if ((Word & 0xFF83EFFE) == 0x362) {
      const unsigned Src = (Word >> 18) & 0x1F;
      if (Src >= 16)
        return Fail;
      const bool Cross = (Word >> 12) & 1;
      Inst.setOpcode(Cross ? TMS320::B_S2X : TMS320::B_S2);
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
