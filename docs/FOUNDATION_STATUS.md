# MegaEmu foundation status

Snapshot of what is present on `main` versus what is still missing. This is documentation only — no implementation work is authorized from this file alone.

## Present on `main`

- Z80-only CMake/ctest harness (repo-root `CMakeLists.txt`)
- 9 standalone Z80 tests: `smoke_primary`, `test_100k`, `test_alu`, `test_alu_exhaustive`, `test_ed`, `test_index`, `test_io`, `test_nmi_bus`, `test_prefix_refresh`
- GitHub Actions CI (`.github/workflows/z80-tests.yml`):
  - `z80-standalone` — configure/build/ctest
  - `z80-baseline-integrity` — fail if `core/z80.cpp` / `core/z80.h` diverge from `v76-z80-baseline`
- Dependabot for GitHub Actions
- Soft baseline protection via the integrity job (branch-protection API may be unavailable)

## Not ready / not present

- Integration paths needing missing headers (e.g. `megadrive.h`): `core/megadrive.cpp`, `tests/cp_fast.cpp`, `tests/daa_final.cpp`
- Full Mega Drive stack: 68000, VDP, YM2612, PSG, buses, scheduler, frontend
- A claim of a full application build or emulator feature completeness

## Header provenance ANALYZE

See [ANALYZE_MEGADRIVE_HEADERS.md](./ANALYZE_MEGADRIVE_HEADERS.md) (2026-09-05): **no verified in-repo provenance** for `megadrive.h` / `savestate.h`. Do not restore headers until a PLAN after that ANALYZE is accepted.

## Next step (ANALYZE only — no implementation)

1. Establish **verified provenance** for `megadrive.h` and any integration headers required by `megadrive.cpp` / `cp_fast` / `daa_final` (archives are reference only; do not import blindly).
2. Keep **`core/z80.cpp` and `core/z80.h` untouched** and identical to `v76-z80-baseline`.
3. Do **not** restore headers, wire integration tests, or add emulator features until ANALYZE completes and is accepted.

## Governing docs

- [MEGAEMU_ENGINEERING_PROTOCOL.md](../MEGAEMU_ENGINEERING_PROTOCOL.md)
- [AGENTS.md](../AGENTS.md)
