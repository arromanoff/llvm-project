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

## C674x non-header 32-bit baseline

The embedded IR must contain function definitions and explicit `target-cpu`
(`c674x`, or alias `c6740`) and `target-features` attributes. Producers must
propagate the same selection to MC and TargetMachine; the ELF machine number
alone is insufficient. `+no-compact` records an independently established
non-header-input assertion when bounded packet context is unavailable.

BNOP operand order is `[condition-register, zero-test,] target, count, p, delay`.
`target` is a signed 12-bit displacement for `BNOP_S{1,2}_DISP`, or an explicit
register use for `BNOP_S2`/`BNOP_S2X`. `_PRED` adds the leading predicate use
and test bit. Count preserves the encoded unsigned value 0–7; delay is always
5. MC analysis and printing compute direct targets as
`uint32_t((PC & ~31) + sign_extend_12(target) * 4)`.
No additional implicit register operands are introduced: like B, the branch
effect is represented by branch descriptors/events, not a physical PC def.
Displacement BNOP has TSFlags unit 0 (unitless hardware operation); register
BNOP reserves S2 (4). Assembly .S annotations on displacement BNOP do not
prove a hardware reservation (SPRUFE8B p. 166).

These opcodes specifically encode **non-header packet context**, not merely
instruction width. Future header-based BNOP must use distinct opcodes or
persistent explicit context so analysis selects scale two even for 32-bit
instructions. Neither instruction size nor transient side tables suffice.

### Consumer integration requirements (pending in llvm-bleach)

SPRUFE8B pp. 165–169: branch issue consumes a cycle, followed by `count`
inserted NOP cycles regardless of predicate. The architectural transfer is
after five delay cycles. Counts 0/3/5 leave respectively 5/2/0 further delay
cycles to represent; they do not require that many additional encoded words.
For counts 6–7, taken branches terminate the NOP interval at transfer while
false predicates consume the full count. A single unconditional packet-cycle
number cannot represent both paths. Consumers must reject these temporal
cases until they implement path-dependent events, even though MC decodes them.

Use the existing non-terminating `C6_ISSUE` to retain the raw word and every
operand above. Sample target and predicate at issue; commits must not reread
registers overwritten during delay cycles. Preserve register uses in the issue
record. BNOP itself is a branch/terminator, unconditional forms are barriers,
and predicated forms allow fallthrough. Do not place a raw BNOP terminator in
the middle of a linear block containing its delay instructions.

For `increment` in Probe A, BNOP A0,3 leaves two delay cycles occupied by ADD
and STW before commit. BNOP A0,5 in the other leaves needs no further source
words. Add persistent timing events, CPU input, packet policy and two verified
MIR round trips in the consumer before claiming these C-to-MIR cases work.
Retain rejection of overlapping transfers, unresolved code relocations and
unmodeled loop state. Compact packets additionally require bounded section
context, instruction-boundary lookup, provenance, effective p-bits and PROT
timing; the current fixed-word `C6_PACKET` contract is insufficient.
