//===-- Z80InstrInfo.cpp - Z80 Instruction Information --------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains the Z80 implementation of the TargetInstrInfo class.
//
//===----------------------------------------------------------------------===//

#include "Z80InstrInfo.h"

#include "MCTargetDesc/Z80MCTargetDesc.h"
#include "Z80RegisterInfo.h"
#include "Z80Subtarget.h"

#include "llvm/CodeGen/MachineBasicBlock.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstr.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/TargetInstrInfo.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/raw_ostream.h"

using namespace llvm;

#define DEBUG_TYPE "z80-instrinfo"

#define GET_INSTRINFO_CTOR_DTOR
#include "Z80GenInstrInfo.inc"

Z80InstrInfo::Z80InstrInfo(const Z80Subtarget &STI)
    : Z80GenInstrInfo(STI, *STI.getRegisterInfo(),
                      /*CFSetupOpcode=*/-1,
                      /*CFDestroyOpcode=*/-1),
      STI(&STI) {}

Register Z80InstrInfo::isLoadFromStackSlot(const MachineInstr &MI,
                                           int &FrameIndex) const {
  // TODO: Implement for Z80 load instructions
  return 0;
}

Register Z80InstrInfo::isStoreToStackSlot(const MachineInstr &MI,
                                          int &FrameIndex) const {
  // TODO: Implement for Z80 store instructions
  return 0;
}

// Helper to get the opcode for 8-bit register copy: LD dest, src
static unsigned getLD8RegOpcode(Register Dest, Register Src) {
  // Table of LD r,r' opcodes indexed by [dest][src]
  // Registers: A=0, B=1, C=2, D=3, E=4, H=5, L=6
  static const unsigned LDOpcodes[7][7] = {
    // src:   A            B            C            D            E            H            L
    /*A*/ {Z80::LD_A_A, Z80::LD_A_B, Z80::LD_A_C, Z80::LD_A_D, Z80::LD_A_E, Z80::LD_A_H, Z80::LD_A_L},
    /*B*/ {Z80::LD_B_A, Z80::LD_B_B, Z80::LD_B_C, Z80::LD_B_D, Z80::LD_B_E, Z80::LD_B_H, Z80::LD_B_L},
    /*C*/ {Z80::LD_C_A, Z80::LD_C_B, Z80::LD_C_C, Z80::LD_C_D, Z80::LD_C_E, Z80::LD_C_H, Z80::LD_C_L},
    /*D*/ {Z80::LD_D_A, Z80::LD_D_B, Z80::LD_D_C, Z80::LD_D_D, Z80::LD_D_E, Z80::LD_D_H, Z80::LD_D_L},
    /*E*/ {Z80::LD_E_A, Z80::LD_E_B, Z80::LD_E_C, Z80::LD_E_D, Z80::LD_E_E, Z80::LD_E_H, Z80::LD_E_L},
    /*H*/ {Z80::LD_H_A, Z80::LD_H_B, Z80::LD_H_C, Z80::LD_H_D, Z80::LD_H_E, Z80::LD_H_H, Z80::LD_H_L},
    /*L*/ {Z80::LD_L_A, Z80::LD_L_B, Z80::LD_L_C, Z80::LD_L_D, Z80::LD_L_E, Z80::LD_L_H, Z80::LD_L_L},
  };

  // Map register to index
  auto regToIdx = [](Register R) -> int {
    switch (R.id()) {
    case Z80::A: return 0;
    case Z80::B: return 1;
    case Z80::C: return 2;
    case Z80::D: return 3;
    case Z80::E: return 4;
    case Z80::H: return 5;
    case Z80::L: return 6;
    default: return -1;
    }
  };

  int destIdx = regToIdx(Dest);
  int srcIdx = regToIdx(Src);

  if (destIdx >= 0 && srcIdx >= 0)
    return LDOpcodes[destIdx][srcIdx];

  return 0; // Invalid
}

// Get PUSH opcode for a 16-bit register
static unsigned getPUSHOpcode(Register Reg) {
  switch (Reg.id()) {
  case Z80::BC: return Z80::PUSH_BC;
  case Z80::DE: return Z80::PUSH_DE;
  case Z80::HL: return Z80::PUSH_HL;
  case Z80::AF: return Z80::PUSH_AF;
  case Z80::IX: return Z80::PUSH_IX;
  case Z80::IY: return Z80::PUSH_IY;
  default: return 0;
  }
}

// Get POP opcode for a 16-bit register
static unsigned getPOPOpcode(Register Reg) {
  switch (Reg.id()) {
  case Z80::BC: return Z80::POP_BC;
  case Z80::DE: return Z80::POP_DE;
  case Z80::HL: return Z80::POP_HL;
  case Z80::AF: return Z80::POP_AF;
  case Z80::IX: return Z80::POP_IX;
  case Z80::IY: return Z80::POP_IY;
  default: return 0;
  }
}

void Z80InstrInfo::copyPhysReg(MachineBasicBlock &MBB,
                               MachineBasicBlock::iterator I,
                               const DebugLoc &DL, Register DestReg,
                               Register SrcReg, bool KillSrc,
                               bool RenamableDest, bool RenamableSrc) const {
  // Handle 8-bit register copies: LD r,r'
  if (Z80::GR8RegClass.contains(DestReg) &&
      Z80::GR8RegClass.contains(SrcReg)) {
    unsigned Opcode = getLD8RegOpcode(DestReg, SrcReg);
    if (Opcode) {
      BuildMI(MBB, I, DL, get(Opcode));
      return;
    }
  }

  // Handle 16-bit register copies using PUSH/POP sequence
  // This works for BC, DE, HL, IX, IY (but not SP directly)
  if ((Z80::GR16RegClass.contains(DestReg) ||
       Z80::IR16RegClass.contains(DestReg)) &&
      (Z80::GR16RegClass.contains(SrcReg) ||
       Z80::IR16RegClass.contains(SrcReg))) {
    unsigned PushOp = getPUSHOpcode(SrcReg);
    unsigned PopOp = getPOPOpcode(DestReg);
    if (PushOp && PopOp) {
      BuildMI(MBB, I, DL, get(PushOp));
      BuildMI(MBB, I, DL, get(PopOp));
      return;
    }
  }

  // Handle SP loads from HL, IX, IY
  if (DestReg == Z80::SP) {
    switch (SrcReg.id()) {
    case Z80::HL:
      BuildMI(MBB, I, DL, get(Z80::LD_SP_HL));
      return;
    case Z80::IX:
      BuildMI(MBB, I, DL, get(Z80::LD_SP_IX));
      return;
    case Z80::IY:
      BuildMI(MBB, I, DL, get(Z80::LD_SP_IY));
      return;
    }
  }

  // Handle copying TO a 16-bit pair FROM individual 8-bit registers via
  // copying the low/high bytes. This requires copying each half.
  // For now, we only handle specific cases that may arise.

  llvm_unreachable("Cannot copy between these registers");
}

// Get the indexed store opcode for LD (IX+d),r
static unsigned getStoreIXdOpcode(Register Reg) {
  switch (Reg.id()) {
  case Z80::A: return Z80::LD_IXd_A;
  case Z80::B: return Z80::LD_IXd_B;
  case Z80::C: return Z80::LD_IXd_C;
  case Z80::D: return Z80::LD_IXd_D;
  case Z80::E: return Z80::LD_IXd_E;
  case Z80::H: return Z80::LD_IXd_H;
  case Z80::L: return Z80::LD_IXd_L;
  default: return 0;
  }
}

// Get the indexed load opcode for LD r,(IX+d)
static unsigned getLoadIXdOpcode(Register Reg) {
  switch (Reg.id()) {
  case Z80::A: return Z80::LD_A_IXd;
  case Z80::B: return Z80::LD_B_IXd;
  case Z80::C: return Z80::LD_C_IXd;
  case Z80::D: return Z80::LD_D_IXd;
  case Z80::E: return Z80::LD_E_IXd;
  case Z80::H: return Z80::LD_H_IXd;
  case Z80::L: return Z80::LD_L_IXd;
  default: return 0;
  }
}

void Z80InstrInfo::storeRegToStackSlot(MachineBasicBlock &MBB,
                                       MachineBasicBlock::iterator MI,
                                       Register SrcReg, bool isKill,
                                       int FrameIndex,
                                       const TargetRegisterClass *RC,
                                       Register VReg,
                                       MachineInstr::MIFlag Flags) const {
  DebugLoc DL;
  if (MI != MBB.end())
    DL = MI->getDebugLoc();

  MachineFunction &MF = *MBB.getParent();
  MachineFrameInfo &MFI = MF.getFrameInfo();

  // For 8-bit registers, use LD (IX+d),r
  if (Z80::GR8RegClass.hasSubClassEq(RC)) {
    unsigned Opcode = getStoreIXdOpcode(SrcReg);
    if (Opcode) {
      BuildMI(MBB, MI, DL, get(Opcode))
          .addFrameIndex(FrameIndex)
          .addImm(0)
          .addMemOperand(MF.getMachineMemOperand(
              MachinePointerInfo::getFixedStack(MF, FrameIndex),
              MachineMemOperand::MOStore, MFI.getObjectSize(FrameIndex),
              MFI.getObjectAlign(FrameIndex)));
      return;
    }
  }

  // For 16-bit registers, store both bytes
  // Only works for physical registers - virtual registers don't have sub-regs
  if (SrcReg.isPhysical() &&
      (Z80::GR16RegClass.hasSubClassEq(RC) ||
       Z80::IR16RegClass.hasSubClassEq(RC))) {
    // Get the sub-registers (low and high bytes)
    const TargetRegisterInfo *TRI = STI->getRegisterInfo();
    Register LoReg = TRI->getSubReg(SrcReg, Z80::sub_lo);
    Register HiReg = TRI->getSubReg(SrcReg, Z80::sub_hi);

    if (LoReg && HiReg) {
      unsigned LoOp = getStoreIXdOpcode(LoReg);
      unsigned HiOp = getStoreIXdOpcode(HiReg);

      if (LoOp && HiOp) {
        // Store low byte at offset 0
        BuildMI(MBB, MI, DL, get(LoOp))
            .addFrameIndex(FrameIndex)
            .addImm(0)
            .addMemOperand(MF.getMachineMemOperand(
                MachinePointerInfo::getFixedStack(MF, FrameIndex),
                MachineMemOperand::MOStore, 1, MFI.getObjectAlign(FrameIndex)));

        // Store high byte at offset 1
        BuildMI(MBB, MI, DL, get(HiOp))
            .addFrameIndex(FrameIndex)
            .addImm(1)
            .addMemOperand(MF.getMachineMemOperand(
                MachinePointerInfo::getFixedStack(MF, FrameIndex),
                MachineMemOperand::MOStore, 1, MFI.getObjectAlign(FrameIndex)));
        return;
      }
    }
  }

  // Handle intersection classes that include 16-bit registers
  // These are auto-generated by TableGen and include classes like gr16_and_hli
  // Only works for physical registers - virtual registers don't have sub-regs
  if (SrcReg.isPhysical()) {
    const TargetRegisterInfo *TRI2 = STI->getRegisterInfo();
    if (RC->hasSuperClassEq(&Z80::GR16RegClass) ||
        TRI2->getCommonSubClass(RC, &Z80::GR16RegClass)) {
      Register LoReg = TRI2->getSubReg(SrcReg, Z80::sub_lo);
      Register HiReg = TRI2->getSubReg(SrcReg, Z80::sub_hi);

      if (LoReg && HiReg) {
        unsigned LoOp = getStoreIXdOpcode(LoReg);
        unsigned HiOp = getStoreIXdOpcode(HiReg);

        if (LoOp && HiOp) {
          BuildMI(MBB, MI, DL, get(LoOp))
              .addFrameIndex(FrameIndex)
              .addImm(0)
              .addMemOperand(MF.getMachineMemOperand(
                  MachinePointerInfo::getFixedStack(MF, FrameIndex),
                  MachineMemOperand::MOStore, 1, MFI.getObjectAlign(FrameIndex)));

          BuildMI(MBB, MI, DL, get(HiOp))
              .addFrameIndex(FrameIndex)
              .addImm(1)
              .addMemOperand(MF.getMachineMemOperand(
                  MachinePointerInfo::getFixedStack(MF, FrameIndex),
                  MachineMemOperand::MOStore, 1, MFI.getObjectAlign(FrameIndex)));
          return;
        }
      }
    }
  }

  // For virtual 16-bit registers, emit a SPILL_GR16 pseudo that will be
  // expanded after register allocation assigns a physical register
  if (SrcReg.isVirtual()) {
    const TargetRegisterInfo *TRI3 = STI->getRegisterInfo();
    if (RC->hasSuperClassEq(&Z80::GR16RegClass) ||
        TRI3->getCommonSubClass(RC, &Z80::GR16RegClass)) {
      BuildMI(MBB, MI, DL, get(Z80::SPILL_GR16))
          .addReg(SrcReg)
          .addImm(FrameIndex)
          .addMemOperand(MF.getMachineMemOperand(
              MachinePointerInfo::getFixedStack(MF, FrameIndex),
              MachineMemOperand::MOStore, 2, MFI.getObjectAlign(FrameIndex)));
      return;
    }
  }

  llvm_unreachable("storeRegToStackSlot: unsupported register class");
}

void Z80InstrInfo::loadRegFromStackSlot(MachineBasicBlock &MBB,
                                        MachineBasicBlock::iterator MI,
                                        Register DestReg, int FrameIndex,
                                        const TargetRegisterClass *RC,
                                        Register VReg,
                                        MachineInstr::MIFlag Flags) const {
  DebugLoc DL;
  if (MI != MBB.end())
    DL = MI->getDebugLoc();

  MachineFunction &MF = *MBB.getParent();
  MachineFrameInfo &MFI = MF.getFrameInfo();

  // For 8-bit registers, use LD r,(IX+d)
  if (Z80::GR8RegClass.hasSubClassEq(RC)) {
    unsigned Opcode = getLoadIXdOpcode(DestReg);
    if (Opcode) {
      BuildMI(MBB, MI, DL, get(Opcode))
          .addFrameIndex(FrameIndex)
          .addImm(0)
          .addMemOperand(MF.getMachineMemOperand(
              MachinePointerInfo::getFixedStack(MF, FrameIndex),
              MachineMemOperand::MOLoad, MFI.getObjectSize(FrameIndex),
              MFI.getObjectAlign(FrameIndex)));
      return;
    }
  }

  // For 16-bit registers, load both bytes
  // Only works for physical registers - virtual registers don't have sub-regs
  if (DestReg.isPhysical() &&
      (Z80::GR16RegClass.hasSubClassEq(RC) ||
       Z80::IR16RegClass.hasSubClassEq(RC))) {
    // Get the sub-registers (low and high bytes)
    const TargetRegisterInfo *TRI = STI->getRegisterInfo();
    Register LoReg = TRI->getSubReg(DestReg, Z80::sub_lo);
    Register HiReg = TRI->getSubReg(DestReg, Z80::sub_hi);

    if (LoReg && HiReg) {
      unsigned LoOp = getLoadIXdOpcode(LoReg);
      unsigned HiOp = getLoadIXdOpcode(HiReg);

      if (LoOp && HiOp) {
        // Load low byte from offset 0
        BuildMI(MBB, MI, DL, get(LoOp))
            .addFrameIndex(FrameIndex)
            .addImm(0)
            .addMemOperand(MF.getMachineMemOperand(
                MachinePointerInfo::getFixedStack(MF, FrameIndex),
                MachineMemOperand::MOLoad, 1, MFI.getObjectAlign(FrameIndex)));

        // Load high byte from offset 1
        BuildMI(MBB, MI, DL, get(HiOp))
            .addFrameIndex(FrameIndex)
            .addImm(1)
            .addMemOperand(MF.getMachineMemOperand(
                MachinePointerInfo::getFixedStack(MF, FrameIndex),
                MachineMemOperand::MOLoad, 1, MFI.getObjectAlign(FrameIndex)));
        return;
      }
    }
  }

  // Handle intersection classes that include 16-bit registers
  // These are auto-generated by TableGen and include classes like gr16_and_hli
  // Only works for physical registers - virtual registers don't have sub-regs
  if (DestReg.isPhysical()) {
    const TargetRegisterInfo *TRI2 = STI->getRegisterInfo();
    if (RC->hasSuperClassEq(&Z80::GR16RegClass) ||
        TRI2->getCommonSubClass(RC, &Z80::GR16RegClass)) {
      Register LoReg = TRI2->getSubReg(DestReg, Z80::sub_lo);
      Register HiReg = TRI2->getSubReg(DestReg, Z80::sub_hi);

      if (LoReg && HiReg) {
        unsigned LoOp = getLoadIXdOpcode(LoReg);
        unsigned HiOp = getLoadIXdOpcode(HiReg);

        if (LoOp && HiOp) {
          BuildMI(MBB, MI, DL, get(LoOp))
              .addFrameIndex(FrameIndex)
              .addImm(0)
              .addMemOperand(MF.getMachineMemOperand(
                  MachinePointerInfo::getFixedStack(MF, FrameIndex),
                  MachineMemOperand::MOLoad, 1, MFI.getObjectAlign(FrameIndex)));

          BuildMI(MBB, MI, DL, get(HiOp))
              .addFrameIndex(FrameIndex)
              .addImm(1)
              .addMemOperand(MF.getMachineMemOperand(
                  MachinePointerInfo::getFixedStack(MF, FrameIndex),
                  MachineMemOperand::MOLoad, 1, MFI.getObjectAlign(FrameIndex)));
          return;
        }
      }
    }
  }

  // For virtual 16-bit registers, emit a RELOAD_GR16 pseudo that will be
  // expanded after register allocation assigns a physical register
  if (DestReg.isVirtual()) {
    const TargetRegisterInfo *TRI3 = STI->getRegisterInfo();
    if (RC->hasSuperClassEq(&Z80::GR16RegClass) ||
        TRI3->getCommonSubClass(RC, &Z80::GR16RegClass)) {
      BuildMI(MBB, MI, DL, get(Z80::RELOAD_GR16))
          .addReg(DestReg, RegState::Define)
          .addImm(FrameIndex)
          .addMemOperand(MF.getMachineMemOperand(
              MachinePointerInfo::getFixedStack(MF, FrameIndex),
              MachineMemOperand::MOLoad, 2, MFI.getObjectAlign(FrameIndex)));
      return;
    }
  }

  llvm_unreachable("loadRegFromStackSlot: unsupported register class or virtual register");
}

bool Z80InstrInfo::reverseBranchCondition(
    SmallVectorImpl<MachineOperand> &Cond) const {
  // TODO: Implement branch reversal for Z80
  return true; // Cannot reverse
}

bool Z80InstrInfo::expandPostRAPseudo(MachineInstr &MI) const {
  MachineBasicBlock &MBB = *MI.getParent();
  MachineFunction &MF = *MBB.getParent();
  MachineFrameInfo &MFI = MF.getFrameInfo();
  const TargetRegisterInfo *TRI = STI->getRegisterInfo();
  DebugLoc DL = MI.getDebugLoc();

  switch (MI.getOpcode()) {
  case Z80::SPILL_GR16: {
    // SPILL_GR16 src, fi -> LD (IX+d),lo ; LD (IX+d+1),hi
    Register SrcReg = MI.getOperand(0).getReg();
    int FrameIndex = MI.getOperand(1).getImm();

    // After RA, the register should be physical
    if (!SrcReg.isPhysical()) {
      return false;
    }

    Register LoReg = TRI->getSubReg(SrcReg, Z80::sub_lo);
    Register HiReg = TRI->getSubReg(SrcReg, Z80::sub_hi);

    if (!LoReg || !HiReg) {
      return false;
    }

    unsigned LoOp = getStoreIXdOpcode(LoReg);
    unsigned HiOp = getStoreIXdOpcode(HiReg);

    if (!LoOp || !HiOp) {
      return false;
    }

    // Calculate actual offset from IX (frame indices already eliminated at this point)
    int64_t Offset = MFI.getObjectOffset(FrameIndex);
    Offset += MFI.getStackSize();

    // Store low byte at offset
    BuildMI(MBB, MI, DL, get(LoOp))
        .addImm(Offset)
        .addMemOperand(MF.getMachineMemOperand(
            MachinePointerInfo::getFixedStack(MF, FrameIndex),
            MachineMemOperand::MOStore, 1, MFI.getObjectAlign(FrameIndex)));

    // Store high byte at offset+1
    BuildMI(MBB, MI, DL, get(HiOp))
        .addImm(Offset + 1)
        .addMemOperand(MF.getMachineMemOperand(
            MachinePointerInfo::getFixedStack(MF, FrameIndex),
            MachineMemOperand::MOStore, 1, MFI.getObjectAlign(FrameIndex)));

    MI.eraseFromParent();
    return true;
  }

  case Z80::RELOAD_GR16: {
    // RELOAD_GR16 dst, fi -> LD lo,(IX+d) ; LD hi,(IX+d+1)
    Register DestReg = MI.getOperand(0).getReg();
    int FrameIndex = MI.getOperand(1).getImm();

    // After RA, the register should be physical
    if (!DestReg.isPhysical()) {
      return false;
    }

    Register LoReg = TRI->getSubReg(DestReg, Z80::sub_lo);
    Register HiReg = TRI->getSubReg(DestReg, Z80::sub_hi);

    if (!LoReg || !HiReg) {
      return false;
    }

    unsigned LoOp = getLoadIXdOpcode(LoReg);
    unsigned HiOp = getLoadIXdOpcode(HiReg);

    if (!LoOp || !HiOp) {
      return false;
    }

    // Calculate actual offset from IX (frame indices already eliminated at this point)
    int64_t Offset = MFI.getObjectOffset(FrameIndex);
    Offset += MFI.getStackSize();

    // Load low byte from offset
    BuildMI(MBB, MI, DL, get(LoOp))
        .addImm(Offset)
        .addMemOperand(MF.getMachineMemOperand(
            MachinePointerInfo::getFixedStack(MF, FrameIndex),
            MachineMemOperand::MOLoad, 1, MFI.getObjectAlign(FrameIndex)));

    // Load high byte from offset+1
    BuildMI(MBB, MI, DL, get(HiOp))
        .addImm(Offset + 1)
        .addMemOperand(MF.getMachineMemOperand(
            MachinePointerInfo::getFixedStack(MF, FrameIndex),
            MachineMemOperand::MOLoad, 1, MFI.getObjectAlign(FrameIndex)));

    MI.eraseFromParent();
    return true;
  }

  default:
    return false;
  }
}

bool Z80InstrInfo::analyzeBranch(MachineBasicBlock &MBB,
                                 MachineBasicBlock *&TBB,
                                 MachineBasicBlock *&FBB,
                                 SmallVectorImpl<MachineOperand> &Cond,
                                 bool AllowModify) const {
  // Look at the last instructions of the block
  MachineBasicBlock::iterator I = MBB.end();
  while (I != MBB.begin()) {
    --I;

    if (I->isDebugInstr())
      continue;

    // Not a terminator - stop analyzing
    if (!I->isTerminator())
      break;

    // Handle unconditional branches
    if (I->getOpcode() == Z80::JP_nn) {
      if (TBB) {
        // Already have a target - this is the fallthrough case with conditional
        FBB = I->getOperand(0).getMBB();
      } else {
        TBB = I->getOperand(0).getMBB();
      }
      continue;
    }

    // Handle conditional branches
    if (I->getOpcode() == Z80::JP_Z_nn || I->getOpcode() == Z80::JP_NZ_nn ||
        I->getOpcode() == Z80::JP_C_nn || I->getOpcode() == Z80::JP_NC_nn) {
      if (TBB) {
        // Already saw a branch - can't analyze
        return true;
      }
      TBB = I->getOperand(0).getMBB();
      Cond.push_back(MachineOperand::CreateImm(I->getOpcode()));
      continue;
    }

    // Unknown terminator
    return true;
  }

  return false;
}

unsigned Z80InstrInfo::insertBranch(MachineBasicBlock &MBB,
                                    MachineBasicBlock *TBB,
                                    MachineBasicBlock *FBB,
                                    ArrayRef<MachineOperand> Cond,
                                    const DebugLoc &DL,
                                    int *BytesAdded) const {
  assert(TBB && "insertBranch requires a target block");
  unsigned Count = 0;

  if (Cond.empty()) {
    // Unconditional branch
    BuildMI(&MBB, DL, get(Z80::JP_nn)).addMBB(TBB);
    ++Count;
    if (BytesAdded)
      *BytesAdded = 3; // JP nn is 3 bytes
  } else {
    // Conditional branch
    unsigned CondOpc = Cond[0].getImm();
    BuildMI(&MBB, DL, get(CondOpc)).addMBB(TBB);
    ++Count;
    if (BytesAdded)
      *BytesAdded = 3; // JP cc,nn is 3 bytes

    if (FBB) {
      // Need to add the fallthrough branch
      BuildMI(&MBB, DL, get(Z80::JP_nn)).addMBB(FBB);
      ++Count;
      if (BytesAdded)
        *BytesAdded += 3;
    }
  }

  return Count;
}

unsigned Z80InstrInfo::removeBranch(MachineBasicBlock &MBB,
                                    int *BytesRemoved) const {
  MachineBasicBlock::iterator I = MBB.end();
  unsigned Count = 0;
  int Removed = 0;

  while (I != MBB.begin()) {
    --I;

    if (I->isDebugInstr())
      continue;

    if (I->getOpcode() != Z80::JP_nn &&
        I->getOpcode() != Z80::JP_Z_nn && I->getOpcode() != Z80::JP_NZ_nn &&
        I->getOpcode() != Z80::JP_C_nn && I->getOpcode() != Z80::JP_NC_nn)
      break;

    Removed += 3; // All JP instructions are 3 bytes
    I->eraseFromParent();
    I = MBB.end();
    ++Count;
  }

  if (BytesRemoved)
    *BytesRemoved = Removed;

  return Count;
}

unsigned Z80InstrInfo::getInstSizeInBytes(const MachineInstr &MI) const {
  unsigned Opcode = MI.getOpcode();

  // Handle pseudo-instructions that have no encoding
  if (MI.isDebugInstr() || MI.isLabel() || MI.isPseudo())
    return 0;

  // COPY is a pseudo that gets eliminated
  if (Opcode == TargetOpcode::COPY)
    return 0;

  // PHI nodes get eliminated
  if (Opcode == TargetOpcode::PHI)
    return 0;

  // Get the MCInstrDesc for size info
  const MCInstrDesc &Desc = MI.getDesc();

  // If the instruction has a fixed size from TableGen, use it
  unsigned Size = Desc.getSize();
  if (Size != 0)
    return Size;

  // Default sizes for Z80 instructions
  switch (Opcode) {
  // Single-byte instructions (most 8-bit ops, register-to-register)
  case Z80::NOP:
  case Z80::HALT:
  case Z80::RET:
  case Z80::LD_A_A: case Z80::LD_A_B: case Z80::LD_A_C: case Z80::LD_A_D:
  case Z80::LD_A_E: case Z80::LD_A_H: case Z80::LD_A_L:
  case Z80::LD_B_A: case Z80::LD_B_B: case Z80::LD_B_C: case Z80::LD_B_D:
  case Z80::LD_B_E: case Z80::LD_B_H: case Z80::LD_B_L:
  case Z80::LD_C_A: case Z80::LD_C_B: case Z80::LD_C_C: case Z80::LD_C_D:
  case Z80::LD_C_E: case Z80::LD_C_H: case Z80::LD_C_L:
  case Z80::LD_D_A: case Z80::LD_D_B: case Z80::LD_D_C: case Z80::LD_D_D:
  case Z80::LD_D_E: case Z80::LD_D_H: case Z80::LD_D_L:
  case Z80::LD_E_A: case Z80::LD_E_B: case Z80::LD_E_C: case Z80::LD_E_D:
  case Z80::LD_E_E: case Z80::LD_E_H: case Z80::LD_E_L:
  case Z80::LD_H_A: case Z80::LD_H_B: case Z80::LD_H_C: case Z80::LD_H_D:
  case Z80::LD_H_E: case Z80::LD_H_H: case Z80::LD_H_L:
  case Z80::LD_L_A: case Z80::LD_L_B: case Z80::LD_L_C: case Z80::LD_L_D:
  case Z80::LD_L_E: case Z80::LD_L_H: case Z80::LD_L_L:
  case Z80::LD_A_HLind:
  case Z80::LD_HLind_A:
  case Z80::ADD_A_A: case Z80::ADD_A_B: case Z80::ADD_A_C: case Z80::ADD_A_D:
  case Z80::ADD_A_E: case Z80::ADD_A_H: case Z80::ADD_A_L:
  case Z80::SUB_A: case Z80::SUB_B: case Z80::SUB_C: case Z80::SUB_D:
  case Z80::SUB_E: case Z80::SUB_H: case Z80::SUB_L:
  case Z80::AND_A: case Z80::AND_B: case Z80::AND_C: case Z80::AND_D:
  case Z80::AND_E: case Z80::AND_H: case Z80::AND_L:
  case Z80::OR_A: case Z80::OR_B: case Z80::OR_C: case Z80::OR_D:
  case Z80::OR_E: case Z80::OR_H: case Z80::OR_L:
  case Z80::XOR_A: case Z80::XOR_B: case Z80::XOR_C: case Z80::XOR_D:
  case Z80::XOR_E: case Z80::XOR_H: case Z80::XOR_L:
  case Z80::CP_A: case Z80::CP_B: case Z80::CP_C: case Z80::CP_D:
  case Z80::CP_E: case Z80::CP_H: case Z80::CP_L:
  case Z80::INC_A: case Z80::INC_B: case Z80::INC_C: case Z80::INC_D:
  case Z80::INC_E: case Z80::INC_H: case Z80::INC_L:
  case Z80::DEC_A: case Z80::DEC_B: case Z80::DEC_C: case Z80::DEC_D:
  case Z80::DEC_E: case Z80::DEC_H: case Z80::DEC_L:
  case Z80::INC_BC: case Z80::INC_DE: case Z80::INC_HL: case Z80::INC_SP:
  case Z80::DEC_BC: case Z80::DEC_DE: case Z80::DEC_HL: case Z80::DEC_SP:
  case Z80::ADD_HL_BC: case Z80::ADD_HL_DE: case Z80::ADD_HL_HL: case Z80::ADD_HL_SP:
  case Z80::PUSH_AF: case Z80::PUSH_BC: case Z80::PUSH_DE: case Z80::PUSH_HL:
  case Z80::POP_AF: case Z80::POP_BC: case Z80::POP_DE: case Z80::POP_HL:
  case Z80::RLCA: case Z80::RRCA: case Z80::RLA: case Z80::RRA:
  case Z80::SCF: case Z80::CCF:
  case Z80::SBC_A_A:
    return 1;

  // Two-byte instructions (with immediate or CB prefix)
  case Z80::LD_A_n: case Z80::LD_B_n: case Z80::LD_C_n: case Z80::LD_D_n:
  case Z80::LD_E_n: case Z80::LD_H_n: case Z80::LD_L_n:
  case Z80::ADD_A_n: case Z80::SUB_n: case Z80::AND_n: case Z80::OR_n:
  case Z80::XOR_n: case Z80::CP_n:
  case Z80::SLA_A: case Z80::SLA_B: case Z80::SLA_C: case Z80::SLA_D:
  case Z80::SLA_E: case Z80::SLA_H: case Z80::SLA_L:
  case Z80::SRA_A: case Z80::SRA_B: case Z80::SRA_C: case Z80::SRA_D:
  case Z80::SRA_E: case Z80::SRA_H: case Z80::SRA_L:
  case Z80::SRL_A: case Z80::SRL_B: case Z80::SRL_C: case Z80::SRL_D:
  case Z80::SRL_E: case Z80::SRL_H: case Z80::SRL_L:
  case Z80::SBC_HL_BC: case Z80::SBC_HL_DE: case Z80::SBC_HL_HL: case Z80::SBC_HL_SP:
  case Z80::ADC_HL_BC: case Z80::ADC_HL_DE: case Z80::ADC_HL_HL: case Z80::ADC_HL_SP:
  case Z80::PUSH_IX: case Z80::PUSH_IY:
  case Z80::POP_IX: case Z80::POP_IY:
    return 2;

  // Three-byte instructions (JP nn, CALL nn, LD rr,nn)
  case Z80::JP_nn:
  case Z80::JP_Z_nn: case Z80::JP_NZ_nn: case Z80::JP_C_nn: case Z80::JP_NC_nn:
  case Z80::CALL_nn:
  case Z80::LD_BC_nn: case Z80::LD_DE_nn: case Z80::LD_HL_nn: case Z80::LD_SP_nn:
    return 3;

  // Four-byte instructions (IX/IY indexed)
  case Z80::LD_IX_nn: case Z80::LD_IY_nn:
    return 4;

  default:
    // For unknown instructions, return a safe default
    return 3;
  }
}

bool Z80InstrInfo::isBranchOffsetInRange(unsigned BranchOpc,
                                         int64_t BrOffset) const {
  // Z80 JP instructions use absolute 16-bit addresses, so they can reach
  // anywhere in the 64KB address space. Since LLVM's branch relaxation
  // uses relative offsets, we need to ensure the offset fits within
  // the addressable range.
  // JP nn is unconditional and can reach any 16-bit address.
  // JP cc,nn is conditional and can also reach any 16-bit address.
  // Since these are absolute, not relative branches, they don't really
  // have an offset limit - but LLVM uses relative offsets internally.
  // We return true for any reasonable offset.
  switch (BranchOpc) {
  case Z80::JP_nn:
  case Z80::JP_Z_nn:
  case Z80::JP_NZ_nn:
  case Z80::JP_C_nn:
  case Z80::JP_NC_nn:
    // 16-bit absolute address can reach anywhere
    return true;
  default:
    return false;
  }
}

MachineBasicBlock *
Z80InstrInfo::getBranchDestBlock(const MachineInstr &MI) const {
  switch (MI.getOpcode()) {
  case Z80::JP_nn:
  case Z80::JP_Z_nn:
  case Z80::JP_NZ_nn:
  case Z80::JP_C_nn:
  case Z80::JP_NC_nn:
    return MI.getOperand(0).getMBB();
  default:
    llvm_unreachable("unexpected opcode in getBranchDestBlock");
  }
}
