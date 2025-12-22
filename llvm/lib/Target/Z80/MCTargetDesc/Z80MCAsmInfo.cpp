//===-- Z80MCAsmInfo.cpp - Z80 asm properties -----------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains the declarations of the Z80MCAsmInfo properties.
//
//===----------------------------------------------------------------------===//

#include "Z80MCAsmInfo.h"
#include "MCTargetDesc/Z80MCExpr.h"
#include "Z80MCTargetDesc.h"

#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/TargetParser/Triple.h"

namespace llvm {

static const MCAsmInfo::AtSpecifier AtSpecifiers[] = {
    {Z80MCExpr::VK_IMM8, "mosimm8"},
    {Z80MCExpr::VK_IMM16, "mosimm16"},
    {Z80MCExpr::VK_ADDR8, "z80_8"},
    {Z80MCExpr::VK_ADDR16, "z80_16"},
    {Z80MCExpr::VK_ADDR16_LO, "z80_16lo"},
    {Z80MCExpr::VK_ADDR16_HI, "z80_16hi"},
    {Z80MCExpr::VK_ADDR24, "mos24"},
    {Z80MCExpr::VK_ADDR24_BANK, "mos24bank"},
    {Z80MCExpr::VK_ADDR24_SEGMENT, "mos24segment"},
    {Z80MCExpr::VK_ADDR24_SEGMENT_LO, "mos24segmentlo"},
    {Z80MCExpr::VK_ADDR24_SEGMENT_HI, "mos24segmenthi"},
    {Z80MCExpr::VK_ADDR13, "mos13"},
};

Z80MCAsmInfo::Z80MCAsmInfo(const Triple &TT, const MCTargetOptions &Options) {
  // While the platform uses 2-byte pointers, the ELF files use 4-byte pointers
  // to convey banking information; this field is used, among others, by the
  // DWARF debug structures.
  CodePointerSize = 4;
  CalleeSaveStackSlotSize = 0;
  SeparatorString = "\n";
  CommentString = ";";
  UseMotorolaIntegers = true;
  // Required for SPC700 $xx.0 bit addressing.
  DotAsIntSeparator = true;
  // Maximum instruction length across all supported subtargets.
  MaxInstLength = 7;
  SupportsDebugInformation = true;

  initializeAtSpecifiers(AtSpecifiers);
}

unsigned Z80MCAsmInfo::getMaxInstLength(const MCSubtargetInfo *STI) const {
  if (!STI)
    return MaxInstLength;

  // Z80 max instruction length:
  // - Basic Z80: 4 bytes (prefix + opcode + 2 bytes operand)
  // - eZ80: 6 bytes (ADL prefix + DD/FD + CB + displacement + opcode + operand)
  if (STI->hasFeature(Z80::FeatureEZ80))
    return 6;
  return 4;
}

} //  namespace llvm
