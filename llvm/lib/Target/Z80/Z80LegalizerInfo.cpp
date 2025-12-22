//===-- Z80LegalizerInfo.cpp - Z80 Legalizer -----------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file defines the interface that Z80 uses to legalize generic MIR.
//
// The Z80 is an 8-bit processor with some 16-bit operations. The legalizer
// needs to handle breaking down larger operations into sequences of 8-bit
// and 16-bit operations.
//
//===----------------------------------------------------------------------===//

#include "Z80LegalizerInfo.h"

#include "MCTargetDesc/Z80MCTargetDesc.h"
#include "Z80Subtarget.h"

#include "llvm/CodeGen/GlobalISel/GenericMachineInstrs.h"
#include "llvm/CodeGen/GlobalISel/LegalizerHelper.h"
#include "llvm/CodeGen/GlobalISel/MachineIRBuilder.h"
#include "llvm/CodeGen/TargetOpcodes.h"
#include "llvm/IR/IntrinsicsZ80.h"

using namespace llvm;

Z80LegalizerInfo::Z80LegalizerInfo(const Z80Subtarget &STI) {
  using namespace TargetOpcode;

  const LLT S1 = LLT::scalar(1);
  const LLT S8 = LLT::scalar(8);
  const LLT S16 = LLT::scalar(16);
  const LLT S32 = LLT::scalar(32);
  const LLT P0 = LLT::pointer(0, 16); // Default address space, 16-bit pointers

  // Basic type legalization for Z80
  // Most operations need to be broken down to 8-bit or 16-bit
  // 32-bit operations are narrowed to pairs of 16-bit operations

  // Constants - clamp to legal sizes, narrow larger
  getActionDefinitionsBuilder(G_CONSTANT)
      .legalFor({S8, S16})
      .widenScalarToNextPow2(0, 8)
      .clampScalar(0, S8, S16);

  // Frame index
  getActionDefinitionsBuilder(G_FRAME_INDEX).legalFor({P0});

  // Global values
  getActionDefinitionsBuilder(G_GLOBAL_VALUE).legalFor({P0});

  // Integer extension/truncation
  getActionDefinitionsBuilder({G_ANYEXT, G_SEXT, G_ZEXT})
      .legalFor({{S16, S8}})
      .clampScalar(0, S8, S16);

  getActionDefinitionsBuilder(G_TRUNC)
      .legalFor({{S8, S16}})
      .clampScalar(0, S8, S16);

  // Basic ALU operations
  // For 32-bit and larger, narrow to 16-bit which generates carry chains
  getActionDefinitionsBuilder({G_ADD, G_SUB})
      .legalFor({S8, S16})
      .narrowScalar(0, LegalizeMutations::changeTo(0, S16))
      .clampScalar(0, S8, S16);

  // Carry-chain operations for multi-precision arithmetic
  // G_UADDO: unsigned add with overflow (returns result + overflow flag)
  // G_UADDE: unsigned add with carry in (for chaining)
  // These are used when narrowing 32-bit+ operations
  getActionDefinitionsBuilder({G_UADDO, G_SADDO})
      .legalFor({{S16, S1}})
      .narrowScalar(0, LegalizeMutations::changeTo(0, S16))
      .minScalar(1, S1);

  getActionDefinitionsBuilder({G_UADDE, G_SADDE})
      .legalFor({{S16, S1}})
      .narrowScalar(0, LegalizeMutations::changeTo(0, S16))
      .minScalar(2, S1);

  getActionDefinitionsBuilder({G_USUBO, G_SSUBO})
      .legalFor({{S16, S1}})
      .narrowScalar(0, LegalizeMutations::changeTo(0, S16))
      .minScalar(1, S1);

  getActionDefinitionsBuilder({G_USUBE, G_SSUBE})
      .legalFor({{S16, S1}})
      .narrowScalar(0, LegalizeMutations::changeTo(0, S16))
      .minScalar(2, S1);

  getActionDefinitionsBuilder({G_AND, G_OR, G_XOR})
      .legalFor({S8})
      .clampScalar(0, S8, S8);

  // Shifts - 8-bit shifts are native, 16-bit left shift uses ADD HL,HL
  getActionDefinitionsBuilder(G_SHL)
      .legalFor({{S8, S8}, {S16, S8}})
      .clampScalar(0, S8, S16)
      .clampScalar(1, S8, S8);

  getActionDefinitionsBuilder({G_LSHR, G_ASHR})
      .legalFor({{S8, S8}})
      .clampScalar(0, S8, S8)
      .clampScalar(1, S8, S8);

  // Multiply - Z80 has no hardware multiply
  // Mark as legal and handle in instruction selector by emitting a call
  getActionDefinitionsBuilder(G_MUL)
      .legalFor({S16})
      .widenScalarToNextPow2(0)
      .clampScalar(0, S16, S16);

  // Division - Z80 has no hardware divide
  // Mark as legal and handle in instruction selector by emitting a call
  getActionDefinitionsBuilder({G_SDIV, G_UDIV, G_SREM, G_UREM})
      .legalFor({S16})
      .widenScalarToNextPow2(0)
      .clampScalar(0, S16, S16);

  // Comparisons
  // G_ICMP produces a boolean result - we widen it to S8 since Z80 has
  // no 1-bit registers. The result will be 0 or 1.
  // Note: s1 IS a power of 2, so widenScalarToNextPow2 won't widen it.
  // We must use minScalar to force s1 -> s8.
  getActionDefinitionsBuilder(G_ICMP)
      .legalFor({{S8, S8}, {S8, S16}})
      .minScalar(0, S8)
      .clampScalar(1, S8, S16);

  // Select
  // G_SELECT condition (operand 1) is s1, which needs widening to s8
  getActionDefinitionsBuilder(G_SELECT)
      .legalFor({{S8, S8}, {S16, S8}})
      .minScalar(1, S8)
      .clampScalar(0, S8, S16);

  // Memory operations
  getActionDefinitionsBuilder({G_LOAD, G_STORE})
      .legalForTypesWithMemDesc({{S8, P0, S8, 1},
                                  {S16, P0, S16, 1},
                                  {P0, P0, S16, 1}})
      .clampScalar(0, S8, S16);

  // Pointer operations
  getActionDefinitionsBuilder(G_PTR_ADD).legalFor({{P0, S16}});

  // Branches
  // G_BRCOND takes a boolean condition - we use S8 since Z80 has no 1-bit regs.
  // Non-zero means branch taken.
  // Note: s1 IS a power of 2, so widenScalarToNextPow2 won't widen it.
  getActionDefinitionsBuilder(G_BRCOND)
      .legalFor({S8})
      .minScalar(0, S8);
  getActionDefinitionsBuilder(G_BR).legalIf([](const LegalityQuery &) { return true; });

  // PHI nodes
  getActionDefinitionsBuilder(G_PHI)
      .legalFor({S8, S16, P0})
      .clampScalar(0, S8, S16);

  // Copy
  getActionDefinitionsBuilder(G_IMPLICIT_DEF)
      .legalFor({S8, S16, P0})
      .clampScalar(0, S8, S16);

  // Merge/unmerge for extracting/combining values
  // S8 from S16, S16 from S32
  getActionDefinitionsBuilder(G_UNMERGE_VALUES)
      .legalFor({{S8, S16}, {S16, S32}});

  getActionDefinitionsBuilder(G_MERGE_VALUES)
      .legalFor({{S16, S8}, {S32, S16}});

  // Build vector (for creating 16-bit from two 8-bit values)
  getActionDefinitionsBuilder(G_BUILD_VECTOR)
      .legalFor({{S16, S8}});

  getLegacyLegalizerInfo().computeTables();
}

bool Z80LegalizerInfo::legalizeIntrinsic(LegalizerHelper &Helper,
                                          MachineInstr &MI) const {
  // Handle Z80-specific intrinsics
  unsigned IntrinsicID = cast<GIntrinsic>(MI).getIntrinsicID();

  switch (IntrinsicID) {
  case Intrinsic::z80_in:
  case Intrinsic::z80_out:
  case Intrinsic::z80_halt:
  case Intrinsic::z80_di:
  case Intrinsic::z80_ei:
  case Intrinsic::z80_nop:
    // These intrinsics are legal and will be selected directly
    return true;
  default:
    return false;
  }
}

bool Z80LegalizerInfo::legalizeCustom(LegalizerHelper &Helper,
                                       MachineInstr &MI,
                                       LostDebugLocObserver &LocObserver) const {
  // TODO: Handle custom legalization for Z80
  return false;
}
