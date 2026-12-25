# m68k/bsd ABI: evidence from the port's compiler (tasks A1, A2)

Source of truth is what GCC does for the port's userland. Evidence comes from
compiling `docs/abi-probes/*.c` with Debian `m68k-linux-gnu-gcc` 16.2.0 and
the port's flags:

```
-mcpu=68030 -m68881 -std=gnu99 -ffreestanding -fno-pic -fno-pie
-fno-stack-protector -fomit-frame-pointer -nostdinc -U__linux__ -Ulinux -Os -S
```

(`-O0` gives the same conventions.) Status: **observed**; the items earlier
marked (verify) were checked in the A2 section below.

Reproduce: `m68k-linux-gnu-gcc <flags> -S docs/abi-probes/abi1.c`.

## Type metrics (feeds the `Interface` record, spec §2)

| Type | size | align |
|---|---|---|
| char / short / int / long | 1 / 2 / 4 / 4 | 1 / 2 / 2 / 2 |
| long long | 8 | 2 |
| float / double | 4 / 8 | 2 / 2 |
| long double | **12** (68881 extended) | 2 |
| pointer | 4 | 2 |
| `struct {char c; int i;}` | 6 | 2 (`i` at offset 2) |

Notes: this table is gcc's ABI. lcc v1 differs in two rows (strategy §9):
`long double` is 8/2 like `double` (as in every lcc backend; 12 bytes is
parked), so `long double` values do not interoperate with gcc-built code;
`long long` is 4 bytes (lcc's convention) while gcc and the port's
`stdint.h` (`int64_t`) use 8, so lcc's headers make `int64_t` an error
(task D3). `char` is signed (`extb.l` used).
Little_endian = 0.

Bit-fields: `struct {char c:3; int i:5; unsigned u:20;}` with values (1,2,3)
is laid out as bytes `22 00 00 30`: fields packed contiguously from the most
significant bit, in one 4-byte unit. lcc keeps its own layout where it
differs (decided, see A2 item 5).

## Calling convention

- All arguments on the stack, **pushed right to left** (`left_to_right = 0`), **caller pops**
  (gcc may defer the pop; lcc can pop right after the call).
- Each argument occupies a multiple of 4 bytes (a 6-byte struct takes 8, a
  12-byte struct 12, `double` 8, `long long` 8, `float` 4, `long double` 12).
- Narrow scalars are pushed as a full 4-byte slot but live in its **low-address-plus-offset**
  part, i.e. big-endian: a `char` is at slot+3, a `short` at slot+2. The callee reads
  the byte or word there (`move.b 27(%sp),...`); it does not need the caller to
  extend it.
- Struct arguments are copied by value onto the stack (`wants_argb = 1` style).
- Variadic: same layout, `va_list` is a plain pointer into the argument area,
  `float` promotes to `double` (8 bytes).
- Registers: scratch `d0 d1 a0 a1 fp0 fp1`; callee-saved `d2-d7 a2-a6 fp2-fp7`
  (`movem.l` of d2-d7 and `fmovem` of fp2/fp3 seen in the probes; a2-a6 from
  the port's `jmp_buf`, D42). `a7` is the stack pointer; no frame pointer is
  required (`-fomit-frame-pointer`), a6 is just callee-saved. Stack alignment on
  entry: no guarantee beyond the 4-byte argument slots (A2 item 2).
- Syscalls (libc asm only): `trap #0`, number in `d0`, args on the stack.

## Return values

| Type | Where |
|---|---|
| char/short/int/long, enum | `d0` (gcc callees do not extend narrow types; the caller extends, A2 item 3) |
| pointer | `a0` **and** `d0` (callee sets both; callers read `a0`) |
| long long | `d0:d1` (high:low) |
| float / double | `fp0` (extended precision register; value only rounded when stored) |
| long double | `fp0` |
| struct of size **1, 2, 4** (any members) | `d0` |
| struct of size **8**, integer-like members (also `{float,float}`, `{int,float}`) | `d0:d1` |
| struct of one `float` or one `double` | `fp0` |
| struct with a pointer only (4 bytes) | `d0` |
| struct of size 3, 5, 6, 7, and **12 or more**, `{float,double}`, `{double,double}` | memory: caller passes the address in **`a1`**; callee returns the same address in `a0` |

So the rule is "register return only when the struct fits one of the machine
modes (1, 2, 4, 8 bytes), else hidden pointer in `a1`". lcc's `wants_callb`
mechanism (spec §6) only models the memory case natively: matching the
register rules (decided: match gcc) is task C2 and needs a hook in
`function()` and `CALL+B`. The port's headers contain one function that
returns a struct by value: `inet_makeaddr` (`include/arpa/inet.h`,
4-byte `struct in_addr` in `d0`), which makes a good real-world C2 test.
Otherwise the risk is limited to user code compiled with lcc calling
gcc-built code or the reverse.

## Floating point

- `fmove.s/.d/.x`, `fadd.x` etc.: GCC does arithmetic in 68881 extended
  precision registers (`-fexcess-precision=fast` from `-std=gnu99`, port D44).
  lcc can instead round each result to its type; both are valid, but results of
  comparisons against constants can differ from gcc-built code.
- Float constants are loaded as immediates (`fadd.s #0x3f800000,%fp0`,
  `fmul.d #0x4008000000000000,%fp3`); `fmovecr` is used for ROM constants.
- float -> int uses `fintrz.x` + `fmove.l`.

## Symbols and sections

- **No leading underscore** (verified with `nm` on the port's `src/libc.a`:
  `malloc`, `cerror`, `_exit`, `_start`, `__start`, `environ`).
- Local labels `.L<n>`, `.text`, `.data`, `.bss`, `.section .rodata`,
  `.align 2`, `.globl`, `.type X,@function`, `.size X,.-X`.
- Entry: `_start` (crt0) -> `__start(argc, argv, envp)` -> `main`.

## A2 verification results (probes `abi-probes/a2.c`, `a2-clobber.c`)

1. **Callee-saved `a2-a6`: confirmed.** A function using a2 saves/restores it
   (`movem.l #14368,-(%sp)` = a2,d2,d3,d4); an asm clobber of a3-a6 produced
   `movem.l #30,-(%sp)` / `#30720` restore (a3-a6). So callee-saved are
   `d2-d7`, `a2-a6` (`a6` is not a frame pointer under
   `-fomit-frame-pointer`), `fp2-fp7`.
2. **Entry stack alignment:** gcc makes no alignment guarantee beyond the
   4-byte multiples of pushes; no `-mpreferred-stack-boundary` handling
   (m68k default). The backend must keep `sp` 2-byte aligned (4 in practice)
   and need not realign.
3. **Narrow returns:** the *callee does not extend*: `signed char f()` is
   `move.b 7(%sp),%d0 ; rts`; the *caller* extends (`jsr getc_ ; extb.l
   %d0`). So lcc must extend on the caller side of a `CALL` of char/short
   type, and the callee need not.
4. **`long double` argument slot is 12 bytes**, laid out in sequence with
   4-byte-multiple slots (`ldadd(a,b)`: a at 4(%sp), b at 16(%sp); with
   `int i` before and `int j` after, `a` at +8 and `j` at +20 relative to
   the entry `sp` after the 4-byte return address is accounted for).
   Returned in `fp0`.
5. **Bit-fields: lcc and gcc layouts differ in some cases.**
   - Same: `struct {char c:3; int i:5; unsigned u:20;}` (4 bytes, packed from
     the MSB, bytes `22 00 00 30`).
   - Different: gcc (`-mbitfield`, no type-based alignment, fields may
     straddle) gives `{int a:3; int b:30; char z;}` size **6** and
     `{char c; int a:4; char d;}` size **3**; lcc (`src/decl.c` ~l.609:
     fixed 32-bit `unsigned` unit, never straddles, aligned to
     `unsigned`'s alignment) gives sizes 10 and 4. `{unsigned a:4; unsigned
     :0; unsigned b:4;}` is 4 in gcc.
   - lcc's layout is front-end code shared by all targets (only
     `IR->structmetric` and `little_endian` are backend knobs), so matching
     gcc would mean changing the front end, which is not upstreamable.
     **Decision (accepted): follow lcc's current bit-field layout**, no
     front-end change. Document it and add a test.
6. Struct returns and `long double` are decided (strategy §9, C2;
   `long double` is 8 bytes in lcc v1, so item 4 only matters for the
   parked 12-byte work).

## Open items

- None for v1. If the parked 12-byte `long double` is picked up, verify
  its argument offsets with an lcc-built caller against a gcc-built callee.

## Assembler dialect check (task A3)

Decided syntax: **GNU m68k syntax as gcc emits it** (`move.l %d2,-(%sp)`,
`%`-prefixed registers, `.L<n>` local labels). Verified with
`m68k-linux-gnu-as -mcpu=68030 -m68881` (binutils 2.47.50) on
`docs/abi-probes/asm-syntax.s`, which assembled cleanly, and
`docs/abi-probes/hello.s`, which linked with the port's
`elf32-m68k.lds`, `crt0.o` and `libc.a` (`ld -m m68kelf --nmagic`) into a
two-segment EXEC at `0x80000` with text/rodata then data/bss. (`elf2aout`
and running were not attempted: they are port code and the harness is E1.)

Constructs confirmed to assemble: `movem.l #mask` (predecrement mask is
bit-reversed by the assembler), `moveq`, `extb.l`, `lea sym,%a0`,
`(sym+4)` absolute operands, indexed `8(%a0,%d0.l*4)`, `muls.l`, `divs.l`,
`divsl.l %d1,%d2:%d3`, `jlt`/`jra`/`jbsr` (relaxed by the assembler to
the right size), `fmove.x/.d/.l`, `fadd.d #0x4008...,%fp0`, `fcmp.x`,
`fjngt`, `fmovem.x #mask`, `.align 2`, `.long sym`, `.word`, `.byte`,
`.ascii`, `.string`, `.single`, `.double`, `.extend` (emits the 12-byte
format `4000 0000 e000 0000 0000 0000` for 3.5, the gcc `long double`
layout; lcc v1 does not emit it), `.skip`, `.comm sym,size,align`, `.lcomm`, `.section
.rodata`, `.bss`, `.type`/`.size`.

Findings for the backend:
- Local labels must be `.L<n>`; a label like `Lx` or `L1` stays in the symbol
  table. lcc's default local-label prefix is `L`, so the `m68k.md` templates
  and `defsymbol` must use `.L`.
- `jra`/`jlt`/`jbsr` let the assembler choose branch sizes, which avoids doing
  range analysis in the backend.
- `.extend` accepts decimal constants, so if the parked 12-byte `long double`
  is picked up, `defconst` can print the value as text instead of converting binary layouts, if the host
  `long double` has enough digits (check precision: needs ~21 significant
  digits for 64-bit mantissa); otherwise emit the 3 words with `.long`.
