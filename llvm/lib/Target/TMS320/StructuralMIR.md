# C67x+ structural MIR events

For structural ELF lifting, llvm-bleach serializes an execute-packet header
(`C6_PACKET section-index, address, word-count, cycles`), a sampled branch
(`C6_ISSUE raw-word, ...`) and a separate commit terminator. `C6_ISSUE`
carries the original encoding, all decoded operands and implicit IRP/NRP
uses. It is not a terminator. `C6_COMMIT issue-address, %bb` transfers to a
local block; `C6_EXIT issue-address` refers back to an external or indirect
target at issue. The `_COND` variants allow fallthrough. A commit does not
resample the condition or target register.

See llvm-bleach `docs/mctomir.md` for input restrictions and timing details.
TSFlags bits 0–3 identify the reserved functional unit (zero for no unit).
These pseudos are for MIR interchange, not scheduling or code emission.
