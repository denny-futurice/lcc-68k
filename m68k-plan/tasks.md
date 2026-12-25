# lcc 68k backend: initial backlog

Companion to `docs/strategy.md` (section numbers refer to it). Status:
`[ ]` todo, `[~]` in progress, `[x]` done. Each task has an *outcome* you can
verify; "Learn" tasks are intentionally about understanding, not code.
Order within a milestone is the suggested order; `needs:` lists hard
prerequisites.

## Effort estimate (remaining work)

Unit: focused developer-days (d, about 6 productive hours). Assumes the
backend is written by hand by an experienced C++ developer who reads and
writes m68k assembly, with AI used as tutor/reviewer (not code generator),
and that the port's harness and gcc toolchain keep working. Size reference:
existing backends are 1,000-1,200 lines of `.md` with 170-270 rules; expect
`m68k.md` at about 1,200-1,500 lines (A/D split, gcc struct returns).
Done tasks (A1-A3, D1, S0-S2) are excluded. Reflects the scope cuts in
strategy §9 (no 12-byte `long double`, one host file, seeded goldens,
C7/H4 parked).

| Milestone | Remaining tasks (d per task) | Estimate | Main uncertainty |
|---|---|---|---|
| M0 Orientation | L1 0.5-1, L2 0.5, L3 0.5-1, L4 1-1.5, L5 1-2; U1 (moved here) counted in M7 | 3.5-6 d | `gen.c` allocator contract (`target`/`clobber`/spill) is dense; worth the time |
| M1 Skeleton | S3 0.5-1, S4 0.5, S5 1-2, S6 0.5-1 | 2.5-4.5 d | C89 habits (declarations at block top, no `//`, no C++ idioms) cost most here |
| M2 Integer code | R1 1-2, R2 2-3, G1 2-4, G2 2-3, G3 0.5-1, G4 1, G5 1-2, G6 2-3, V1 1-2 | 12.5-21 d | Core of the backend. A/D split in addressing rules (G1), frame/`movem` masks (R2), two-address idioms (G2) |
| M3 Execution and tests | E1 1.5-3, E2 0.5-1, E3 0.5-1, T1 1-2, T2 1-3, T3 2-4 | 6.5-14 d | Harness stdin/stdout plumbing (E1); first real interop bugs surface in T1-T3 |
| M4 Completeness | C1 2-3, C2 3-5, C3 0.5-1, C4 1-3, C5 4-5, C6 1-2, T4 0.5-1 | 12-20 d | C2 (gcc struct returns); C4 spill bugs. `paranoia` is informational, so FP rabbit holes are capped |
| M5 Driver, headers | D2 1-2, D3 1-2, D4 0.25-0.5, D5 0.25-0.5 | 2.5-5 d | `elf2aout`/script paths as macros, `int64_t` guard, 68881 `float.h` values |
| M6 Native | H1 0.5-1, H1b 0.5, H2 1.5-3, H3 1-3, H5 0.5-1 | 4-8.5 d | **Gated by the external native `as`/`ld`** (not counted); 256 KB user window until the port's VM work lands |
| M7 Upstream | U1 0.5, U2 0.5-1, U3 1-3, U4 0.5-1 | 2.5-5.5 d | Upstream is dormant (no source change since 2014); if U1 gets no reply, U3 shrinks to about 0.5-1 d (total M7 1.5-3 d) |
| **Total** | | **46-85 d** | About 9-17 weeks of full-time focus (45-82 d if upstream does not reply) |

Reading the range:
- The low end assumes the lcc model clicks early (M0 done properly) and the
  harness needs little new plumbing; the high end covers one or two deep
  debugging rabbit holes (spill/register targeting, struct return).
- Critical path: M0 -> M1 -> M2 -> M3 -> M4. M5 can overlap late M4;
  H1b's first handover can happen now; H3 waits for the native `as`/`ld`.
- The best predictor is M2: if it lands within about 15 d, expect the
  lower half of the total. Re-estimate at V1.
- C89 adjustment is front-loaded (M1/M2, roughly +10% there) and fades;
  the `.clangd` config (S0) catches the common slips.

## M0: Orientation and ABI discovery

- [ ] **L1 Read the spec.** `docs/interface4.pdf` §§1-11; reread §5 (dag
  operators) and §10 (functions). Outcome: you can say what `function`,
  `gen`, `emit`, `local`, `defsymbol`, `address` each receive and produce.
- [ ] **L2 Look at dags.** Run `rcc -target=symbolic` over 5-10 tiny C files
  (arithmetic, pointer deref, call with args, struct copy, `switch`, `for`).
  Outcome: a scratch note mapping each C construct to its dag operators.
  needs: host build (strategy §5).
- [ ] **L3 Learn lburg.** Read `lburg/lburg.1` and `lburg/lburg.c` usage; run
  `lburg -T` on `src/x86.md` and look at the generated matcher. Outcome:
  you can explain nonterminals, rule cost, chain rules, and the `?` cost
  prefix used in two-address templates.
- [ ] **L4 Side-by-side trace.** Pick `int f(int a,int b){return a+b;}`;
  follow it through `mips.md` and `x86.md` (`function`, `doarg`, `target`,
  `clobber`, `emit2`, `rmap`, `progbeg`). Outcome: a list of what is
  target-specific vs boilerplate to copy.
- [ ] **L5 Read the register allocator contract.** `src/gen.c`, `src/config.h`
  (`Xnode`, `Xsymbol`, `Regnode`, `tmask/vmask/freemask/usedmask`,
  `mkreg`, `mkwildcard`, `rtarget`, `setreg`, `spill`). Outcome: you can
  explain how `target` pre-colours a node and how `clobber` marks scratch use.
- [x] **A1 ABI probe corpus.** Done: `docs/abi-probes/`, results in `docs/abi.md`. (Port toolchain known: Debian `m68k-linux-gnu-gcc`
  16.2.0, flags in strategy §9; also confirm with `nm` that the port's `libc.a`
  has no leading underscore.) The reference compiler is the cross gcc that
  built the port, with its exact flags (e.g. `-m68030 -m68881`); also probe
  `long double`, the pointer return register and the fp return register. Write ~15 tiny C files that expose each item
  of the strategy §4.2 checklist (arg order/size, narrow args, return of
  int/ptr/float/double/small struct/large struct, struct args, varargs,
  `sizeof`/`offsetof` of mixed structs, `char` signedness, callee-saved
  regs, stack alignment, symbol naming). Compile them with that
  compiler using `-S` (`m68k-linux-gnu-gcc` here *is* the port's compiler) and
  keep the `.s` files under a scratch dir. Outcome: raw evidence, for
  every checklist line.
  Learn: this is the best way to understand the ABI; do it by hand.
- [x] **A2 ABI document.** Done: `docs/abi.md` and the strategy §4.6 table. Distil A1 into `docs/abi.md`: register roles,
  frame diagram, call sequence, return conventions, type metrics, naming,
  data directives. Fill the table in strategy §4.6. needs: A1.
- [x] **A3 Assembler/linker dialect check.** Decide syntax (Motorola vs
  MIT), sections, label and alignment directives; verify that *both* your
  target `as` and `m68k-linux-gnu-as` accept it. Outcome: a 20-line
  hand-written `.s` (frame, call, data, string) that assembles on both.
  needs: A1. (Done with GNU `as` only: the native assembler does not exist
  yet and will be built to accept this subset, H1b.)
- [x] **D1 Decide and log.** Done (strategy §9): 68030+FPU, hardware FP,
  `m68k/bsd`, qemu-virtio harness, gcc-cross ABI, GNU syntax, A/D register
  approach (A then B; d2-d7 allocatable + d0/d1 temps). `long long` 4 bytes
  in v1 (8 parked). needs: A2, A3.
- [ ] **U1 Ask upstream first (moved from M7; do it now).** Open an issue on
  `drh/lcc` describing the port and asking whether a new target is welcome
  and what they expect. Upstream is dormant (last source change 2014, only a
  README PR merged since 2021, 44 open issues), so ask before investing in
  upstream-only polish. Nothing waits on the answer; if there is no reply by
  the time U2 starts, treat the 2.11BSD port's submodule as the real home
  and keep U3 minimal (the upstream style rules stay, by choice).

## M1: Skeleton

- [x] **S0 Upstream code standard + local clangd config.** (Done: `docs/style.md`, `.clangd` (`-std=c89 -Wcomment -Wdeclaration-after-statement`), `.clang-format` (advisory, new code only), `m68k-scripts/gen-ccdb.sh`.) Upstream style
  must be followed in full. Derive it from the existing sources (`src/*.c`,
  `src/*.md` C sections of `mips.md`/`sparc.md`: tabs, K&R function
  definitions or ANSI as used, brace/spacing conventions, comment style,
  C89 only, 8-char tab) and write it down in `docs/style.md` with examples.
  Then generate local, untracked-by-upstream tooling: a `.clangd`
  (`CompileFlags: -std=gnu89 -Wall -I src ...`, `Diagnostics` set to flag C99
  constructs such as `//` comments and mixed declarations) and a
  `.clang-format` matching the style, plus a `compile_commands.json` from
  the out-of-tree build (`bear -- make ...` or `compiledb`). Note: `.md` grammars are not C, so only the C
  sections/generated `m68k.c` can be checked; lburg's `.md` needs manual care.
  Keep these files out of the upstream submission (add to `.git/info/exclude`
  or the submodule's local ignore). needs: S1.

- [x] **S1 Environment hygiene** (done: branch `motorola-68k` exists; out-of-tree build leaves `git status` clean apart from the untracked `.gitignore`, which lists `docs/` and `m68k-scripts/`; `BUILDDIR` must be created first: `mkdir -p /tmp/lccb && make BUILDDIR=/tmp/lccb CFLAGS="-g -w -std=gnu89" HOSTFILE=etc/linux.c lcc rcc cpp lburg bprint`; keep `docs/` ignored locally, move to `.git/info/exclude` before the submodule/upstream step) (also keeps the repo submodule-friendly:
  out-of-tree builds, relative paths). Build outside the tree
  (`BUILDDIR=/tmp/...`, see §5); decide whether `docs/` stays in
  `.gitignore`; create a branch. Outcome: clean `git status` after a build.
- [x] **S2 Cross-test loop (done: `m68k-scripts/c2s.sh [-t target] [-n] [-k] file.c`; verified up to rcc, the m68k/bsd target is unknown until S3).** A shell script (not committed upstream) that
  runs `cpp` -> `rcc -target=m68k/bsd` -> `m68k-linux-gnu-as` ->
  `objdump -d`, printing errors clearly. Outcome: one command from `.c` to
  disassembly. needs: A3.
- [ ] **S3 Wire the target.** New `src/m68k.md` with the `%{ %}` prologue,
  `%term` block, empty-ish `%%` rules; `bind.c` entry; `makefile` rules
  (`RCCOBJS`, object rule, lburg rule, clean list). Outcome: `rcc` builds
  and lists `-target=m68k/bsd`. Learn: copy only the mechanical parts
  (the `%term` list, file layout). needs: D1.
- [ ] **S4 Interface record.** Fill type metrics and flags from the ABI
  doc (strategy §4.2 items 2-4, 7, table §4.6). Outcome: `sizeof`/alignment
  probes compile and the front end lays out structs as the ABI says.
  `long long` metric is 4/2 and `long double` is 8/2, the same as `double`
  (strategy §9). needs: A2, S3.
- [ ] **S5 Data-side functions.** `progbeg`/`progend`, `segment`, `space`,
  `defsymbol`, `export`/`import`/`global`/`local`, `address`, `defconst`
  (int/ptr; floats later), `defaddress`, `defstring`. Outcome: globals,
  initialised arrays, strings and pointer initialisers assemble with the
  cross-assembler and have the right bytes (`objdump -s`). needs: S2, S4.
- [ ] **S6 Stubs for the rest.** `function` (minimal), `blockbeg/end`, null
  stab hooks (`0`), stubbed `blkfetch/blkstore/blkloop`, `emit2`, `doarg`,
  `target`, `clobber`. Outcome: `rcc` links; a function containing only
  `return;` compiles.

## M2: Integer straight-line code

- [ ] **R1 Registers.** Define register symbols, `rmap`, temp/var masks
  (`tmask`/`vmask`), return register(s), `progbeg` setup per D1.
  needs: A2, S6.
- [ ] **R2 Frame.** `function`: frame/link, callee-saved save/restore,
  param homes (incl. narrow params in big-endian words), local allocation
  (`offset`/`maxoffset`/`framesize`), epilogue. Outcome: prologue/epilogue
  match what the reference compiler does in A1. needs: R1.
- [ ] **G1 Constants and addresses.** CNST, ADDRG, ADDRL, ADDRF, INDIR,
  ASGN for I1/U1/I2/U2/I4/U4/P4 including addressing-mode nonterminals.
  Outcome: loads/stores/globals/locals all compile. needs: R1.
- [ ] **G2 Integer ALU.** ADD/SUB/NEG/BAND/BOR/BXOR/BCOM/LSH/RSH with the
  two-address idiom (`?`-cost moves, `target`/`clobber` hooks). Outcome:
  every operator x type pair `dagcheck.md` allows is covered or consciously
  lowered. needs: G1.
- [ ] **G3 Multiply/divide/remainder.** 68030: hardware `muls.l`/`divs.l`
  with `mulops_calls=0`. Learn: how the 68k remainder forms (`divsl.l`) map
  onto separate DIV and MOD dags, and why the front end cares (spec §6).
- [ ] **G4 Conversions.** CVI/CVU/CVP between 1/2/4-byte types (sign/zero
  extension: `ext`, `and`, `moveq`), plus pointer casts. needs: G1.
- [ ] **G5 Control flow.** LABEL, JUMP, EQ/NE/LT/LE/GT/GE for signed and
  unsigned (`cmp` + `bcc` variants; mind 68k flag semantics and operand
  order of `cmp`). Outcome: loops and ifs compile. needs: G1.
- [ ] **G6 Calls and returns.** ARG, CALL (direct, indirect, void), RET,
  return-value register(s), stack cleanup, `doarg` (`argoffset`
  maintenance). Pointer returns: set both `a0` and `d0` as callee, read
  `a0` as caller. Narrow returns: gcc callees do not extend `char`/`short`
  results (A2), so check that lcc's caller side truncates/extends after a
  call to a gcc function. Outcome: nested and many-argument calls compile;
  matches A1 evidence. needs: R2, G1.
- [ ] **V1 First end-to-end checkpoint.** A hand-picked set of ~10 small C
  functions compile; review disassembly manually vs gcc `-S` for sanity.
  Commit golden `.s` for them. needs: G1-G6.

## M3: Execution and first test programs

- [ ] **E1 Wire to the port's QEMU harness.** Pipeline: `rcc` -> GNU `as`
  -> `ld -m m68kelf --nmagic` with the port's `elf32-m68k.lds`, `crt0.o`,
  `libc.a` -> `tools/elf2aout` -> install in the root image
  (`rootfs.manifest`/`fsutil`) -> boot, run, compare console output (model on
  the port's `docs/porting/smoke/` `userland-e2e`). Make the port's paths
  variables and give the port one entry-point script. Must also feed stdin
  (`tst/*.0`) to the program and capture stdout and the exit status. WinUAE is
  the fallback. needs: S2.
- [ ] **E2 First hello.** Link lcc output against the port's own crt0/libc
  with the cross linker, run in the harness. Outcome: "hello" printed; this
  is also the first real ABI-interop test. needs: E1, V1.
- [ ] **E3 Test runner.** A script mirroring `src/run.sh`: compile
  `tst/X.c`, run with `tst/X.0` as stdin, diff stdout against the
  `m68k/bsd/tst/X.1bk` golden. Seed the goldens from `x86/linux/tst/*.1bk`:
  that target is also 32-bit with signed `char`, 4-byte `long long` and
  8-byte `long double`, so most outputs should match as-is. Only when a test
  differs and the cause is unclear, build that program with the port's m68k
  gcc and run it in the harness as the tiebreaker (likely candidates: the
  float tests `cf`, `cvt`, `paranoia`, whose output depends on libc `printf`
  and the FPU, and `fields`). Never use an amd64 host gcc build: `long` and
  pointers are 8 bytes there. needs: E2.
- [ ] **T1** `tst/8q`, `array`, `sort`, `incr` pass. needs: E3.
- [ ] **T2** `tst/limits`, `switch`, `wf1`, `init` pass (switch exercises
  JUMP tables or compare chains; `init` exercises data emission).
- [ ] **T3** `tst/fields`, `yacc` pass (bit-fields; `yacc` is large and a
  good stress test). `fields` also checks the accepted lcc bit-field layout.
- [ ] **T4** `tst/struct` passes (needs C1, C2); `front`, `stdarg`, `spill`
  contain `float`/`double` code and pass after C5 (see M4).

## M4: Completeness

- [ ] **C1 Block moves.** ASGNB, ARGB, `blkfetch`/`blkstore`/`blkloop`,
  `max_unaligned_load` (the 68030 allows misaligned access, but the ABI
  only guarantees 2-byte alignment). Outcome: struct copies of all
  sizes/alignments are right.
- [ ] **C2 Struct return/args (decided: match gcc, strategy §9).** Register returns for sizes 1/2/4/8
  (`d0`, `d0:d1`, lone float/double in `fp0`) and the `a1`/`a0` hidden pointer
  otherwise, per `docs/abi.md`; `wants_callb=1`. Test both directions: lcc caller
  vs gcc callee and gcc caller vs lcc callee, for every size in
  `docs/abi-probes/structret.c`. Real libc case: `inet_makeaddr`
  (`include/arpa/inet.h` in the port) returns a 4-byte `struct in_addr` in
  `d0`. Feasibility (checked in `src/dag.c`): a
  `CALL+B` node keeps the callee's function type in `syms[0]->type` (moved to
  `syms[1]` by `docall` in `gen.c`), so the caller can find the struct size
  with `freturn()` and choose register or `a1` return. Original description: `wants_callb`/`wants_argb` behaviour per
  ABI; hidden pointer plumbing in `function`. Outcome: functions
  returning and receiving structs of 1..100 bytes interoperate with the
  reference compiler (compile caller with one, callee with the other).
- [ ] **C3 Varargs.** `include/m68k/bsd/stdarg.h`; verify `tst/stdarg`
  and mixed narrow/wide variadic arguments.
- [ ] **C4 Register pressure.** Make `tst/spill` pass: exercises `spill`
  and register targeting; verify there is no live-range bug with
  call-clobbered registers.
- [ ] **C5 Floating point (68881/2 hardware).** FREG = fp0-fp7, `fmove`/
  `fadd` etc., `defconst` for F4/F8 (big-endian IEEE), conversions CVF/CVI,
  `fcmp`+`fbcc` (mind NaN/unordered), float/double return register per the
  ABI, `float.h`. `long double` is the same as `double` (8/2, strategy §9),
  so the front end emits F8 operators for it and no extra rules are needed.
  Then `tst/front`, `stdarg`, `spill`, `cvt`, `cf`, `cq` must pass;
  `paranoia` is informational, not a gate: record its verdict, and only
  chase failures that trace back to generated code (libc `printf`/`strtod`
  and FPU extended-precision effects are out of scope). needs: G-series.
- C8 (12-byte `long double`) was cut, see strategy §9 and the parking lot.
- [ ] **C6 Coverage sweep.** Cross-check grammar against `src/dagcheck.md`
  and the operator list in spec §5: every legal op/type combination has a
  rule or is intentionally expanded by the front end. Outcome: a checklist in
  this file of operators not supported. needs: C5.
- C7 (optional quality pass) moved to the parking lot.

## M5: Driver, headers, libraries

- [ ] **D2 Host file `etc/bsd.c` (one file, cross and native).** `cpp[]`,
  `include[]`, `com[]`, `as[]`, `ld[]`, `suffixes`, `option()`; model on
  `etc/linux.c`, which already defaults `LCCDIR` with `#ifndef`. Do the same
  for the assembler, linker, linker script, crt0/libc and the optional
  `elf2aout` post-link step, with defaults for the native 2.11BSD layout.
  The cross build overrides them with `-D...` (e.g. through `CFLAGS` from the
  port's build or a small wrapper in `m68k-scripts/`), so no separate
  cross host file exists. Outcome: `lcc foo.c` works on the Linux host for
  the cross target; H2 reuses the same file unchanged. needs: E1.
- [ ] **D3 Headers.** `include/m68k/bsd/`: `stdarg.h`, `float.h`, `limits.h`,
  `stddef.h` as needed; decide what to take from the target's own
  `/usr/include`. Because `long long` is 4 bytes in lcc but 8 in the port's
  ABI, make `int64_t`/`uint64_t` (the port's `stdint.h`) a compile error
  under lcc (e.g. an lcc-specific `stdint.h` that leaves them undefined, or
  an `#error` guard), and set `LLONG_MAX` etc. in `limits.h` to 32-bit
  values. Test that using `int64_t` fails loudly. `float.h`: `LDBL_*` equal
  the `DBL_*` values (`long double` is `double`). needs: C3, C5.
- [ ] **D4 Library bits.** Check that `lib/` (`assert.c`, `yynull.c`) builds
  for the target. `-b` profiling (`bbexit.c`) and `-n` null checks are
  unsupported in v1 unless they work without effort; document that in U4.
- [ ] **D5 Makefile and docs.** Add the target to `makefile` and add a
  `doc/install.html` entry. No `makefile.nt` or `custom.mk` changes.

## M6: Running lcc natively on the port

- [ ] **H1 Target inventory.** (Coordinate with the port's M17/D55.) The
  assembler and linker are decided (separate project, strategy §9). What is
  left: libc features lcc's own sources need (`stdio`, `malloc`, `strtod`,
  `qsort`, `getopt`), process limits, and whether the native linker reads the
  port's ELF `libc.a`. Outcome: a gap list.
- [ ] **H1b Assembler subset spec.** Out of lcc's scope (separate agent
  writes the native GNU-compatible `as`/`ld` from the PIC32 tools). lcc's
  deliverable: a list of the directives, mnemonics and addressing modes
  `m68k.md` emits, to hand over as the assembler's acceptance test. Two
  handovers: (1) now, the A3 subset (`docs/abi.md`,
  `docs/abi-probes/asm-syntax.s`) so that work can start; (2) final, after
  U2, generated from the golden `.sbk` files. Between the two, keep
  `m68k.md` inside the A3 subset or note additions in `docs/abi.md`.
  needs: A3.
- [ ] **H2 Cross-build lcc with m68k gcc** (`rcc`, `cpp`, `lcc`, `liblcc`)
  for the port, using `HOSTFILE=etc/bsd.c` from D2 with its native
  defaults (no second host file). needs: D2, H1, native `as`/`ld`
  available.
- [ ] **H3 Run on target.** Install, compile and run `tst/` natively and
  compare with cross results.
- H4 (optional self-compile stress test) moved to the parking lot.
- [ ] **H5 Performance and memory sanity** on real hardware.

## M7: Upstream preparation

- U1 moved to M0 (ask now). If upstream has not replied by U2, keep U3 to
  the style and cleanliness rules and skip upstream-specific packaging.
- [ ] **U2 Golden outputs.** Generate `m68k/bsd/tst/*.{1bk,2bk,sbk}` as
  the other targets provide (see `x86/linux/tst/`).
- [ ] **U3 Clean up.** Consistent style with sibling `.md` files, no dead
  scaffolding, a single clean commit series, license/headers per
  `CPYRIGHT`, no changes to shared files beyond binding, makefile and docs.
- [ ] **U4 Port notes.** Short document (could live in
  `doc/`): supported CPUs, ABI summary, known limitations (4-byte
  `long long` and 8-byte `long double` vs gcc's 8 and 12, bit-field layout
  differences, `-b`/`-n` unsupported), install steps.

## Parking lot (not in v1)

- C7 quality pass: cheaper encodings (`moveq`, `addq`, `lea`, `clr`, `tst`,
  `dbra`), better address-register use (strategy §4.4, approach B). Only
  after all tests pass; measure each change with a code-size comparison.
- H4 self-compile stress test: compile lcc with `rcc -target=m68k/bsd`, run
  the result, check identical output (`make triple` style). A good backend
  bug finder.
- 12-byte `long double` matching gcc (was C8): metric 12/2, F12 `%term`s
  via `ops x=12` (`etc/ops.c`), F12 in the shared `src/dagcheck.md`,
  `defconst` converting the host's `long double` to the 68881 extended
  format (or printing it for `.extend`), `fmove.x` rules, `float.h`, and
  interop tests passing `long double` both ways. Then drop the limitation
  from U4.

- Stabs/debug info (`stabinit`, `stabline`, `stabsym`, ...) in the target's
  debug format.
- 68040/060 support (FPU instruction subset differences, emulated
  instructions) via flags or a second binding.
- 68020+ bit-field instructions (`bfextu`/`bfins`) for bit-field access.
- PIC / shared libraries.
- 8-byte `long long` matching gcc (`d0:d1`): I8/U8 rules on d-register
  pairs, 64-bit multiply/divide/shift helpers (no GPL code, port D60), and a
  front-end fix so 64-bit constants survive on a 32-bit host (`Value.i` is a
  host `long`, `src/c.h`). Then drop the `int64_t` guard from D3.
- Windows makefile (`makefile.nt`) support.
- Peephole optimisation or register-class improvements beyond C7.
