# MegaEmu Engineering Protocol

## Mission

Develop MegaEmu into a functionally correct and testable Sega Mega Drive emulator while preserving verified fixes and preventing regressions.

## Mandatory workflow

Every engineering task MUST follow this order:

1. Inspect current repository state.
2. Inspect relevant source files and tests.
3. Identify ALL relevant defects, risks, dependencies and regressions before editing.
4. Explain root causes and relationships between defects.
5. Create a minimal, logically isolated implementation change.
6. Compile immediately.
7. Run targeted tests.
8. Perform a second independent verification of the change.
9. Run the complete available regression suite.
10. Only after PASS may the task be considered complete.

A FAIL blocks progression to the next stage.

## Golden rules

- Never force-push.
- Never rewrite Git history.
- Never delete working code merely to make tests pass.
- Never replace the verified v76 Z80 implementation blindly with an older implementation.
- Preserve the `v76-z80-baseline` branch.
- Treat old archives as reference material, not as automatically correct source.
- Never trust historical README/report PASS claims without reproducing the tests.
- Never declare the emulator functional merely because it compiles.
- Do not hide compiler warnings.
- Do not weaken tests to obtain PASS.
- Do not remove failing tests.
- Do not skip regression testing after a fix.
- Do not introduce unrelated refactors during a focused fix.

## Verification standard

For every fix:

PASS requires:

- clean compilation;
- targeted test PASS;
- independent re-check of the modified logic;
- regression suite PASS;
- no newly introduced compiler warnings unless explicitly justified.

## MegaEmu architecture

The project consists of, or may require:

- Z80 CPU
- Z80 bus
- Motorola 68000 CPU
- MegaDrive system bus
- VDP
- YM2612
- PSG
- scheduler / clock domains
- audio mixer
- controller input
- ROM loading and validation
- save states
- application/front-end integration

The architecture must be restored from verified reference material where possible rather than recreated blindly.

## Z80 preservation rule

The current v76 Z80 implementation is a protected baseline.

Before modifying Z80 code:

- compare against `v76-z80-baseline`;
- identify exactly what behavior is being changed;
- preserve all previously verified fixes unless a regression is demonstrated;
- run the existing Z80 test suite after every Z80 change.

Important verified v76 areas include:

- ALU behavior and flags
- ED instructions
- I/O callbacks
- block I/O
- IX/IY
- DDCB/FDCB
- NMI
- BUSREQ
- refresh register behavior
- instruction timing

## Reference archives

Historical MegaEmu archives may contain a more complete system architecture.

They must be treated as forensic reference sources.

Before importing historical code:

1. identify its provenance/version;
2. inspect its tests and audit reports;
3. compile it independently where possible;
4. identify known failures;
5. compare it with the current v76 baseline;
6. import only justified components.

## Git policy

Before substantial work:

- verify `git status`;
- verify current branch;
- verify baseline branches.

Commits should be small and logically isolated.

Do not push until the corresponding verification is complete.

## Stop conditions

STOP and report instead of guessing if:

- required source files are missing;
- architecture conflicts cannot be resolved safely;
- a test exposes an unexplained regression;
- a historical implementation contradicts a verified current fix;
- compilation cannot be reproduced;
- test expectations appear incorrect.

## Reporting

Every completed task must report:

- files inspected;
- files changed;
- defects found;
- root causes;
- changes made;
- commands used;
- tests executed;
- PASS/FAIL results;
- warnings;
- remaining risks;
- recommended next stage.

## Autonomy boundary

Codex may autonomously inspect, compile, test and make narrowly scoped code changes that are required by the approved task.

Codex must NOT autonomously:

- force-push;
- rewrite history;
- delete the protected baseline;
- discard user work;
- make large architectural changes without first producing an analysis and implementation plan;
- declare success without running verification.

Commit/push of major architectural changes requires explicit approval.

