//===-- Z80InsertCopies.cpp - Z80 Copy Insertion --------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file defines the Z80 copy insertion pass.
//
// Currently a stub - Z80 doesn't have the same register coalescing issues
// as MOS 6502 due to its more flexible register architecture.
//
//===----------------------------------------------------------------------===//

#include "Z80InsertCopies.h"

#include "MCTargetDesc/Z80MCTargetDesc.h"
#include "Z80.h"
#include "Z80RegisterInfo.h"

#include "llvm/CodeGen/MachineBasicBlock.h"
#include "llvm/CodeGen/MachineInstr.h"
#include "llvm/CodeGen/MachineOperand.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/TargetRegisterInfo.h"

#define DEBUG_TYPE "z80-insert-copies"

using namespace llvm;

namespace {

class Z80InsertCopies : public MachineFunctionPass {
public:
  static char ID;

  Z80InsertCopies() : MachineFunctionPass(ID) {
    llvm::initializeZ80InsertCopiesPass(*PassRegistry::getPassRegistry());
  }

  bool runOnMachineFunction(MachineFunction &MF) override;
};

bool Z80InsertCopies::runOnMachineFunction(MachineFunction &MF) {
  // Z80 doesn't need the same copy insertion optimization as MOS 6502
  // due to its more flexible register set
  return false;
}

} // namespace

char Z80InsertCopies::ID = 0;

INITIALIZE_PASS(Z80InsertCopies, DEBUG_TYPE, "Z80 Copy Insertion", false, false)

MachineFunctionPass *llvm::createZ80InsertCopiesPass() {
  return new Z80InsertCopies;
}
