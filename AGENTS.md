# MegaEmu Codex Engineering Rules

Before doing any engineering work, read:
MEGAEMU_ENGINEERING_PROTOCOL.md

These rules are mandatory.

## Required workflow

For every task:

1. Inspect repository state.
2. Inspect all relevant source files and tests.
3. Find all relevant defects, risks, dependencies and regressions before editing.
4. Determine root causes and relationships.
5. Produce an analysis/plan before major architectural changes.
6. Make the smallest justified change.
7. Compile immediately.
8. Run targeted tests.
9. Perform a second independent verification.
10. Run the complete available regression suite.
11. Only PASS permits completion or progression.

A FAIL blocks progression.

## Protected baseline

`v76-z80-baseline` is the protected Z80 baseline.

Never delete it.
Never force-push.
Never rewrite Git history.
Never blindly replace the v76 Z80 with historical code.

Historical MegaEmu archives are reference material only. Their code and audit reports must be independently verified.

## Testing rules

Never:

- weaken a test;
- delete a failing test;
- hide compiler warnings;
- claim PASS from historical reports;
- skip regression tests;
- modify expected results merely to obtain PASS.

If a test appears incorrect, STOP and report the problem instead of changing the test to make it pass.

## Architecture rules

The current project contains a verified Z80 baseline.

When restoring the broader MegaEmu architecture, preserve verified Z80 behavior unless a specific regression is demonstrated.

Do not perform large architectural rewrites without first producing an analysis and implementation plan.

## Git rules

Before substantial work:

- check git status;
- check current branch;
- verify the protected baseline.

Never force-push.
Never rewrite history.
Never discard user work.

Major architectural commits and pushes require explicit user approval.

## Reporting

Every completed task must report:

- files inspected;
- files changed;
- defects found;
- root causes;
- changes made;
- commands executed;
- tests executed;
- PASS/FAIL results;
- compiler warnings;
- remaining risks;
- recommended next stage.

## Stop conditions

STOP and report if:

- required files are missing;
- architecture conflicts cannot be resolved safely;
- a regression is unexplained;
- historical code contradicts a verified current fix;
- tests cannot be reproduced;
- test expectations appear incorrect.

Do not guess.

## Autonomous scope

Codex may autonomously inspect, compile, test, and make narrowly scoped changes required by an explicitly approved task.

Codex must not autonomously perform major architectural changes, force-push, rewrite history, delete the protected baseline, discard user work, or claim success without verification.
