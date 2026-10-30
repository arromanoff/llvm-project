add_llvm_component_library(LLVMTMS320Desc
  TMS320MCTargetDesc.cpp
  TMS320InstPrinter.cpp

  LINK_COMPONENTS
  MC
  Support
  TMS320Info

  ADD_TO_COMPONENT
  TMS320
)
add_dependencies(LLVMTMS320Desc TMS320CommonTableGen)
