# iTidy2 ARexx handover for a new Codex session

**Snapshot · 10 December 2026**

This workspace is iTidy2. The goal is to add a synchronous AmigaDOS CLI and incoming ARexx host while reusing the existing GUI processing engine. The public contract is intended to be shared with original iTidy after iTidy2 is validated.

## Start here

1. Open the iTidy2 repository folder on the new computer. Use paths relative to the repository, since the drive and WinUAE mappings may differ.
2. Run `git status --short --branch` and `git log -5 --oneline`. Read the repository instructions before editing. At handover, the source and planning work was clean on `dev-itidy2` at `ea991eb` (`stage 1 and 2 implemented`), matching the local `origin/dev-itidy2` tracking ref. Preserve any newer commits and local edits you find.
3. Read [the implementation plan](ITIDY_AREXX_IMPLEMENTATION_PLAN.md), [the API specification and open issues](ITIDY_AREXX_API.md#17-outstanding-phase-2-issues), and [the Phase 1 baseline](ITIDY_AREXX_PHASE_1_BASELINE.md). Use the API specification for behaviour, the plan for sequencing, and the baseline for fixture evidence.

## Current state

- **Phase 1 baseline captured and reviewed.** The baseline records the tested executable, Workbench environment, native quoting and return-code probes, GUI fixture recipes, legacy backup and restore, and outgoing Workbench ARexx observations. The earlier review independently verified the original eight single-drawer icon hashes and coordinates against `TestsIcons/test-icons/`.
- **Phase 2 implemented, with review issues open.** GUI Start now calls a shared synchronous operation. It takes explicit settings and environment inputs, supports optional progress and cancellation, and returns an internal result. Existing v3 preset I/O is callable outside the GUI. Follow-up changes cover the starting-path bound, accepted settings, recursive DefIcons accounting and write outcomes. [Progress record](ITIDY_AREXX_IMPLEMENTATION_PLAN.md#2-extract-a-shared-synchronous-processing-entry-point)
- **Validation so far.** The implementation report recorded a clean VBCC build and WinUAE runs for normal, recursive and empty drawers, DefIcons, presets, legacy backup, failure and cancellation. The later review independently ran the GCC path-boundary test, checked `git diff --check`, and verified the workspace executable hash. It did not rerun the reported WinUAE tests.
- **Phases 3–6 remain planned.** The current build has no CLI `TIDY`, incoming `ITIDY` host, target environment overrides, protected backup format, or new live synchronisation. The source already contains unrelated outgoing ARexx clients for DefIcons and Workbench.

The Phase 2 executable at [`Bin/Amiga/iTidy2/iTidy2`](../../Bin/Amiga/iTidy2/iTidy2) is 495,488 bytes. Its SHA-256 at this snapshot was:

```text
43BE6761688D7D678F493C4BD955C23235B70ED292D1F66CC573D28674CA8584
```

## Suggested next task

If asked to resume implementation, start with the unresolved Phase 2 review findings. Verify each against the new checkout before changing code.

1. Bound recursive descendant paths through geometry reading and writing, including the volume-root `Disk` suffix.
2. Report failed DefIcons replacements and preserve uncertain geometry-write outcomes in the terminal result.
3. Check cancellation after folding in a child's result and before the parent writes the post-order drawer icon.
4. Load legacy GlowIcons presets with the harmonised flag and a stored value of 256 by restoring the intended 29-colour selection.
5. Remove temporary fault hooks or isolate fault-enabled build outputs from release outputs so incremental builds cannot mix them.

Use the [open issues and acceptance checks](ITIDY_AREXX_API.md#17-outstanding-phase-2-issues) for details and source links. The shared operation and result are in [`src/layout_processor.c`](../../src/layout_processor.c), GUI Start is in [`src/GUI/main_window.c`](../../src/GUI/main_window.c), and preset loading is in [`src/layout_preferences_io.c`](../../src/layout_preferences_io.c).

Before moving to CLI work, compare the Phase 1 and Phase 2 binaries with identical pristine inputs, preset, screen and font. The reported Phase 2 runs did not reproduce all earlier icon hashes or the DefIcons grid. A repeat of the same new build does not establish parity with Phase 1. Also verify `Disk.info` geometry using a disposable volume. Keep the Icons Only geometry and both-open Workbench geometry checks for the planned restore and live-sync stages.

## Testing on the other computer

- Confirm which build tools are installed. The project targets 68000 via VBCC and the [Makefile](../../Makefile). The path-boundary test can be compiled with GCC from `src/tests/test_path_validate.c` and `src/itidy_path_validate.c` into a temporary output.
- The earlier runtime used WinUAE with Workbench 3.2 and Amigent MCP. Check whether those are available in the new session, what the Amiga share maps to, and which executable will actually launch. Use disposable fixture copies and record build hashes. Identify backup runs by the catalog source directory since run numbers can differ.
- If the new computer has no emulator or Amigent connection, continue source and host checks and report the runtime cases as pending. Use the baseline fixture recipes to recreate any test data that was stored only in the earlier WinUAE guest.
- Follow the existing phase boundaries. The incoming host is event-driven and synchronous. Protected `BACKUP=YES` uses the agreed pre-write recovery contract and has its own [release tests](ITIDY_AREXX_API.md#16-protected-backup-release-tests). Live Workbench refresh is optional, and iTidy's saved icon state remains authoritative.
