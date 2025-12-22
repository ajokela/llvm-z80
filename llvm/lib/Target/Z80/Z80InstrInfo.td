//===-- Z80InstrInfo.td - Z80 Instruction defs --------------*- tablegen -*-===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file describes the Z80 instructions in TableGen format.
//
// Z80 instruction encoding:
//   - Unprefixed: 1-3 bytes
//   - CB prefix: Bit manipulation (2 bytes)
//   - DD prefix: IX operations (2-4 bytes)
//   - FD prefix: IY operations (2-4 bytes)
//   - ED prefix: Extended operations (2-4 bytes)
//   - DD CB / FD CB: Indexed bit operations (4 bytes)
//
//===----------------------------------------------------------------------===//

include "Z80InstrFormats.td"

let Predicates = [HasZ80] in {

//===----------------------------------------------------------------------===//
//  8-bit Load Group
//===----------------------------------------------------------------------===//

// LD r,r' - Load register to register
// Opcode: 0b01dddsss where ddd=dest, sss=src
def LD_B_B : Inst8<"ld b,b", 0x40>;
def LD_B_C : Inst8<"ld b,c", 0x41>;
def LD_B_D : Inst8<"ld b,d", 0x42>;
def LD_B_E : Inst8<"ld b,e", 0x43>;
def LD_B_H : Inst8<"ld b,h", 0x44>;
def LD_B_L : Inst8<"ld b,l", 0x45>;
def LD_B_A : Inst8<"ld b,a", 0x47>;

def LD_C_B : Inst8<"ld c,b", 0x48>;
def LD_C_C : Inst8<"ld c,c", 0x49>;
def LD_C_D : Inst8<"ld c,d", 0x4A>;
def LD_C_E : Inst8<"ld c,e", 0x4B>;
def LD_C_H : Inst8<"ld c,h", 0x4C>;
def LD_C_L : Inst8<"ld c,l", 0x4D>;
def LD_C_A : Inst8<"ld c,a", 0x4F>;

def LD_D_B : Inst8<"ld d,b", 0x50>;
def LD_D_C : Inst8<"ld d,c", 0x51>;
def LD_D_D : Inst8<"ld d,d", 0x52>;
def LD_D_E : Inst8<"ld d,e", 0x53>;
def LD_D_H : Inst8<"ld d,h", 0x54>;
def LD_D_L : Inst8<"ld d,l", 0x55>;
def LD_D_A : Inst8<"ld d,a", 0x57>;

def LD_E_B : Inst8<"ld e,b", 0x58>;
def LD_E_C : Inst8<"ld e,c", 0x59>;
def LD_E_D : Inst8<"ld e,d", 0x5A>;
def LD_E_E : Inst8<"ld e,e", 0x5B>;
def LD_E_H : Inst8<"ld e,h", 0x5C>;
def LD_E_L : Inst8<"ld e,l", 0x5D>;
def LD_E_A : Inst8<"ld e,a", 0x5F>;

def LD_H_B : Inst8<"ld h,b", 0x60>;
def LD_H_C : Inst8<"ld h,c", 0x61>;
def LD_H_D : Inst8<"ld h,d", 0x62>;
def LD_H_E : Inst8<"ld h,e", 0x63>;
def LD_H_H : Inst8<"ld h,h", 0x64>;
def LD_H_L : Inst8<"ld h,l", 0x65>;
def LD_H_A : Inst8<"ld h,a", 0x67>;

def LD_L_B : Inst8<"ld l,b", 0x68>;
def LD_L_C : Inst8<"ld l,c", 0x69>;
def LD_L_D : Inst8<"ld l,d", 0x6A>;
def LD_L_E : Inst8<"ld l,e", 0x6B>;
def LD_L_H : Inst8<"ld l,h", 0x6C>;
def LD_L_L : Inst8<"ld l,l", 0x6D>;
def LD_L_A : Inst8<"ld l,a", 0x6F>;

def LD_A_B : Inst8<"ld a,b", 0x78>;
def LD_A_C : Inst8<"ld a,c", 0x79>;
def LD_A_D : Inst8<"ld a,d", 0x7A>;
def LD_A_E : Inst8<"ld a,e", 0x7B>;
def LD_A_H : Inst8<"ld a,h", 0x7C>;
def LD_A_L : Inst8<"ld a,l", 0x7D>;
def LD_A_A : Inst8<"ld a,a", 0x7F>;

// LD r,n - Load immediate to register
def LD_B_n : LDrn<REG_B>;
def LD_C_n : LDrn<REG_C>;
def LD_D_n : LDrn<REG_D>;
def LD_E_n : LDrn<REG_E>;
def LD_H_n : LDrn<REG_H>;
def LD_L_n : LDrn<REG_L>;
def LD_A_n : Inst16<"ld a,", 0x3E, Imm8Mode> { let Defs = [A]; }

// LD r,(HL) - Load from memory at HL
def LD_B_HLind : Inst8<"ld b,(hl)", 0x46> { let Uses = [HL]; let Defs = [B]; }
def LD_C_HLind : Inst8<"ld c,(hl)", 0x4E> { let Uses = [HL]; let Defs = [C]; }
def LD_D_HLind : Inst8<"ld d,(hl)", 0x56> { let Uses = [HL]; let Defs = [D]; }
def LD_E_HLind : Inst8<"ld e,(hl)", 0x5E> { let Uses = [HL]; let Defs = [E]; }
def LD_H_HLind : Inst8<"ld h,(hl)", 0x66> { let Uses = [HL]; let Defs = [H]; }
def LD_L_HLind : Inst8<"ld l,(hl)", 0x6E> { let Uses = [HL]; let Defs = [L]; }
def LD_A_HLind : Inst8<"ld a,(hl)", 0x7E> { let Uses = [HL]; let Defs = [A]; }

// LD (HL),r - Store to memory at HL
def LD_HLind_B : Inst8<"ld (hl),b", 0x70> { let Uses = [HL, B]; }
def LD_HLind_C : Inst8<"ld (hl),c", 0x71> { let Uses = [HL, C]; }
def LD_HLind_D : Inst8<"ld (hl),d", 0x72> { let Uses = [HL, D]; }
def LD_HLind_E : Inst8<"ld (hl),e", 0x73> { let Uses = [HL, E]; }
def LD_HLind_H : Inst8<"ld (hl),h", 0x74> { let Uses = [HL, H]; }
def LD_HLind_L : Inst8<"ld (hl),l", 0x75> { let Uses = [HL, L]; }
def LD_HLind_A : Inst8<"ld (hl),a", 0x77> { let Uses = [HL, A]; }

// LD (HL),n - Store immediate to memory at HL
def LD_HLind_n : Inst16<"ld (hl),", 0x36, Imm8Mode>;

// LD A,(BC/DE) - Load from indirect
def LD_A_BCind : Inst8<"ld a,(bc)", 0x0A>;
def LD_A_DEind : Inst8<"ld a,(de)", 0x1A>;

// LD (BC/DE),A - Store to indirect
def LD_BCind_A : Inst8<"ld (bc),a", 0x02>;
def LD_DEind_A : Inst8<"ld (de),a", 0x12>;

// LD A,(nn) / LD (nn),A - Direct addressing
def LD_A_nnind : Inst24<"ld a,", 0x3A, DirectMode>;
def LD_nnind_A : Inst24<"ld", 0x32, DirectMode> {
  let AsmString = "ld ( $imm ),a";
}

// LD A,I / LD A,R / LD I,A / LD R,A - Special registers
def LD_A_I : InstED8<"ld a,i", 0x57>;
def LD_A_R : InstED8<"ld a,r", 0x5F>;
def LD_I_A : InstED8<"ld i,a", 0x47>;
def LD_R_A : InstED8<"ld r,a", 0x4F>;

//===----------------------------------------------------------------------===//
//  16-bit Load Group
//===----------------------------------------------------------------------===//

// LD dd,nn - Load 16-bit immediate (defines the target register)
def LD_BC_nn : LDrrnn<REGPAIR_BC> { let Defs = [BC]; }
def LD_DE_nn : LDrrnn<REGPAIR_DE> { let Defs = [DE]; }
def LD_HL_nn : LDrrnn<REGPAIR_HL> { let Defs = [HL]; }
def LD_SP_nn : LDrrnn<REGPAIR_SP> { let Defs = [SP]; }

// LD HL,(nn) - Load HL from direct address
def LD_HL_nnind : Inst24<"ld hl,", 0x2A, DirectMode>;

// LD (nn),HL - Store HL to direct address
def LD_nnind_HL : Inst24<"ld", 0x22, DirectMode> {
  let AsmString = "ld ( $imm ),hl";
}

// LD dd,(nn) / LD (nn),dd - ED prefixed
def LD_BC_nnind : InstED24<"ld bc,", 0x4B, DirectMode>;
def LD_DE_nnind : InstED24<"ld de,", 0x5B, DirectMode>;
def LD_SP_nnind : InstED24<"ld sp,", 0x7B, DirectMode>;

def LD_nnind_BC : InstED24<"ld", 0x43, DirectMode> { let AsmString = "ld ( $imm ),bc"; }
def LD_nnind_DE : InstED24<"ld", 0x53, DirectMode> { let AsmString = "ld ( $imm ),de"; }
def LD_nnind_SP : InstED24<"ld", 0x73, DirectMode> { let AsmString = "ld ( $imm ),sp"; }

// LD SP,HL
def LD_SP_HL : Inst8<"ld sp,hl", 0xF9>;

// PUSH/POP
def PUSH_BC : PUSHrr<REGPAIR_BC>;
def PUSH_DE : PUSHrr<REGPAIR_DE>;
def PUSH_HL : PUSHrr<REGPAIR_HL>;
def PUSH_AF : PUSHrr<REGPAIR_AF>;

def POP_BC : POPrr<REGPAIR_BC>;
def POP_DE : POPrr<REGPAIR_DE>;
def POP_HL : POPrr<REGPAIR_HL>;
def POP_AF : POPrr<REGPAIR_AF>;

//===----------------------------------------------------------------------===//
//  Exchange Group
//===----------------------------------------------------------------------===//

def EX_DE_HL : Inst8<"ex de,hl", 0xEB> { let Uses = [DE, HL]; let Defs = [DE, HL]; }
def EX_AF_AF : Inst8<"ex af,af'", 0x08>;
def EXX : Inst8<"exx", 0xD9>;
def EX_SPind_HL : Inst8<"ex (sp),hl", 0xE3>;

//===----------------------------------------------------------------------===//
//  Block Transfer and Search Group (ED prefixed)
//===----------------------------------------------------------------------===//

def LDI  : InstED8<"ldi",  0xA0>;
def LDIR : InstED8<"ldir", 0xB0>;
def LDD  : InstED8<"ldd",  0xA8>;
def LDDR : InstED8<"lddr", 0xB8>;

def CPI  : InstED8<"cpi",  0xA1>;
def CPIR : InstED8<"cpir", 0xB1>;
def CPD  : InstED8<"cpd",  0xA9>;
def CPDR : InstED8<"cpdr", 0xB9>;

//===----------------------------------------------------------------------===//
//  8-bit Arithmetic Group
//===----------------------------------------------------------------------===//

// ADD A,r - Add to A
def ADD_A_B : Inst8<"add a,b", 0x80> { let Uses = [A, B]; let Defs = [A]; }
def ADD_A_C : Inst8<"add a,c", 0x81> { let Uses = [A, C]; let Defs = [A]; }
def ADD_A_D : Inst8<"add a,d", 0x82> { let Uses = [A, D]; let Defs = [A]; }
def ADD_A_E : Inst8<"add a,e", 0x83> { let Uses = [A, E]; let Defs = [A]; }
def ADD_A_H : Inst8<"add a,h", 0x84> { let Uses = [A, H]; let Defs = [A]; }
def ADD_A_L : Inst8<"add a,l", 0x85> { let Uses = [A, L]; let Defs = [A]; }
def ADD_A_HLind : Inst8<"add a,(hl)", 0x86> { let Uses = [A, HL]; let Defs = [A]; }
def ADD_A_A : Inst8<"add a,a", 0x87> { let Uses = [A]; let Defs = [A]; }
def ADD_A_n : Inst16<"add a,", 0xC6, Imm8Mode> { let Uses = [A]; let Defs = [A]; }

// ADC A,r - Add with carry to A
def ADC_A_B : Inst8<"adc a,b", 0x88> { let Uses = [A, B]; let Defs = [A]; }
def ADC_A_C : Inst8<"adc a,c", 0x89> { let Uses = [A, C]; let Defs = [A]; }
def ADC_A_D : Inst8<"adc a,d", 0x8A> { let Uses = [A, D]; let Defs = [A]; }
def ADC_A_E : Inst8<"adc a,e", 0x8B> { let Uses = [A, E]; let Defs = [A]; }
def ADC_A_H : Inst8<"adc a,h", 0x8C> { let Uses = [A, H]; let Defs = [A]; }
def ADC_A_L : Inst8<"adc a,l", 0x8D> { let Uses = [A, L]; let Defs = [A]; }
def ADC_A_HLind : Inst8<"adc a,(hl)", 0x8E> { let Uses = [A, HL]; let Defs = [A]; }
def ADC_A_A : Inst8<"adc a,a", 0x8F> { let Uses = [A]; let Defs = [A]; }
def ADC_A_n : Inst16<"adc a,", 0xCE, Imm8Mode> { let Uses = [A]; let Defs = [A]; }

// SUB r - All subtract from A and store in A
def SUB_B : Inst8<"sub b", 0x90> { let Uses = [A, B]; let Defs = [A]; }
def SUB_C : Inst8<"sub c", 0x91> { let Uses = [A, C]; let Defs = [A]; }
def SUB_D : Inst8<"sub d", 0x92> { let Uses = [A, D]; let Defs = [A]; }
def SUB_E : Inst8<"sub e", 0x93> { let Uses = [A, E]; let Defs = [A]; }
def SUB_H : Inst8<"sub h", 0x94> { let Uses = [A, H]; let Defs = [A]; }
def SUB_L : Inst8<"sub l", 0x95> { let Uses = [A, L]; let Defs = [A]; }
def SUB_HLind : Inst8<"sub (hl)", 0x96> { let Uses = [A, HL]; let Defs = [A]; }
def SUB_A : Inst8<"sub a", 0x97> { let Uses = [A]; let Defs = [A]; }
def SUB_n : Inst16<"sub", 0xD6, Imm8Mode> { let Uses = [A]; let Defs = [A]; }

// SBC A,r - Subtract with carry from A
def SBC_A_B : Inst8<"sbc a,b", 0x98> { let Uses = [A, B]; let Defs = [A]; }
def SBC_A_C : Inst8<"sbc a,c", 0x99> { let Uses = [A, C]; let Defs = [A]; }
def SBC_A_D : Inst8<"sbc a,d", 0x9A> { let Uses = [A, D]; let Defs = [A]; }
def SBC_A_E : Inst8<"sbc a,e", 0x9B> { let Uses = [A, E]; let Defs = [A]; }
def SBC_A_H : Inst8<"sbc a,h", 0x9C> { let Uses = [A, H]; let Defs = [A]; }
def SBC_A_L : Inst8<"sbc a,l", 0x9D> { let Uses = [A, L]; let Defs = [A]; }
def SBC_A_HLind : Inst8<"sbc a,(hl)", 0x9E> { let Uses = [A, HL]; let Defs = [A]; }
def SBC_A_A : Inst8<"sbc a,a", 0x9F> { let Uses = [A]; let Defs = [A]; }
def SBC_A_n : Inst16<"sbc a,", 0xDE, Imm8Mode> { let Uses = [A]; let Defs = [A]; }

// AND r - Logical AND with A
def AND_B : Inst8<"and b", 0xA0> { let Uses = [A, B]; let Defs = [A]; }
def AND_C : Inst8<"and c", 0xA1> { let Uses = [A, C]; let Defs = [A]; }
def AND_D : Inst8<"and d", 0xA2> { let Uses = [A, D]; let Defs = [A]; }
def AND_E : Inst8<"and e", 0xA3> { let Uses = [A, E]; let Defs = [A]; }
def AND_H : Inst8<"and h", 0xA4> { let Uses = [A, H]; let Defs = [A]; }
def AND_L : Inst8<"and l", 0xA5> { let Uses = [A, L]; let Defs = [A]; }
def AND_HLind : Inst8<"and (hl)", 0xA6> { let Uses = [A, HL]; let Defs = [A]; }
def AND_A : Inst8<"and a", 0xA7> { let Uses = [A]; let Defs = [A]; }
def AND_n : Inst16<"and", 0xE6, Imm8Mode> { let Uses = [A]; let Defs = [A]; }

// XOR r - Logical XOR with A
def XOR_B : Inst8<"xor b", 0xA8> { let Uses = [A, B]; let Defs = [A]; }
def XOR_C : Inst8<"xor c", 0xA9> { let Uses = [A, C]; let Defs = [A]; }
def XOR_D : Inst8<"xor d", 0xAA> { let Uses = [A, D]; let Defs = [A]; }
def XOR_E : Inst8<"xor e", 0xAB> { let Uses = [A, E]; let Defs = [A]; }
def XOR_H : Inst8<"xor h", 0xAC> { let Uses = [A, H]; let Defs = [A]; }
def XOR_L : Inst8<"xor l", 0xAD> { let Uses = [A, L]; let Defs = [A]; }
def XOR_HLind : Inst8<"xor (hl)", 0xAE> { let Uses = [A, HL]; let Defs = [A]; }
def XOR_A : Inst8<"xor a", 0xAF> { let Uses = [A]; let Defs = [A]; }
def XOR_n : Inst16<"xor", 0xEE, Imm8Mode> { let Uses = [A]; let Defs = [A]; }

// OR r - Logical OR with A
def OR_B : Inst8<"or b", 0xB0> { let Uses = [A, B]; let Defs = [A]; }
def OR_C : Inst8<"or c", 0xB1> { let Uses = [A, C]; let Defs = [A]; }
def OR_D : Inst8<"or d", 0xB2> { let Uses = [A, D]; let Defs = [A]; }
def OR_E : Inst8<"or e", 0xB3> { let Uses = [A, E]; let Defs = [A]; }
def OR_H : Inst8<"or h", 0xB4> { let Uses = [A, H]; let Defs = [A]; }
def OR_L : Inst8<"or l", 0xB5> { let Uses = [A, L]; let Defs = [A]; }
def OR_HLind : Inst8<"or (hl)", 0xB6> { let Uses = [A, HL]; let Defs = [A]; }
def OR_A : Inst8<"or a", 0xB7> { let Uses = [A]; let Defs = [A]; }
def OR_n : Inst16<"or", 0xF6, Imm8Mode> { let Uses = [A]; let Defs = [A]; }

// CP r - Compare with A (only sets flags, doesn't modify A)
def CP_B : Inst8<"cp b", 0xB8> { let Uses = [A, B]; }
def CP_C : Inst8<"cp c", 0xB9> { let Uses = [A, C]; }
def CP_D : Inst8<"cp d", 0xBA> { let Uses = [A, D]; }
def CP_E : Inst8<"cp e", 0xBB> { let Uses = [A, E]; }
def CP_H : Inst8<"cp h", 0xBC> { let Uses = [A, H]; }
def CP_L : Inst8<"cp l", 0xBD> { let Uses = [A, L]; }
def CP_HLind : Inst8<"cp (hl)", 0xBE> { let Uses = [A, HL]; }
def CP_A : Inst8<"cp a", 0xBF> { let Uses = [A]; }
def CP_n : Inst16<"cp", 0xFE, Imm8Mode> { let Uses = [A]; }

// INC/DEC r
def INC_B : INCr<REG_B>;
def INC_C : INCr<REG_C>;
def INC_D : INCr<REG_D>;
def INC_E : INCr<REG_E>;
def INC_H : INCr<REG_H>;
def INC_L : INCr<REG_L>;
def INC_HLind : Inst8<"inc (hl)", 0x34>;
def INC_A : Inst8<"inc a", 0x3C>;

def DEC_B : DECr<REG_B>;
def DEC_C : DECr<REG_C>;
def DEC_D : DECr<REG_D>;
def DEC_E : DECr<REG_E>;
def DEC_H : DECr<REG_H>;
def DEC_L : DECr<REG_L>;
def DEC_HLind : Inst8<"dec (hl)", 0x35>;
def DEC_A : Inst8<"dec a", 0x3D>;

//===----------------------------------------------------------------------===//
//  General-Purpose Arithmetic and CPU Control
//===----------------------------------------------------------------------===//

def DAA : Inst8<"daa", 0x27> { let Uses = [A]; let Defs = [A]; }
def CPL : Inst8<"cpl", 0x2F> { let Uses = [A]; let Defs = [A]; }
def NEG : InstED8<"neg", 0x44> { let Uses = [A]; let Defs = [A]; }
def CCF : Inst8<"ccf", 0x3F>;
def SCF : Inst8<"scf", 0x37>;
def NOP : Inst8<"nop", 0x00>;
def HALT : Inst8<"halt", 0x76>;
def DI : Inst8<"di", 0xF3>;
def EI : Inst8<"ei", 0xFB>;

// IM instructions
def IM_0 : InstED8<"im 0", 0x46>;
def IM_1 : InstED8<"im 1", 0x56>;
def IM_2 : InstED8<"im 2", 0x5E>;

//===----------------------------------------------------------------------===//
//  16-bit Arithmetic Group
//===----------------------------------------------------------------------===//

// ADD HL,ss - Uses HL and the source register pair, defines HL
def ADD_HL_BC : ADDHLrr<REGPAIR_BC> { let Uses = [HL, BC]; let Defs = [HL]; }
def ADD_HL_DE : ADDHLrr<REGPAIR_DE> { let Uses = [HL, DE]; let Defs = [HL]; }
def ADD_HL_HL : ADDHLrr<REGPAIR_HL> { let Uses = [HL]; let Defs = [HL]; }
def ADD_HL_SP : ADDHLrr<REGPAIR_SP> { let Uses = [HL, SP]; let Defs = [HL]; }

// ADC HL,ss (ED prefixed) - Add with carry
def ADC_HL_BC : InstED8<"adc hl,bc", 0x4A> { let Uses = [HL, BC]; let Defs = [HL]; }
def ADC_HL_DE : InstED8<"adc hl,de", 0x5A> { let Uses = [HL, DE]; let Defs = [HL]; }
def ADC_HL_HL : InstED8<"adc hl,hl", 0x6A> { let Uses = [HL]; let Defs = [HL]; }
def ADC_HL_SP : InstED8<"adc hl,sp", 0x7A> { let Uses = [HL, SP]; let Defs = [HL]; }

// SBC HL,ss (ED prefixed) - Subtract with carry
def SBC_HL_BC : InstED8<"sbc hl,bc", 0x42> { let Uses = [HL, BC]; let Defs = [HL]; }
def SBC_HL_DE : InstED8<"sbc hl,de", 0x52> { let Uses = [HL, DE]; let Defs = [HL]; }
def SBC_HL_HL : InstED8<"sbc hl,hl", 0x62> { let Uses = [HL]; let Defs = [HL]; }
def SBC_HL_SP : InstED8<"sbc hl,sp", 0x72> { let Uses = [HL, SP]; let Defs = [HL]; }

// INC/DEC ss
def INC_BC : INCrr<REGPAIR_BC> { let Uses = [BC]; let Defs = [BC]; }
def INC_DE : INCrr<REGPAIR_DE> { let Uses = [DE]; let Defs = [DE]; }
def INC_HL : INCrr<REGPAIR_HL> { let Uses = [HL]; let Defs = [HL]; }
def INC_SP : INCrr<REGPAIR_SP> { let Uses = [SP]; let Defs = [SP]; }

def DEC_BC : DECrr<REGPAIR_BC>;
def DEC_DE : DECrr<REGPAIR_DE>;
def DEC_HL : DECrr<REGPAIR_HL>;
def DEC_SP : DECrr<REGPAIR_SP>;

//===----------------------------------------------------------------------===//
//  Rotate and Shift Group
//===----------------------------------------------------------------------===//

// Accumulator rotates
def RLCA : Inst8<"rlca", 0x07>;
def RRCA : Inst8<"rrca", 0x0F>;
def RLA  : Inst8<"rla",  0x17>;
def RRA  : Inst8<"rra",  0x1F>;

// CB-prefixed rotates/shifts
// RLC r
def RLC_B : CBRotate<0b000, REG_B, "rlc">;
def RLC_C : CBRotate<0b000, REG_C, "rlc">;
def RLC_D : CBRotate<0b000, REG_D, "rlc">;
def RLC_E : CBRotate<0b000, REG_E, "rlc">;
def RLC_H : CBRotate<0b000, REG_H, "rlc">;
def RLC_L : CBRotate<0b000, REG_L, "rlc">;
def RLC_HLind : InstCB<"rlc (hl)", 0x06>;
def RLC_A : CBRotate<0b000, REG_A, "rlc">;

// RRC r
def RRC_B : CBRotate<0b001, REG_B, "rrc">;
def RRC_C : CBRotate<0b001, REG_C, "rrc">;
def RRC_D : CBRotate<0b001, REG_D, "rrc">;
def RRC_E : CBRotate<0b001, REG_E, "rrc">;
def RRC_H : CBRotate<0b001, REG_H, "rrc">;
def RRC_L : CBRotate<0b001, REG_L, "rrc">;
def RRC_HLind : InstCB<"rrc (hl)", 0x0E>;
def RRC_A : CBRotate<0b001, REG_A, "rrc">;

// RL r
def RL_B : CBRotate<0b010, REG_B, "rl">;
def RL_C : CBRotate<0b010, REG_C, "rl">;
def RL_D : CBRotate<0b010, REG_D, "rl">;
def RL_E : CBRotate<0b010, REG_E, "rl">;
def RL_H : CBRotate<0b010, REG_H, "rl">;
def RL_L : CBRotate<0b010, REG_L, "rl">;
def RL_HLind : InstCB<"rl (hl)", 0x16>;
def RL_A : CBRotate<0b010, REG_A, "rl">;

// RR r
def RR_B : CBRotate<0b011, REG_B, "rr">;
def RR_C : CBRotate<0b011, REG_C, "rr">;
def RR_D : CBRotate<0b011, REG_D, "rr">;
def RR_E : CBRotate<0b011, REG_E, "rr">;
def RR_H : CBRotate<0b011, REG_H, "rr">;
def RR_L : CBRotate<0b011, REG_L, "rr">;
def RR_HLind : InstCB<"rr (hl)", 0x1E>;
def RR_A : CBRotate<0b011, REG_A, "rr">;

// SLA r
def SLA_B : CBRotate<0b100, REG_B, "sla">;
def SLA_C : CBRotate<0b100, REG_C, "sla">;
def SLA_D : CBRotate<0b100, REG_D, "sla">;
def SLA_E : CBRotate<0b100, REG_E, "sla">;
def SLA_H : CBRotate<0b100, REG_H, "sla">;
def SLA_L : CBRotate<0b100, REG_L, "sla">;
def SLA_HLind : InstCB<"sla (hl)", 0x26>;
def SLA_A : CBRotate<0b100, REG_A, "sla">;

// SRA r
def SRA_B : CBRotate<0b101, REG_B, "sra">;
def SRA_C : CBRotate<0b101, REG_C, "sra">;
def SRA_D : CBRotate<0b101, REG_D, "sra">;
def SRA_E : CBRotate<0b101, REG_E, "sra">;
def SRA_H : CBRotate<0b101, REG_H, "sra">;
def SRA_L : CBRotate<0b101, REG_L, "sra">;
def SRA_HLind : InstCB<"sra (hl)", 0x2E>;
def SRA_A : CBRotate<0b101, REG_A, "sra">;

// SRL r
def SRL_B : CBRotate<0b111, REG_B, "srl">;
def SRL_C : CBRotate<0b111, REG_C, "srl">;
def SRL_D : CBRotate<0b111, REG_D, "srl">;
def SRL_E : CBRotate<0b111, REG_E, "srl">;
def SRL_H : CBRotate<0b111, REG_H, "srl">;
def SRL_L : CBRotate<0b111, REG_L, "srl">;
def SRL_HLind : InstCB<"srl (hl)", 0x3E>;
def SRL_A : CBRotate<0b111, REG_A, "srl">;

// RLD / RRD (ED prefixed)
def RLD : InstED8<"rld", 0x6F>;
def RRD : InstED8<"rrd", 0x67>;

//===----------------------------------------------------------------------===//
//  Bit Set, Reset, and Test Group (CB prefixed)
//===----------------------------------------------------------------------===//

// BIT b,r - Test bit
def BIT_0_B : BITbr<0, REG_B>;  def BIT_0_C : BITbr<0, REG_C>;
def BIT_0_D : BITbr<0, REG_D>;  def BIT_0_E : BITbr<0, REG_E>;
def BIT_0_H : BITbr<0, REG_H>;  def BIT_0_L : BITbr<0, REG_L>;
def BIT_0_A : BITbr<0, REG_A>;
def BIT_0_HLind : InstCB<"bit 0,(hl)", 0x46>;

def BIT_1_B : BITbr<1, REG_B>;  def BIT_1_C : BITbr<1, REG_C>;
def BIT_1_D : BITbr<1, REG_D>;  def BIT_1_E : BITbr<1, REG_E>;
def BIT_1_H : BITbr<1, REG_H>;  def BIT_1_L : BITbr<1, REG_L>;
def BIT_1_A : BITbr<1, REG_A>;
def BIT_1_HLind : InstCB<"bit 1,(hl)", 0x4E>;

def BIT_2_B : BITbr<2, REG_B>;  def BIT_2_C : BITbr<2, REG_C>;
def BIT_2_D : BITbr<2, REG_D>;  def BIT_2_E : BITbr<2, REG_E>;
def BIT_2_H : BITbr<2, REG_H>;  def BIT_2_L : BITbr<2, REG_L>;
def BIT_2_A : BITbr<2, REG_A>;
def BIT_2_HLind : InstCB<"bit 2,(hl)", 0x56>;

def BIT_3_B : BITbr<3, REG_B>;  def BIT_3_C : BITbr<3, REG_C>;
def BIT_3_D : BITbr<3, REG_D>;  def BIT_3_E : BITbr<3, REG_E>;
def BIT_3_H : BITbr<3, REG_H>;  def BIT_3_L : BITbr<3, REG_L>;
def BIT_3_A : BITbr<3, REG_A>;
def BIT_3_HLind : InstCB<"bit 3,(hl)", 0x5E>;

def BIT_4_B : BITbr<4, REG_B>;  def BIT_4_C : BITbr<4, REG_C>;
def BIT_4_D : BITbr<4, REG_D>;  def BIT_4_E : BITbr<4, REG_E>;
def BIT_4_H : BITbr<4, REG_H>;  def BIT_4_L : BITbr<4, REG_L>;
def BIT_4_A : BITbr<4, REG_A>;
def BIT_4_HLind : InstCB<"bit 4,(hl)", 0x66>;

def BIT_5_B : BITbr<5, REG_B>;  def BIT_5_C : BITbr<5, REG_C>;
def BIT_5_D : BITbr<5, REG_D>;  def BIT_5_E : BITbr<5, REG_E>;
def BIT_5_H : BITbr<5, REG_H>;  def BIT_5_L : BITbr<5, REG_L>;
def BIT_5_A : BITbr<5, REG_A>;
def BIT_5_HLind : InstCB<"bit 5,(hl)", 0x6E>;

def BIT_6_B : BITbr<6, REG_B>;  def BIT_6_C : BITbr<6, REG_C>;
def BIT_6_D : BITbr<6, REG_D>;  def BIT_6_E : BITbr<6, REG_E>;
def BIT_6_H : BITbr<6, REG_H>;  def BIT_6_L : BITbr<6, REG_L>;
def BIT_6_A : BITbr<6, REG_A>;
def BIT_6_HLind : InstCB<"bit 6,(hl)", 0x76>;

def BIT_7_B : BITbr<7, REG_B>;  def BIT_7_C : BITbr<7, REG_C>;
def BIT_7_D : BITbr<7, REG_D>;  def BIT_7_E : BITbr<7, REG_E>;
def BIT_7_H : BITbr<7, REG_H>;  def BIT_7_L : BITbr<7, REG_L>;
def BIT_7_A : BITbr<7, REG_A>;
def BIT_7_HLind : InstCB<"bit 7,(hl)", 0x7E>;

// RES b,r - Reset bit (selected examples, full set would be 64 instructions)
def RES_0_A : RESbr<0, REG_A>;
def RES_7_A : RESbr<7, REG_A>;

// SET b,r - Set bit (selected examples)
def SET_0_A : SETbr<0, REG_A>;
def SET_7_A : SETbr<7, REG_A>;

//===----------------------------------------------------------------------===//
//  Jump Group
//===----------------------------------------------------------------------===//

// JP nn - Unconditional jump
def JP_nn : Inst24<"jp", 0xC3, Imm16Mode>, InstUnconditionalBranch;

// JP cc,nn - Conditional jump
def JP_NZ_nn : JPcond<CC_NZ>;
def JP_Z_nn  : JPcond<CC_Z>;
def JP_NC_nn : JPcond<CC_NC>;
def JP_C_nn  : JPcond<CC_C>;
def JP_PO_nn : JPcond<CC_PO>;
def JP_PE_nn : JPcond<CC_PE>;
def JP_P_nn  : JPcond<CC_P>;
def JP_M_nn  : JPcond<CC_M>;

// JR e - Relative jump
def JR_e : Inst16<"jr", 0x18, RelativeMode>, InstUnconditionalBranch;

// JR cc,e - Conditional relative jump (only NZ/Z/NC/C)
def JR_NZ_e : JRcond<CC_NZ>;
def JR_Z_e  : JRcond<CC_Z>;
def JR_NC_e : JRcond<CC_NC>;
def JR_C_e  : JRcond<CC_C>;

// JP (HL) - Jump to address in HL
def JP_HLind : Inst8<"jp (hl)", 0xE9>, InstUnconditionalBranch {
  let isIndirectBranch = true;
}

// DJNZ e - Decrement B and jump if not zero
def DJNZ_e : Inst16<"djnz", 0x10, RelativeMode>, InstConditionalBranch;

//===----------------------------------------------------------------------===//
//  Call and Return Group
//===----------------------------------------------------------------------===//

// CALL nn - Caller-saved registers are clobbered by calls
def CALL_nn : Inst24<"call", 0xCD, Imm16Mode>, InstCall {
  let Defs = [A, BC, DE, HL];
  let Uses = [A, BC, DE, HL];  // Arguments passed in these registers
}

// CALL cc,nn
def CALL_NZ_nn : CALLcond<CC_NZ>;
def CALL_Z_nn  : CALLcond<CC_Z>;
def CALL_NC_nn : CALLcond<CC_NC>;
def CALL_C_nn  : CALLcond<CC_C>;
def CALL_PO_nn : CALLcond<CC_PO>;
def CALL_PE_nn : CALLcond<CC_PE>;
def CALL_P_nn  : CALLcond<CC_P>;
def CALL_M_nn  : CALLcond<CC_M>;

// RET - Return value convention uses HL (or HL:DE for 32-bit)
def RET : Inst8<"ret", 0xC9>, InstReturn { let Uses = [DE, HL]; }

// RET cc
def RET_NZ : RETcond<CC_NZ>;
def RET_Z  : RETcond<CC_Z>;
def RET_NC : RETcond<CC_NC>;
def RET_C  : RETcond<CC_C>;
def RET_PO : RETcond<CC_PO>;
def RET_PE : RETcond<CC_PE>;
def RET_P  : RETcond<CC_P>;
def RET_M  : RETcond<CC_M>;

// RETI / RETN
def RETI : InstED8<"reti", 0x4D>, InstReturn;
def RETN : InstED8<"retn", 0x45>, InstReturn;

// RST p
def RST_00 : RSTvec<0>;
def RST_08 : RSTvec<1>;
def RST_10 : RSTvec<2>;
def RST_18 : RSTvec<3>;
def RST_20 : RSTvec<4>;
def RST_28 : RSTvec<5>;
def RST_30 : RSTvec<6>;
def RST_38 : RSTvec<7>;

//===----------------------------------------------------------------------===//
//  Input and Output Group
//===----------------------------------------------------------------------===//

// IN A,(n)
def IN_A_n : Inst16<"in a,", 0xDB, PortMode> {
  let AsmString = "in a, ( $imm )";
}

// OUT (n),A
def OUT_n_A : Inst16<"out", 0xD3, PortMode> {
  let AsmString = "out ( $imm ), a";
}

// IN r,(C) - ED prefixed
// These instructions read from port specified by C and store in the register
let Uses = [C] in {
  def IN_B_C : InstED8<"in b,(c)", 0x40> { let Defs = [B]; }
  def IN_C_C : InstED8<"in c,(c)", 0x48> { let Defs = [C]; }
  def IN_D_C : InstED8<"in d,(c)", 0x50> { let Defs = [D]; }
  def IN_E_C : InstED8<"in e,(c)", 0x58> { let Defs = [E]; }
  def IN_H_C : InstED8<"in h,(c)", 0x60> { let Defs = [H]; }
  def IN_L_C : InstED8<"in l,(c)", 0x68> { let Defs = [L]; }
  def IN_A_C : InstED8<"in a,(c)", 0x78> { let Defs = [A]; }
}

// OUT (C),r - ED prefixed
// These instructions write the register value to port specified by C
let Uses = [C] in {
  def OUT_C_B : InstED8<"out (c),b", 0x41> { let Uses = [C, B]; }
  def OUT_C_C : InstED8<"out (c),c", 0x49> { let Uses = [C]; }
  def OUT_C_D : InstED8<"out (c),d", 0x51> { let Uses = [C, D]; }
  def OUT_C_E : InstED8<"out (c),e", 0x59> { let Uses = [C, E]; }
  def OUT_C_H : InstED8<"out (c),h", 0x61> { let Uses = [C, H]; }
  def OUT_C_L : InstED8<"out (c),l", 0x69> { let Uses = [C, L]; }
  def OUT_C_A : InstED8<"out (c),a", 0x79> { let Uses = [C, A]; }
}

// Block I/O
def INI  : InstED8<"ini",  0xA2>;
def INIR : InstED8<"inir", 0xB2>;
def IND  : InstED8<"ind",  0xAA>;
def INDR : InstED8<"indr", 0xBA>;

def OUTI : InstED8<"outi", 0xA3>;
def OTIR : InstED8<"otir", 0xB3>;
def OUTD : InstED8<"outd", 0xAB>;
def OTDR : InstED8<"otdr", 0xBB>;

} // Predicates = [HasZ80]

//===----------------------------------------------------------------------===//
//  IX/IY Instructions (DD/FD prefixed) - Selected examples
//===----------------------------------------------------------------------===//

let Predicates = [HasZ80] in {

// LD IX,nn / LD IY,nn
def LD_IX_nn : InstDD24<"ld ix,", 0x21, Imm16Mode>;
def LD_IY_nn : InstFD24<"ld iy,", 0x21, Imm16Mode>;

// PUSH IX / PUSH IY
def PUSH_IX : InstDD8<"push ix", 0xE5>;
def PUSH_IY : InstFD8<"push iy", 0xE5>;

// POP IX / POP IY
def POP_IX : InstDD8<"pop ix", 0xE1>;
def POP_IY : InstFD8<"pop iy", 0xE1>;

// JP (IX) / JP (IY)
def JP_IXind : InstDD8<"jp (ix)", 0xE9>, InstUnconditionalBranch {
  let isIndirectBranch = true;
}
def JP_IYind : InstFD8<"jp (iy)", 0xE9>, InstUnconditionalBranch {
  let isIndirectBranch = true;
}

// LD SP,IX / LD SP,IY
def LD_SP_IX : InstDD8<"ld sp,ix", 0xF9>;
def LD_SP_IY : InstFD8<"ld sp,iy", 0xF9>;

// INC IX / INC IY / DEC IX / DEC IY
def INC_IX : InstDD8<"inc ix", 0x23>;
def INC_IY : InstFD8<"inc iy", 0x23>;
def DEC_IX : InstDD8<"dec ix", 0x2B>;
def DEC_IY : InstFD8<"dec iy", 0x2B>;

// ADD IX,pp / ADD IY,rr
def ADD_IX_BC : InstDD8<"add ix,bc", 0x09>;
def ADD_IX_DE : InstDD8<"add ix,de", 0x19>;
def ADD_IX_IX : InstDD8<"add ix,ix", 0x29>;
def ADD_IX_SP : InstDD8<"add ix,sp", 0x39>;

def ADD_IY_BC : InstFD8<"add iy,bc", 0x09>;
def ADD_IY_DE : InstFD8<"add iy,de", 0x19>;
def ADD_IY_IY : InstFD8<"add iy,iy", 0x29>;
def ADD_IY_SP : InstFD8<"add iy,sp", 0x39>;

// EX (SP),IX / EX (SP),IY
def EX_SPind_IX : InstDD8<"ex (sp),ix", 0xE3>;
def EX_SPind_IY : InstFD8<"ex (sp),iy", 0xE3>;

//===----------------------------------------------------------------------===//
// Indexed addressing: LD r,(IX+d) / LD r,(IY+d)
// Opcode: DD [46|4E|56|5E|66|6E|7E] d for IX
// Opcode: FD [46|4E|56|5E|66|6E|7E] d for IY
//===----------------------------------------------------------------------===//

// LD r,(IX+d)
def LD_B_IXd : InstDD16<"ld b,", 0x46, IndexedIXMode> { let mayLoad = 1; let mayStore = 0; let hasSideEffects = 0; }
def LD_C_IXd : InstDD16<"ld c,", 0x4E, IndexedIXMode> { let mayLoad = 1; let mayStore = 0; let hasSideEffects = 0; }
def LD_D_IXd : InstDD16<"ld d,", 0x56, IndexedIXMode> { let mayLoad = 1; let mayStore = 0; let hasSideEffects = 0; }
def LD_E_IXd : InstDD16<"ld e,", 0x5E, IndexedIXMode> { let mayLoad = 1; let mayStore = 0; let hasSideEffects = 0; }
def LD_H_IXd : InstDD16<"ld h,", 0x66, IndexedIXMode> { let mayLoad = 1; let mayStore = 0; let hasSideEffects = 0; }
def LD_L_IXd : InstDD16<"ld l,", 0x6E, IndexedIXMode> { let mayLoad = 1; let mayStore = 0; let hasSideEffects = 0; }
def LD_A_IXd : InstDD16<"ld a,", 0x7E, IndexedIXMode> { let mayLoad = 1; let mayStore = 0; let hasSideEffects = 0; }

// LD r,(IY+d)
def LD_B_IYd : InstFD16<"ld b,", 0x46, IndexedIYMode> { let mayLoad = 1; let mayStore = 0; let hasSideEffects = 0; }
def LD_C_IYd : InstFD16<"ld c,", 0x4E, IndexedIYMode> { let mayLoad = 1; let mayStore = 0; let hasSideEffects = 0; }
def LD_D_IYd : InstFD16<"ld d,", 0x56, IndexedIYMode> { let mayLoad = 1; let mayStore = 0; let hasSideEffects = 0; }
def LD_E_IYd : InstFD16<"ld e,", 0x5E, IndexedIYMode> { let mayLoad = 1; let mayStore = 0; let hasSideEffects = 0; }
def LD_H_IYd : InstFD16<"ld h,", 0x66, IndexedIYMode> { let mayLoad = 1; let mayStore = 0; let hasSideEffects = 0; }
def LD_L_IYd : InstFD16<"ld l,", 0x6E, IndexedIYMode> { let mayLoad = 1; let mayStore = 0; let hasSideEffects = 0; }
def LD_A_IYd : InstFD16<"ld a,", 0x7E, IndexedIYMode> { let mayLoad = 1; let mayStore = 0; let hasSideEffects = 0; }

//===----------------------------------------------------------------------===//
// Indexed addressing: LD (IX+d),r / LD (IY+d),r
// Opcode: DD [70|71|72|73|74|75|77] d for IX
// Opcode: FD [70|71|72|73|74|75|77] d for IY
//===----------------------------------------------------------------------===//

// LD (IX+d),r
def LD_IXd_B : InstDD16<"ld", 0x70, IndexedIXMode> { let AsmString = "ld ( ix + $imm ), b"; let mayLoad = 0; let mayStore = 1; let hasSideEffects = 0; }
def LD_IXd_C : InstDD16<"ld", 0x71, IndexedIXMode> { let AsmString = "ld ( ix + $imm ), c"; let mayLoad = 0; let mayStore = 1; let hasSideEffects = 0; }
def LD_IXd_D : InstDD16<"ld", 0x72, IndexedIXMode> { let AsmString = "ld ( ix + $imm ), d"; let mayLoad = 0; let mayStore = 1; let hasSideEffects = 0; }
def LD_IXd_E : InstDD16<"ld", 0x73, IndexedIXMode> { let AsmString = "ld ( ix + $imm ), e"; let mayLoad = 0; let mayStore = 1; let hasSideEffects = 0; }
def LD_IXd_H : InstDD16<"ld", 0x74, IndexedIXMode> { let AsmString = "ld ( ix + $imm ), h"; let mayLoad = 0; let mayStore = 1; let hasSideEffects = 0; }
def LD_IXd_L : InstDD16<"ld", 0x75, IndexedIXMode> { let AsmString = "ld ( ix + $imm ), l"; let mayLoad = 0; let mayStore = 1; let hasSideEffects = 0; }
def LD_IXd_A : InstDD16<"ld", 0x77, IndexedIXMode> { let AsmString = "ld ( ix + $imm ), a"; let mayLoad = 0; let mayStore = 1; let hasSideEffects = 0; }

// LD (IY+d),r
def LD_IYd_B : InstFD16<"ld", 0x70, IndexedIYMode> { let AsmString = "ld ( iy + $imm ), b"; let mayLoad = 0; let mayStore = 1; let hasSideEffects = 0; }
def LD_IYd_C : InstFD16<"ld", 0x71, IndexedIYMode> { let AsmString = "ld ( iy + $imm ), c"; let mayLoad = 0; let mayStore = 1; let hasSideEffects = 0; }
def LD_IYd_D : InstFD16<"ld", 0x72, IndexedIYMode> { let AsmString = "ld ( iy + $imm ), d"; let mayLoad = 0; let mayStore = 1; let hasSideEffects = 0; }
def LD_IYd_E : InstFD16<"ld", 0x73, IndexedIYMode> { let AsmString = "ld ( iy + $imm ), e"; let mayLoad = 0; let mayStore = 1; let hasSideEffects = 0; }
def LD_IYd_H : InstFD16<"ld", 0x74, IndexedIYMode> { let AsmString = "ld ( iy + $imm ), h"; let mayLoad = 0; let mayStore = 1; let hasSideEffects = 0; }
def LD_IYd_L : InstFD16<"ld", 0x75, IndexedIYMode> { let AsmString = "ld ( iy + $imm ), l"; let mayLoad = 0; let mayStore = 1; let hasSideEffects = 0; }
def LD_IYd_A : InstFD16<"ld", 0x77, IndexedIYMode> { let AsmString = "ld ( iy + $imm ), a"; let mayLoad = 0; let mayStore = 1; let hasSideEffects = 0; }

//===----------------------------------------------------------------------===//
// Indexed addressing: LD (IX+d),n / LD (IY+d),n - Store immediate to indexed
// Opcode: DD 36 d n for IX
// Opcode: FD 36 d n for IY
//===----------------------------------------------------------------------===//

// TODO: These need 4-byte format (DD 36 d n)
// def LD_IXd_n : ...
// def LD_IYd_n : ...

} // Predicates = [HasZ80]

//===----------------------------------------------------------------------===//
// Z80 Spill Pseudos
// These are expanded in expandPostRAPseudo after physical registers are assigned
//===----------------------------------------------------------------------===//

// Base class for Z80 pseudo instructions
class Z80Pseudo<dag outs, dag ins> : Instruction {
  let Namespace = "Z80";
  dag OutOperandList = outs;
  dag InOperandList = ins;
  let hasSideEffects = false;
  let isPseudo = true;
  let isCodeGenOnly = true;
}

// Spill a 16-bit register to a stack slot (frame index)
def SPILL_GR16 : Z80Pseudo<(outs), (ins GR16:$src, i32imm:$fi)> {
  let mayStore = true;
  let mayLoad = false;
}

// Reload a 16-bit register from a stack slot (frame index)
def RELOAD_GR16 : Z80Pseudo<(outs GR16:$dst), (ins i32imm:$fi)> {
  let mayLoad = true;
  let mayStore = false;
}

// Include pseudo-instructions for code generation
// include "Z80InstrPseudos.td"
// include "Z80InstrLogical.td"
include "Z80InstrGISel.td"
