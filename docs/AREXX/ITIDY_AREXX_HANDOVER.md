# iTidy2 ARexx handover for a new Codex session

**Snapshot · 11 December 2026**

This workspace is iTidy2. The goal is to add a synchronous AmigaDOS CLI and incoming ARexx host while reusing the existing GUI processing engine. The public contract is intended to be shared with original iTidy after iTidy2 is validated.

## Start here

1. Open the iTidy2 repository folder on the new computer. Use paths relative to the repository, since the drive and WinUAE mappings may differ.
2. Run `git status --short --branch` and `git log -5 --oneline`. Read the repository instructions before editing. The historical 10 December handover began at `ea991eb`, but the current Phase 3 worktree is intentionally dirty and contains protected-backup, test and documentation changes. Preserve any local edits and identify the worktree state separately from historical build evidence.
3. Read [the implementation plan](ITIDY_AREXX_IMPLEMENTATION_PLAN.md), [the API specification and open issues](ITIDY_AREXX_API.md#17-outstanding-phase-2-issues), and [the Phase 1 baseline](ITIDY_AREXX_PHASE_1_BASELINE.md). Use the API specification for behaviour, the plan for sequencing, and the baseline for fixture evidence.

## Current state

- **Phase 1 baseline captured and reviewed.** The baseline records the tested executable, Workbench environment, native quoting and return-code probes, GUI fixture recipes, legacy backup and restore, and outgoing Workbench ARexx observations. The earlier review independently verified the original eight single-drawer icon hashes and coordinates against `TestsIcons/test-icons/`.
- **Phase 2 implemented and its five review findings resolved.** GUI Start now calls a shared synchronous operation. It takes explicit settings and environment inputs, supports optional progress and cancellation, and returns an internal result. Existing v3 preset I/O is callable outside the GUI. Follow-up work bounded recursive geometry paths, propagated replacement/uncertain outcomes, fixed the post-child cancellation boundary, restored legacy harmonised presets and isolated fault builds. [Progress record](ITIDY_AREXX_IMPLEMENTATION_PLAN.md#2-extract-a-shared-synchronous-processing-entry-point) · [Detailed DEV-001..005 evidence](../DevLog.md#10-december-2026)
- **Validation so far.** The implementation report recorded a clean VBCC build and WinUAE runs for normal, recursive and empty drawers, DefIcons, presets, legacy backup, failure and cancellation. The later review independently ran the GCC path-boundary test, checked `git diff --check`, and verified the workspace executable hash. It did not rerun the reported WinUAE tests.
- **Phase 3 is partially implemented.** The one-shot CLI `TIDY` route, headless
  target metrics, strict preset/override options and terminal result/RC handling
  are implemented and have native WinUAE evidence.   The protected run mechanism exists behind an all-filesystem fail-closed
  capability gate and is not advertised or considered complete. The incoming
  host has a Phase 4 discovery/lifecycle implementation with targeted exit checks passed;
  new live synchronisation and Phases 5-6 remain unimplemented. The protected source now has version 2
  original/intent/publication records, repeated-write chains, immutable
  archive/member verification, strict restore path scope, explicit
  quiescence confirmation and retry evidence. A standalone identity probe
  and isolated fault matrix are retained. No filesystem is approved and
  release `BACKUP=YES` remains unavailable.

The authoritative clean Phase 2 executable was 497,120 bytes. Its SHA-256 at
the handover snapshot is:

```text
1E30FA6A9C17DA7DDDAE89AC0805C7C9EF3D8B04F5698772DCADBA7F89C45B6C
```

That historical Phase 2 binary is preserved at
[`Bin/Amiga/phase2-baseline/iTidy2`](../../Bin/Amiga/phase2-baseline/iTidy2).
The pre-Phase-4 protected release is 539,104 bytes with SHA-256
`458AE8B3F4740DCC4068ED79D6E6512C6A604ECABB32AB5CAD72639B747C94BA`. The
isolated fault build is 542,924 bytes with SHA-256
`5053826A144168DB878CA340A1ACEC8941EF7B3D7E87C43CB68574B52A85A812`.

Native disposable-guest evidence now covers identity across rename,
replacement, byte-identical replacement, in-place edit and reboot; the
backup/publication fault matrix; protected restore faults and retries; both
restore modes; and fail-closed release backup/restore. The strict present-file
publication guard remains unavailable on the tested DH1 handler, so neither
build advertises or enables release protected mutation. See DEV-014 through
DEV-016 in [DevLog.md](../DevLog.md).

The isolated Phase 4 candidate at `phase4bin/iTidy2` is 551,296 bytes,
SHA-256 `D9AF81758817AB319998B29BC18BAEB186D09F5C4A62458FBAA734D6253DD74D`.
The guest readback matched. The default or overridden port implements
`VERSION`, `HELP`, `CAPABILITIES`, `GETSTATUS`, initial `GETRESULT` and idle
`QUIT`. Nested windows, requesters and processing delay replies. Native checks,
including injected host failures, synchronized registration, thirty measured
cycles, GUI tidying and outgoing DefIcons/Workbench Info, are recorded in
[the Phase 4 report](../../tests/Phase4/phase4_runtime_report.txt). Dependency
absence was injected, not caused by stopping shared guest services.
The active WinUAE process was independently observed holding the disposable
HDF. `pc1:` maps the host `C:\Amiga` tree and is not disposable. See
DEV-017 onward in [DevLog.md](../DevLog.md).

## Suggested next task

The five Phase 2 review findings listed at this handover are resolved. Phase 3
work is recorded as DEV-006 onward in the developer log. The remaining Phase 3
blocker is a real present-path conditional guard on each advertised filesystem.
Do not remove the release `BACKUP=YES` or protected-restore gate merely because
the fault-only matrix passes. The retained `TESTFAULTS` build provides
disposable-only permission attestations and does not advertise support.

Use the [open issues and acceptance checks](ITIDY_AREXX_API.md#17-outstanding-phase-2-issues) for details and source links. The shared operation and result are in [`src/layout_processor.c`](../../src/layout_processor.c), GUI Start is in [`src/GUI/main_window.c`](../../src/GUI/main_window.c), and preset loading is in [`src/layout_preferences_io.c`](../../src/layout_preferences_io.c).

Phase 1 and the fixed release have now been run on independently pristine ordinary-layout and DefIcons copies with the same preset, screen and font. Coordinates, drawer geometry, parsed metadata, ToolTypes and decoded image/palette content matched. Raw `.info` bytes differ in ignored serialized pointer-marker fields. A dedicated `RAD:` volume with a genuine WBDISK `Disk.info` completed successfully and its root mutation was verified. Keep the Icons Only geometry and both-open Workbench geometry checks for the planned restore and live-sync stages.

## Testing on the other computer

- Confirm which build tools are installed. The project targets 68000 via VBCC and the [Makefile](../../Makefile). The path-boundary test can be compiled with GCC from `src/tests/test_path_validate.c` and `src/itidy_path_validate.c` into a temporary output.
- The earlier runtime used WinUAE with Workbench 3.2 and Amigent MCP. Check whether those are available in the new session, what the Amiga share maps to, and which executable will actually launch. Use disposable fixture copies and record build hashes. Identify backup runs by the catalog source directory since run numbers can differ.
- If the new computer has no dedicated emulator/disks or Amigent connection, continue source and host checks and report the runtime cases as pending. Do not substitute the connected user's Workbench, `Work:` or host shares. Use the standalone probe and scripts under [tests/Phase3](../../tests/Phase3/) after disposable isolation is established.
- Follow the existing phase boundaries. The incoming host is event-driven and synchronous. Protected `BACKUP=YES` uses the agreed pre-write recovery contract and has its own [release tests](ITIDY_AREXX_API.md#16-protected-backup-release-tests). Live Workbench refresh is optional, and iTidy's saved icon state remains authoritative.
