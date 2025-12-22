add_llvm_component_group(Z80)

set(LLVM_TARGET_DEFINITIONS Z80.td)

tablegen(LLVM Z80GenAsmMatcher.inc -gen-asm-matcher)
tablegen(LLVM Z80GenAsmWriter.inc -gen-asm-writer)
tablegen(LLVM Z80GenCallingConv.inc -gen-callingconv)
tablegen(LLVM Z80GenDAGISel.inc -gen-dag-isel)
tablegen(LLVM Z80GenDisassemblerTables.inc -gen-disassembler)
tablegen(LLVM Z80GenGICombiner.inc -gen-global-isel-combiner -combiners="Z80Combiner")
tablegen(LLVM Z80GenGlobalISel.inc -gen-global-isel)
tablegen(LLVM Z80GenInstrInfo.inc -gen-instr-info)
tablegen(LLVM Z80GenMCCodeEmitter.inc -gen-emitter)
tablegen(LLVM Z80GenMCPseudoLowering.inc -gen-pseudo-lowering)
tablegen(LLVM Z80GenRegisterBank.inc -gen-register-bank)
tablegen(LLVM Z80GenRegisterInfo.inc -gen-register-info)
tablegen(LLVM Z80GenSearchableTables.inc -gen-searchable-tables)
tablegen(LLVM Z80GenSubtargetInfo.inc -gen-subtarget)

add_public_tablegen_target(Z80CommonTableGen)

add_llvm_target(Z80CodeGen
  Z80AsmPrinter.cpp
  Z80CallGraphUtils.cpp
  Z80CallLowering.cpp
  Z80CallingConv.cpp
  Z80Combiner.cpp
  Z80CopyOpt.cpp
  Z80FrameLowering.cpp
  Z80ISelLowering.cpp
  Z80IndexIV.cpp
  Z80InlineAsmLowering.cpp
  Z80InsertCopies.cpp
  Z80InstrCost.cpp
  Z80InstrInfo.cpp
  Z80InstructionSelector.cpp
  Z80Internalize.cpp
  Z80LateOptimization.cpp
  Z80LegalizerInfo.cpp
  Z80LowerSelect.cpp
  Z80MCInstLower.cpp
  Z80MachineScheduler.cpp
  Z80NonReentrant.cpp
  Z80PostRAScavenging.cpp
  Z80RegisterBankInfo.cpp
  Z80RegisterInfo.cpp
  Z80ShiftRotateChain.cpp
  Z80StaticStackAlloc.cpp
  Z80Subtarget.cpp
  Z80TargetMachine.cpp
  Z80TargetObjectFile.cpp
  Z80ZeroPageAlloc.cpp

  DEPENDS
  intrinsics_gen

  LINK_COMPONENTS
  Analysis
  AsmPrinter
  BinaryFormat
  CodeGen
  CodeGenTypes
  Core
  GlobalISel
  IPO
  InstCombine
  LTO
  MC
  Z80Desc
  Z80Info
  Passes
  Scalar
  SelectionDAG
  Support
  Target
  TargetParser
  TransformUtils

  ADD_TO_COMPONENT
  Z80
)

add_subdirectory(AsmParser)
add_subdirectory(Disassembler)
add_subdirectory(MCTargetDesc)
add_subdirectory(TargetInfo)
