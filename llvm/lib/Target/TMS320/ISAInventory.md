# C67x+ ISA coverage inventory

Scope: the instruction families in SPRU733A Table A-1 that are valid on the
C67x+, plus the C67x+-specific entries. “Partial” means at least one encoding
is decoded, not that every operand form, unit, predicate, or addressing mode is
covered. This list is an implementation checklist, not a claim of completeness.

## Coverage implemented so far

### Supported-input matrix

| Input | Decode | Direct-branch analysis | Structural MIR |
| --- | --- | --- | --- |
| C67x+ (`generic`, `c672x`, `c67x+`) | Existing partial subset | B, PCE1 + signed word offset | Existing operand/event contract |
| Restricted C674x (`c674x`, `c6740`) | Shared subset plus 32-bit BNOP; A0 predicates | B and BNOP in non-header packets, 32-bit wraparound | Operand round trips; consumer timing integration pending |
| Compact/header-based C674x | Rejected before interpreting packet words | Unsupported, including 32-bit BNOP in header packets | Unsupported |
| C674x hardware loops | Unsupported | No reconstructed loop CFG | Pending loop-state contract |

BNOP uses the SPRUFE8B §3.12 pp. 165–169 scst12/ucst3 and xuint/ucst3
maps. Displacement low bits `0x120/0x122` and register fixed fields
`0x00800362` do not overlap the implemented C67x+ B encodings. These paths
are gated by the C674x feature before shared decoding. SPRUFE8B §3.10.2
defines the packet header check. This does not constitute an audit of every
C67x+ instruction variant on C674x.

CALLP/ADDKPC need separate return-address/PC and inserted-cycle operands;
they are not aliases for BNOP. MVC to ILC (observed in the optimized loop)
is rejected, as are RILC and the unmodeled C674x control-register extensions.
Ordinary supported B conditionals remain available. Calls and unresolved code
relocations are not part of this milestone.

### C67x+ families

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

## Extended operand coverage

`TMS320InstrFormats.td` now provides shared operand/decoder metadata for:

- `.L` signed-immediate arithmetic, logic and comparisons, unsigned comparison
  immediates, 40-bit arithmetic/comparisons, ABS/NORM, and source-1 cross paths.
- `.D` immediate arithmetic and address arithmetic.
- `.M` immediate MPY, MPYSU, MPYI and MPYID.
- DPINT, DPSP, DPTRUNC, INTDP, INTDPU, INTSPU, SPTRUNC and SPDP.
- Single- and double-precision `.S` comparisons and C67x+ `.S` floating arithmetic.
- EXT/EXTU, SSHL, and 40-bit shifts.
- Basic memory negative offsets, byte/halfword updates, both data paths and
  LDDW, including tied base-register writeback operands.
- MVC with the control registers in SPRU733A Table 2-4, including direction
  checks for read-only/write-only registers and the source cross path.

These forms include both sides and predication. The extended MC fixtures use TI
CGT 8.3.15 C6700 output; C67x+-only `.S` arithmetic vectors are manual-derived.
`extended.mir` checks operand classes, control-register defs/uses, paired loads,
writeback constraints, and verified serialization round trips.

## Coverage audit notes

Mnemonic coverage alone is insufficient for a completeness claim. The remaining
audit is variant-level: boundary operands, reserved fields, alternate encodings,
and comparison with a C67x+-capable reference toolchain.

### `.D`

LDDW and all twelve basic addressing modes are represented. ZERO is a SUB
pseudo-operation and is decoded using the underlying arithmetic instruction.

### `.L`

remaining operand-width, immediate, long-register, and cross-path forms
of the partially implemented operations.

### `.M`

Remaining operand and unit variants of implemented multiplier families.

### `.S`

Comparisons, extraction, conversion and C67x+ floating arithmetic now have
descriptors and decoding. Alias spellings are not separate encodings.

### `.L`/`.S` shared floating-point and conversion families

Floating-point state dependencies, delayed results and packet execution remain
separate semantic work for lifting; decoding does not model those effects.

### No-unit / control

MVC registers and access directions follow Table 2-4. Loop/emulation extensions
from other C6000 variants must not be assumed to exist on C67x+.

## Validation rule

Do not mark a row complete until the manual's encoding variants have been
enumerated, legal and reserved forms are distinguished, and TI CGT vectors are
covered by MC disassembly tests. MIR serialization and the target-specific
`mayLoad`/`mayStore`/register-def properties also need focused checks.
