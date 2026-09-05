# ANALYZE: megadrive.h / savestate.h provenance

Status: **COMPLETE (ANALYZE)** — 2026-09-05 night ops (Europe/Berlin).  
Scope: documentation only. No header restore, no integration wiring, no Z80 edits.

## Question

Do `core/megadrive.cpp`, `tests/cp_fast.cpp`, and `tests/daa_final.cpp` have **verified in-repo provenance** for the missing headers they include (`megadrive.h`, `savestate.h`)?

## Method

- Remote tree of `main` and `v76-z80-baseline` (GitHub API recursive tree).
- Read `core/megadrive.cpp`, `tests/cp_fast.cpp`, `tests/daa_final.cpp` from `main`.
- Forensic listing of the already-unpacked reference archive `MegaEmu-75-Z80-FIX` (reference only; prior decision: do not import).
- Recent commit history on `main` (no historical header commits found).

## Findings

### 1. Headers are absent on both protected refs

| Path | `main` | `v76-z80-baseline` | Archive `MegaEmu-75-Z80-FIX` |
|------|--------|--------------------|------------------------------|
| `core/megadrive.h` | missing | missing | missing |
| `core/savestate.h` | missing | missing | missing |
| `core/megadrive.cpp` | present (~191 lines) | present | present (prior compare: byte-identical to baseline) |
| `core/z80.h` / `core/z80.cpp` | present | present | present |

On `main`, the only `.h` under `core/` is `z80.h`. There is no `megadrive.h` or `savestate.h` anywhere in the recursive tree of `main` or `v76-z80-baseline`.

### 2. Consumers of the missing headers

- `core/megadrive.cpp` includes `"megadrive.h"` and `"savestate.h"`.
- `tests/cp_fast.cpp` and `tests/daa_final.cpp` include `"megadrive.h"` only.
- Standalone Z80 suite (9 tests) includes only `"z80.h"` and does **not** need MegaDrive headers.

### 3. Implied types / subsystems (from `megadrive.cpp` only — not a header reconstruct)

The orphan `.cpp` implies a full Mega Drive façade that is **not** present as sources on `main`:

- Types / APIs referenced: `MegaDrive`, `SaveState` (+ `encodeState` / `decodeState`), `Scheduler` (+ `Region::NTSC`, `Snapshot`), `VDP::Snapshot`, `Z80` (+ snapshot / IRQ / bus-grant APIs already partly on `z80.h`), `PSG::Snapshot`, `YM2612::Snapshot`, `AudioMixer`, `ClockDomains`, bus / controller APIs (`read68000Gated8`, `attachVDP`, `controller1`, Z80 bus grant/reset, etc.).
- Member-shaped dependencies visible in the constructor / methods: `bus_`, `vdp_`, `z80_`, `cpu_`, `scheduler_`, `z80_bus_`, `ym_`, `psg_`, `audio_`, `clocks_`, plus control fields such as `z80Accumulator_`, `vblankIrq_`, `z80ClockEnabled_`, `z80_executed_cycles_`.
- Integration tests call through MegaDrive into Z80 (`m.z80()`, `m.bus()`, `loadZ80Ram`, `runZ80Cycles`) — i.e. they need the façade header **and** the missing subsystem implementations, not a stub header alone.

### 4. Archive / history verdict

- The forensic archive does **not** supply `megadrive.h` or `savestate.h`.
- No commit on recent `main` history introduces those headers.
- Therefore: **no verified in-repo (or previously approved archive) provenance** for the missing headers.

## Conclusion

| Claim | Result |
|-------|--------|
| Verified provenance for `megadrive.h` | **NO** |
| Verified provenance for `savestate.h` | **NO** |
| Safe to restore / invent headers tonight | **NO** |
| Z80-only harness remains the supported build | **YES** |

Restoring headers without provenance would either invent an API surface or pull unverified material — both violate the foundation gate (no blind imports; Z80 untouched; ANALYZE before implement).

## PLAN gates (still no IMPLEMENT)

Only after Juri accepts this ANALYZE and a follow-up PLAN:

1. Obtain **verified** header sources (named provenance: commit, tagged drop, or explicit author supply) for `megadrive.h` and `savestate.h`.
2. Separately inventory every subsystem `.h`/`.cpp` required by those headers (68000, VDP, YM2612, PSG, buses, scheduler, audio, savestate encode/decode) — headers alone will not link.
3. Keep `core/z80.cpp` / `core/z80.h` identical to `v76-z80-baseline` (CI `z80-baseline-integrity`).
4. Do **not** enable `cp_fast` / `daa_final` in CMake until headers **and** required subsystems are present and reviewed.
5. Prefer leaving `core/megadrive.cpp` as an documented orphan until the above lands; do not rewrite it to “compile somehow.”

## Non-goals (explicit)

- No implementation in this PR.
- No archive import.
- No Z80 source changes.
- No claim of full Mega Drive build readiness.
