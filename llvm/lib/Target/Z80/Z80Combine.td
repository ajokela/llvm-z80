//===-- Z80Combine.td - Describe Z80 combiner -------------*- tablegen -*-===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===---------------------------------------------------------------------===//
//
// This file describes which combine operations are included in the Z80
// combiner.
//
// TODO: Add Z80-specific combine rules as the backend matures.
//
//===---------------------------------------------------------------------===//

// Minimal combiner using only standard LLVM GlobalISel combines.
// Target-specific combines can be added here as the Z80 backend develops.

def Z80Combiner : GICombiner<"Z80CombinerImpl", [
  all_combines,
]>;
