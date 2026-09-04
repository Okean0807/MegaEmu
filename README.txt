MegaEmu Z80 continuation patch

Implemented/validated in this revision:
- I/O callback interface for IN/OUT.
- ED IN r,(C) and OUT (C),r using full BC port address.
- Immediate IN A,(n) / OUT (n),A through I/O callbacks.
- INI/IND/INIR/INDR and OUTI/OUTD/OTIR/OTDR transfer paths and repeat timing.
- R refresh increments for CB/ED/DD/FD/DDCB/FDCB opcode fetches.
- Repeated DD/FD prefix timing (last prefix wins + 4T per extra prefix).
- Conditional CALL/RET cycle prediction fixed for untaken branches.
- Existing IX/IY, DDCB/FDCB, ED, NMI, BUSREQ fixes retained.

## Build & test (Z80 standalone harness)

Requires CMake >= 3.16 and a C++17 compiler.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

CI: GitHub Actions workflow `.github/workflows/z80-tests.yml` runs the same suite on push/PR to `main` (warnings as errors).

Built targets (9): smoke_primary, test_100k, test_alu, test_alu_exhaustive, test_ed, test_index, test_io, test_nmi_bus, test_prefix_refresh.

Not built yet (missing integration headers such as megadrive.h): core/megadrive.cpp, tests/cp_fast.cpp, tests/daa_final.cpp.

Protected baseline branch: v76-z80-baseline (do not force-push / rewrite).

Foundation status (ready vs not-ready): docs/FOUNDATION_STATUS.md

## Standalone validation strings

ALU_EXHAUSTIVE_OK
ALU_CP_OK
ED_BASIC_OK
INDEXED_OK
NMI_BUS_OK
IO_BLOCK_OK
PREFIX_REFRESH_OK
PRIMARY_256_SMOKE_OK 256
100000_INSTRUCTIONS_OK

Note: a full Mega Drive application build cannot be claimed from this package alone until integration headers/modules are restored from verified provenance.
