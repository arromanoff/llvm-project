# TMS320C672x / C67x+ target

This target is an intentionally small initial decoding subset, not a general
C6000 implementation. It recognizes little-endian C67x+ `NOP` counts 1 through
9; register `ADD.L1/.L2` and cross-path `ADD.L1X/.L2X`; and signed 16-bit
immediate `MVK.S1/.S2`. The A/B register files and the ADD cross-path selector
are modeled for these forms. The p-bit is retained (as `NOP_P` for NOP, and an
explicit operand for ADD/MVK). For example, `00 80 00 00` is `NOP 5`, while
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

The ADD/MVK encodings in `arithmetic-immediate.txt` use
`Inputs/arithmetic-immediate.asm`, validated with the same `asm6x`/`dis6x`
commands.

Not yet implemented: other arithmetic operations, loads/stores, branches/calls,
conditional predicates, packet grouping beyond retaining the per-instruction
p-bit, delay-slot semantics, big-endian objects, and relocations/symbolization.
The target-machine layer is for
MCInst-to-MachineInstr/MIR representation only; it does not provide IR lowering
or code generation. A neutral `MCInstrAnalysis` is registered because the
existing MC-to-MIR converter requires one; branch analysis is not implemented
yet. Do not infer that unrecognized words are invalid on a real C672x.
