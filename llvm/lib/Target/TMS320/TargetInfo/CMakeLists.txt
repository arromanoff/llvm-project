add_llvm_component_library(LLVMTMS320Info
  TMS320TargetInfo.cpp

  LINK_COMPONENTS
  MC
  Support

  ADD_TO_COMPONENT
  TMS320
)
