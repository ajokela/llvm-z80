//===-- Z80LowerSelect.cpp - Z80 Select Lowering --------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file defines the Z80 select pseudo lowering pass.
//
// G_SELECT instructions are lowered to a diamond control flow pattern:
//   - Branch on condition to TrueMBB or FalseMBB
//   - Both paths merge at SinkMBB with a PHI node
//
//===----------------------------------------------------------------------===//

#include "Z80LowerSelect.h"

#include "MCTargetDesc/Z80MCTargetDesc.h"
#include "Z80.h"
#include "llvm/ADT/SmallSet.h"
#include "llvm/CodeGen/GlobalISel/GenericMachineInstrs.h"
#include "llvm/CodeGen/GlobalISel/MachineIRBuilder.h"
#include "llvm/CodeGen/GlobalISel/Utils.h"
#include "llvm/CodeGen/MachineBasicBlock.h"
#include "llvm/CodeGen/MachineOperand.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/TargetInstrInfo.h"
#include "llvm/CodeGen/TargetOpcodes.h"

#define DEBUG_TYPE "z80-lower-select"

using namespace llvm;

namespace {

class Z80LowerSelect : public MachineFunctionPass {
public:
  static char ID;

  Z80LowerSelect() : MachineFunctionPass(ID) {
    llvm::initializeZ80LowerSelectPass(*PassRegistry::getPassRegistry());
  }

  MachineFunctionProperties getRequiredProperties() const override {
    return MachineFunctionProperties()
        .set(MachineFunctionProperties::Property::IsSSA)
        .set(MachineFunctionProperties::Property::Legalized);
  }

  MachineFunctionProperties getClearedProperties() const override {
    return MachineFunctionProperties().set(
        MachineFunctionProperties::Property::NoPHIs);
  }

  bool runOnMachineFunction(MachineFunction &MF) override;
  MachineFunction::reverse_iterator lowerSelect(GSelect &MI);
};

bool Z80LowerSelect::runOnMachineFunction(MachineFunction &MF) {
  LLVM_DEBUG(dbgs() << "\n\nHandling G_SELECTs in: " << MF.getName() << "\n\n");

  bool Changed = false;
  for (auto I = MF.rbegin(), E = MF.rend(); I != E; ++I) {
    for (MachineInstr &MBBI : mbb_reverse(*I)) {
      if (auto *S = dyn_cast<GSelect>(&MBBI)) {
        LLVM_DEBUG(dbgs() << "Lowering: " << *S);
        Changed = true;
        I = lowerSelect(*S);
        break;
      }
    }
  }
  return Changed;
}

MachineFunction::reverse_iterator Z80LowerSelect::lowerSelect(GSelect &MI) {
  Register Dst = MI.getOperand(0).getReg();
  Register Tst = MI.getCondReg();
  Register TrueValue = MI.getTrueReg();
  Register FalseValue = MI.getFalseReg();

  MachineIRBuilder Builder(MI);
  MachineBasicBlock &MBB = Builder.getMBB();
  MachineFunction &MF = Builder.getMF();

  // To lower a G_SELECT instruction, we create a diamond control-flow pattern.
  // The incoming instruction knows the destination vreg to set, the condition
  // to branch on, and the true/false values to select between.
  const BasicBlock *LLVM_BB = MBB.getBasicBlock();
  MachineFunction::iterator It = std::next(MBB.getIterator());

  //  thisMBB:
  //   ...
  //   G_BRCOND %Tst, %TrueMBB
  //   G_BR --> %FalseMBB
  //
  //  TrueMBB:
  //   G_BR --> %SinkMBB
  //
  //  FalseMBB:
  //   G_BR --> %SinkMBB
  //
  //  SinkMBB:
  //   %Result = G_PHI [ %TrueValue, TrueMBB ], [ %FalseValue, FalseMBB ]
  MachineBasicBlock *TrueMBB = MF.CreateMachineBasicBlock(LLVM_BB);
  MachineBasicBlock *FalseMBB = MF.CreateMachineBasicBlock(LLVM_BB);
  MachineBasicBlock *SinkMBB = MF.CreateMachineBasicBlock(LLVM_BB);
  MF.insert(It, TrueMBB);
  MF.insert(It, FalseMBB);
  MF.insert(It, SinkMBB);

  // Transfer the remainder of MBB and its successor edges to SinkMBB.
  SinkMBB->splice(SinkMBB->begin(), &MBB, std::next(MI.getIterator()),
                  MBB.end());
  SinkMBB->transferSuccessorsAndUpdatePHIs(&MBB);

  // Add the True and False blocks as successors.
  MBB.addSuccessor(TrueMBB);
  MBB.addSuccessor(FalseMBB);

  // Build conditional branch: if Tst is true, go to TrueMBB
  Builder.buildBrCond(Tst, *TrueMBB);
  // Build unconditional branch to FalseMBB
  Builder.buildBr(*FalseMBB);

  // TrueMBB jumps to SinkMBB
  TrueMBB->addSuccessor(SinkMBB);
  Builder.setInsertPt(*TrueMBB, TrueMBB->end());
  Builder.buildBr(*SinkMBB);

  // FalseMBB jumps to SinkMBB
  FalseMBB->addSuccessor(SinkMBB);
  Builder.setInsertPt(*FalseMBB, FalseMBB->end());
  Builder.buildBr(*SinkMBB);

  // SinkMBB: Build PHI node to select the result
  Builder.setInsertPt(*SinkMBB, SinkMBB->begin());
  Builder.buildInstr(TargetOpcode::G_PHI)
      .addDef(Dst)
      .addUse(TrueValue)
      .addMBB(TrueMBB)
      .addUse(FalseValue)
      .addMBB(FalseMBB);

  MI.eraseFromParent();
  return MachineFunction::reverse_iterator(*SinkMBB);
}

} // namespace

char Z80LowerSelect::ID = 0;

INITIALIZE_PASS(Z80LowerSelect, DEBUG_TYPE,
                "Lower Z80 Select pseudo-instruction", false, false)

MachineFunctionPass *llvm::createZ80LowerSelectPass() {
  return new Z80LowerSelect();
}
