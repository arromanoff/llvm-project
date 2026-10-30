add_llvm_component_library(LLVMTMS320Disassembler
  TMS320Disassembler.cpp

  LINK_COMPONENTS
  MC
  MCDisassembler
  Support
  TMS320Info

  ADD_TO_COMPONENT
  TMS320
)
add_dependencies(LLVMTMS320Disassembler TMS320CommonTableGen)
