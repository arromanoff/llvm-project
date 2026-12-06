# Plan: C674x subtarget support for C6000 disassembly and structural MIR

## Goal and scope

Extend the existing `llvm/lib/Target/TMS320` backend with an explicitly selected
C674x subtarget, while preserving C67x+/C672x behavior. Use TI CGT 8.x to produce
independent reference encodings and real C test inputs.

The first deliverable is useful **32-bit, little-endian C674x decoding and MIR
interchange**, including BNOP and ordinary leaf functions. Follow with compact
instruction support and software-pipelined-loop representation as separate
milestones. Do not equate completing the first milestone with general support
for optimized C674x binaries.

This is not an LLVM C674x code generator: TI compiles the C source, LLVM decodes
the result, and llvm-bleach constructs structural MIR. Instruction selection,
ABI/frame lowering, LLVM IR semantic lowering, C66x, and big-endian support are
outside this plan. Keep unsupported cases explicit.

## Repository and handoff state

- Primary repository: `/home/alexander/projects/llvm-project`.
- Observed branch: `tms320`; HEAD `4b22a7662d42` (`[TMS320] make disasm work`).
  The working tree was clean before this plan was added. Recheck on entry.
- Consumer: `/home/alexander/projects/llvm-bleach`; inspect its status before
  any changes. Its pending optional TI tests currently select **C67x+ / CGT 7.4**;
  they are not validated C674x tests and must not silently be relabeled.
- Triple: `c6000-unknown-elf`; registered LLVM target name `c6000`, directory
  name `TMS320`.
- LLVM reports version `24.0.0git`. Do not accidentally link against Nixpkgs
  LLVM 23 when testing the new backend.
- Read applicable `AGENTS.md` files in both repositories. Preserve unrelated
  changes; make small commits with refactors separate from feature additions.
- Primary implementation belongs in this LLVM checkout. Consumer changes are a
  distinct integration checkpoint; report the required contract even if the
  next session is limited to LLVM changes.

### Files to inspect first

| File | Current responsibility / limitation |
| --- | --- |
| `llvm/lib/Target/TMS320/TMS320.td` | CPUs `generic`, `c672x`, `c67x+`; no C674x feature model |
| `TMS320Subtarget.{h,cpp}` | Subtarget construction and CPU normalization |
| `Disassembler/TMS320Disassembler.cpp` | Handwritten decoding plus generated tables; always reads four bytes and ignores instruction address |
| `TMS320InstrInfo.td`, `TMS320InstrFormats.td` | Operand layouts, branch flags, implicit operands, unit metadata |
| `TMS320RegisterInfo.td` | Scalar/pair/control-register classes |
| `MCTargetDesc/TMS320MCTargetDesc.cpp` | MC subtarget registration, four-byte minimum alignment, direct-branch analysis |
| `MCTargetDesc/TMS320InstPrinter.cpp` | TI-style assembly printing |
| `TargetInfo/TMS320TargetInfo.cpp` | Target registration description currently says C67x+ subset |
| `StructuralMIR.md`, `ISAInventory.md`, `README.md` | Serialization contract and current coverage |
| `llvm/test/MC/Disassembler/TMS320/`, `llvm/test/CodeGen/TMS320/` | Existing MC/MIR regression tests |

Paths in the table after the first row are relative to
`llvm/lib/Target/TMS320/`, except the test paths. The README references a
`BackendOverview.md` that was absent in this checkout; do not assume it exists.

Consumer files: `lib/mctomir/mctomir-transform.cpp`,
`include/mctomir/mctomir-transform.h`, `lib/mctomir/elf-loader.cpp`,
`tools/mctomir/mctomir.cpp`, and `docs/mctomir.md` in llvm-bleach. They currently
assume four-byte words, word-local p-bits, and five delay cycles for ordinary B.

## Downloaded specifications

Downloaded from TI on 2026-12-06. PDFs and `pdftotext -layout` extracts are in
`/home/alexander/projects/tms320/docs/`. Keep these external to the LLVM source
tree; cite manual sections in implementation/tests rather than committing PDFs.

| Document | Local files | Official URL |
| --- | --- | --- |
| C674x CPU and Instruction Set Reference Guide, July 2010 | `sprufe8b.pdf`, `sprufe8b.txt` | https://www.ti.com/lit/ug/sprufe8b/sprufe8b.pdf |
| C6000 Embedded Application Binary Interface, Rev. B | `sprab89b.pdf`, `sprab89b.txt` | https://www.ti.com/lit/an/sprab89b/sprab89b.pdf |
| C6000 Optimizing C/C++ Compiler v8.5.x User's Guide, Rev. G | `sprui04g.pdf`, `sprui04g.txt` | https://www.ti.com/lit/ug/sprui04g/sprui04g.pdf |
| C6000 Assembly Language Tools v8.5.x User's Guide, Rev. F | `sprui03f.pdf`, `sprui03f.txt` | https://www.ti.com/lit/ug/sprui03f/sprui03f.pdf |

PDF SHA-256 values:

```text
sprufe8b.pdf  34bc36312d37b092be9741986e70088f0fcefa00d8401a078f2b2981bb7b1d37
sprab89b.pdf  e20943f31bc1ef86bf9b97a1b34c38885db0830daecd7e8f56e51cace966ed0c
sprui04g.pdf  5abee6c76bd5cb02d4f8ed7b0e9f6bb9a77133a8c355b984f7d408878a64934e
sprui03f.pdf  a34ebfaaf39d31ba1a7a480554714c2975c7abe25f4ec76063d3374b1c9cd591
```

Use SPRUFE8B for hardware encodings/timing, not compiler assembly alone.
The compiler manuals are for 8.5, while the verified local tools are 8.3.15:
check installed `--help` and release notes before using version-specific flags.
Existing C67x+ reference: `/home/alexander/projects/tms320/spru733a.pdf`.

### Reading map and pitfalls

- SPRUFE8B ch. 2, especially control registers §2.9: audit MVC registers,
  addresses, and access directions. ILC/RILC and loop state must not be inferred
  from C67x+ register definitions.
- §§3.4–3.9: delay slots, parallel/predicated operations and resource constraints.
  Check §§3.8.10–3.8.11 for multicycle NOP and unitless-operation restrictions.
- §3.10: compact fetch packets. The eighth 32-bit word may be a header, not an
  instruction. Layout, expansion and p-bit fields affect earlier words.
  PROT can add four NOP cycles after loads, including **32-bit loads** in a
  header-based packet. RS/DSZ/BR/SAT affect operand/opcode interpretation.
- §3.10.4: extra restrictions on execute packets spanning fetch packets and
  branch targets. Do not carry C67x+ packet-validity rules over unchanged.
- §3.11 and Appendix A: instruction compatibility; Appendix F: compact formats.
- §3.12 instruction entries: BNOP displacement and register forms (printed
  pp. 165–169), B, CALLP, ADDKPC, and each newly implemented operation.
  In a non-header fetch packet the 32-bit BNOP displacement scales by four;
  the manual specifies scaling by two in a compact header-based packet.
  **Decoded instruction byte size alone is insufficient to select the scale.**
- BNOP always inserts its specified NOP cycles, even if its predicate is false.
  Counts 6–7 need distinct taken/not-taken timing: a taken transfer can terminate
  the NOP interval while a false predicate leaves the full interval intact.
  Do not model its count as a replacement for the architectural branch delay.
- BNOP functional-unit behavior needs an audit: the manual distinguishes
  unitless scheduling and assembly unit annotations. The current TSFlags
  derivation from assembly spelling is not sufficient evidence for new hazards.
- Ch. 4: pipeline timing; ch. 7: SPLOOP buffer, stage masks, kernel/reload and
  loop termination. Decode-only coverage does not implement these semantics.
- SPRAB89B §5.4: logical versus physical instruction addresses; chs. 13–17:
  object information, relocations and build attributes. §17.2 `Tag_ISA=4`
  identifies ISA compatibility: values 4=C67x+, 7=C64x+, 8=C6740, 10=C6600.
  Respect attribute scope and compatibility, not just a single byte in a section.
- SPRUI04G §4.6.1 and assembler-option descriptions explain
  `--disable_software_pipeline` and `--no_compress`; both were accepted locally.

Use printed manual page numbers and section names when citing PDFs. Text
extraction page breaks do not imply the same page numbers as a PDF viewer.

## Available reference compiler and reproduced gaps

Installed tools:

```text
/home/alexander/projects/tms320/ti-cgt-c6000_8.3.15/bin/cl6x
/home/alexander/projects/tms320/ti-cgt-c6000_8.3.15/bin/asm6x
/home/alexander/projects/tms320/ti-cgt-c6000_8.3.15/bin/dis6x
```

These tools ran directly on the host in this session. Earlier environments
needed `distrobox enter ubuntu -- ...`; use that only if native execution fails.
Verify the version on entry. CGT 8.x supports C674x, not C67x+ as a compiler
target. Do not make this plan depend on the unavailable 7.4.24 installer.

Public 8.5 installer, if packaging a current compiler is useful later:
https://dr-download.ti.com/software-development/ide-configuration-compiler-or-debugger/MD-vqU2jj6ibH/8.5.0.LTS/ti_cgt_c6000_8.5.0.LTS_linux-x64_installer.bin

Do not silently change the reference compiler version when updating fixtures.

### Probe A: restricted 32-bit leaf functions

```c
int add_ints(int a, int b) { return a + b; }
float add_floats(float a, float b) { return a + b; }
unsigned increment(volatile unsigned *p) {
  unsigned value = *p + 1;
  *p = value;
  return value;
}
```

From a writable scratch directory (e.g. `/tmp/opencode`):

```sh
TI=/home/alexander/projects/tms320/ti-cgt-c6000_8.3.15/bin
"$TI/cl6x" --silicon_version=6740 --abi=eabi --opt_level=1 \
  --no_compress --disable_software_pipeline --keep_asm --compile_only \
  c674x-probe.c --output_file=c674x-probe.o
"$TI/dis6x" --all --hex c674x-probe.o
```

Observed `.text` order differs from C source order:

```text
increment:
0x00  01900fd9  MV.L1 A4,A3
0x04  000c16a0  || MV.S1X B3,A0
0x08  020c0264  LDW.D1T1 *+A3[0],A4
0x0c  00807362  BNOP.S2X A0,3
0x10  02102058  ADD.L1 1,A4,A4
0x14  020c0274  STW.D1T1 A4,*+A3[0]
add_ints:
0x18  000c1fd8  MV.L1X B3,A0
0x1c  02109078  ADD.L1X A4,B4,A4
0x20  0080b362  BNOP.S2X A0,5
add_floats:
0x24  000c1fd8  MV.L1X B3,A0
0x28  02109218  ADDSP.L1X A4,B4,A4
0x2c  0080b362  BNOP.S2X A0,5
```

Displayed words are hexadecimal integers; encode MC fixtures little-endian
(e.g. `0x62 0x73 0x80 0x00` for the first BNOP). Existing mctomir stops at
`increment: invalid or truncated instruction at 0xC`. This is direct evidence
that disabling compression/pipelining still requires BNOP support.

### Probe B: normal optimized loop

```c
int sum(const int *p, unsigned n) {
  int total = 0;
  unsigned i;
  for (i = 0; i < n; ++i)
    total += p[i];
  return total;
}
```

Compile with `--silicon_version=6740 --abi=eabi --opt_level=2 --compile_only`,
without the restriction flags. Observed output includes 16-bit MV/LDW/NOP/ADD,
predicated BNOP, MVC to ILC, SPLOOP, SPKERNEL and header `ee201003` at offset
`0x1c`. This is a later-milestone input, not a baseline acceptance fixture.

Scratch files currently exist as `/tmp/opencode/c674x-probe.{c,asm,o,dis}` and
`/tmp/opencode/c674x-loop.{c,o}`. They may disappear; the source and commands
above are sufficient to recreate them. Never use these temporary paths in lit.

## Phase 0 — Baseline and contract

1. Inspect both repositories, applicable instructions and existing build caches.
   Re-run TMS320 MC/MIR tests; do not rely on the earlier count of 38 passes.
2. Verify local LLVM tools report the correct target; rebuild if headers,
   generated tables and libraries are not from the same revision.
3. Reproduce both probes. Inspect ELF headers, symbols, sizes, relocations and
   `.c6xabi.attributes`, not merely disassembly text or the `.o` suffix.
4. Record a supported-input matrix: C67x+; restricted C674x 32-bit; compact
   C674x; hardware loops. Track decode, branch analysis and MIR support separately.
5. Define CPU-selection and packet-context contracts before modifying the decoder.
   An explicit `-mcpu=c674x` must work independently of automatic ELF detection.

Acceptance: reproducible baseline, saved probe sources and independent TI output.

## Phase 1 — Explicit subtarget and feature boundaries

1. Add canonical `c674x` and documented `c6740` alias processors in `TMS320.td`.
   Introduce ISA features sufficient to distinguish C67x+ from C674x extensions;
   do not express C674x as a synonym for existing `generic`.
2. Preserve `generic`, `c672x` and `c67x+` defaults/behavior. Use feature bits in
   MC disassembly and TableGen where appropriate, not string tests per opcode.
3. Audit shared encodings and reserved fields against SPRUFE8B Appendix A and
   SPRU733A. New decoding paths must not steal existing C67x+ encodings.
4. Propagate CPU/features through MC and TargetMachine construction. Preserve
   them as target-cpu/target-features attributes in MIR's embedded IR.
5. Define the baseline's no-compact input mode and how it is enforced. A compact
   halfword can look like part of a valid 32-bit opcode: failure at a later word
   is not a sufficient format check. Do not infer input mode from instruction
   bytes before examining the relevant fetch-packet context.

Acceptance: MC tests using both CPUs; shared encodings decode consistently,
C674x-only words fail under C67x+, and MIR retains the selected CPU on round trip.

## Phase 2 — 32-bit BNOP and real leaf-function coverage

1. Implement displacement and register BNOP forms, predication, cross paths,
   p-bits and encoded count 0–7. Preserve every explicit operand.
2. Specify operand order, architectural delay versus inserted NOP count, and
   implicit state in `StructuralMIR.md`. Do not overload the old B delay operand
   with the BNOP count or discard either value.
3. Implement `MCInstrAnalysis` for direct BNOP using real PC/PCE1 and the correct
   contextual displacement scale. Test signed boundaries, nonzero addresses,
   and wraparound. Define how the later header-based form exposes its context
   to analysis; an opcode variant or explicit decoded metadata is preferable
   to a transient pointer map or a hard-coded size heuristic.
4. Audit branch/terminator/barrier flags and predicates. A sampled branch-issue
   pseudo must not be a terminator. Preserve raw encoding/provenance and register
   uses; commits must not reread targets or predicates modified during delays.
5. Test BNOP counts 0, 3, 5, 6, 7: false predicates still consume NOP cycles;
   taken/false behavior for 6–7 differs. Explicitly reject consumer temporal
   cases not yet represented even when LLVM can decode their instructions.
6. Decode/print/verify all instructions in Probe A. Add other 32-bit arithmetic,
   memory, and control forms only as supported by manual-derived descriptors
   and reference cases. Do not claim family-wide coverage from one opcode.
7. Assess CALLP, ADDKPC, conditional branches and C674x control registers next,
   using small compiler outputs. Document unsupported calls/relocations until
   their operands and ABI effects are represented correctly.

Acceptance: both BNOP forms have reference byte tests and MIR round trips;
all Probe A instructions decode with exact operands under C674x. Existing
C67x+ MC/MIR suites remain passing. This is the first LLVM-only deliverable.

## Phase 3 — Consumer integration checkpoint (separate llvm-bleach changes)

1. Add explicit CPU/features input; optionally select from validated ELF build
   attributes. `EM_TI_C6000` or the `c6000` triple alone does not identify C674x.
   Reject conflicting/unsupported CPU requests rather than guessing C66x support.
2. Move C67x+-specific width, packet and timing rules behind target policy.
   Replace `(target - function_start) / 4` with boundary-aware record lookup
   before accepting variable-width code.
3. Extend persistent records and serialized issue/commit events for BNOP timing.
   Derive the number of cycles from the manual's packet rules, not decoded-word
   counts. Check the two instructions after BNOP A0,3 in `increment` execute
   before commit; BNOP A0,5 must not need five extra source words.
4. Run Probe A through mctomir and two `llc -run-pass=none -verify-machineinstrs`
   round trips. Check source instructions, packet membership, sampled target
   register, commit placement, and absence of invented local successors.
5. Add an optional CGT 8.x producer path in Nix/tests. Keep C67x+/CGT 7.4 tests
   distinct. Ordinary tests should use checked-in deterministic fixtures;
   compiler-driven integration must identify the actual compiler version.
6. Preserve current unsupported relocation diagnostics. Do not treat unresolved
   call/global-reference bytes as final targets to make C fixtures pass.

Acceptance: real restricted C674x C-to-MIR tests succeed. Describe this explicitly
as a restricted structural subset, not execution-equivalent IR or full C674x.

## Phase 4 — Header-aware compact decoding

1. Design a fetch-packet context API usable by MC tests, llvm-objdump and the
   consumer. Audit what bytes each caller supplies: a function-bound slice may
   exclude the packet header at the end of the enclosing fetch packet. Reading
   that header requires bounded section context, not an unchecked overread.
2. Identify header-based packets before decoding words. Expose bounded header
   lookup, layout bits, expansion fields and effective instruction p-bits.
   The header consumes section bytes but is not an executable instruction.
3. Support mixed 2-/4-byte records and genuine instruction entry addresses.
   Retain original compact encoding and byte size in the serialization contract.
   Do not expand to a 32-bit opcode while silently losing header semantics.
4. Revisit MC minimum instruction alignment and branch analysis, including
   32-bit instructions inside header packets. Preserve C67x+ alignment checks
   in its own policy even if the target-wide minimum becomes two bytes.
5. Implement compact forms incrementally from Appendix F, starting with actual
   compiler output; cover RS/DSZ/BR/SAT and PROT, predicate conventions and
   packet/header restrictions. Do not use the low bit of each halfword as p.
6. Test truncated/missing headers, entry in the middle of a fetch packet,
   header branch targets, packet crossings, and unsupported compact opcodes.
   If context is unavailable, diagnose it rather than silently decoding as C67x+.

Acceptance: mixed-width MC tests and ordinary compact compiler output round-trip
without losing provenance or packet context. Software loops may still decode
structurally but must not acquire a misleading linear CFG.

## Phase 5 — Software-pipelined loop representation

1. Read SPRUFE8B ch. 7 before assigning semantics to SPLOOP/D/W, SPKERNEL/R,
   SPMASK/R, ILC and RILC. Inventory read/write effects and implicit state.
2. Separate decoding support from structural loop reconstruction. Design
   serialized loop metadata/events for capture, iteration, prolog/kernel/epilog,
   stage masks, termination and reload behavior.
3. A plain backward MBB edge or ordinary sequential MIR is insufficient.
   Implement supported loop forms, and reject remaining state/interrupt cases.
4. Integrate the loop representation in llvm-bleach as a separate checkpoint;
   verify actual compiler outputs rather than inferring loop behavior from
   SPLOOP/SPKERNEL mnemonic presence alone.

Acceptance: Probe B has correct decode and a documented loop representation;
unsupported loop-control semantics are explicit. No claim of executable
lowering follows merely from successful MIR verification.

## Tests and completion checks

- Keep tests native lit (`RUN`, `split-file`, FileCheck, checked-in bytes/YAML).
  Do not add a Python test-launcher script for cases expressible directly in lit.
- Store TI assembly/C sources and exact generation commands alongside fixtures.
  Label manual-derived bytes separately from TI-generated ones.
- Never substitute generic LLVM `llc` compilation for TI reference compilation:
  this backend has no C6000 instruction-selection pipeline.
- Positive matrix: both CPUs; shared versus new opcodes; all predicates and
  cross paths; signed displacement boundaries; BNOP 0–7; counts above five;
  target/predicate writes in delay windows; scalar/pair and updating memory;
  embedded CPU attributes; packet/fetch boundaries; restricted real C functions.
- Negative matrix: C674x-only instructions on C67x+; incomplete instruction or
  packet context; illegal unit combinations; unsupported code relocations;
  unsupported pending-transfer/loop states; CPU/attribute mismatches.
- Later matrix: header-dependent branch scaling, compact layout and expansion
  fields, PROT load timing, mixed-width branch targets and SPLOOP examples.
- Verify critical operands/CFG after **two** MIR parse/print passes. Check
  function definitions exist in embedded IR: llc can skip declarations.
- Re-run existing TMS320 tests and at least one non-TMS320 mctomir regression.
  Do not disable verifier/tests to conceal unsupported representation.

Example baseline commands, after verifying the build directory:

```sh
build/bin/llvm-config --version --targets-built
build/bin/llvm-lit -v llvm/test/MC/Disassembler/TMS320 llvm/test/CodeGen/TMS320
# Once the new CPU exists:
build/bin/llvm-mc --disassemble -triple=c6000 -mcpu=c674x < fixture.txt
build/bin/llvm-objdump -d --mcpu=c674x c674x-probe.o
build/bin/llc -run-pass=none -verify-machineinstrs fixture.mir -o roundtrip.mir
```

Suggested commits: CPU/features and gating; BNOP descriptors/analysis; reference
fixtures; additional baseline instruction gaps; consumer policy/timing contract;
compact context and decode; loop representation. Keep mechanical refactors
separate. Update `README.md`, `ISAInventory.md` and `StructuralMIR.md` as each
milestone becomes true; distinguish supported decoding from supported CFGs.

## First instruction for the next session

Start in `/home/alexander/projects/llvm-project`. Read this plan and the downloaded
SPRUFE8B BNOP entries, inspect status in both repositories, establish the baseline,
and reproduce Probe A. Implement Phases 1–2 first. Do not rename generic C67x+
behavior to C674x, silently enable compact decoding, or claim end-to-end lifting
until the consumer's BNOP timing and CPU selection have been validated.
