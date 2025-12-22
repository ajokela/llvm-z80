//===-- Z80MachineScheduler.cpp - Z80 Instruction Scheduler ---------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file defines the Z80 machine instruction scheduler.
//
// The Z80 has limited registers and no cache. Register pressure is the
// primary concern for scheduling.
//
//===----------------------------------------------------------------------===//

#include "Z80MachineScheduler.h"
#include "MCTargetDesc/Z80MCTargetDesc.h"
#include "Z80RegisterInfo.h"
#include "llvm/CodeGen/MachineInstr.h"
#include "llvm/CodeGen/MachineOperand.h"
#include "llvm/CodeGen/MachineScheduler.h"

using namespace llvm;

Z80SchedStrategy::Z80SchedStrategy(const MachineSchedContext *C)
    : GenericScheduler(C) {}

bool Z80SchedStrategy::tryCandidate(SchedCandidate &Cand,
                                    SchedCandidate &TryCand,
                                    SchedBoundary *Zone) const {

  // Initialize the candidate if needed.
  if (!Cand.isValid()) {
    TryCand.Reason = NodeOrder;
    return true;
  }

  // Prioritize accumulator pressure - the A register is most constrained
  if (tryLess(
          registerClassPressureDiff(Z80::AcRegClass, TryCand.SU, TryCand.AtTop),
          registerClassPressureDiff(Z80::AcRegClass, Cand.SU, Cand.AtTop),
          TryCand, Cand, PhysReg))
    return TryCand.Reason != NoCand;

  // Then 16-bit register pressure (HL, DE, BC)
  if (tryLess(
          registerClassPressureDiff(Z80::GR16RegClass, TryCand.SU, TryCand.AtTop),
          registerClassPressureDiff(Z80::GR16RegClass, Cand.SU, Cand.AtTop),
          TryCand, Cand, PhysReg))
    return TryCand.Reason != NoCand;

  // Then 8-bit register pressure
  if (tryLess(
          registerClassPressureDiff(Z80::GR8RegClass, TryCand.SU, TryCand.AtTop),
          registerClassPressureDiff(Z80::GR8RegClass, Cand.SU, Cand.AtTop),
          TryCand, Cand, PhysReg))
    return TryCand.Reason != NoCand;

  // Avoid exceeding the target's limit.
  if (DAG->isTrackingPressure() &&
      tryPressure(TryCand.RPDelta.Excess, Cand.RPDelta.Excess, TryCand, Cand,
                  RegExcess, TRI, DAG->MF))
    return TryCand.Reason != NoCand;

  // Avoid increasing the max critical pressure in the scheduled region.
  if (DAG->isTrackingPressure() &&
      tryPressure(TryCand.RPDelta.CriticalMax, Cand.RPDelta.CriticalMax,
                  TryCand, Cand, RegCritical, TRI, DAG->MF))
    return TryCand.Reason != NoCand;

  // Avoid increasing the max pressure of the entire region.
  if (DAG->isTrackingPressure() &&
      tryPressure(TryCand.RPDelta.CurrentMax, Cand.RPDelta.CurrentMax, TryCand,
                  Cand, RegMax, TRI, DAG->MF))
    return TryCand.Reason != NoCand;

  // We only compare a subset of features when comparing nodes between
  // Top and Bottom boundary. Some properties are simply incomparable, in many
  // other instances we should only override the other boundary if something
  // is a clear good pick on one boundary. Skip heuristics that are more
  // "tie-breaking" in nature.
  bool SameBoundary = Zone != nullptr;
  if (SameBoundary) {
    // Fall through to original instruction order.
    if ((Zone->isTop() && TryCand.SU->NodeNum < Cand.SU->NodeNum) ||
        (!Zone->isTop() && TryCand.SU->NodeNum > Cand.SU->NodeNum)) {
      TryCand.Reason = NodeOrder;
      return true;
    }
  }

  return false;
}

// Returns the change in pressure in a SU for a physical register.
int Z80SchedStrategy::registerClassPressureDiff(const TargetRegisterClass &RC,
                                                const SUnit *SU,
                                                bool IsTop) const {
  const MachineInstr *MI = SU->getInstr();

  int PressureDiff = 0;
  for (const MachineOperand &MO : MI->operands()) {
    if (!MO.isReg() || !MO.getReg().isPhysical() || !RC.contains(MO.getReg()))
      continue;
    if (MO.isDef()) {
      PressureDiff += IsTop ? 1 : -1;
    } else {
      PressureDiff += IsTop ? -1 : 1;
    }
  }
  return PressureDiff;
}
