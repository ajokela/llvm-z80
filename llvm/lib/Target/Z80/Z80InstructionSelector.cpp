//===-- Z80InstructionSelector.cpp - Z80 Instruction Selector -------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file defines the Z80 instruction selector for GlobalISel.
//
//===----------------------------------------------------------------------===//

#include "Z80InstructionSelector.h"

#include "MCTargetDesc/Z80MCTargetDesc.h"
#include "Z80.h"
#include "Z80RegisterInfo.h"
#include "Z80Subtarget.h"

#include "llvm/CodeGen/GlobalISel/GIMatchTableExecutor.h"
#include "llvm/CodeGen/GlobalISel/GenericMachineInstrs.h"
#include "llvm/CodeGen/GlobalISel/InstructionSelector.h"
#include "llvm/CodeGen/GlobalISel/MachineIRBuilder.h"
#include "llvm/CodeGenTypes/LowLevelType.h"
#include "llvm/CodeGen/MachineBasicBlock.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstr.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/TargetOpcodes.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Intrinsics.h"
#include "llvm/IR/IntrinsicsZ80.h"
#include "llvm/Support/ErrorHandling.h"

using namespace llvm;

#define DEBUG_TYPE "z80-isel"

namespace {

/// Get the ADD A,r opcode for the given source register.
static unsigned getAddARegOpcode(Register SrcReg) {
  switch (SrcReg) {
  case Z80::A: return Z80::ADD_A_A;
  case Z80::B: return Z80::ADD_A_B;
  case Z80::C: return Z80::ADD_A_C;
  case Z80::D: return Z80::ADD_A_D;
  case Z80::E: return Z80::ADD_A_E;
  case Z80::H: return Z80::ADD_A_H;
  case Z80::L: return Z80::ADD_A_L;
  default: return 0;
  }
}

/// Get the SUB r opcode for the given source register.
static unsigned getSubRegOpcode(Register SrcReg) {
  switch (SrcReg) {
  case Z80::A: return Z80::SUB_A;
  case Z80::B: return Z80::SUB_B;
  case Z80::C: return Z80::SUB_C;
  case Z80::D: return Z80::SUB_D;
  case Z80::E: return Z80::SUB_E;
  case Z80::H: return Z80::SUB_H;
  case Z80::L: return Z80::SUB_L;
  default: return 0;
  }
}

/// Get the AND r opcode for the given source register.
static unsigned getAndRegOpcode(Register SrcReg) {
  switch (SrcReg) {
  case Z80::A: return Z80::AND_A;
  case Z80::B: return Z80::AND_B;
  case Z80::C: return Z80::AND_C;
  case Z80::D: return Z80::AND_D;
  case Z80::E: return Z80::AND_E;
  case Z80::H: return Z80::AND_H;
  case Z80::L: return Z80::AND_L;
  default: return 0;
  }
}

/// Get the OR r opcode for the given source register.
static unsigned getOrRegOpcode(Register SrcReg) {
  switch (SrcReg) {
  case Z80::A: return Z80::OR_A;
  case Z80::B: return Z80::OR_B;
  case Z80::C: return Z80::OR_C;
  case Z80::D: return Z80::OR_D;
  case Z80::E: return Z80::OR_E;
  case Z80::H: return Z80::OR_H;
  case Z80::L: return Z80::OR_L;
  default: return 0;
  }
}

/// Get the XOR r opcode for the given source register.
static unsigned getXorRegOpcode(Register SrcReg) {
  switch (SrcReg) {
  case Z80::A: return Z80::XOR_A;
  case Z80::B: return Z80::XOR_B;
  case Z80::C: return Z80::XOR_C;
  case Z80::D: return Z80::XOR_D;
  case Z80::E: return Z80::XOR_E;
  case Z80::H: return Z80::XOR_H;
  case Z80::L: return Z80::XOR_L;
  default: return 0;
  }
}

/// Get the CP r opcode for the given source register.
static unsigned getCpRegOpcode(Register SrcReg) {
  switch (SrcReg) {
  case Z80::A: return Z80::CP_A;
  case Z80::B: return Z80::CP_B;
  case Z80::C: return Z80::CP_C;
  case Z80::D: return Z80::CP_D;
  case Z80::E: return Z80::CP_E;
  case Z80::H: return Z80::CP_H;
  case Z80::L: return Z80::CP_L;
  default: return 0;
  }
}

class Z80InstructionSelector : public InstructionSelector {
public:
  Z80InstructionSelector(const Z80TargetMachine &TM, Z80Subtarget &STI,
                         Z80RegisterBankInfo &RBI);

  bool select(MachineInstr &MI) override;
  void setupGeneratedPerFunctionState(MachineFunction &MF) override {}
  static const char *getName() { return DEBUG_TYPE; }

private:
  const Z80InstrInfo &TII;
  const Z80RegisterInfo &TRI;
  const Z80RegisterBankInfo &RBI;

  bool select8BitBinaryOp(MachineInstr &MI, MachineBasicBlock &MBB,
                          MachineRegisterInfo &MRI,
                          unsigned (*getOpcode)(Register));
  bool select16BitAdd(MachineInstr &MI, MachineBasicBlock &MBB,
                      MachineRegisterInfo &MRI);
  bool selectBranch(MachineInstr &MI, MachineBasicBlock &MBB);
  bool selectCondBranch(MachineInstr &MI, MachineBasicBlock &MBB,
                        MachineRegisterInfo &MRI);
};

} // namespace

Z80InstructionSelector::Z80InstructionSelector(const Z80TargetMachine &TM,
                                               Z80Subtarget &STI,
                                               Z80RegisterBankInfo &RBI)
    : TII(*STI.getInstrInfo()), TRI(*STI.getRegisterInfo()), RBI(RBI) {}

bool Z80InstructionSelector::select(MachineInstr &MI) {
  MachineBasicBlock &MBB = *MI.getParent();
  MachineFunction &MF = *MBB.getParent();
  MachineRegisterInfo &MRI = MF.getRegInfo();

  unsigned Opcode = MI.getOpcode();

  // If the instruction is already selected (not a G_* pseudo), it's done
  if (!isPreISelGenericOpcode(Opcode)) {
    // COPYs need special handling to constrain virtual register classes
    if (Opcode == TargetOpcode::COPY) {
      Register DstReg = MI.getOperand(0).getReg();
      Register SrcReg = MI.getOperand(1).getReg();

      // If destination is virtual and source is physical, constrain destination
      if (DstReg.isVirtual() && SrcReg.isPhysical()) {
        const TargetRegisterClass *RC = TRI.getMinimalPhysRegClass(SrcReg);
        // Try to constrain; if it fails, the register may have incompatible
        // constraints from multiple uses. We'll handle this during register
        // allocation with copyPhysReg.
        RBI.constrainGenericRegister(DstReg, *RC, MRI);
        // Don't fail here - let register allocator handle it
      }
      // If source is virtual and destination is physical, check for conflicts
      else if (SrcReg.isVirtual() && DstReg.isPhysical()) {
        const TargetRegisterClass *DstRC = TRI.getMinimalPhysRegClass(DstReg);
        const TargetRegisterClass *SrcRC = MRI.getRegClassOrNull(SrcReg);

        // If source already has a conflicting register class, we need to
        // emit explicit copy instructions via PUSH/POP
        if (SrcRC && DstRC) {
          // Check if the intersection is empty or problematic
          const TargetRegisterClass *Common =
              TRI.getCommonSubClass(SrcRC, DstRC);

          if (!Common || Common->getNumRegs() == 0) {
            // Incompatible classes - emit PUSH/POP sequence for 16-bit regs
            LLT Ty = MRI.getType(SrcReg);
            if (Ty.isValid() && Ty.getSizeInBits() == 16) {
              // Get push opcode for source's physical register
              // First, we need to get the actual physical reg that will be used
              // For now, emit a generic sequence using BC as intermediate
              // PUSH src_class; POP dst_class
              // But we don't know the physical source yet...

              // Alternative: Don't constrain here, let the register allocator
              // insert the copy via copyPhysReg which handles PUSH/POP
              // Just mark as needing special handling
              return true;
            }
          }
        }

        // Try to constrain
        if (!RBI.constrainGenericRegister(SrcReg, *DstRC, MRI)) {
          // If constraining fails, still return true and let register
          // allocator handle it via spill/reload or copyPhysReg
          return true;
        }
      }
      return true;
    }

    // For target instructions, just verify they're okay
    return constrainSelectedInstRegOperands(MI, TII, TRI, *MF.getSubtarget().getRegBankInfo());
  }

  // Handle generic opcodes
  switch (Opcode) {
  default:
    return false;

  case TargetOpcode::G_CONSTANT: {
    // Materialize constant into register
    Register DstReg = MI.getOperand(0).getReg();
    const LLT DstTy = MRI.getType(DstReg);
    int64_t Val = MI.getOperand(1).getCImm()->getSExtValue();

    if (DstTy.getSizeInBits() <= 8) {
      // Constrain destination to 8-bit register class
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI))
        return false;
      // 8-bit constant: LD r,n
      // For now, materialize into A then copy
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::LD_A_n))
          .addImm(Val & 0xFF);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::A);
    } else if (DstTy.getSizeInBits() <= 16) {
      // Constrain destination to 16-bit register class
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI))
        return false;
      // 16-bit constant: LD rr,nn
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::LD_HL_nn))
          .addImm(Val & 0xFFFF);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::HL);
    } else {
      return false;
    }

    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_FRAME_INDEX: {
    // Load frame index address into register
    Register DstReg = MI.getOperand(0).getReg();

    // Constrain destination to 16-bit register class
    if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI))
      return false;

    // For now, use IX as the frame pointer and add the offset
    // This is a simplified version - proper implementation needed
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
        .addReg(Z80::IX);

    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_GLOBAL_VALUE: {
    // Load address of global variable
    Register DstReg = MI.getOperand(0).getReg();
    const GlobalValue *GV = MI.getOperand(1).getGlobal();

    // Constrain destination to 16-bit register class
    if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI))
      return false;

    // Use LD HL,nn with the global's address
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::LD_HL_nn))
        .addGlobalAddress(GV);
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
        .addReg(Z80::HL);
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_LOAD: {
    // Load from memory
    Register DstReg = MI.getOperand(0).getReg();
    Register AddrReg = MI.getOperand(1).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() <= 8) {
      // 8-bit load via HL indirection
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI))
        return false;

      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(AddrReg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::LD_A_HLind));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::A);
      MI.eraseFromParent();
      return true;
    } else if (DstTy.getSizeInBits() <= 16) {
      // 16-bit load: load low byte, then high byte
      // addr -> HL, load (HL) to E, inc HL, load (HL) to D
      // Result in DE, then copy to DstReg
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI))
        return false;

      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(AddrReg);
      // Load low byte
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::LD_E_HLind));
      // Increment address
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::INC_HL));
      // Load high byte
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::LD_D_HLind));
      // Copy result to destination
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::DE);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_STORE: {
    // Store to memory
    Register SrcReg = MI.getOperand(0).getReg();
    Register AddrReg = MI.getOperand(1).getReg();
    const LLT SrcTy = MRI.getType(SrcReg);

    if (SrcTy.getSizeInBits() <= 8) {
      // 8-bit store via HL indirection
      if (!RBI.constrainGenericRegister(SrcReg, Z80::GR8RegClass, MRI))
        return false;

      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(AddrReg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
          .addReg(SrcReg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::LD_HLind_A));
      MI.eraseFromParent();
      return true;
    } else if (SrcTy.getSizeInBits() <= 16) {
      // 16-bit store: store low byte, then high byte
      // Copy value to DE, addr to HL, store E to (HL), inc HL, store D to (HL)
      if (!RBI.constrainGenericRegister(SrcReg, Z80::GR16RegClass, MRI))
        return false;

      // Copy value to DE (for E=low, D=high)
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::DE)
          .addReg(SrcReg);
      // Copy address to HL
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(AddrReg);
      // Store low byte
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
          .addReg(Z80::E);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::LD_HLind_A));
      // Increment address
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::INC_HL));
      // Store high byte
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
          .addReg(Z80::D);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::LD_HLind_A));
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_ADD: {
    // Addition
    Register DstReg = MI.getOperand(0).getReg();
    Register Src1Reg = MI.getOperand(1).getReg();
    Register Src2Reg = MI.getOperand(2).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() <= 8) {
      // Constrain registers
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src1Reg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src2Reg, Z80::GR8RegClass, MRI))
        return false;

      // 8-bit add: Copy src1 to A, copy src2 to B, ADD A,B, copy A to dst
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
          .addReg(Src1Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::B)
          .addReg(Src2Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::ADD_A_B));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::A);
      MI.eraseFromParent();
      return true;
    } else if (DstTy.getSizeInBits() <= 16) {
      // Constrain registers
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src1Reg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src2Reg, Z80::GR16RegClass, MRI))
        return false;

      // 16-bit add
      if (Src1Reg == Src2Reg) {
        // Self-add: use ADD HL,HL (doubles the value)
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
            .addReg(Src1Reg);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::ADD_HL_HL));
      } else {
        // Different operands: Copy src2 to DE first (in case src2 is in HL),
        // then copy src1 to HL, then ADD HL,DE
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::DE)
            .addReg(Src2Reg);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
            .addReg(Src1Reg);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::ADD_HL_DE));
      }
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::HL);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_SUB: {
    // Subtraction
    Register DstReg = MI.getOperand(0).getReg();
    Register Src1Reg = MI.getOperand(1).getReg();
    Register Src2Reg = MI.getOperand(2).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() <= 8) {
      // Constrain registers
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src1Reg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src2Reg, Z80::GR8RegClass, MRI))
        return false;

      // 8-bit sub: Copy src1 to A, copy src2 to B, SUB B, copy A to dst
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
          .addReg(Src1Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::B)
          .addReg(Src2Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SUB_B));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::A);
      MI.eraseFromParent();
      return true;
    } else if (DstTy.getSizeInBits() <= 16) {
      // Constrain registers
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src1Reg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src2Reg, Z80::GR16RegClass, MRI))
        return false;

      // 16-bit sub: Use SBC HL,DE (need to clear carry first)
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(Src1Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::DE)
          .addReg(Src2Reg);
      // Clear carry with AND A
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_A));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_HL_DE));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::HL);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_AND: {
    // Bitwise AND
    Register DstReg = MI.getOperand(0).getReg();
    Register Src1Reg = MI.getOperand(1).getReg();
    Register Src2Reg = MI.getOperand(2).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() <= 8) {
      // Constrain registers
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src1Reg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src2Reg, Z80::GR8RegClass, MRI))
        return false;

      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
          .addReg(Src1Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::B)
          .addReg(Src2Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_B));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::A);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_OR: {
    // Bitwise OR
    Register DstReg = MI.getOperand(0).getReg();
    Register Src1Reg = MI.getOperand(1).getReg();
    Register Src2Reg = MI.getOperand(2).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() <= 8) {
      // Constrain registers
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src1Reg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src2Reg, Z80::GR8RegClass, MRI))
        return false;

      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
          .addReg(Src1Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::B)
          .addReg(Src2Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::OR_B));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::A);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_XOR: {
    // Bitwise XOR
    Register DstReg = MI.getOperand(0).getReg();
    Register Src1Reg = MI.getOperand(1).getReg();
    Register Src2Reg = MI.getOperand(2).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() <= 8) {
      // Constrain registers
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src1Reg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src2Reg, Z80::GR8RegClass, MRI))
        return false;

      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
          .addReg(Src1Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::B)
          .addReg(Src2Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::XOR_B));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::A);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_SHL: {
    // Shift left
    Register DstReg = MI.getOperand(0).getReg();
    Register SrcReg = MI.getOperand(1).getReg();
    Register ShiftAmtReg = MI.getOperand(2).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() <= 8) {
      // Constrain registers
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(SrcReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(ShiftAmtReg, Z80::GR8RegClass, MRI))
        return false;

      // 8-bit: SLA A shifts A left, bit 0 becomes 0, bit 7 goes to carry
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
          .addReg(SrcReg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SLA_A));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::A);
      MI.eraseFromParent();
      return true;
    } else if (DstTy.getSizeInBits() <= 16) {
      // Constrain registers
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(SrcReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(ShiftAmtReg, Z80::GR8RegClass, MRI))
        return false;

      // 16-bit: Use ADD HL,HL for shift by 1 (equivalent to SLA HL)
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(SrcReg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::ADD_HL_HL));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::HL);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_LSHR: {
    // Logical shift right (Z80: SRL)
    Register DstReg = MI.getOperand(0).getReg();
    Register SrcReg = MI.getOperand(1).getReg();
    Register ShiftAmtReg = MI.getOperand(2).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() <= 8) {
      // Constrain registers
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(SrcReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(ShiftAmtReg, Z80::GR8RegClass, MRI))
        return false;

      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
          .addReg(SrcReg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SRL_A));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::A);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_ASHR: {
    // Arithmetic shift right (Z80: SRA)
    Register DstReg = MI.getOperand(0).getReg();
    Register SrcReg = MI.getOperand(1).getReg();
    Register ShiftAmtReg = MI.getOperand(2).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() <= 8) {
      // Constrain registers
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(SrcReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(ShiftAmtReg, Z80::GR8RegClass, MRI))
        return false;

      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
          .addReg(SrcReg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SRA_A));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::A);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_ICMP: {
    // Integer comparison - produces 0 or 1 result in s8 (branchless)
    //
    // The key insight for Z80 branchless comparisons:
    // - SUB B sets C (borrow) if A < B unsigned
    // - SUB 1 on 0 sets C (borrow), on non-zero clears C
    // - SBC A,A = 0-0-C = -C = 0xFF if C set, 0 if C clear
    //
    // For EQ (equal):
    //   SUB B gives 0 if equal, non-zero otherwise
    //   SUB 1 sets C only if result of SUB B was 0
    //   SBC A,A gives 0xFF if C (was equal), 0 otherwise
    //   AND 1 normalizes to 1 or 0
    //
    // For NE (not equal):
    //   SUB B gives 0 if equal, non-zero otherwise
    //   OR A sets Z if A==0
    //   For NE, non-zero result means true
    //   We can use: SUB B gives non-zero if NE
    //   To normalize: ADD 0xFF sets C if A > 0
    //   Then SBC A,A gives 0xFF if C
    //   AND 1 normalizes to 1
    //   OR: if non-zero, compare to 0 and invert logic
    //   Simpler: SUB B; OR A (just to set flags); then normalize differently
    //   Actually for NE: just need non-zero=1, zero=0
    //   SUB B; NEG; SBC A,A; AND 1 works but NEG has side effects
    //   Better: SUB B; ADD 0xFF; SBC A,A; AND 1
    //   For A=0: ADD 0xFF -> 0xFF, C=0; SBC A,A -> 0; AND 1 -> 0 (equal->false for NE)
    //   For A=1: ADD 0xFF -> 0, C=1; SBC A,A -> 0xFF; AND 1 -> 1 (not equal->true for NE)
    //   For A=2: ADD 0xFF -> 1, C=1; SBC A,A -> 0xFF; AND 1 -> 1 (not equal->true for NE)
    //
    // For ULT (unsigned less than):
    //   CP B sets C if A < B
    //   SBC A,A gives 0xFF if C set
    //   AND 1 normalizes
    //
    // For UGE (unsigned greater or equal):
    //   CP B sets C if A < B, clears C if A >= B
    //   CCF (complement carry flag) inverts C
    //   SBC A,A gives 0xFF if C set (now means A >= B)
    //   AND 1 normalizes

    Register DstReg = MI.getOperand(0).getReg();
    CmpInst::Predicate Pred =
        static_cast<CmpInst::Predicate>(MI.getOperand(1).getPredicate());
    Register LHS = MI.getOperand(2).getReg();
    Register RHS = MI.getOperand(3).getReg();
    const LLT LHSTy = MRI.getType(LHS);

    // Constrain destination register class (only destination needs constraining,
    // operands will be copied to physical regs so their class doesn't matter)
    if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI))
      return false;

    if (LHSTy.getSizeInBits() <= 8) {
      // 8-bit comparison
      // Copy operands to A and B
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
          .addReg(LHS);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::B)
          .addReg(RHS);

      switch (Pred) {
    case CmpInst::ICMP_EQ:
      // EQ: SUB B; DEC A; SBC A,A; INC A
      // Wait, let me recalculate:
      // SUB B: A=LHS-RHS, C set if LHS < RHS
      // We want: 1 if LHS==RHS (A=0), 0 otherwise
      // After SUB B, A=0 means equal
      // DEC A: if A was 0, now A=0xFF and C is set (borrow from 0)
      //        if A was non-zero, A=A-1 and C is clear (unless A was 1->0, C clear)
      // Actually Z80 DEC doesn't affect C flag! Only INC/DEC on registers don't affect C.
      // Let me use SUB 1 instead (which does affect C):
      // SUB B; SUB 1; SBC A,A; AND 1
      // For A=0 (equal): SUB 1 -> A=0xFF, C=1; SBC A,A -> 0xFF; AND 1 -> 1
      // For A!=0: SUB 1 -> A=A-1, C=0 (unless A was 0); SBC A,A -> 0; AND 1 -> 0
      // But wait, if A=1: SUB 1 -> A=0, C=0; SBC A,A -> 0. Correct!
      // If A=0: SUB 1 -> A=0xFF, C=1 (borrow); SBC A,A -> 0xFF; AND 1 -> 1. Correct!
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SUB_B));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SUB_n)).addImm(1);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
      break;

    case CmpInst::ICMP_NE:
      // NE: inverse of EQ
      // SUB B gives 0 if equal, non-zero if NE
      // We want 1 if non-zero, 0 if zero
      // ADD 0xFF: if A=0, result=0xFF, C=0; if A>0, result wraps, C=1
      // Actually: ADD 0xFF to A:
      //   A=0: 0 + 0xFF = 0xFF, C=0 (no overflow in unsigned sense)
      //   A=1: 1 + 0xFF = 0x100 = 0, C=1 (overflow)
      //   A=2: 2 + 0xFF = 0x101 = 1, C=1
      // So C is set if A was non-zero. Then SBC A,A gives 0xFF if C.
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SUB_B));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::ADD_A_n)).addImm(0xFF);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
      break;

    case CmpInst::ICMP_ULT:
      // ULT: A < B unsigned
      // CP B sets C if A < B
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::CP_B));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
      break;

    case CmpInst::ICMP_UGE:
      // UGE: A >= B unsigned (inverse of ULT)
      // CP B sets C if A < B, clears if A >= B
      // CCF inverts C, then SBC A,A gives 0xFF if A >= B
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::CP_B));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::CCF));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
      break;

    case CmpInst::ICMP_UGT:
      // UGT: A > B unsigned means B < A
      // Swap and use ULT logic: CP A (with B in A, original A in B)
      // Actually we have LHS in A, RHS in B. We want LHS > RHS.
      // That means RHS < LHS. So we need to compare B with A.
      // But CP only compares A with operand. So we need to swap.
      // LD C,A; LD A,B; CP C sets C if B < LHS
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::C)
          .addReg(Z80::A);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
          .addReg(Z80::B);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::CP_C));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
      break;

    case CmpInst::ICMP_ULE:
      // ULE: A <= B unsigned (inverse of UGT)
      // Same as UGT but invert result
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::C)
          .addReg(Z80::A);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
          .addReg(Z80::B);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::CP_C));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::CCF)); // Invert C
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
      break;

      default:
        // Signed comparisons and other predicates not yet implemented
        return false;
      }
    } else if (LHSTy.getSizeInBits() <= 16) {
      // 16-bit comparison using SBC HL,DE
      // Copy operands to HL and DE
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(LHS);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::DE)
          .addReg(RHS);
      // Clear carry
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_A));
      // SBC HL,DE - sets Z if equal, C if HL < DE
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_HL_DE));

      switch (Pred) {
      case CmpInst::ICMP_EQ:
        // EQ: After SBC, HL=0 if equal. We need to check if H|L==0
        // LD A,H; OR L; result is Z if equal
        // Then convert Z flag to value: SUB 1; SBC A,A; AND 1
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
            .addReg(Z80::H);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::OR_L));
        // Now A = H|L. A=0 means equal, A!=0 means not equal
        // SUB 1: if A=0, A=0xFF with C=1; if A!=0, A=A-1 with C=0
        // SBC A,A: A=0xFF if C, A=0 if no C
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SUB_n)).addImm(1);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
        break;

      case CmpInst::ICMP_NE:
        // NE: After SBC, HL!=0 if not equal
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
            .addReg(Z80::H);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::OR_L));
        // A = H|L. A!=0 means not equal (true), A=0 means equal (false)
        // ADD 0xFF: if A=0, A=0xFF with C=0; if A!=0, C=1
        // SBC A,A gives 0xFF if C, then AND 1
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::ADD_A_n)).addImm(0xFF);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
        break;

      case CmpInst::ICMP_ULT:
        // ULT: SBC HL,DE sets C if HL < DE
        // SBC A,A gives 0xFF if C, AND 1 normalizes
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
        break;

      case CmpInst::ICMP_UGE:
        // UGE: HL >= DE, inverse of ULT
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::CCF));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
        break;

      case CmpInst::ICMP_UGT:
        // UGT: HL > DE means DE < HL
        // Swap operands: SBC DE,HL would work but we don't have that
        // Instead: do SBC HL,DE, if result > 0 and no borrow, then HL > DE
        // Actually: HL > DE iff !(HL <= DE) iff !(HL < DE or HL == DE)
        // After SBC HL,DE: C set means HL < DE, Z set means HL == DE
        // HL > DE iff C=0 and Z=0
        // This is complex for branchless code, for now use swap approach
        // Swap: put DE in HL, HL in DE, then compare
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::EX_DE_HL));
        // Now HL has original RHS, DE has original LHS
        // Clear carry and compare
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_HL_DE));
        // C set means original RHS < original LHS, i.e., LHS > RHS
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
        break;

      case CmpInst::ICMP_ULE:
        // ULE: HL <= DE, inverse of UGT
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::EX_DE_HL));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_HL_DE));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::CCF));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
        break;

      case CmpInst::ICMP_SLT:
        // SLT: HL < DE (signed)
        // For signed comparison:
        // - If sign(HL) != sign(DE): HL < DE iff sign(HL) = 1 (HL is negative)
        // - If sign(HL) == sign(DE): HL < DE iff HL <u DE
        // We use: XOR H,D to get sign diff in bit 7
        // If signs same (bit 7 of XOR = 0): use unsigned result
        // If signs diff (bit 7 of XOR = 1): use sign of HL
        //
        // Branchless approach:
        // sign_diff = (H ^ D) & 0x80  -- 0x80 if different, 0 if same
        // unsigned_lt = (HL <u DE)    -- from carry after SBC
        // lhs_neg = H & 0x80          -- 0x80 if HL negative, 0 if positive
        // result = sign_diff ? lhs_neg : unsigned_lt
        //        = (sign_diff & lhs_neg) | (~sign_diff & unsigned_lt)
        //
        // But this is complex. Let's use the XOR method with the P/V (overflow) flag.
        // After SBC HL,DE: result = (S XOR V) where S=sign flag, V=overflow
        // The Z80 sets S from bit 7 of result, V from signed overflow.
        // For SLT: if (S XOR V) = 1, then HL < DE signed.
        //
        // Simpler approach using comparison:
        // LD A,H; XOR D  -- A bit 7 = 1 if signs differ
        // JP P, same_sign -- branch if positive (bit 7 = 0)
        // ; signs differ: HL < DE iff HL is negative (H bit 7 = 1)
        // LD A,H; RLA; result in carry
        // JP done
        // same_sign:
        // AND A; SBC HL,DE; carry = HL <u DE
        // done:
        // SBC A,A; AND 1
        //
        // For branchless, we can compute both and mux:
        // B = (H ^ D) & 0x80     -- sign_diff (0x80 or 0)
        // C = H & 0x80           -- lhs_neg (0x80 or 0)
        // Compute unsigned: AND A; SBC HL,DE
        // D = carry_to_byte      -- unsigned_lt (0 or 0xFF from SBC A,A)
        // result = B ? C : D
        //
        // Using: result = ((B >> 7) & C_adjusted) | ((~B >> 7) & D_adjusted)
        // This is getting too complex. Let's use a helper function.
        //
        // Actually, simplest: use JP based selection in generated code.
        // But GlobalISel wants branchless for G_ICMP. Let's use:
        //
        // LD A,H
        // XOR D           ; A bit 7 = sign_diff
        // LD C,A          ; C = H^D
        // AND A           ; clear carry (doesn't change A)
        // SBC HL,DE       ; do unsigned compare, C=unsigned_lt
        // SBC A,A         ; A = 0xFF if unsigned_lt, 0 otherwise
        // LD B,A          ; B = unsigned_lt_byte
        // LD A,H          ; (but H was modified by SBC!) - need to save
        //
        // Problem: SBC HL,DE modifies HL. We need H before.
        // Solution: save H first.
        //
        // LD A,H          ; A = original H high byte
        // LD C,A          ; C = original H
        // XOR D           ; A = H^D, bit 7 = sign_diff
        // AND 0x80        ; A = 0x80 if sign_diff, 0 if same
        // LD B,A          ; B = sign_diff_mask (0x80 or 0)
        // AND A           ; clear carry (wait, this changes A - use OR A)
        // OR A            ; clear carry (doesn't change A)
        // Actually AND A also clears carry. Let me use XOR A at right place.
        // Let's restart:
        //
        // LD B,H          ; save H
        // LD C,D          ; save D for XOR
        // AND A           ; clear carry
        // SBC HL,DE       ; HL = HL - DE, C set if HL <u DE
        // SBC A,A         ; A = 0xFF if C (unsigned_lt), 0 otherwise
        // AND 1           ; A = 1 if unsigned_lt, 0 otherwise
        // PUSH AF         ; save unsigned result
        // LD A,B          ; A = original H
        // XOR C           ; A = H^D
        // AND 0x80        ; A = 0x80 if signs differ, 0 if same
        // JR Z, use_unsigned  ; if signs same, use unsigned result
        // ; signs differ - result is (H < 0)
        // LD A,B          ; A = original H
        // RLA             ; carry = bit 7 of H (1 if negative)
        // SBC A,A
        // AND 1
        // POP BC          ; discard saved unsigned
        // JR done
        // use_unsigned:
        // POP AF          ; restore unsigned result
        // done:
        //
        // This has branches. For truly branchless, let me try:
        //
        // Compute: result = (sign_diff AND lhs_neg) OR (NOT sign_diff AND unsigned_lt)
        // Where all values are in 0/1 form.
        //
        // Step by step:
        // 1. Save H before modifying
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::B)
            .addReg(Z80::H);
        // 2. XOR with D to get sign diff
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
            .addReg(Z80::H);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::XOR_D));
        // A = H ^ D, bit 7 is sign_diff
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(0x80);
        // A = 0x80 if signs differ, 0 if same
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::ADD_A_A));
        // A << 1, bit 7 goes to carry, A = 0 or 0 (0x80 << 1 = 0x100 = 0 with C=1)
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
        // A = 0xFF if C (signs differ), 0 if same
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::C)
            .addReg(Z80::A);
        // C = sign_diff_mask (0xFF or 0x00)

        // 3. Compute unsigned compare
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_A)); // clear carry
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_HL_DE));
        // carry = (original HL) <u DE
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
        // A = 0xFF if unsigned_lt, 0 otherwise
        // 4. Now: C = sign_diff_mask, A = unsigned_lt_mask, B = original H
        // We want: (sign_diff AND lhs_neg) OR (NOT sign_diff AND unsigned_lt)
        // = (C AND (B >> 7)) OR (~C AND A)
        // First compute lhs_neg from B
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
        // A = unsigned_lt (0 or 1)
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::E)
            .addReg(Z80::A);
        // E = unsigned_lt
        // Compute NOT sign_diff AND unsigned_lt
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
            .addReg(Z80::C);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::CPL));
        // A = ~C = NOT sign_diff_mask
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_E));
        // A = (~sign_diff) AND unsigned_lt
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::E)
            .addReg(Z80::A);
        // E = part2
        // Compute sign_diff AND lhs_neg
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
            .addReg(Z80::B);
        // A = original H
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::ADD_A_A));
        // A << 1, carry = bit 7 of H (lhs was negative)
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
        // A = lhs_neg (0 or 1)
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_C));
        // A = sign_diff AND lhs_neg
        // Combine with part2
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::OR_E));
        // A = (sign_diff AND lhs_neg) OR (NOT sign_diff AND unsigned_lt)
        break;

      case CmpInst::ICMP_SGE:
        // SGE: HL >= DE (signed) = NOT SLT = NOT (HL < DE)
        // Same as SLT but invert the final result
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::B)
            .addReg(Z80::H);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
            .addReg(Z80::H);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::XOR_D));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(0x80);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::ADD_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::C)
            .addReg(Z80::A);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_HL_DE));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::E)
            .addReg(Z80::A);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
            .addReg(Z80::C);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::CPL));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_E));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::E)
            .addReg(Z80::A);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
            .addReg(Z80::B);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::ADD_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_C));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::OR_E));
        // Now invert: XOR 1
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::XOR_n)).addImm(1);
        break;

      case CmpInst::ICMP_SGT:
        // SGT: HL > DE (signed) = DE < HL (signed)
        // Swap operands and use SLT logic
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::EX_DE_HL));
        // Now HL = original DE, DE = original HL
        // Apply SLT logic
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::B)
            .addReg(Z80::H);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
            .addReg(Z80::H);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::XOR_D));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(0x80);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::ADD_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::C)
            .addReg(Z80::A);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_HL_DE));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::E)
            .addReg(Z80::A);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
            .addReg(Z80::C);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::CPL));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_E));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::E)
            .addReg(Z80::A);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
            .addReg(Z80::B);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::ADD_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_C));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::OR_E));
        break;

      case CmpInst::ICMP_SLE:
        // SLE: HL <= DE (signed) = NOT SGT = NOT (DE < HL)
        // Same as SGT but invert result
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::EX_DE_HL));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::B)
            .addReg(Z80::H);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
            .addReg(Z80::H);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::XOR_D));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(0x80);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::ADD_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::C)
            .addReg(Z80::A);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_HL_DE));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::E)
            .addReg(Z80::A);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
            .addReg(Z80::C);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::CPL));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_E));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::E)
            .addReg(Z80::A);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
            .addReg(Z80::B);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::ADD_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_C));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::OR_E));
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::XOR_n)).addImm(1);
        break;

      default:
        return false;
      }
    } else {
      return false;
    }

    // Copy result from A to destination
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
        .addReg(Z80::A);

    MI.eraseFromParent();
    return true;
  }

  case Z80::G_Z80_CMP_BR_EQ:
  case Z80::G_Z80_CMP_BR_NE:
  case Z80::G_Z80_CMP_BR_ULT:
  case Z80::G_Z80_CMP_BR_UGE: {
    // Fused compare-and-branch
    Register LHS = MI.getOperand(0).getReg();
    Register RHS = MI.getOperand(1).getReg();
    MachineBasicBlock *TargetBB = MI.getOperand(2).getMBB();
    const LLT LHSTy = MRI.getType(LHS);

    if (LHSTy.getSizeInBits() <= 8) {
      // 8-bit comparison: CP B (compare A with B)
      // Constrain the register classes before copying to physical registers
      if (!RBI.constrainGenericRegister(LHS, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(RHS, Z80::GR8RegClass, MRI))
        return false;

      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
          .addReg(LHS);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::B)
          .addReg(RHS);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::CP_B));

      // Select the right conditional jump based on opcode
      unsigned JumpOpc;
      switch (Opcode) {
      case Z80::G_Z80_CMP_BR_EQ:
        JumpOpc = Z80::JP_Z_nn;  // Jump if Zero (equal)
        break;
      case Z80::G_Z80_CMP_BR_NE:
        JumpOpc = Z80::JP_NZ_nn; // Jump if Not Zero (not equal)
        break;
      case Z80::G_Z80_CMP_BR_ULT:
        JumpOpc = Z80::JP_C_nn;  // Jump if Carry (unsigned less than)
        break;
      case Z80::G_Z80_CMP_BR_UGE:
        JumpOpc = Z80::JP_NC_nn; // Jump if No Carry (unsigned greater or equal)
        break;
      default:
        return false;
      }

      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(JumpOpc))
          .addMBB(TargetBB);

      MI.eraseFromParent();
      return true;
    } else if (LHSTy.getSizeInBits() <= 16) {
      // 16-bit comparison: Use SBC HL,DE and check flags
      // Constrain the register classes before copying to physical registers
      if (!RBI.constrainGenericRegister(LHS, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(RHS, Z80::GR16RegClass, MRI))
        return false;

      // First clear carry, then SBC HL,DE sets Z if equal, C if LHS < RHS
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(LHS);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::DE)
          .addReg(RHS);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_A)); // Clear carry
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_HL_DE));

      unsigned JumpOpc;
      switch (Opcode) {
      case Z80::G_Z80_CMP_BR_EQ:
        JumpOpc = Z80::JP_Z_nn;
        break;
      case Z80::G_Z80_CMP_BR_NE:
        JumpOpc = Z80::JP_NZ_nn;
        break;
      case Z80::G_Z80_CMP_BR_ULT:
        JumpOpc = Z80::JP_C_nn;
        break;
      case Z80::G_Z80_CMP_BR_UGE:
        JumpOpc = Z80::JP_NC_nn;
        break;
      default:
        return false;
      }

      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(JumpOpc))
          .addMBB(TargetBB);

      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_BR: {
    // Unconditional branch
    MachineBasicBlock *TargetMBB = MI.getOperand(0).getMBB();
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::JP_nn))
        .addMBB(TargetMBB);
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_BRCOND: {
    // Conditional branch - branch if condition is non-zero
    Register CondReg = MI.getOperand(0).getReg();
    MachineBasicBlock *TargetMBB = MI.getOperand(1).getMBB();

    // Constrain the condition register to a valid 8-bit class
    if (!RBI.constrainGenericRegister(CondReg, Z80::GR8RegClass, MRI))
      return false;

    // Test the condition: Copy to A, OR A (sets Z if zero)
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
        .addReg(CondReg);
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::OR_A)); // Sets Z flag
    // Branch if not zero (condition was true)
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::JP_NZ_nn))
        .addMBB(TargetMBB);
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_ZEXT: {
    // Zero extend
    Register DstReg = MI.getOperand(0).getReg();
    Register SrcReg = MI.getOperand(1).getReg();
    const LLT DstTy = MRI.getType(DstReg);
    const LLT SrcTy = MRI.getType(SrcReg);

    if (SrcTy.getSizeInBits() <= 8 && DstTy.getSizeInBits() <= 16) {
      // Constrain registers
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(SrcReg, Z80::GR8RegClass, MRI))
        return false;

      // Zero extend 8-bit to 16-bit: Copy to L, set H to 0
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::L)
          .addReg(SrcReg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::LD_H_n)).addImm(0);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::HL);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_SEXT: {
    // Sign extend
    Register DstReg = MI.getOperand(0).getReg();
    Register SrcReg = MI.getOperand(1).getReg();
    const LLT DstTy = MRI.getType(DstReg);
    const LLT SrcTy = MRI.getType(SrcReg);

    if (SrcTy.getSizeInBits() <= 8 && DstTy.getSizeInBits() <= 16) {
      // Constrain registers
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(SrcReg, Z80::GR8RegClass, MRI))
        return false;

      // Sign extend 8-bit to 16-bit
      // Copy to A, then extend sign: if bit 7 set, H=0xFF else H=0x00
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
          .addReg(SrcReg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::L)
          .addReg(Z80::A);
      // RLCA moves bit 7 to bit 0 and carry, SBC A,A gives 0xFF if carry, 0x00 if not
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::RLCA));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::RLCA));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::RLCA));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::RLCA));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::RLCA));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::RLCA));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::RLCA)); // 7 rotates to get bit 7 into carry
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A)); // A = 0xFF if C, 0x00 if not
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::H)
          .addReg(Z80::A);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::HL);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_TRUNC: {
    // Truncate - just take the low byte
    Register DstReg = MI.getOperand(0).getReg();
    Register SrcReg = MI.getOperand(1).getReg();

    // Constrain registers
    if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI) ||
        !RBI.constrainGenericRegister(SrcReg, Z80::GR16RegClass, MRI))
      return false;

    // For 16->8 bit truncation, extract low byte
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
        .addReg(SrcReg);
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
        .addReg(Z80::L);
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_IMPLICIT_DEF: {
    // Undefined value - just leave the register undefined
    Register DstReg = MI.getOperand(0).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    // Constrain the register based on size
    if (DstTy.getSizeInBits() <= 8) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI))
        return false;
    } else if (DstTy.getSizeInBits() <= 16) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI))
        return false;
    }
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_PHI: {
    // PHI nodes become machine PHI nodes
    const DebugLoc &DL = MI.getDebugLoc();
    Register DstReg = MI.getOperand(0).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    // Constrain the destination and all incoming values
    if (DstTy.getSizeInBits() <= 8) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI))
        return false;
      for (unsigned i = 1; i < MI.getNumOperands(); i += 2) {
        Register SrcReg = MI.getOperand(i).getReg();
        if (!RBI.constrainGenericRegister(SrcReg, Z80::GR8RegClass, MRI))
          return false;
      }
    } else if (DstTy.getSizeInBits() <= 16) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI))
        return false;
      for (unsigned i = 1; i < MI.getNumOperands(); i += 2) {
        Register SrcReg = MI.getOperand(i).getReg();
        if (!RBI.constrainGenericRegister(SrcReg, Z80::GR16RegClass, MRI))
          return false;
      }
    }

    MachineInstrBuilder MIB =
        BuildMI(MBB, MI, DL, TII.get(TargetOpcode::PHI), DstReg);
    for (unsigned i = 1; i < MI.getNumOperands(); i += 2) {
      MIB.addReg(MI.getOperand(i).getReg());
      MIB.addMBB(MI.getOperand(i + 1).getMBB());
    }
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_UNMERGE_VALUES: {
    // Extract low and high bytes from 16-bit value
    // G_UNMERGE_VALUES %lo:s8, %hi:s8 = %src:s16
    Register LoReg = MI.getOperand(0).getReg();
    Register HiReg = MI.getOperand(1).getReg();
    Register SrcReg = MI.getOperand(2).getReg();

    // Constrain registers
    if (!RBI.constrainGenericRegister(LoReg, Z80::GR8RegClass, MRI) ||
        !RBI.constrainGenericRegister(HiReg, Z80::GR8RegClass, MRI) ||
        !RBI.constrainGenericRegister(SrcReg, Z80::GR16RegClass, MRI))
      return false;

    // Copy 16-bit source to HL, then extract L and H
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
        .addReg(SrcReg);
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), LoReg)
        .addReg(Z80::L);
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), HiReg)
        .addReg(Z80::H);
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_MERGE_VALUES: {
    // Combine low and high bytes into 16-bit value
    // G_MERGE_VALUES %dst:s16 = %lo:s8, %hi:s8
    Register DstReg = MI.getOperand(0).getReg();
    Register LoReg = MI.getOperand(1).getReg();
    Register HiReg = MI.getOperand(2).getReg();

    // Constrain registers
    if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
        !RBI.constrainGenericRegister(LoReg, Z80::GR8RegClass, MRI) ||
        !RBI.constrainGenericRegister(HiReg, Z80::GR8RegClass, MRI))
      return false;

    // Copy low byte to L, high byte to H, then extract HL
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::L)
        .addReg(LoReg);
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::H)
        .addReg(HiReg);
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
        .addReg(Z80::HL);
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_BUILD_VECTOR: {
    // Same as MERGE_VALUES for our purposes
    Register DstReg = MI.getOperand(0).getReg();
    Register LoReg = MI.getOperand(1).getReg();
    Register HiReg = MI.getOperand(2).getReg();

    // Constrain registers
    if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
        !RBI.constrainGenericRegister(LoReg, Z80::GR8RegClass, MRI) ||
        !RBI.constrainGenericRegister(HiReg, Z80::GR8RegClass, MRI))
      return false;

    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::L)
        .addReg(LoReg);
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::H)
        .addReg(HiReg);
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
        .addReg(Z80::HL);
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_UADDO: {
    // Unsigned add with overflow detection
    // %result, %overflow = G_UADDO %a, %b
    // overflow is 1 if carry occurred
    Register DstReg = MI.getOperand(0).getReg();
    Register OverflowReg = MI.getOperand(1).getReg();
    Register Src1Reg = MI.getOperand(2).getReg();
    Register Src2Reg = MI.getOperand(3).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() <= 16) {
      // Constrain registers
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(OverflowReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src1Reg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src2Reg, Z80::GR16RegClass, MRI))
        return false;

      // 16-bit add: ADD HL,DE sets carry flag
      // Since ADD is commutative, swap operands to avoid register conflicts
      // Src2 (often a constant already in HL) goes to HL
      // Src1 (often the input value in DE) goes to DE
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(Src2Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::DE)
          .addReg(Src1Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::ADD_HL_DE));
      // Copy result
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::HL);
      // Capture carry flag: SBC A,A gives 0xFF if C set, 0 if C clear
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), OverflowReg)
          .addReg(Z80::A);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_UADDE: {
    // Unsigned add with carry in/out (for chaining)
    // %result, %carry_out = G_UADDE %a, %b, %carry_in
    Register DstReg = MI.getOperand(0).getReg();
    Register CarryOutReg = MI.getOperand(1).getReg();
    Register Src1Reg = MI.getOperand(2).getReg();
    Register Src2Reg = MI.getOperand(3).getReg();
    Register CarryInReg = MI.getOperand(4).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() <= 16) {
      // Constrain registers
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(CarryOutReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src1Reg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src2Reg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(CarryInReg, Z80::GR8RegClass, MRI))
        return false;

      // Set up carry flag from carry_in:
      // Copy carry_in to A, then RRA to shift bit 0 into carry
      // Or: SUB 1 (if carry_in is 0 or 1, SUB 1 from 1 gives 0 with C=0,
      //           SUB 1 from 0 gives 0xFF with C=1 - that's backwards!)
      // Better: Copy to A, then NEG, then RRA? No...
      // Simplest: A = carry_in, then RRCA to put bit 0 into carry
      // Wait, RRCA rotates right and puts bit 0 into carry. Perfect!
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
          .addReg(CarryInReg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::RRCA)); // Bit 0 -> Carry

      // Now do ADC HL,DE
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(Src1Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::DE)
          .addReg(Src2Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::ADC_HL_DE));

      // Copy result
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::HL);

      // Capture carry out
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), CarryOutReg)
          .addReg(Z80::A);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_USUBO: {
    // Unsigned subtract with overflow (borrow) detection
    Register DstReg = MI.getOperand(0).getReg();
    Register OverflowReg = MI.getOperand(1).getReg();
    Register Src1Reg = MI.getOperand(2).getReg();
    Register Src2Reg = MI.getOperand(3).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() <= 16) {
      // Constrain registers
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(OverflowReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src1Reg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src2Reg, Z80::GR16RegClass, MRI))
        return false;

      // Clear carry first, then SBC HL,DE
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(Src1Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::DE)
          .addReg(Src2Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_A)); // Clear carry
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_HL_DE));

      // Copy result
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::HL);

      // Capture borrow flag
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), OverflowReg)
          .addReg(Z80::A);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_USUBE: {
    // Unsigned subtract with borrow in/out (for chaining)
    Register DstReg = MI.getOperand(0).getReg();
    Register BorrowOutReg = MI.getOperand(1).getReg();
    Register Src1Reg = MI.getOperand(2).getReg();
    Register Src2Reg = MI.getOperand(3).getReg();
    Register BorrowInReg = MI.getOperand(4).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() <= 16) {
      // Constrain registers
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(BorrowOutReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src1Reg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src2Reg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(BorrowInReg, Z80::GR8RegClass, MRI))
        return false;

      // Set carry from borrow_in
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
          .addReg(BorrowInReg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::RRCA)); // Bit 0 -> Carry

      // SBC HL,DE
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(Src1Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::DE)
          .addReg(Src2Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_HL_DE));

      // Copy result
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::HL);

      // Capture borrow out
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_A_A));
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::AND_n)).addImm(1);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), BorrowOutReg)
          .addReg(Z80::A);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_MUL: {
    // 16-bit multiply - emit call to __mulhi3
    Register DstReg = MI.getOperand(0).getReg();
    Register Src1Reg = MI.getOperand(1).getReg();
    Register Src2Reg = MI.getOperand(2).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() <= 16) {
      // Constrain registers
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src1Reg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src2Reg, Z80::GR16RegClass, MRI))
        return false;

      // Set up arguments: first in HL, second in DE
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(Src1Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::DE)
          .addReg(Src2Reg);

      // Call __mulhi3
      MachineFunction &MF = *MBB.getParent();
      Module *M = const_cast<Module *>(MF.getFunction().getParent());
      FunctionCallee MulFunc = M->getOrInsertFunction(
          "__mulhi3", FunctionType::get(
                          Type::getInt16Ty(M->getContext()),
                          {Type::getInt16Ty(M->getContext()),
                           Type::getInt16Ty(M->getContext())},
                          false));
      GlobalValue *MulGV = cast<GlobalValue>(MulFunc.getCallee());

      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::CALL_nn))
          .addGlobalAddress(MulGV);

      // Result in HL
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::HL);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_SDIV:
  case TargetOpcode::G_UDIV: {
    // 16-bit divide - emit call to __divhi3 or __udivhi3
    Register DstReg = MI.getOperand(0).getReg();
    Register Src1Reg = MI.getOperand(1).getReg();
    Register Src2Reg = MI.getOperand(2).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() <= 16) {
      // Constrain registers
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src1Reg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src2Reg, Z80::GR16RegClass, MRI))
        return false;

      // Set up arguments: first in HL, second in DE
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(Src1Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::DE)
          .addReg(Src2Reg);

      // Call appropriate function
      const char *FuncName = (Opcode == TargetOpcode::G_SDIV) ? "__divhi3" : "__udivhi3";
      MachineFunction &MF = *MBB.getParent();
      Module *M = const_cast<Module *>(MF.getFunction().getParent());
      FunctionCallee DivFunc = M->getOrInsertFunction(
          FuncName, FunctionType::get(
                        Type::getInt16Ty(M->getContext()),
                        {Type::getInt16Ty(M->getContext()),
                         Type::getInt16Ty(M->getContext())},
                        false));
      GlobalValue *DivGV = cast<GlobalValue>(DivFunc.getCallee());

      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::CALL_nn))
          .addGlobalAddress(DivGV);

      // Result in HL
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::HL);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_SREM:
  case TargetOpcode::G_UREM: {
    // 16-bit remainder - emit call to __modhi3 or __umodhi3
    Register DstReg = MI.getOperand(0).getReg();
    Register Src1Reg = MI.getOperand(1).getReg();
    Register Src2Reg = MI.getOperand(2).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() <= 16) {
      // Constrain registers
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src1Reg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src2Reg, Z80::GR16RegClass, MRI))
        return false;

      // Set up arguments: first in HL, second in DE
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(Src1Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::DE)
          .addReg(Src2Reg);

      // Call appropriate function
      const char *FuncName = (Opcode == TargetOpcode::G_SREM) ? "__modhi3" : "__umodhi3";
      MachineFunction &MF = *MBB.getParent();
      Module *M = const_cast<Module *>(MF.getFunction().getParent());
      FunctionCallee ModFunc = M->getOrInsertFunction(
          FuncName, FunctionType::get(
                        Type::getInt16Ty(M->getContext()),
                        {Type::getInt16Ty(M->getContext()),
                         Type::getInt16Ty(M->getContext())},
                        false));
      GlobalValue *ModGV = cast<GlobalValue>(ModFunc.getCallee());

      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::CALL_nn))
          .addGlobalAddress(ModGV);

      // Result in HL
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::HL);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_INTRINSIC:
  case TargetOpcode::G_INTRINSIC_W_SIDE_EFFECTS: {
    // Handle Z80-specific intrinsics
    unsigned IntrinsicID = cast<GIntrinsic>(MI).getIntrinsicID();

    switch (IntrinsicID) {
    case Intrinsic::z80_in: {
      // i8 @llvm.z80.in(i8 port)
      // IN A,(C) where C contains the port number
      Register DstReg = MI.getOperand(0).getReg();
      Register PortReg = MI.getOperand(2).getReg();

      // Constrain port register to C
      if (!RBI.constrainGenericRegister(PortReg, Z80::GR8RegClass, MRI))
        return false;
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI))
        return false;

      // Move port to C if not already there
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::C)
          .addReg(PortReg);

      // IN A,(C)
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::IN_A_C))
          .addDef(Z80::A, RegState::Implicit);

      // Copy result from A to destination
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::A);

      MI.eraseFromParent();
      return true;
    }

    case Intrinsic::z80_out: {
      // void @llvm.z80.out(i8 port, i8 value)
      // OUT (C),A where C contains the port number
      Register PortReg = MI.getOperand(1).getReg();
      Register ValueReg = MI.getOperand(2).getReg();

      // Constrain registers
      if (!RBI.constrainGenericRegister(PortReg, Z80::GR8RegClass, MRI))
        return false;
      if (!RBI.constrainGenericRegister(ValueReg, Z80::GR8RegClass, MRI))
        return false;

      // Move port to C
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::C)
          .addReg(PortReg);

      // Move value to A
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::A)
          .addReg(ValueReg);

      // OUT (C),A
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::OUT_C_A));

      MI.eraseFromParent();
      return true;
    }

    case Intrinsic::z80_halt: {
      // void @llvm.z80.halt()
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::HALT));
      MI.eraseFromParent();
      return true;
    }

    case Intrinsic::z80_di: {
      // void @llvm.z80.di()
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::DI));
      MI.eraseFromParent();
      return true;
    }

    case Intrinsic::z80_ei: {
      // void @llvm.z80.ei()
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::EI));
      MI.eraseFromParent();
      return true;
    }

    case Intrinsic::z80_nop: {
      // void @llvm.z80.nop()
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::NOP));
      MI.eraseFromParent();
      return true;
    }

    default:
      return false;
    }
  }
  }

  return false;
}

InstructionSelector *
llvm::createZ80InstructionSelector(const Z80TargetMachine &TM,
                                   Z80Subtarget &STI,
                                   Z80RegisterBankInfo &RBI) {
  return new Z80InstructionSelector(TM, STI, RBI);
}
