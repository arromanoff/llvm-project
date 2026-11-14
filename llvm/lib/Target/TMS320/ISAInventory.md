# C67x+ ISA coverage inventory

Scope: the instruction families in SPRU733A Table A-1 that are valid on the
C67x+, plus the C67x+-specific entries. “Partial” means at least one encoding
is decoded, not that every operand form, unit, predicate, or addressing mode is
covered. This list is an implementation checklist, not a claim of completeness.

## Coverage implemented so far

| Family | Status |
| --- | --- |
| `NOP` | Counts 1–9; packet p-bit |
| `IDLE` | Fixed infinite-NOP encoding; packet p-bit |
| `CLR`, `SET` | Partial constant-range and register-range bitfield forms |
| `ADD`, `SUB`, `AND`, `OR`, `XOR`, `MV` | Partial `.L` register forms and selected cross paths |
| `MVK` | Partial signed 16-bit immediate `.S1/.S2` forms |
| `MVKL`, `MVKH`, `MVKLH` | `MVKL` shares the `MVK` encoding; `MVKH`/`MVKLH` decode canonically as `MVKH` |
| `B` displacement, `B` register | Partial `.S1/.S2` direct displacement and `.S2/.S2X` indirect forms |
| `B IRP`, `B NRP` | Fixed-target indirect forms, conditional and unconditional |
| `CMPEQ`, `CMPGT`, `CMPGTU`, `CMPLT`, `CMPLTU` | Partial `.L` register/register forms |
| `NEG`, `NOT`, `ABS`, `NORM` | Partial `.L` register forms |
| `LMBD`, `SUBC`, `SADD`, `SSUB` | Partial `.L` register/register forms |
| `ADDU`, `SUBU` | Partial `.L` register-source to aligned 64-bit pair, including cross-path variants |
| `SAT` | Partial `.L` 40-bit pair to 32-bit register conversion |
| `INTSP`, `SPINT` | Partial `.L` signed integer/single-precision conversion forms |
| `ADD`, `SUB`, `MV` | Basic `.D1/.D2` register forms |
| `ADDAB`, `ADDAD`, `ADDAH`, `ADDAW`, `SUBAB`, `SUBAH`, `SUBAW` | Partial `.D1/.D2` register forms |
| `SHL`, `SHR`, `SHRU` | Partial `.S1/.S2` register-count and 5-bit immediate forms |
| `ADD`, `SUB`, `AND`, `OR`, `XOR` | Partial `.S1/.S2` register/register and 5-bit constant forms |
| `ADDK` | Partial signed-16-bit in-place `.S1/.S2` forms |
| `ADD2`, `SUB2` | Partial packed-halfword `.S1/.S2` register forms |
| `MPY`, `MPYH`, `MPYHU`, `MPYLH`, `MPYHL`, `MPYHLU`, `MPYHSLU`, `MPYHSU`, `MPYHULS`, `MPYHUS`, `MPYLHU`, `MPYLSHU`, `MPYLUHS`, `MPYI`, `MPYID`, `MPYSP`, `MPYSU`, `MPYU`, `MPYUS`, `SMPY`, `SMPYH`, `SMPYHL`, `SMPYLH` | Partial `.M` register/register forms |
| `MPYSPDP`, `MPYSP2DP` | Partial C67x+ double-result forms with register-pair operands |
| `MPYDP` | Partial double-precision pair multiply forms |
| `ADDSP`, `SUBSP` | Partial `.L1/.L2` single-precision floating register/register forms |
| `ADDDP`, `SUBDP` | Partial `.L1/.L2` double-precision register-pair forms |
| `ABSSP` | Partial `.S1/.S2` single-precision unary register forms |
| `ABSDP`, `RCPDP`, `RSQRDP` | Partial `.S1/.S2` double-precision register-pair unary forms |
| `RCPSP`, `RSQRSP` | Partial `.S1/.S2` single-precision reciprocal approximations |
| `LDB`, `LDBU`, `LDH`, `LDHU`, `LDW`, `STB`, `STH`, `STW` | Partial basic and D2 long-immediate forms; positive 5-/15-bit offsets; word-only update modes |
| Predication | Partial: supported instruction forms with B0/B1/B2/A1/A2 predicates |

## Remaining instruction families

Entries are grouped by the manual's functional-unit tables. Every family below
still needs encoding/operand-form accounting and tests; some may share encodings
with implemented families but have currently unsupported opcode variants.

### `.D`

`LDDW`, `ZERO`;
unimplemented addressing modes and data-register cross paths of the otherwise
partially supported memory operations.

### `.L`

remaining operand-width, immediate, long-register, and cross-path forms
of the partially implemented operations.

### `.M`

Remaining operand and unit variants of implemented multiplier families.

### `.S`

`CMPEQDP`, `CMPEQSP`, `CMPGTDP`, `CMPGTSP`,
`CMPLTDP`, `CMPLTSP`, `DPSP`,
`DPTRUNC`, `EXT`, `EXTU`, `SET`, `SPDP`, `SPTRUNC`,
`SUBDP`, `SUBSP`;
remaining branch, arithmetic, move, and unary forms where not explicitly listed.

### `.L`/`.S` shared floating-point and conversion families

`ABSSP`, `CMPEQDP`, `CMPEQSP`, `CMPGTDP`, `CMPGTSP`,
`CMPLTDP`, `CMPLTSP`, `DPINT`, `DPSP`, `DPTRUNC`, `INTDP`, `INTDPU`, `INTSPU`,
`SPDP`, `SPTRUNC`, `SUBDP`, `SUBSP`; remaining unit/operand forms.

### No-unit / control

Remaining NOP encodings and reserved-field validation. Interrupt/control
register transfers and loop/emulation encodings must be checked against the
C67x+ silicon scope before inclusion.

## Validation rule

Do not mark a row complete until the manual's encoding variants have been
enumerated, legal and reserved forms are distinguished, and TI CGT vectors are
covered by MC disassembly tests. MIR serialization and the target-specific
`mayLoad`/`mayStore`/register-def properties also need focused checks.
