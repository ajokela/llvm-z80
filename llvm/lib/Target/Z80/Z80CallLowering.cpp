//===-- Z80CallLowering.cpp - Z80 Call lowering -----------------*- C++ -*-===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements the lowering of LLVM calls to machine code calls for
// GlobalISel.
//
// TODO: Implement proper Z80 call lowering.
//
//===----------------------------------------------------------------------===//

#include "Z80CallLowering.h"

#include "MCTargetDesc/Z80MCTargetDesc.h"
#include "Z80CallingConv.h"
#include "Z80FrameLowering.h"
#include "Z80MachineFunctionInfo.h"
#include "Z80RegisterInfo.h"
#include "Z80Subtarget.h"

#include "llvm/CodeGen/Analysis.h"
#include "llvm/CodeGen/CallingConvLower.h"
#include "llvm/CodeGen/FunctionLoweringInfo.h"
#include "llvm/CodeGen/GlobalISel/MachineIRBuilder.h"
#include "llvm/CodeGen/GlobalISel/Utils.h"
#include "llvm/CodeGen/MachineBasicBlock.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineMemOperand.h"
#include "llvm/CodeGen/TargetCallingConv.h"
#include "llvm/CodeGen/TargetFrameLowering.h"
#include "llvm/CodeGen/TargetOpcodes.h"
#include "llvm/CodeGen/TargetRegisterInfo.h"
#include "llvm/IR/CallingConv.h"
#include "llvm/Target/TargetMachine.h"
#include <memory>

using namespace llvm;

#define DEBUG_TYPE "z80-call-lowering"

bool Z80CallLowering::lowerReturn(MachineIRBuilder &MIRBuilder,
                                  const Value *Val, ArrayRef<Register> VRegs,
                                  FunctionLoweringInfo &FLI) const {
  MachineFunction &MF = MIRBuilder.getMF();
  MachineBasicBlock &MBB = MIRBuilder.getMBB();

  // If there's no return value, just emit RET
  if (VRegs.empty() || Val == nullptr) {
    MIRBuilder.buildInstr(Z80::RET);
    return true;
  }

  // Return value conventions:
  // - 8-bit return value goes in A
  // - 16-bit return value goes in HL
  // - 32-bit return value goes in HL:DE (HL=high, DE=low)
  Type *RetTy = Val->getType();
  unsigned BitWidth = RetTy->getPrimitiveSizeInBits();

  if (BitWidth <= 8) {
    // Return 8-bit value in A
    MBB.addLiveIn(Z80::A);
    MIRBuilder.buildCopy(Z80::A, VRegs[0]);
  } else if (BitWidth <= 16) {
    // Return 16-bit value in HL
    MBB.addLiveIn(Z80::HL);
    MIRBuilder.buildCopy(Z80::HL, VRegs[0]);
  } else if (BitWidth <= 32) {
    // Return 32-bit value in HL:DE (HL=high word, DE=low word)
    // VRegs should have been split into two 16-bit registers by the legalizer
    if (VRegs.size() >= 2) {
      MBB.addLiveIn(Z80::DE);
      MBB.addLiveIn(Z80::HL);
      MIRBuilder.buildCopy(Z80::DE, VRegs[0]); // Low word
      MIRBuilder.buildCopy(Z80::HL, VRegs[1]); // High word
    } else {
      // Single 32-bit vreg - need to unmerge
      MachineRegisterInfo &MRI = MF.getRegInfo();
      Register LoReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
      Register HiReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
      MIRBuilder.buildUnmerge({LoReg, HiReg}, VRegs[0]);
      MBB.addLiveIn(Z80::DE);
      MBB.addLiveIn(Z80::HL);
      MIRBuilder.buildCopy(Z80::DE, LoReg);
      MIRBuilder.buildCopy(Z80::HL, HiReg);
    }
  } else {
    // Larger values not yet supported
    return false;
  }

  MIRBuilder.buildInstr(Z80::RET);
  return true;
}

bool Z80CallLowering::lowerFormalArguments(MachineIRBuilder &MIRBuilder,
                                           const Function &F,
                                           ArrayRef<ArrayRef<Register>> VRegs,
                                           FunctionLoweringInfo &FLI) const {
  MachineFunction &MF = MIRBuilder.getMF();
  MachineBasicBlock &MBB = MIRBuilder.getMBB();

  // If no arguments, nothing to do
  if (F.arg_empty())
    return true;

  // Argument passing convention:
  // - First 8-bit arg in A
  // - 16-bit args in HL, DE, BC (in order)
  // - 32-bit args use two consecutive 16-bit registers (HL:DE or DE:BC)
  // - Rest go on stack (not yet implemented)
  MachineRegisterInfo &MRI = MF.getRegInfo();
  bool Used8bit = false;
  unsigned Next16bit = 0; // 0=HL, 1=DE, 2=BC
  static const Register Regs16[] = {Z80::HL, Z80::DE, Z80::BC};

  unsigned ArgIdx = 0;
  for (const Argument &Arg : F.args()) {
    ArrayRef<Register> ArgVRegs = VRegs[ArgIdx];
    if (ArgVRegs.empty()) {
      ++ArgIdx;
      continue;
    }

    Register VReg = ArgVRegs[0];
    Type *ArgTy = Arg.getType();
    unsigned BitWidth = ArgTy->getPrimitiveSizeInBits();

    if (BitWidth == 0) {
      // Pointers and such - treat as 16-bit
      BitWidth = 16;
    }

    if (BitWidth <= 8 && !Used8bit) {
      // First 8-bit arg in A
      MBB.addLiveIn(Z80::A);
      MIRBuilder.buildCopy(VReg, Register(Z80::A));
      Used8bit = true;
    } else if (BitWidth <= 8 && Next16bit < 3) {
      // Additional 8-bit args in L, E, C (low bytes of HL, DE, BC)
      static const Register Regs8Low[] = {Z80::L, Z80::E, Z80::C};
      Register PhysReg = Regs8Low[Next16bit++];
      MBB.addLiveIn(PhysReg);
      MIRBuilder.buildCopy(VReg, Register(PhysReg));
    } else if (BitWidth <= 16 && Next16bit < 3) {
      // 16-bit args in HL, DE, BC
      Register PhysReg = Regs16[Next16bit++];
      MBB.addLiveIn(PhysReg);
      MIRBuilder.buildCopy(VReg, Register(PhysReg));
    } else if (BitWidth <= 32 && Next16bit < 2) {
      // 32-bit arg uses two 16-bit registers
      // Convention: HL = high word, DE = low word (consistent with return)
      Register FirstPhysReg = Regs16[Next16bit++];  // HL (high word)
      Register SecondPhysReg = Regs16[Next16bit++]; // DE (low word)
      MBB.addLiveIn(FirstPhysReg);
      MBB.addLiveIn(SecondPhysReg);

      // Create temp registers for the two halves
      Register HighReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
      Register LowReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
      MIRBuilder.buildCopy(HighReg, Register(FirstPhysReg));  // HL = high
      MIRBuilder.buildCopy(LowReg, Register(SecondPhysReg));  // DE = low

      // Merge into the 32-bit vreg (G_MERGE_VALUES takes low first, then high)
      MIRBuilder.buildMergeLikeInstr(VReg, {LowReg, HighReg});
    } else {
      // Stack argument - not yet implemented
      return false;
    }

    ++ArgIdx;
  }

  return true;
}

bool Z80CallLowering::lowerCall(MachineIRBuilder &MIRBuilder,
                                CallLoweringInfo &Info) const {
  MachineFunction &MF = MIRBuilder.getMF();

  // Pass arguments in registers
  bool Used8bit = false;
  unsigned Next16bit = 0;
  static const Register Regs16[] = {Z80::HL, Z80::DE, Z80::BC};

  for (const ArgInfo &Arg : Info.OrigArgs) {
    if (Arg.Regs.empty())
      continue;

    Register VReg = Arg.Regs[0];
    unsigned BitWidth = Arg.Ty->getPrimitiveSizeInBits();

    if (BitWidth == 0)
      BitWidth = 16; // Pointers

    if (BitWidth <= 8 && !Used8bit) {
      MIRBuilder.buildCopy(Z80::A, VReg);
      Used8bit = true;
    } else if (BitWidth <= 8 && Next16bit < 3) {
      // Additional 8-bit args in L, E, C (low bytes of HL, DE, BC)
      static const Register Regs8Low[] = {Z80::L, Z80::E, Z80::C};
      Register PhysReg = Regs8Low[Next16bit++];
      MIRBuilder.buildCopy(PhysReg, VReg);
    } else if (BitWidth <= 16 && Next16bit < 3) {
      Register PhysReg = Regs16[Next16bit++];
      MIRBuilder.buildCopy(PhysReg, VReg);
    } else {
      // Stack argument - not yet implemented
      return false;
    }
  }

  // Build the call instruction
  auto CallMI = MIRBuilder.buildInstr(Z80::CALL_nn);
  if (Info.Callee.isReg()) {
    CallMI.addReg(Info.Callee.getReg());
  } else {
    CallMI.add(Info.Callee);
  }

  // Handle return value
  if (!Info.OrigRet.Regs.empty()) {
    Register VReg = Info.OrigRet.Regs[0];
    unsigned BitWidth = Info.OrigRet.Ty->getPrimitiveSizeInBits();

    if (BitWidth == 0)
      BitWidth = 16;

    if (BitWidth <= 8) {
      MIRBuilder.buildCopy(VReg, Register(Z80::A));
    } else if (BitWidth <= 16) {
      MIRBuilder.buildCopy(VReg, Register(Z80::HL));
    } else {
      return false;
    }
  }

  return true;
}

void Z80CallLowering::splitToValueTypes(const ArgInfo &OrigArg,
                                        SmallVectorImpl<ArgInfo> &SplitArgs,
                                        const DataLayout &DL) const {
  CallLowering::splitToValueTypes(OrigArg, SplitArgs, DL, CallingConv::C);
}
