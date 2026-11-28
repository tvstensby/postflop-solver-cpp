# postflop-solver-cpp

A C++20 port of the Rust [postflop-solver](https://github.com/b-inary/postflop-solver) (Discounted
CFR). AGPL-3.0-or-later, see `LICENSE`. `README.md` covers usage and options, and `STATUS.md`
covers what was validated and every deliberate deviation from the Rust code.

## Related repository: poker-tools

`poker-tools` is a separate repository with poker utilities: a range combiner, an HRC export
analyzer and a GTO+ file exporter. Both repositories are assumed to be cloned next to each other,
together with the Rust sources this was ported from:

```
<workspace>/
  postflop-solver-cpp/   this repository (AGPL-3.0-or-later)
  poker-tools/           MIT
  postflop-solver-main/  the Rust original, the reference for the port
```

Refer to the others as `../poker-tools` and `../postflop-solver-main`. The repositories are kept
separate because their licenses differ:

- Do not copy code from this repository into `poker-tools`.
- Do not make `poker-tools` build or link this library without asking first. That would put the
  linking program under the AGPL.

## Building

A C++20 compiler and CMake 3.24 or later. No external dependencies in the default configuration.

On Windows with Visual Studio 2022, into `build-vscode/` (the folder VS Code uses):

```sh
cmake -S . -B build-vscode -G "Visual Studio 17 2022" -A x64
cmake --build build-vscode --config Release
ctest --test-dir build-vscode -C Release -LE slow --output-on-failure
```

Elsewhere:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build -LE slow --output-on-failure
```

- `ctest -LE slow` runs the unit suite (`pfs_tests`) and the solver application's tests
  (`postflop_solver_tests`) in about 11 seconds. Without `-LE slow` the
  three examples also run as tests, and each can take up to 30 minutes.
- `PFS_RUN_SLOW=1` enables the long-running unit cases (exhaustive 7-card evaluation, the
  PioSOLVER presets).
- Tests, examples and the solver application are built when this is the top-level project
  (`PFS_BUILD_TESTS`, `PFS_BUILD_EXAMPLES`, `PFS_BUILD_SOLVER`). The other options are listed in
  `README.md`.
- 64-bit targets only.

## The postflop-solver application

`solver/` contains `postflop-solver` (`postflop-solver.exe`), which solves games exported using
JSON exported by tools in `../poker-tools`:

```sh
build-vscode/solver/Release/postflop-solver.exe game.json --output result.json
```

- The two repositories exchange data only through files, mostly json: the input game file
  (`poker-tools/game`), game tree file (`poker-tools/tree`, used with `--tree` and `--board`
  instead of a game file) and range file (`poker-tools/range`, used with `--ranges`), described
  in `solver/src/game_file.hpp`, and the result described in `solver/src/result_file.hpp`.
  When either format changes, update the other repository's reader or writer too and bump the format version.
- `--solution <file.pfsol>` writes the complete solved tree, every street and card, as a binary
  file that is read one node at a time (`documentation/SolverFileFormat.md`,
  `solver/src/solution_file.hpp`, reader in `solver/src/solution_reader.hpp`). When the format
  changes, update the specification and bump its version. It prunes rarely played lines by
  default, because without that a deep river solve runs to gigabytes; see "Keeping the file small"
  in `README.md` for what each option is worth.
- Both repositories build on their own. `third-party/nlohmann` is a copy of the one in
  `../poker-tools/third-party/nlohmann`. Keep the copies at the same version.
  `third-party/miniz` (MIT, release 3.1.2) compresses the solution file and is only in this
  repository.
- Amounts in both files are integers: GTO+ chips times `chipScale`.
- `--risk-premium <oop> <ip>` solves with an ICM risk premium per player instead of chip EV
  (`README.md`, "Risk premium"). The game and range files may carry `riskPremiumPercent`, since
  the premium belongs with the ranges it was solved under. A premium makes the game non-zero-sum,
  so the EVs are risk-adjusted and do not sum to the pot.

## Rules that keep results correct

- Never build with `/fp:fast`, `-ffast-math` or `-Ofast`, and keep FMA contraction off. The solver
  relies on signed zeros and on the order of its reductions. CMake and `src/core/numeric.hpp`
  reject fast-math. See "Floating point" in `README.md`.
- Results must stay bit-identical to the Rust reference and for any thread count. Changes to
  kernels or reductions must keep the pinned test numbers passing. Don't update expected values to
  make a test pass.
- The code builds without warnings (`/W4` on MSVC; `-Wall -Wextra -Wpedantic` and more elsewhere).
