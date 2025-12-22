//===-- Z80RegisterInfo.cpp - Z80 Register Information --------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains the Z80 implementation of the TargetRegisterInfo class.
//
//===----------------------------------------------------------------------===//

#include "Z80RegisterInfo.h"

#include "MCTargetDesc/Z80MCTargetDesc.h"
#include "Z80.h"
#include "Z80FrameLowering.h"
#include "Z80Subtarget.h"
#include "llvm/CodeGen/MachineBasicBlock.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/TargetFrameLowering.h"
#include "llvm/IR/CallingConv.h"
#include "llvm/Support/ErrorHandling.h"

#define DEBUG_TYPE "z80-reginfo"

#define GET_REGINFO_TARGET_DESC
#include "Z80GenRegisterInfo.inc"

using namespace llvm;

Z80RegisterInfo::Z80RegisterInfo()
    : Z80GenRegisterInfo(/*RA=*/0, /*DwarfFlavor=*/0, /*EHFlavor=*/0,
                         /*PC=*/0, /*HwMode=*/0) {}

const MCPhysReg *
Z80RegisterInfo::getCalleeSavedRegs(const MachineFunction *MF) const {
  return Z80_CSR_SaveList;
}

const uint32_t *
Z80RegisterInfo::getCallPreservedMask(const MachineFunction &MF,
                                      CallingConv::ID CallingConv) const {
  return Z80_CSR_RegMask;
}

BitVector Z80RegisterInfo::getReservedRegs(const MachineFunction &MF) const {
  BitVector Reserved(getNumRegs());

  // Reserve the stack pointer
  Reserved.set(Z80::SP);

  // Reserve the frame pointer if needed
  const TargetFrameLowering *TFI = getFrameLowering(MF);
  if (TFI->hasFP(MF)) {
    Reserved.set(Z80::IX);
  }

  return Reserved;
}

const TargetRegisterClass *
Z80RegisterInfo::getLargestLegalSuperClass(const TargetRegisterClass *RC,
                                           const MachineFunction &) const {
  if (RC->hasSuperClass(&Z80::Anyi8RegClass))
    return &Z80::Anyi8RegClass;
  if (RC->hasSuperClass(&Z80::Anyi16RegClass))
    return &Z80::Anyi16RegClass;
  return RC;
}

bool Z80RegisterInfo::eliminateFrameIndex(MachineBasicBlock::iterator MI,
                                          int SPAdj, unsigned FIOperandNum,
                                          RegScavenger *RS) const {
  MachineFunction &MF = *MI->getMF();
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  const TargetFrameLowering *TFI = getFrameLowering(MF);

  int Idx = MI->getOperand(FIOperandNum).getIndex();
  int64_t Offset = MFI.getObjectOffset(Idx);

  // Z80 stack frame layout (with frame pointer):
  //   [parameters]     (IX+4, IX+5, ...)  - passed by caller
  //   [return address] (IX+2, IX+3)       - pushed by CALL
  //   [saved IX]       (IX+0, IX+1)       - pushed in prologue, IX points here
  //   [local var 1]    (IX-2, IX-1)       - allocated in prologue
  //   [local var 2]    (IX-4, IX-3)       <- SP after allocation
  //
  // Local variables have negative offsets from IX (they're below the saved IX).
  // The object offset from MFI is already negative for locals.
  // We do NOT add StackSize here - that would make the offset positive,
  // which would incorrectly access the saved IX or return address.

  if (TFI->hasFP(MF)) {
    // With a frame pointer, locals are at negative offsets from IX.
    // Object offsets are already set up correctly (negative for locals).
    // No adjustment needed.
  } else {
    // Without a frame pointer, we reference from SP.
    // Need to add stack size since SP points to bottom of frame.
    Offset += MFI.getStackSize();
  }

  // Add any additional offset from the instruction operand
  // (for accessing bytes within a multi-byte stack slot)
  if (FIOperandNum + 1 < MI->getNumOperands() &&
      MI->getOperand(FIOperandNum + 1).isImm()) {
    Offset += MI->getOperand(FIOperandNum + 1).getImm();
    // Remove the extra immediate operand
    MI->removeOperand(FIOperandNum + 1);
  }

  // Clamp offset to signed 8-bit range for Z80 indexed addressing
  // (IX+d) displacement is signed byte: -128 to +127
  if (Offset < -128 || Offset > 127) {
    // TODO: Handle large offsets by using temporary register
    llvm_unreachable("Frame offset out of range for Z80 indexed addressing");
  }

  // For Z80 IX-indexed instructions (LD r,(IX+d) etc.), the IX register
  // is implicit in the opcode. We just need to change the frame index
  // operand to the displacement value.
  MI->getOperand(FIOperandNum).ChangeToImmediate(Offset);

  return false;
}

Register Z80RegisterInfo::getFrameRegister(const MachineFunction &MF) const {
  const TargetFrameLowering *TFI = getFrameLowering(MF);
  return TFI->hasFP(MF) ? Z80::IX : Z80::SP;
}

StringRef Z80RegisterInfo::getRegAsmName(MCRegister Reg) const {
  // Return register names for inline assembly
  switch (Reg.id()) {
  case Z80::A: return "a";
  case Z80::B: return "b";
  case Z80::C: return "c";
  case Z80::D: return "d";
  case Z80::E: return "e";
  case Z80::H: return "h";
  case Z80::L: return "l";
  case Z80::BC: return "bc";
  case Z80::DE: return "de";
  case Z80::HL: return "hl";
  case Z80::IX: return "ix";
  case Z80::IY: return "iy";
  case Z80::SP: return "sp";
  default: return "";
  }
}
