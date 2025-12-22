//===-- Z80Features.td - Z80 Features ---------------------*- tablegen -*-===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===---------------------------------------------------------------------===//
// Z80 Features and Subtarget Definitions
//===---------------------------------------------------------------------===//

// Base Z80 feature - standard Z80 instruction set
def FeatureZ80
    : SubtargetFeature<"z80", "HasZ80", "true",
                       "Standard Z80 instruction set">;

// Z180 extensions (includes Z80)
def FeatureZ180
    : SubtargetFeature<"z180", "HasZ180", "true",
                       "Z180 extended instruction set",
                       [FeatureZ80]>;

// R800 extensions (MSX TurboR) - includes Z80 plus multiply
def FeatureR800
    : SubtargetFeature<"r800", "HasR800", "true",
                       "R800 instruction set with multiply",
                       [FeatureZ80]>;

// eZ80 extensions - 24-bit addressing mode
def FeatureEZ80
    : SubtargetFeature<"ez80", "HasEZ80", "true",
                       "eZ80 24-bit addressing extensions",
                       [FeatureZ80]>;

// Undocumented instructions (IX/IY half registers, etc.)
def FeatureUndocumented
    : SubtargetFeature<"undocumented", "HasUndocumented", "true",
                       "Enable undocumented Z80 instructions (IXH, IXL, IYH, IYL)">;

// Static stack allocation
def FeatureStaticStack
    : SubtargetFeature<"static-stack", "StaticStack", "true",
                       "Use statically-allocated stack frames if possible">;
