# TMS320C672x / C67x+ target

This target is an intentionally small initial decoding subset, not a general
C6000 implementation. It recognizes little-endian C67x+ `NOP` counts 1 through
9; selected `.L` `ADD`, `SUB`, `AND`, `OR`, `XOR`, and `MV` forms; register-
operand `.L` `CMPEQ`, `CMPGT`, `CMPGTU`, `CMPLT`, `CMPLTU`, `ABS`, `NEG`, `NOT`,
`NORM`, `LMBD`, `SUBC`, `SADD`, `SSUB`, and pair-input `SAT`; signed 16-bit
immediate `MVK.S1/.S2`; `B.S2/.S2X`, `B IRP/NRP`, and direct displacement branches
`B.S1/.S2`; partial long-result `ADDU.L`/`SUBU.L`; basic register `ADD`, `SUB`,
and `MV` on `.D1/.D2`; and register
`ADDAB/ADDAD/ADDAH/ADDAW` and `SUBAB/SUBAH/SUBAW` address arithmetic. The A/B
register files, selected cross-path variants, and register-count `.S`
`SHL`/`SHR`/`SHRU` forms and signed immediate `ADDK` are modeled. The p-bit is
retained (as `NOP_P` for NOP, and an explicit operand for the other decoded
forms). Packed-halfword `ADD2`/`SUB2` register forms are also supported.
Basic register/register `.S` integer `ADD`, `SUB`, `AND`, `OR`, and `XOR` forms
are covered as well.
`ADDSP` and `SUBSP` single-precision arithmetic register forms are also
implemented on `.L1/.L2`; `ADDDP`/`SUBDP` cover register-pair forms there.
Conditional
forms using B0/B1/B2/A1/A2 are represented with an explicit predicate-register
use and zero/nonzero test bit. For example,
`00 80 00 00` is `NOP 5`, while
`01 80 00 00` is `NOP 5` with p=1. Reserved encodings are rejected rather than
interpreted using another C6000 generation's encoding.

For supported predicated forms, MIR carries the condition register and zero-test
bit as operands: `creg` selects B0, B1, B2, A1, or A2; `z=0` tests nonzero and
`z=1` tests zero.

Register and direct branches preserve their source/displacement, p-bit, and
five-cycle delay-slot count in MIR operands. Direct targets use the TI-defined
PCE1 (32-byte fetch-packet base) convention.

The memory subset currently includes predicated or unpredicated `LDW`, `LDB`,
`LDBU`, `LDH`, `LDHU`, `STW`, `STB`, and `STH`, using positive 5-bit constant
or register offsets without base-register updates. Word loads and stores also
support predecrement, preincrement, postdecrement, and postincrement, with
constant or register offsets. These forms preserve the updated base as a tied
definition in MIR. The target supports matched `.D1T1` and `.D2T2` paths. MIR
retains the data register, base register, offset, predicate, and p-bit;
load/store descriptors are marked accordingly. Updated byte/halfword modes,
doubleword operations, and cross-file T paths are not yet decoded. The D2-only
15-bit-offset forms using B14/B15 bases are also decoded for all eight load/
store widths; the base is an implicit MIR use selected by the opcode.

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

The ADD/MVK, register-branch, conditional, and memory vectors in the disassembler
tests use their corresponding sources under `Inputs/`, validated with the same
TI tools. Direct branch displacements are sign-extended 21-bit word offsets
from the 32-byte fetch-packet base (PCE1), then scaled by four.

`ISAInventory.md` tracks the instruction families in the TI compatibility
appendix and their remaining encoding forms. Coverage remains partial; not yet
implemented are other arithmetic operations and memory forms, calls,
predicates on unsupported instructions, packet grouping beyond per-instruction
p-bits, big-endian objects, and relocations/symbolization. The
target-machine layer is for
MCInst-to-MachineInstr/MIR representation only; it does not provide IR lowering
or code generation. `MCInstrAnalysis` evaluates direct branches using the
fetch-packet base; indirect branch targets remain unknown. Do not infer that
unrecognized words are invalid on a real C672x.
