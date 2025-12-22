//===-- Z80CallingConv.td - Calling Conventions Z80 --------*- tablegen -*-===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This describes the calling conventions for the Z80 architecture.
//
//===----------------------------------------------------------------------===//
//
// Z80 Calling Convention Notes:
//
// The Z80 has limited registers compared to modern architectures:
// - 8-bit: A, B, C, D, E, H, L (7 general purpose)
// - 16-bit pairs: BC, DE, HL, IX, IY, SP
// - Flags: F register (not directly accessible)
//
// Register usage:
// - A: Accumulator, used for return values (8-bit)
// - HL: Primary 16-bit register, used for return values and pointers
// - BC, DE: Additional 16-bit registers for parameters
// - IX: Often used as frame pointer
// - IY: Sometimes reserved for system use (e.g., on ZX Spectrum)
// - SP: Stack pointer (callee-saved)
//
// Caller-saved: A, BC, DE, HL, F
// Callee-saved: IX, IY, SP
//
// Arguments are passed:
// 1. First 8-bit value in A
// 2. First 16-bit pointer/value in HL
// 3. Additional 16-bit values in DE, then BC
// 4. Remaining arguments on stack (right to left)
//
// Return values:
// - 8-bit: A
// - 16-bit: HL
// - 32-bit: DE:HL (DE high, HL low)
//
//===----------------------------------------------------------------------===//

let Entry = 1 in {
def CC_Z80 : CallingConv<[
  CCIfType<[i1], CCPromoteToType<i8>>,

  // 8-bit values go in A first
  CCIfType<[i8], CCAssignToReg<[A]>>,

  // 16-bit values and pointers go in HL first, then DE, then BC
  CCIfType<[i16], CCAssignToReg<[HL, DE, BC]>>,

  // Remaining values go on the stack
  CCAssignToStack<0, 1>
]>;

// Return value convention
def RetCC_Z80 : CallingConv<[
  CCIfType<[i1], CCPromoteToType<i8>>,

  // 8-bit returns in A
  CCIfType<[i8], CCAssignToReg<[A]>>,

  // 16-bit returns in HL
  CCIfType<[i16], CCAssignToReg<[HL]>>
]>;

// Calling convention for variable arguments
def CC_Z80_VarArgs : CallingConv<[
  CCIfType<[i1], CCPromoteToType<i8>>,

  // All variable arguments are passed on the stack
  CCAssignToStack<0, 1>
]>;
}

// Callee-saved registers: IX, IY (SP is implicitly saved)
def Z80_CSR : CalleeSavedRegs<(add IX, IY)>;

// Interrupt handler saves all registers
def Z80_Interrupt_CSR : CalleeSavedRegs<(add A, B, C, D, E, H, L, BC, DE, HL, IX, IY)>;
