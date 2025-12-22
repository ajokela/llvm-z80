//===-- Z80InstrBuilder.h - Functions to aid building insts -----*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file exposes functions that may be used to handle Z80 instruction
// building quirks in a cleaner way.
//
// Note: Z80 instructions are register-specific (INC_A, INC_B, etc.) rather
// than generic (INC_r). These helper functions may need to be expanded
// to handle specific register cases as needed.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_Z80_Z80INSTRBUILDER_H
#define LLVM_LIB_TARGET_Z80_Z80INSTRBUILDER_H

#include "Z80Subtarget.h"
#include "MCTargetDesc/Z80MCTargetDesc.h"
#include "llvm/CodeGen/GlobalISel/MachineIRBuilder.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineMemOperand.h"
#include "llvm/CodeGen/MachineOperand.h"
#include "llvm/CodeGen/TargetOpcodes.h"

namespace llvm {

// Z80 INC/DEC helpers - these need to be register-specific
// TODO: Implement proper register-based opcode selection
static inline unsigned getIncPseudoOpcode(const MachineIRBuilder &Builder) {
  // Return generic opcode - caller must handle register selection
  return TargetOpcode::G_ADD;  // Use generic add as placeholder
}

static inline unsigned getDecPseudoOpcode(const MachineIRBuilder &Builder) {
  // Return generic opcode - caller must handle register selection
  return TargetOpcode::G_SUB;  // Use generic sub as placeholder
}

// TODO: Implement proper 8-bit and 16-bit immediate load selection
static inline MachineInstrBuilder
buildLdImm(MachineIRBuilder &Builder, const DstOp &Dest) {
  LLT DestType = Dest.getLLTTy(*Builder.getMRI());
  assert(DestType.isByteSized() && DestType.getScalarSizeInBits() <= 16);

  // Use generic constant opcode - proper instruction selection happens later
  return Builder.buildInstr(TargetOpcode::G_CONSTANT, {Dest}, {});
}

} // end namespace llvm

#endif
