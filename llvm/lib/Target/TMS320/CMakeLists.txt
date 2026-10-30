add_llvm_component_group(TMS320)
include_directories(${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
set(LLVM_TARGET_DEFINITIONS TMS320.td)
tablegen(LLVM TMS320GenDisassemblerTables.inc -gen-disassembler)
tablegen(LLVM TMS320GenAsmWriter.inc -gen-asm-writer)
tablegen(LLVM TMS320GenInstrInfo.inc -gen-instr-info)
tablegen(LLVM TMS320GenRegisterInfo.inc -gen-register-info)
tablegen(LLVM TMS320GenSubtargetInfo.inc -gen-subtarget)
add_public_tablegen_target(TMS320CommonTableGen)

add_llvm_target(TMS320CodeGen
  TMS320FrameLowering.cpp
  TMS320InstrInfo.cpp
  TMS320RegisterInfo.cpp
  TMS320Subtarget.cpp
  TMS320TargetMachine.cpp

  LINK_COMPONENTS
  CodeGen
  CodeGenTypes
  Core
  MC
  Passes
  Support
  TMS320Desc
  TMS320Info
  Target
  TargetParser

  ADD_TO_COMPONENT
  TMS320
)
add_dependencies(LLVMTMS320CodeGen TMS320CommonTableGen)

add_subdirectory(TargetInfo)
add_subdirectory(MCTargetDesc)
add_subdirectory(Disassembler)
