# TMS320C672x / C67x+ target

This target is an intentionally small initial decoding subset, not a general
C6000 implementation. It currently recognizes only the little-endian C67x+
`NOP` words `00 80 00 00` and `01 80 00 00`. The latter is represented by a
separate `NOP_P` opcode and printed with its p-bit meaning, retaining the
execute-packet continuation bit. Other 32-bit words are rejected rather than
interpreted using another C6000 generation's encoding.

The encoding was checked with TI CGT 8.3.15 `asm6x --silicon_version=6727`
and `dis6x`; source-level `NOP 5` emits `00 80 00 00`. The scheduling count
does not appear in that instruction word.

Not yet implemented: arithmetic/load/store/branch decoding, both register
files in instruction operands, execute-packet membership and parallel bits,
delay-slot semantics, C67x-vs-C67x+ feature validation beyond NOP, ELF ABI
details, and the target-machine/MIR path. Do not use this subset to infer that
unrecognized words are invalid on a real C672x.
