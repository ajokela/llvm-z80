//===-- Z80FrameLowering.cpp - Z80 Frame Information ----------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains the Z80 implementation of TargetFrameLowering class.
//
// The Z80 stack grows downward. The stack pointer (SP) points to the last
// used stack location. PUSH decrements SP first, then stores. POP loads
// first, then increments SP.
//
//===----------------------------------------------------------------------===//

#include "Z80FrameLowering.h"

#include "MCTargetDesc/Z80MCTargetDesc.h"
#include "Z80.h"
#include "Z80MachineFunctionInfo.h"
#include "Z80RegisterInfo.h"
#include "Z80Subtarget.h"

#include "llvm/CodeGen/MachineBasicBlock.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/TargetFrameLowering.h"
#include "llvm/CodeGen/TargetInstrInfo.h"
#include "llvm/CodeGen/TargetRegisterInfo.h"
#include "llvm/Support/ErrorHandling.h"

#define DEBUG_TYPE "z80-framelowering"

using namespace llvm;

Z80FrameLowering::Z80FrameLowering()
    : TargetFrameLowering(StackGrowsDown, /*StackAlignment=*/Align(1),
                          /*LocalAreaOffset=*/0) {}

bool Z80FrameLowering::hasFPImpl(const MachineFunction &MF) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  // Z80 doesn't support SP-relative addressing with displacement.
  // We must use IX as frame pointer whenever we have:
  // - Stack objects (locals, spills)
  // - Frame address taken
  // - Variable-sized objects
  return MFI.getNumObjects() > 0 || MFI.isFrameAddressTaken() ||
         MFI.hasVarSizedObjects();
}

MachineBasicBlock::iterator Z80FrameLowering::eliminateCallFramePseudoInstr(
    MachineFunction &MF, MachineBasicBlock &MBB,
    MachineBasicBlock::iterator MI) const {
  // Just erase the pseudo - we don't need special handling for now
  // TODO: Implement stack adjustment for variable-sized call frames
  return MBB.erase(MI);
}

void Z80FrameLowering::emitPrologue(MachineFunction &MF,
                                    MachineBasicBlock &MBB) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  MachineBasicBlock::iterator MBBI = MBB.begin();
  DebugLoc DL;

  const TargetInstrInfo &TII = *MF.getSubtarget().getInstrInfo();
  uint64_t StackSize = MFI.getStackSize();
  bool HasFP = hasFP(MF);

  if (!StackSize && !HasFP)
    return;

  // Z80 prologue:
  // 1. PUSH IX          - Save old frame pointer
  // 2. LD IX,0          - Load 0 into IX
  //    ADD IX,SP        - IX now points to stack frame
  // 3. Adjust SP for locals

  if (HasFP) {
    // Save the frame pointer
    BuildMI(MBB, MBBI, DL, TII.get(Z80::PUSH_IX));

    // Set up new frame pointer: IX = SP
    // Z80 doesn't have LD IX,SP directly, so we use:
    // LD IX,0 followed by ADD IX,SP
    BuildMI(MBB, MBBI, DL, TII.get(Z80::LD_IX_nn)).addImm(0);
    BuildMI(MBB, MBBI, DL, TII.get(Z80::ADD_IX_SP));
  }

  // Allocate space for local variables by decrementing SP
  // Z80 doesn't have SUB SP,nn, so we use a sequence of DEC SP
  // or for larger allocations, LD HL,-(stacksize); ADD HL,SP; LD SP,HL
  if (StackSize > 0) {
    if (StackSize <= 4) {
      // For small allocations, use DEC SP multiple times
      for (uint64_t i = 0; i < StackSize; ++i) {
        BuildMI(MBB, MBBI, DL, TII.get(Z80::DEC_SP));
      }
    } else {
      // For larger allocations, use HL as scratch
      // LD HL, -StackSize
      // ADD HL, SP
      // LD SP, HL
      int16_t NegStackSize = -static_cast<int16_t>(StackSize);
      BuildMI(MBB, MBBI, DL, TII.get(Z80::LD_HL_nn)).addImm(NegStackSize & 0xFFFF);
      BuildMI(MBB, MBBI, DL, TII.get(Z80::ADD_HL_SP));
      BuildMI(MBB, MBBI, DL, TII.get(Z80::LD_SP_HL));
    }
  }
}

void Z80FrameLowering::emitEpilogue(MachineFunction &MF,
                                    MachineBasicBlock &MBB) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  MachineBasicBlock::iterator MBBI = MBB.getLastNonDebugInstr();
  DebugLoc DL;
  if (MBBI != MBB.end())
    DL = MBBI->getDebugLoc();

  const TargetInstrInfo &TII = *MF.getSubtarget().getInstrInfo();
  uint64_t StackSize = MFI.getStackSize();
  bool HasFP = hasFP(MF);

  if (!StackSize && !HasFP)
    return;

  // Z80 epilogue (before RET):
  // 1. LD SP,IX   - Restore stack pointer from frame pointer
  // 2. POP IX     - Restore old frame pointer

  if (HasFP) {
    // Restore SP from frame pointer
    BuildMI(MBB, MBBI, DL, TII.get(Z80::LD_SP_IX));
    // Restore old frame pointer
    BuildMI(MBB, MBBI, DL, TII.get(Z80::POP_IX));
  } else if (StackSize > 0) {
    // No frame pointer, just deallocate locals
    if (StackSize <= 4) {
      for (uint64_t i = 0; i < StackSize; ++i) {
        BuildMI(MBB, MBBI, DL, TII.get(Z80::INC_SP));
      }
    } else {
      // LD HL, StackSize
      // ADD HL, SP
      // LD SP, HL
      BuildMI(MBB, MBBI, DL, TII.get(Z80::LD_HL_nn)).addImm(StackSize);
      BuildMI(MBB, MBBI, DL, TII.get(Z80::ADD_HL_SP));
      BuildMI(MBB, MBBI, DL, TII.get(Z80::LD_SP_HL));
    }
  }
}

void Z80FrameLowering::determineCalleeSaves(MachineFunction &MF,
                                            BitVector &SavedRegs,
                                            RegScavenger *RS) const {
  TargetFrameLowering::determineCalleeSaves(MF, SavedRegs, RS);

  // TODO: Add frame pointer register to saved regs if hasFP(MF)
}

// Get the PUSH opcode for a register
static unsigned getPushOpcodeForReg(Register Reg) {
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

// Get the POP opcode for a register
static unsigned getPopOpcodeForReg(Register Reg) {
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

bool Z80FrameLowering::spillCalleeSavedRegisters(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator MI,
    ArrayRef<CalleeSavedInfo> CSI, const TargetRegisterInfo *TRI) const {
  if (CSI.empty())
    return true;

  MachineFunction &MF = *MBB.getParent();
  const TargetInstrInfo &TII = *MF.getSubtarget().getInstrInfo();
  DebugLoc DL;
  if (MI != MBB.end())
    DL = MI->getDebugLoc();

  // Spill registers using PUSH
  for (const CalleeSavedInfo &CS : CSI) {
    Register Reg = CS.getReg();
    unsigned Opcode = getPushOpcodeForReg(Reg);

    if (Opcode) {
      BuildMI(MBB, MI, DL, TII.get(Opcode));
    } else {
      // For 8-bit registers that don't have PUSH, we need to save via stack slot
      // For now, just skip - the register allocator will handle it
    }
  }

  return true;
}

bool Z80FrameLowering::restoreCalleeSavedRegisters(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator MI,
    MutableArrayRef<CalleeSavedInfo> CSI, const TargetRegisterInfo *TRI) const {
  if (CSI.empty())
    return true;

  MachineFunction &MF = *MBB.getParent();
  const TargetInstrInfo &TII = *MF.getSubtarget().getInstrInfo();
  DebugLoc DL;
  if (MI != MBB.end())
    DL = MI->getDebugLoc();

  // Restore registers using POP in reverse order
  for (auto I = CSI.rbegin(), E = CSI.rend(); I != E; ++I) {
    Register Reg = I->getReg();
    unsigned Opcode = getPopOpcodeForReg(Reg);

    if (Opcode) {
      BuildMI(MBB, MI, DL, TII.get(Opcode));
    }
  }

  return true;
}
