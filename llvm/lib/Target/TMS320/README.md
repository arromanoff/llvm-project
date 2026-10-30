# TMS320C672x / C67x+ target

This target is an intentionally small initial decoding subset, not a general
C6000 implementation. It currently recognizes only the little-endian C67x+
`NOP` with counts 1 through 9, for both p-bit values. The count is decoded from
bits 16:13, and the parallel p-bit (bit 0) is retained by using a distinct
`NOP_P` opcode. For example, `00 80 00 00` is `NOP 5`, while
`01 80 00 00` is `NOP 5` with p=1. Reserved encodings are rejected rather than
interpreted using another C6000 generation's encoding.

The encoding was checked with TI CGT 8.3.15 `asm6x --silicon_version=6727`
and `dis6x`; source-level `NOP 5` emits `00 80 00 00`, matching the documented
count-minus-one field. The reproducible source is
`llvm/test/MC/Disassembler/TMS320/Inputs/nop.asm`; assemble it inside the
Ubuntu distrobox with:

```sh
cd /home/alexander/projects/llvm-project-vcsir/llvm/test/MC/Disassembler/TMS320/Inputs
/home/alexander/projects/tms320/ti-cgt-c6000_8.3.15/bin/asm6x \
  --silicon_version=6727 nop.asm -o nop.obj
/home/alexander/projects/tms320/ti-cgt-c6000_8.3.15/bin/dis6x \
  --all --hex nop.obj
```

Not yet implemented: arithmetic/load/store/branch decoding, register operands,
packet grouping beyond retaining the NOP p-bit, delay-slot semantics, big-endian
objects, and relocations/symbolization. The target-machine layer is for
MCInst-to-MachineInstr/MIR representation only; it does not provide IR lowering
or code generation. A neutral `MCInstrAnalysis` is registered because the
existing MC-to-MIR converter requires one; branch analysis is not implemented
yet. Do not infer that unrecognized words are invalid on a real C672x.
