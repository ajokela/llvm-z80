//===-- Z80CallingConv.h - Z80 Calling Convention-----------------*- C++
//-*-===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file declares the Z80 calling convention.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_Z80_Z80CALLINGCONV_H
#define LLVM_LIB_TARGET_Z80_Z80CALLINGCONV_H

#include "MCTargetDesc/Z80MCTargetDesc.h"
#include "llvm/CodeGen/CallingConvLower.h"
#include "llvm/CodeGenTypes/MachineValueType.h"

namespace llvm {

class Type;

/// Regular calling convention.
bool CC_Z80(unsigned ValNo, MVT ValVT, MVT LocVT, CCValAssign::LocInfo LocInfo,
            ISD::ArgFlagsTy ArgFlags, Type *OrigTy, CCState &State);

/// Return calling convention.
bool RetCC_Z80(unsigned ValNo, MVT ValVT, MVT LocVT,
               CCValAssign::LocInfo LocInfo, ISD::ArgFlagsTy ArgFlags,
               Type *OrigTy, CCState &State);

/// Calling convention used for the dynamic portion of varargs calls. Just puts
/// everything on the stack.
bool CC_Z80_VarArgs(unsigned ValNo, MVT ValVT, MVT LocVT,
                    CCValAssign::LocInfo LocInfo, ISD::ArgFlagsTy ArgFlags,
                    Type *OrigTy, CCState &State);

} // namespace llvm

#endif // not LLVM_LIB_TARGET_Z80_Z80CALLINGCONV_H
