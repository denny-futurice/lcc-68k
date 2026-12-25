# lcc Motorola 68k backend: strategy

Audience: the author, writing the backend by hand for upstreaming.
Companion: `docs/tasks.md` (backlog). Reference: `docs/interface4.pdf`
(the lcc interface spec, cited below as "spec §N").

This document is about *how to think about and sequence the work*. It
deliberately contains no backend code. Where a decision is yours to make, it
is listed with the trade-offs and a suggested default so you can overrule it.

## 1. Goals and non-goals

Goals

1. `rcc -target=m68k/bsd` emits correct assembly for a 68k Unix target.
2. Developed and tested on Linux/amd64 as a cross-compiler.
3. Then hosted natively on the 2.11BSD-derived 68k port: lcc cross-built
   with gcc, running natively for userland development (the `triple`
   self-compile is an optional stress test, M6).
4. Upstream-quality: follows the conventions of the existing backends
   (`src/mips.md`, `src/sparc.md`, `src/x86.md`), has golden test output
   under `m68k/bsd/tst/`, and touches shared files minimally.

Non-goals for v1 (explicitly parked, see backlog)

- Soft floating point and FPU-less CPUs (68030 + 68881/2 is mandatory, §9).
- 68020+ bit-field instructions (`bfextu` etc.) and 68040/060 tuning; the
  rest of the 68020+ integer set *is* used (§9).
- `-g` debug info (stabs), `-b` profiling output beyond what comes for free.
- Optimisation beyond what the lburg cost model gives you.

## 2. What the spec says a backend is

A target is one `Interface` record (spec §2) plus the lburg grammar that
drives instruction selection. In the existing ports both live in a single
`src/<target>.md` file ("md" = machine description, *not* Markdown). It is
processed by `lburg/` into `<target>.c` at build time (see the `$Balpha.c:`
rules in `makefile`). The file has the usual lburg shape:

```
%{ C prologue: register masks, prototypes, static state %}
%start stmt
%term ...      operator numbers (copy verbatim from a sibling .md)
%%
nonterminal: tree-pattern   "assembler template"   cost
...
%%
C epilogue: the interface functions + the Interface initialiser
```

The pieces you must supply, grouped by who calls them:

| Group | Items | Spec |
|---|---|---|
| Type metrics | size/align/"outofline" for char..pointer, struct | §2 |
| Interface flags | `little_endian`, `mulops_calls`, `wants_callb`, `wants_argb`, `left_to_right`, `wants_dag`, `unsigned_char` | §6 |
| Init / fini | `progbeg`, `progend` | §7 |
| Symbols | `defsymbol`, `address`, `local`, `global`, `export`, `import` | §3, §8 |
| Data | `segment`, `space`, `defconst`, `defaddress`, `defstring` | §8, §9 |
| Code | `function`, `gen` (shared, from `gen.c`), `emit`, `blockbeg/end` | §10 |
| Selector hooks (`Xinterface`) | `rmap`, `_label/_rule/_nts/...` (generated), `emit2`, `doarg`, `target`, `clobber`, `blkfetch/blkstore/blkloop`, `max_unaligned_load` | `src/config.h` |
| Debug (optional) | `stabblock`, `stabinit`, `stabline`, `stabsym`, ... | §2 |
| Binding | one line in `src/bind.c` | §11 |

Read spec §5 (dag operators) before anything else: the operator set is the
"instruction set" your grammar has to cover. `src/dagcheck.md` is a handy
executable statement of which operator/type combinations the front end may
emit; `-target=symbolic` shows you the actual dags for any C input.

## 3. Reference backends: what to copy ideas from

| Need | Closest sibling | Why |
|---|---|---|
| Big-endian, 32-bit, stack frame, struct handling | `sparc.md`, `mips.md` | Same endianness/word size; shows small-parameter-in-big-endian-word handling in `function` |
| Two-address instructions (`op src,dst` destroys dst) | `x86.md` | The `"?mov %c,%0\nadd ..."` idiom with `?` cost prefix and `target`/`clobber` hooks |
| Stack-pushed args, `ARG` nodes, `doarg`, `argoffset` | `x86.md` | 68k Unix ABIs are stack-based like x86 |
| Memory-operand/addressing-mode nonterminals (`addr`, `mem`, `rc`...) | `x86.md` | 68k has rich EAs; same grammar technique |
| Register pairs for 8-byte values | `sparc.md` (double = reg pair, `mkwildcard`) | Needed if you ever model doubles in data-register pairs |
| Driver config for a Unix target | `etc/linux.c`, `etc/solaris.c` | Template for the `etc/` host file |

Strategy: read these *side by side with the spec*, not top to bottom. Pick
one construct (e.g. "how is a local `int` stored?") and trace it in all
three. That comparison teaches you which parts are target-specific and which
are boilerplate.

## 4. The decisions that shape everything (decide before coding)

Note: all of section 4 is now settled for this project (68030 + FPU,
hardware floats, gcc ABI, A/D approach, GNU syntax, `long long` 4 bytes);
see the decision log in section 9 and `docs/abi.md`. The
text below is kept as rationale; where it says "suggested" or asks a
question, §9 has the answer.

These are cheap to decide now and very expensive to change after the grammar
exists. Each should become a short note appended to this file (§9, decision
log).

### 4.1 Which CPU baseline?

68000/68010 vs 68020+ (and 68030/040/060).

- 68000: no 32-bit `mul`/`div`/`rem` instructions (only 16x16->32, 32/16->16:16),
  words/longs must be 2-byte aligned, no scaled indexing, no `extb.l`
  (use `ext.w`+`ext.l`), no `link.l`.
- 68020+: `muls.l`, `divs.l`, `extb.l`, scaled index, unaligned OK.

Effect on lcc: this chooses `mulops_calls` (spec §6: 1 means MUL/DIV/MOD
become library calls and the front end unnests them), alignment values in the
metrics, and `max_unaligned_load` (`src/config.h`, used by the block-copy
helpers). Original suggested default (superseded: project targets 68030, see section 9): **68000 semantics** (`mulops_calls=1`,
align 2) first. It is the lowest common denominator, and you can relax it
with a flag later. But first find out what CPU your 2.11BSD port actually
runs on and whether it needs to run on 68000-class hardware.

### 4.2 Which ABI? (the question you asked)

lcc does not hard-wire an ABI; *you* implement one in `function()`, `doarg`,
`target`, the `CALL`/`RET`/`ARG` rules, `rmap`, and the metrics. To
interoperate with the existing libc and your port's other binaries you must
match the platform ABI exactly. Don't guess it; extract it from the compiler
that built your port (see task A1). The ABI checklist:

1. Register roles
   - Scratch (caller-saved) vs preserved (callee-saved) among d0-d7, a0-a6.
   - Which register is the frame pointer (usually a6) and the stack pointer (a7).
   - Which registers are reserved (e.g. a5 as GOT/static base is not
     applicable to your non-PIC port, but check).
   These become `INTTMP/INTVAR`-style masks and the `tmask/vmask` setup in `progbeg`.
2. Argument passing: all on the stack? order (right-to-left means
   `left_to_right=0`)? stack alignment? Does the *caller* pop?
   `char`/`short` arguments widened to `int` on the stack? In a big-endian
   word a narrow parameter lives at offset +3 (char) / +2 (short) from the
   slot start: the callee must adjust for this. See how `function` in
   `mips.md`/`sparc.md` copies `caller[]` to `callee[]` symbols.
3. Return values
   - `int`/`long`/small types: d0 (almost certain).
   - Pointers: d0, a0, or both? (Common 68k trap: Linux/SysV vs older BSD/Sun differ.)
   - `float`/`double`: d0 / d0:d1, fp0, or memory? Depends on §4.3.
   - Structures: hidden pointer (`wants_callb=1`, spec §6) vs pcc-style
     "return pointer to a static buffer" vs registers for small structs.
     **This one decides whether lcc code can call/be called by libc routines
     that return structs** (`div`, `ldiv`, `localtime` is pointer-only). If your libc
     has few of these, the cheap spec-conforming option is fine.
4. Structure arguments: copied on the stack (`wants_argb=1`) vs passed by
   hidden pointer (`wants_argb=0`, front end does it, but then you cannot
   mimic the platform convention; see spec §6).
5. Varargs: `va_list` representation and the `<stdarg.h>` you must supply under
   `include/m68k/bsd/`. With a pure stack ABI `va_list` is a `char *`
   and `va_arg` is pointer bumping (mind alignment and big-endian narrow
   types, which are promoted anyway).
6. Frame layout: `link a6,#-n`/`unlk` or frameless sp-relative? Where are
   callee-saved registers stashed (`movem.l` mask order/predecrement quirk)?
   Positive offsets for params, negative for locals (`offset`, `maxoffset`,
   `argoffset`, `maxargoffset`, `framesize` in `src/config.h`).
7. Data alignment and layout (feeds the metrics table): `short` 2/2,
   `int`/`long`/pointer 4/**2 on a 68000 ABI** (gcc and pcc align 32-bit
   objects to 2 on classic 68k, *not* 4: verify with `sizeof`/`offsetof`
   probes), `double` 8/2 or 8/4? Struct alignment (spec says the struct
   metric `0,1,0` means align from members; some ABIs enforce min 2).
   `char` signed? (`unsigned_char`). Bit-field order is derived from
   `little_endian`.
8. Symbol naming (decided: no leading underscore, `.L` locals; §9): leading
   underscore on C symbols, local label prefix (`L` vs `.L`), what `defsymbol`
   must emit for statics (`L<n>` temporaries) and string literals.
9. Calling unprototyped/variadic functions: float promotes to double in the
   front end; make sure your ABI has no "number of args in a register"
   convention (some do for variadic).
10. Floating-point ABI: see §4.3.
11. System interface, relevant for tests only: how `main` is started (crt0),
    stack alignment on entry, how `exit`/syscalls work.

The deliverable of this step is a single table (`docs/abi.md`, task A2) that you
can read back while writing every rule. Treat it as the spec your tests
check.

### 4.3 Floating point

lcc's register allocator has two register *sets*: `IREG` and `FREG`
(`enum { IREG=0, FREG=1 }` in `src/config.h`). Options:

1. **Defer floats** in v1: no float rules in the grammar. The compiler will
   report "no rule" on float code, which is fine for bring-up but fails
   `tst/cvt`, `cf`, `paranoia` and the stdlib. Good for milestones 1-3.
2. **68881/68882/040+ FPU** (`fp0-fp7` as `FREG`): straightforward, closest
   to the other backends. Only valid if your port has an FPU.
3. **Soft float** (probably what a 2.11BSD-on-68000 port needs): lcc has no
   built-in soft-float. Model values as data-register pairs (cf. sparc
   doubles) or keep float temporaries in memory and implement every
   float operator as a rule that emits a `jsr` to a libgcc-style routine
   (`__adddf3`, `__floatsidf`, ...). Also need compile-time constant
   emission (`defconst` for F4/F8 big-endian IEEE) and the library itself.

Suggested path: option 1 for the first milestones, then pick 2 or 3
based on the real hardware. Record the choice.

### 4.4 The A/D register split

The 68k has data registers (d0-d7) and address registers (a0-a7); address
registers cannot be used for byte/word operations or as many sources/targets
of ALU ops, and `a7` is the stack pointer. lcc only knows `IREG` and `FREG`,
and a single register class with no per-operand constraints other than what
your *grammar* expresses. Options:

- **A. One unified IREG set of d-regs, pointers live in d-regs too.**
  Simple; address arithmetic must move to an a-reg for each indirection
  (`move.l d0,a0 ; move.l (a0),d1`). Poor code, but easy. Plausible for v1.
- **B. IREG = d-regs; address regs (a0-a1 scratch) used only as
  internal temporaries via `emit2`/`clobber`.** Intermediate quality; the
  allocator never sees them but your rules may use them as scratch.
  Needs the `clobber` hook.
- **C. Use the second set for address regs** (spend `FREG` on a-regs, and
  rule out hardware FP or give FP its own handling). Best code for
  pointers, but violates lcc's set naming, and floats need a plan from §4.3.
- **D. Extend `enum {IREG, FREG}` with a third set.** Touches shared
  front-end/`gen.c` code: invasive, harder to upstream.

Suggested: A first for correctness, with B refinements. Revisit C only
when tests pass. Look at how `x86.md` handles its restricted byte regs
(`mkreg`/`mkwildcard` sub-register views) for hints on constrained classes.

### 4.5 Assembly dialect and tooling on both sides

You emit *text*; the assembler on each side must accept it.

- Dialect (decided, §9): GNU m68k syntax as gcc emits it (`move.l
  %d2,-(%sp)`, `%`-prefixed registers). GNU `as` accepts both this and MIT
  (`movel d0,sp@-`) syntax; the native assembler will be written to accept
  the GNU form. Wrong choice here is a pure template rewrite, but do it once.
- Object/link format on the target (a.out?), section directives
  (`.text/.data/.bss`, or `.section`), `.globl`, `.comm`, `.align`/`.even`.
  This only affects `segment`, `global`, `export`, `import`, `space`,
  `defconst`, `defstring`, `defaddress`, `local`.
- Local branch/label syntax and `.set`/`.equ`.

### 4.6 Struct/call conventions summary table (filled from A2)

| Question | Choice | Evidence |
|---|---|---|
| `wants_callb` | 1 (hidden pointer in `a1`; register cases by hand, C2) | `docs/abi.md` struct returns |
| `wants_argb` | 1 (structs copied onto the stack) | `docs/abi.md` calling convention |
| `left_to_right` | 0 (pushed right to left) | probes |
| `mulops_calls` | 0 (`muls.l`/`divs.l`/`divsl.l`) | 68030 decision |
| `little_endian` | 0 (68k is big-endian) | architecture |
| `unsigned_char` | 0 (`char` is signed) | `extb.l` in probes |
| type metrics | 2-byte alignment for everything wider than `char`; `long double` 8/2 = `double` (v1, §9); `long long` 4/2 (v1, §9) | `docs/abi.md` type metrics |

## 5. Environment on this machine (checked)

- Host build works: `mkdir -p /tmp/lccb && make BUILDDIR=/tmp/lccb HOSTFILE=etc/linux.c CFLAGS="-g -w -std=gnu89" lcc rcc cpp lburg bprint`
  builds on amd64 (the makefile does not create `BUILDDIR`). `rcc -target=symbolic`
  and `-target=mips/irix` produce output. Depending on file timestamps make
  may regenerate `lburg/gram.c` from `gram.y` and dirty the tree; if
  `git status` shows it, restore it with `git checkout lburg/gram.c`.
- `m68k-linux-gnu-{gcc,as,ld,objdump,...}` are installed: usable as a
  reference compiler (ABI probing with `-S`), assembler, linker, disassembler.
  The `-S` output of that gcc is also a convenient "what would a good compiler
  do" comparison, but it is the Linux ABI, not necessarily yours.
- `qemu-system-m68k` is installed; tests run in the port's harness (§9),
  so user-mode `qemu-m68k` is not needed.
- `.gitignore` (untracked) contains `docs/` and `m68k-scripts/`; local
  tooling (`.clangd`, `.clang-format`, `compile_commands.json`) is in
  `.git/info/exclude`. None of it shows in `git status` or gets committed.
- Local scripts: `m68k-scripts/c2s.sh` (`.c` -> assembly/disassembly) and
  `m68k-scripts/gen-ccdb.sh` (clangd database); see `docs/style.md`.

## 6. Phased plan

Each milestone has an exit criterion you can verify. Items map to
`docs/tasks.md` IDs.

### M0: Orientation and baselines (learning-heavy, no 68k code)

Exit: you can explain a dag, an lburg rule and the life of one function
through `gen`, and you have the ABI document.

- Run `rcc -target=symbolic` on small inputs; read the dags.
- Read spec §§1-11 once through, then §5, §10 again.
- Read `lburg/lburg.1` (there is no lburg material in `doc/`) and the
  lburg paper's rule/cost model (Fraser, Hanson, Proebsting, "Engineering a
  Simple, Efficient Code Generator Generator", 1992).
- Trace one trivial function in `mips.md` and `x86.md` side by side.
- ABI discovery (A1) and decisions (A2, §4).

### M1: Skeleton that compiles and emits nothing useful

Exit: `rcc -target=m68k/bsd` is a valid target; `make rcc` builds; an empty
translation unit and `int x;` compile and produce plausible data directives.

Mechanical wiring first: new `src/m68k.md` (type metrics, flags,
copy the `%term` block), a line in `src/bind.c`, the build rules in
`makefile` (`RCCOBJS`, `$Bm68k.o`, `$Bm68k.c:` lburg rule, the `clobber`
list). Data-side interface functions (`segment`, `global`, `defconst`,
`defaddress`, `defstring`, `space`, `export`, `import`, `local`, `defsymbol`)
are the easiest and give instant feedback by eye.

### M2: Integer "hello": straight-line code

Exit: `int f(int a,int b){return a+b;}` and friends compile correctly; assembled
with the cross assembler, disassembly matches intent.

Registers (`progbeg`, `rmap`, `tmask/vmask`), then the *minimum grammar* (the
lburg "cover" must exist for every operator reaching it): CNST, ADDR*, INDIR,
ASGN, ADD/SUB/NEG/BCOM/BAND/BOR/BXOR, comparisons + JUMP/LABEL, CALL/RET/ARG,
conversions CVI/CVU/CVP. `function()` prologue/epilogue, `doarg`, `target`,
`clobber`. Expect the lburg-generated `_label` to abort with "Bad terminal"
or the matcher to report no cover: treat these as a to-do list of missing rules.

Drive it with `m68k-scripts/c2s.sh` (cpp + rcc + as + objdump). The
`lcc` driver is not configured for this target until M5.

### M3: Make it executable and testable

Exit: lcc-compiled C runs in the qemu-virtio harness and prints correct output.

Decided: execute in the existing harness (section 9, `-cpu m68030`). Open
details (E1): how binaries get into the image, how stdin (`tst/*.0`) is fed
and how stdout/exit status come back. Build the program on the host with
`rcc` + the cross `as`/`ld` against the port's crt0/libc, so every run is also
an ABI-interop test against gcc-built code. Keep compile-only golden tests
(`.sbk`) as a cheap regression layer; `src/run.sh` shows the existing
conventions (golden `.1bk` output, `.2bk` diagnostics, `.sbk` assembly).
Expected stdout is seeded from `x86/linux/tst/*.1bk` (also 32-bit, signed
`char`, same `long long`/`long double` sizes); the port's gcc built in the
harness is only the tiebreaker for tests whose output differs (E3).

Then bring up `tst/*.c` in this order (rough growing difficulty):
`8q`, `array`, `sort`, `incr`, `limits`, `switch`, `wf1`, `init`, `fields`,
`yacc`, `struct`, then with floats (C5): `front`, `stdarg`, `spill`,
`cf`/`cq`/`cvt`, and `paranoia` last as an informational run, not a gate
(§9 scope cuts). `front`, `stdarg` and `spill` contain
`float`/`double` code. The `tst/*.0` files are stdin inputs; the `.1bk`/
`.2bk`/`.sbk` golden files live in `<target>/<os>/tst/` (see `x86/linux/tst/`).

### M4: Completeness

Exit: all `tst/` programs pass; the grammar has no missing operator
combinations (`dagcheck`-style sweep); blocks (`ASGNB`, `ARGB`, `blk*`
helpers), bit-fields, switch tables (`JUMP` through label tables or compare
chains), `stdarg`, struct return, `long long` as 4 bytes (§9; the port's ABI uses
8, so lcc's headers make `int64_t` an error).
Add floating point per §4.3. Run lcc over larger programs.

### M5: Driver, headers, libraries

Exit: `lcc foo.c` works end to end on the host for the cross target.

- `etc/bsd.c`: arrays `cpp[]`, `include[]`, `com[]`, `as[]`, `ld[]` (see
  `etc/linux.c`), `-target=m68k/bsd` in `com[]`. One host file serves both
  builds (§9 scope cuts): tool and library paths are macros with
  `#ifndef` defaults for the native 2.11BSD layout, like `LCCDIR` in
  `etc/linux.c`; the cross build passes `-D` overrides naming the
  `m68k-linux-gnu-` tools, the port's linker script, crt0/libc and
  `elf2aout`.
- `include/m68k/bsd/`: at least `stdarg.h`, `float.h`, `limits.h`, plus
  whichever libc headers cannot come from the target's `/usr/include`.
- `lib/`: `assert.c`, `yynull.c` must build; `-b` profiling (`bbexit.c`)
  and `-n` are unsupported in v1 unless they work without effort.
- `makefile`: add the target to the clean list, and a `doc/install.html`
  mention.

### M6: Running lcc natively on the 2.11BSD port

Exit: `lcc` (driver, `cpp`, `rcc`) runs on the port and compiles userland
programs to working binaries there.

The port has no compiler, so lcc cannot be bootstrapped natively. Instead
**build lcc's own sources with the modern m68k gcc cross compiler** (lcc is
ANSI C, so that is easy), install into `LCCDIR` on the port and use it
from there. The self-compile (`make triple` style, lcc built by
`rcc -target=m68k/bsd`) becomes an optional backend stress test, not a
requirement.

The real dependency is the rest of the toolchain, since lcc only emits
assembly: the port needs an **assembler and linker** (decided, §9: a
separate GNU-syntax-compatible `as`/`ld` derived from the RetroBSD PIC32
tools; lcc hands over the emitted subset, H1b), `crt0`, libc and headers.
Inventory the libc features lcc's sources need (`stdio`, `malloc`,
`strtod`, `qsort`, `getopt`) in H1. Build with the same `etc/bsd.c` host
file (`HOSTFILE`) as M5, using its native defaults (H2).

### M7: Upstream polish

- Conform to the existing files' conventions (tabs/spaces, comment style,
  `%term` ordering); minimal edits to shared files (`bind.c`, `makefile`,
  `doc/`).
- Golden outputs in `m68k/bsd/tst/` generated from the final compiler.
- Document install steps for the target.
- Ask upstream whether it wants a new target at all early (task U1, moved
  to M0). Upstream is dormant: the last source change is from 2014 and the
  only PR merged since 2021 is a README blurb. Without a reply, the port's
  submodule is the real home and this milestone shrinks to style and
  cleanliness (§9 scope cuts).

## 7. Debugging and learning toolbox

- `rcc -target=symbolic < x.i`: the dags the front end hands you.
- `lburg -T` (adds tracing to the generated matcher) and the generated `.c`
  to see which rule covered which node.
- `m68k-linux-gnu-gcc -S -O0` on the same source as an ABI/idiom oracle;
  `m68k-linux-gnu-objdump -d` to verify encoding/assembler acceptance.
- The `-d` and `-b` flags parsed by `parseflags` in `src/gen.c` (`dflag`,
  `bflag`) set globals backends may use for debug dumps; `src/main.c`
  parses the `-little_endian=`, `-wants_callb=`, `-wants_argb=`,
  `-left_to_right=`, `-wants_dag=` overrides, which let you flip interface
  flags from the command line (via `-Wf-...`) without rebuilding while you
  experiment. `-mulops_calls=` is parsed too but is broken upstream
  (`src/main.c` compares 18 characters of a 14-character prefix, so it never
  matches); a candidate for a separate small upstream fix.
- Tiny inputs first. One C feature per file; commit each working
  language construct with its golden `.s`.
- Differential testing: compile each `tst/*.c` with host gcc and with
  rcc+68k, compare stdout.
- Keep a "no-rule" log: every `lburg`/`gen` failure message becomes a
  backlog line.

## 8. Risks

| Risk | Mitigation |
|---|---|
| ABI mismatch discovered late | A1/A2 up front; first cross-calls into target libc in M3 |
| A/D register split makes codegen poor or convoluted | Start with option A in §4.4; isolate in `rmap`/`target` so it's changeable |
| QEMU's 68030 model is inaccurate (MMU; no bus/address errors, FPU exceptions, `fsave`) | Irrelevant to user code so far; WinUAE harness and real hardware as fallback |
| Native `as`/`ld` (separate project) lags or diverges from GNU `as` | Hand over the emitted subset early (H1b); keep GNU binutils as the oracle |
| Submodule consumers break on repo-local assumptions | Out-of-tree builds, relative paths only, one entry script |
| Target `as` dialect differs from GNU as, so cross tests pass but native fail | Pick one syntax verified on *both* assemblers in A3 |
| Native lcc needs libc features the port lacks | Inventory early (H1), shim in `etc/` host file |
| 2-byte ABI alignment of 32-bit types | Metrics from `docs/abi.md`; tests with odd-offset struct members |
| `long long` is 4 bytes in lcc but 8 in gcc (§9) | lcc headers make `int64_t` a compile error; documented in U4; 8-byte support parked |
| `long double` is 8 bytes in lcc but 12 in gcc (§9) | Silent only across lcc/gcc boundaries with `long double` in a signature or struct; the port's libc has none; documented in U4; 12-byte support parked |
| Upstream doesn't take the port (dormant since 2014) | Ask now (U1, M0); the port's submodule is the fallback home |
| Host 64-bit amd64 pitfalls | rcc builds there already; keep target `int/long/pointer = 4` and use host-independent constant handling (`Value` unions) |

## 9. Decision log

- **CPU: 68030 + mandatory FPU (68881/68882).** The 68020+ integer set is
  allowed (`muls.l`/`mulu.l`, `divs.l`/`divu.l`, `extb.l`, scaled indexing,
  `link.l`; misaligned access works but is slower), so `mulops_calls=0`.
  Floats use hardware `fp0-fp7` as the `FREG` set (section 4.3, option 2);
  soft-float and float deferral are dropped. 68040/060-only behaviour is out
  of scope.
- **Target name: `m68k/bsd`.**
- **ABI source of truth: the gcc cross compiler that built the port**
  (Debian `m68k-linux-gnu-gcc` 16.2.0 with the flags below; recorded and
  probed in A1/A2, results in `docs/abi.md`).
- **No native compiler on the port; no kernel rebuild.** lcc is for native
  userland development on real hardware. See revised M6.
- **Test execution: the port's QEMU harness** (verified by reading the port's
  `CLAUDE.md` and `docs/porting/`): `qemu-system-m68k -M virt -cpu m68030`,
  virtio disk, console driven through a FIFO (`userland-e2e` smoke test).
  Programs reach the guest by being installed in the root image
  (`rootfs.manifest` + `tools/fsutil`), so the lcc test loop must produce a
  finished user binary (see "Port facts"). QEMU lacks bus/address errors, FPU
  exceptions, `fsave` and the PMMU (port D25); the port's headless WinUAE
  `uae-*` tests cover those, which do not affect compiler output. WinUAE
  stays the heavier fallback.
- **Port facts (from the port's docs):**
  - The port is RetroBSD-derived: 2.11BSD for small no-MMU machines, one fixed
    user region (`USER_DATA_START`..`USER_DATA_END`), whole-process swapping,
    user programs are **OMAGIC a.out, machine ID 0, no symbols** (D39).
  - Userland build: Debian `m68k-linux-gnu-gcc` 16.2.0 with
    `-mcpu=68030 -m68881 -std=gnu99 -ffreestanding -fno-pic -fno-pie
    -fno-stack-protector -fomit-frame-pointer -Os -nostdinc -U__linux__`;
    link `ld -m m68kelf --nmagic -Tsrc/elf32-m68k.lds src/crt0.o ... -lc`, then
    `tools/elf2aout` makes the a.out (text, data, bss contiguous in that
    order). The lcc pipeline to match is: `rcc` -> GNU `as` -> `ld` with the
    same script/crt0/libc -> `elf2aout`.
  - ABI = GCC's default m68k-linux ABI: no `-malign-int` (2-byte alignment for
    `int`/`long`/pointers/floats, D17); no struct-return flags in the build
    (so the register/`a1` rules in `docs/abi.md`);
    pointers returned in `a0` (and copied to `d0` by libc asm, D42);
    `long double` is the 96-bit 68881 extended type (D16); `-std=gnu99`
    implies `-fexcess-precision=fast`, so doubles can stay at extended
    precision in FP registers (D44). Syscalls: `trap #0`, number in `d0`, args
    on the stack (D23, D42). Process entry: `sp` at `argc` (D30). `jmp_buf`
    saves `d2-d7`, `a2-a6`, `sp`, `fp2-fp7` (D42: the callee-saved set).
  - Symbols have no leading underscore (ELF + GNU as): confirmed with `nm`
    on the port's `libc.a`.
  - The port's own libc assembly is **GNU syntax**: `%`-prefixed registers,
    `moveq #N,%d0`, `jcs`, `.if/.else`, `.type/.size/.weak/.even`, run through
    `gcc -x assembler-with-cpp`.
  - Native tools are out of scope in the port until its **M17 (D55)**, which
    evaluates vbcc vs PCC, and lists "native assembler and linker producing
    a.out executables" and `ar`/`ranlib` as tasks. Its existing `src/cmd/as`
    (2.9k lines, "syntax compatible with GCC output") and `src/cmd/ld`
    (1.5k lines, writes OMAGIC) are **MIPS32-only** single-file programs.
    lcc enters as an M17 candidate: check `CPYRIGHT` against the port's
    licence needs and record an entry in the port's
    `docs/porting/03-decisions.md` when adopting it (it is not revived
    automatically, D55).
  - Port conventions that apply to the submodule integration: small focused
    commits, no GPL code (D60), numbered decision records.
- **Reference gcc flags (owner-supplied; matches the port's `target.mk`):**
  `-mcpu=68030 -m68881 -ffreestanding -fno-pic -fno-pie -fno-stack-protector -fomit-frame-pointer`.
  So: non-PIC, no stack protector, and gcc itself uses no frame pointer
  (lcc may still use `link`/`a6` as long as the call convention is
  respected: only the ABI is a contract, not the frame shape).
- **Struct returns: match gcc (more compatible).** lcc-built code returns
  1/2/4/8-byte structs in `d0`/`d0:d1` (lone float/double in `fp0`) and
  all others through the hidden `a1` pointer, per `docs/abi.md`, so
  lcc and gcc code can call each other in both directions. Implementation
  consequence: `wants_callb=1`, with the register cases handled in the
  backend's `function()` epilogue and `CALL+B` handling (task C2). This is
  the hardest ABI item; keep it behind its own test file.
- **`long double`: 8 bytes, 2-byte aligned, same as `double` (v1).**
  Revised by the scope cuts below; the 12-byte 68881 extended type that gcc
  uses is parked. This is what every upstream backend does
  (`x86linux.md`, `x86.md`, `mips.md`, `sparc.md`, `alpha.md`) and is
  valid C89. The front end then emits F8 operators for `long double`, so
  no extra rules are needed. Old plan, kept for the parked work: a 12-byte
  type needs F12 operators (`sizeop(n) = n<<10`, `ops x=12` in
  `etc/ops.c`), F12 in the shared `src/dagcheck.md` (which lists only
  F4/F8/F16), and a `defconst` that converts the host's x87 layout to the
  68881 extended format. Consequence: a silent ABI mismatch with
  gcc-built code that passes or returns `long double`; the port's headers
  and libc use none (only gcc's soft-float runtime sources mention it).
  Document it in U4.
- **Packaging: lcc will be a git submodule of the 2.11BSD port repo.**
  Therefore: keep all changes self-contained under this tree, build
  out-of-tree (`BUILDDIR`), no absolute paths, no dependence on untracked
  files, and ship a single entry-point script for the port's test workflow.
- **Probe result (A1 seed, `m68k-linux-gnu-gcc` with the flags above):**
  - `int`/`long`/pointer/`float` args on the stack; `float` takes 4 bytes,
    `double` 8, 4-byte slots otherwise; caller pops (`lea (n,%sp),%sp`).
  - Scratch: `d0-d1`, `a0-a1`, `fp0-fp1`; callee-saved: the rest
    (`d2-d7`, `a2-a6`, `fp2-fp7`), verified in A2.
  - Pointers return in `a0` and `d0` (callee sets both, callers read `a0`);
    `int` in `d0`; `double`/`float` in
    `fp0` (via the `-m68881` ABI); structs of size 1/2/4/8 in `d0`/`d0:d1` (or `fp0` for a lone
    float/double), all others by hidden pointer in **`a1`** with the address
    returned in `a0`. Full tables in `docs/abi.md`; the port's flags add no
    struct-return options.
  - `struct {char c; int i;}` has `sizeof` 6 and `i` at offset 2, i.e.
    32-bit types are only **2-byte aligned** in the ABI (struct metric must
    follow this; do not use 4).
  - `char` is signed; `extb.l` used (68020+).
  These probes were run with the port's own cross gcc and flags (A1).

- **A/D registers:** approach A first (IREG = data registers only,
  pointers live in d-regs; `d0`/`d1` temps, `d2`-`d7` callee-saved
  allocatable; `a0`/`a1` fixed scratch inside rules), then approach B
  (address regs as rule-internal temporaries via `clobber`) once the tests
  pass; B is part of the C7 quality pass, parked after v1 (scope cuts).
  Keep it isolated in `rmap`/register naming. Option D (third
  register set) rejected as too invasive to upstream; option C is moot
  since `FREG` is `fp0`-`fp7`.

- **Native assembler/linker:** not part of lcc and not upstreamed. The user
  will have a separate agent write a GNU-syntax-compatible m68k assembler
  and linker as drop-in replacements for GNU `as`/`ld`, using the RetroBSD
  PIC32 tools (`src/cmd/as`, `src/cmd/ld`) as the template. Consequences for
  lcc: (1) the contract is "whatever `m68k-linux-gnu-as` accepts" for the
  subset lcc emits, so keep emitted assembly within the subset verified in
  `docs/abi.md` (A3) and document it as the assembler's spec; (2) cross
  testing keeps using GNU binutils as the oracle, native tools are verified
  against it (assemble the same `.s`, compare objects/executables);
  (3) lcc's driver config (`etc/bsd.c`) only needs the tool names/paths;
  (4) the port's no-GPL rule (D60) applies to that work; the tools must not
  copy binutils code; (5) the tools' object format (ELF vs a.out) is their
  call but must be what the native linker and libc agree on.

- **Driver and `elf2aout`:** for cross testing the driver may use the port's
  `elf2aout` and `elf32-m68k.lds` through configurable paths (`-D`
  overrides of the macros in `etc/bsd.c`, M5/D2, never hard-coded
  absolute). Later, if the native
  assembler/linker emit OMAGIC a.out directly, the `elf2aout` step and the
  linker script drop out of the native flow; keep the driver's
  post-link step and script path optional so this is a config change, not a
  code change.

- **Native memory budget:** real boards have 16 MB RAM; the user window is
  currently 256 KB, which will be tight for `rcc`/`cpp`. Virtual memory and
  a dynamic user-space size are under development in the port, so this is
  not expected to block release. Consequence: do not redesign lcc for the
  256 KB limit; just measure `rcc`/`cpp` size and peak heap in H5 and report
  it to the port. lcc's arena allocator will use whatever `malloc` gives it.

- **Upstream code standard:** followed in full (lcc's existing C89 style, tabs
  and conventions, derived from the sources and confirmed with maintainers in
  U1). Enforced locally with a clangd/clang-format config (task S0), kept
  out of the submission.

- **`long long`: 4 bytes in v1 (lcc's convention), 8 bytes parked.** gcc
  and the port's ABI use 8 bytes (`d0:d1`), so the mismatch must be loud,
  not silent: lcc's own headers (`include/m68k/bsd/`, task D3) must not
  define `int64_t`/`uint64_t` as `long long` and should make their use a
  compile error, and the port notes (U4) document the difference. The
  `long long` metric is 4/2. 8-byte support (I8/U8 rules on register
  pairs, 64-bit helper routines without GPL code, a front-end fix for
  64-bit constants on 32-bit hosts) is in the parking lot.

- **Bit-fields:** follow lcc's current front-end layout (fixed 32-bit
  unit, no straddling); differs from gcc in some cases (docs/abi.md A2).
  Accepted; document and test, no front-end change.

- **Scope cuts (effort review, after the estimate).** Applied to
  `docs/tasks.md`; saves about 4-8 d, plus 1-2.5 d if upstream does not
  reply.
  1. `long double` = `double` (above); task C8 parked.
  2. Ask upstream now (U1 moved to M0); upstream is dormant, so without a
     reply M7 shrinks to style and cleanliness.
  3. One host file `etc/bsd.c` for cross and native, paths as `-D`
     overridable macros (D2); H2 reuses it.
  4. Golden stdout seeded from `x86/linux/tst/*.1bk`; port gcc in the
     harness only as a tiebreaker for tests that differ (E3).
  5. `tst/paranoia` is informational, not a gate (C5).
  6. `-b`/`-n` unsupported in v1 unless free; no `makefile.nt`/`custom.mk`
     changes (D4, D5).
  7. H1b: two assembler-subset handovers (now, and after U2).
  8. C7 (quality pass) and H4 (self-compile) parked.

## 10. Open questions for you

1. ~~Native assembler/linker implementation~~ Decided, see §9.
2. ~~Driver dependency on `elf2aout`/linker script~~ Decided, see §9.
   (Old text: may the lcc driver depend on the port's `elf2aout` and
   `elf32-m68k.lds` through configurable paths (submodule context)?)
3. ~~User-window size~~ Decided, see §9.
4. ~~Upstream coding standards~~ Decided, see §9.
5. ~~`long long` size~~ Decided, see §9 (old text kept for rationale): The port's ABI and `stdint.h`
   (`int64_t`) use an 8-byte `long long` returned in `d0:d1`; every existing
   lcc backend uses 4 bytes. 8 bytes needs I8/U8 rules on register pairs,
   and the front end folds constants in `Value.i`, a host `long`, which is
   32 bits on the native m68k host, so 64-bit constants would be wrong in
   the natively hosted compiler.
