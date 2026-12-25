# Code style for the m68k backend (derived from the lcc sources)

Rule: match what the neighbouring upstream code does (`src/gen.c`, `src/mips.md`,
`src/sparc.md`, `src/x86.md`). Re-check against the files before submitting.

## Observed conventions

- C89 only (`-std=gnu89 -Wdeclaration-after-statement`); `/* */` comments, no `//`.
- Indent with **tabs** (width 8); no spaces for indentation. Continuation lines
  of long conditions start with `||` / `&&` at the indent of the body, as in
  `decl.c`.
- Function definitions are ANSI, opening brace on the same line, one-line
  gaps between functions are not used: `void blockbeg(Env *e) {`.
- `if (x)` / `for (...)` / `while (...)`: space after the keyword; a single
  statement is not braced and goes on the next line, indented one tab; braces
  are attached (`} else {`).
- `switch`: `case` labels at the same indent as `switch`, body indented one tab.
- Pointers bind to the name (`Symbol *p`, `char *s`); function-parameter
  arrays are written `Symbol []`.
- Trailing comments are separated from code by a tab.
- Static prototypes at the top of the file, aligned with tabs/spaces to a
  column (`static Symbol   askreg(Symbol, unsigned*);` in `gen.c`).
- Hand-aligned tables (opcode/regset tables, `%term` lists, `case` tables
  in `decl.c`) are accepted exceptions; do not reflow them.
- In `.md` grammars: rules start in column 0, cost and template strings in
  the same line layout as `mips.md`, templates use `\t` and `\n` escapes;
  keep one rule per line and align `# ...` rule columns like the existing
  backends. `%{ ... %}` and the trailing C section follow the C rules above.

## Tooling (local only, not part of the upstream submission)

Files (excluded via `.git/info/exclude`): `.clangd`, `.clang-format`,
`compile_commands.json`; scripts in `m68k-scripts/` (ignored via `.gitignore`).

- `m68k-scripts/gen-ccdb.sh` regenerates `compile_commands.json` (clangd).
- `clangd` flags C99-isms (`-Wdeclaration-after-statement`, gnu89 mode).
- `.clang-format` encodes the rules above but **cannot reproduce** the
  hand-aligned parts of lcc (running it over `src/decl.c` changes ~500
  lines). Use it only on code you add:
  `git clang-format --diff` (or format a selected range), never on whole
  existing files.
- `.md` grammar files are not C; clangd/clang-format do not understand them.
  Format their C parts by hand, or check the generated `$BUILDDIR/m68k.c`
  with clangd (`-I$BUILDDIR` is in the compile database).
