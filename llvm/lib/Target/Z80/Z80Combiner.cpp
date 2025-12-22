//===-- Z80Combiner.cpp - Z80 GlobalIsel Combiner -------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file declares the Z80 global machine instruction combiner.
//
// Key combines:
// - G_ICMP + G_BRCOND -> Conditional branch (JP Z/NZ/C/NC/etc.)
//
//===----------------------------------------------------------------------===//

#include "Z80Combiner.h"

#include "MCTargetDesc/Z80MCTargetDesc.h"
#include "Z80.h"
#include "Z80Subtarget.h"

#include "llvm/CodeGen/GlobalISel/MachineIRBuilder.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/TargetOpcodes.h"
#include "llvm/IR/Instructions.h"

#define DEBUG_TYPE "z80-combiner"

using namespace llvm;

namespace {

class Z80Combiner : public MachineFunctionPass {
public:
  static char ID;

  bool IsPreLegalize;

  Z80Combiner(bool IsPreLegalize) : MachineFunctionPass(ID), IsPreLegalize(IsPreLegalize) {
    initializeZ80CombinerPass(*PassRegistry::getPassRegistry());
  }

  StringRef getPassName() const override { return "Z80Combiner"; }

  bool runOnMachineFunction(MachineFunction &MF) override;

  void getAnalysisUsage(AnalysisUsage &AU) const override;

private:
  bool tryCombineBrCond(MachineInstr &MI, MachineRegisterInfo &MRI);
};

void Z80Combiner::getAnalysisUsage(AnalysisUsage &AU) const {
  getSelectionDAGFallbackAnalysisUsage(AU);
  MachineFunctionPass::getAnalysisUsage(AU);
}

bool Z80Combiner::tryCombineBrCond(MachineInstr &MI, MachineRegisterInfo &MRI) {
  // Look for: G_BRCOND %cond, %bb
  // Where %cond = G_ICMP pred, %lhs, %rhs
  // And %cond has only one use (this G_BRCOND)
  //
  // NOTE: This optimization is currently disabled due to register coalescer
  // issues with the generated COPY instructions. The fused compare-branch
  // creates copies to physical registers that the coalescer can't handle.
  // TODO: Fix this by using proper register class constraints or a different
  // approach to instruction selection.
  return false;

  if (MI.getOpcode() != TargetOpcode::G_BRCOND)
    return false;

  Register CondReg = MI.getOperand(0).getReg();
  if (!MRI.hasOneNonDBGUse(CondReg))
    return false;

  MachineInstr *CondDef = MRI.getVRegDef(CondReg);
  if (!CondDef || CondDef->getOpcode() != TargetOpcode::G_ICMP)
    return false;

  // We found G_ICMP -> G_BRCOND pattern
  CmpInst::Predicate Pred =
      static_cast<CmpInst::Predicate>(CondDef->getOperand(1).getPredicate());
  Register LHS = CondDef->getOperand(2).getReg();
  Register RHS = CondDef->getOperand(3).getReg();
  MachineBasicBlock *TargetBB = MI.getOperand(1).getMBB();

  // Choose the right fused opcode based on predicate
  unsigned NewOpc;
  switch (Pred) {
  case CmpInst::ICMP_EQ:
    NewOpc = Z80::G_Z80_CMP_BR_EQ;
    break;
  case CmpInst::ICMP_NE:
    NewOpc = Z80::G_Z80_CMP_BR_NE;
    break;
  case CmpInst::ICMP_ULT:
    NewOpc = Z80::G_Z80_CMP_BR_ULT;
    break;
  case CmpInst::ICMP_UGE:
    NewOpc = Z80::G_Z80_CMP_BR_UGE;
    break;
  default:
    // Unsupported predicate, don't fuse
    return false;
  }

  MachineIRBuilder MIB(MI);

  // Create the fused compare-and-branch instruction
  MIB.buildInstr(NewOpc)
      .addUse(LHS)
      .addUse(RHS)
      .addMBB(TargetBB);

  // Remove the original G_BRCOND and G_ICMP
  MI.eraseFromParent();
  CondDef->eraseFromParent();

  return true;
}

bool Z80Combiner::runOnMachineFunction(MachineFunction &MF) {
  if (MF.getProperties().hasProperty(
          MachineFunctionProperties::Property::FailedISel))
    return false;

  bool Changed = false;
  MachineRegisterInfo &MRI = MF.getRegInfo();

  // Post-legalization combines for branch optimization
  if (!IsPreLegalize) {
    for (MachineBasicBlock &MBB : MF) {
      // Collect instructions to process (to avoid iterator invalidation)
      SmallVector<MachineInstr *, 16> WorkList;
      for (MachineInstr &MI : MBB) {
        if (MI.getOpcode() == TargetOpcode::G_BRCOND)
          WorkList.push_back(&MI);
      }

      for (MachineInstr *MI : WorkList) {
        Changed |= tryCombineBrCond(*MI, MRI);
      }
    }
  }

  return Changed;
}

} // namespace

char Z80Combiner::ID = 0;

INITIALIZE_PASS(Z80Combiner, DEBUG_TYPE, "Z80 Combiner", false, false)

FunctionPass *llvm::createZ80PreLegalizerCombiner() {
  return new Z80Combiner(/*IsPreLegalize*/ true);
}

FunctionPass *llvm::createZ80PostLegalizerCombiner() {
  return new Z80Combiner(/*IsPreLegalize*/ false);
}
