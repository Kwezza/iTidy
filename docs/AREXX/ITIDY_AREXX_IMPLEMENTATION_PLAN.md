# iTidy ARexx implementation plan

**Implementation plan and progress · Updated 11 December 2026**

Implement the incoming `ITIDY` ARexx host in iTidy2 first, then backport the supported common commands to original iTidy. The [ARexx and CLI specification](ITIDY_AREXX_API.md) defines the proposed public behaviour. Use synchronous command execution and keep one active processing operation per instance. The first useful workflow is discovery, preset selection, one `TIDY` call and retrieval of its terminal result.

## 1. Agree the first command set and capture the GUI baseline

**Status.** Baseline captured and reviewed. The disk-only fixtures can be reused. The public command contract and live geometry details remain open.

- Review API version, command grammar and quoting, preset resolution, result encoding and return codes from the specification. Probe the agreed syntax with native ARexx and AmigaDOS, including paths with spaces and installer handling of nonzero return codes. Run the full iTidy examples once the commands exist.
- Capture disposable fixtures and expected outputs for an ordinary drawer, recursion, an empty drawer, DefIcons creation or replacement, and a drawer with saved geometry. Record which workflows require protected backups and which Workbench versions support outgoing live refresh. Use the fixtures to compare saved output after introducing the shared processing entry point.
- Keep incoming iTidy commands and outgoing `WORKBENCH` commands distinct. Complete the outgoing investigation on the actual writer and restore path before enabling live refresh. A disk-only development milestone can proceed independently. Use the existing DefIcons ARexx client and Workbench Info request as source references for transport and lifecycle behaviour. [DefIcons client](../../src/deficons/deficons_identify.c#L253) · [Workbench Info request](../../src/GUI/deficons/text_templates_window.c#L1240)

### Work completed

- Recorded the iTidy2 executable and WinUAE environment, the proposed command workflow, and native ARexx and AmigaDOS quoting and return-code probes. The probes used existing native commands. Incoming iTidy commands remain planned.
- Captured GUI fixtures for a single drawer, recursion, an empty drawer, DefIcons creation and replacement, and legacy backup and restore. Reviewed the executable hash and the original single-drawer icon hashes and positions against the workspace fixtures. [Phase 1 baseline](ITIDY_AREXX_PHASE_1_BASELINE.md)
- Verified outgoing Workbench commands in the tested environment and observed the both-open parent cache behaviour for icon placement. The Icons Only test still needs a distinct before-restore rectangle. A separate both-open test needs distinct saved and live rectangles to establish when cached window geometry is refreshed. Confirm the accepted `CHANGEWINDOW` grammar before implementing that client. These checks can run at the restore and live-sync stages. [Outstanding baseline comparisons](ITIDY_AREXX_API.md#remaining-baseline-comparisons)
- Keep the API version, exact quoting and result encoding, preset path conventions and native return-code mapping on the public contract review list. [API review decisions](ITIDY_AREXX_API.md#15-review-decisions-before-implementation)

## 2. Extract a shared, synchronous processing entry point

**Status.** Implemented and retained. The five Phase 2 review fixes are complete, with host/build and targeted WinUAE evidence recorded in [the developer log](../DevLog.md#10-december-2026). Ordinary-layout, DefIcons and parsed `.info` semantic comparisons are complete. Raw `.info` hash differences were traced to ignored serialized pointer markers.

- Keep the existing layout, icon saving and DefIcons processing code. Make the operation accept a validated snapshot of settings, a target drawer and resolved environment metrics. Where the engine still consumes global state, bound its lifetime to the call and restore the previous state on every exit. Keep GUI preferences separate from staged ARexx settings.
- Reuse the existing preset loader and serializer through a small callable interface. Validate the complete snapshot before processing. Load a staged preset atomically and enforce explicit persistence for `SAVEPRESET`. Keep the command and option definitions in one place per edition so validation, `HELP` and `CAPABILITIES` agree.
- Return a small operation result with the terminal status, counts, committed changes, backup reference and separate live-sync outcome. Audit early returns, recursive child failures and cancelled paths so the result matches what persisted and cleanup runs consistently. Have the existing GUI Start action use the same processing entry point and compare it against the baseline. [GUI Start and preset handling](../../src/GUI/main_window.c) · [Processing engine](../../src/layout_processor.c)

**Exit check.** GUI processing follows the same layout and write paths on the baseline fixtures. Validation and cleanup work with or without a progress window.

### Work completed

- Added the synchronous processing entry point, settings and environment snapshots, optional progress and cancellation callbacks, and an internal result. GUI Start now calls it. Extracted the existing v3 preset reader and writer into a callable module. [GUI Start](../../src/GUI/main_window.c) · [Shared processing](../../src/layout_processor.c) · [Preset I/O](../../src/layout_preferences_io.c)
- Follow-up changes accept a zero minimum icon count and the canonical GlowIcons preset representation, validate one bounded and normalised starting drawer, merge recursive DefIcons results before handling cancellation, and distinguish confirmed, absent and uncertain writes in the operation result. [Preferences](../../src/layout_preferences.c) · [Path boundary test](../../src/tests/test_path_validate.c) · [DefIcons creation](../../src/deficons/deficons_creation.c)

### Validation to date

- The implementation report records a clean VBCC build and WinUAE runs for the single drawer, recursion, the empty drawer, DefIcons creation and replacement, preset round trips, legacy layout backup, and a normal run after failure and cancellation. A temporary private test exercised operation without a progress window. Follow-up WinUAE tests covered cancellation before and after representative writes and the outcome pairs `FAILED/NONE`, `FAILED/UNKNOWN` and `PARTIAL/YES`.
- The review independently reran the GCC path-boundary test and checked `git diff --check`. Its historical pre-fix executable hash was `43BE6761688D7D678F493C4BD955C23235B70ED292D1F66CC573D28674CA8584`; the authoritative clean post-fix release is 497,120 bytes with SHA-256 `1E30FA6A9C17DA7DDDAE89AC0805C7C9EF3D8B04F5698772DCADBA7F89C45B6C`.

### Before the CLI starts using this entry point

- The recursive path, replacement/uncertainty, cancellation, legacy palette and build-isolation findings are resolved and runtime-checked. Fault output is isolated outside the release destination. [Resolved Phase 2 issues](ITIDY_AREXX_API.md#17-outstanding-phase-2-issues)
- Phase 1 and the fixed release produced identical ordinary icon coordinates/drawer geometry and matching DefIcons grids on timestamp-identical inputs. Parsed DiskObject metadata, ToolTypes, decoded pixels/palettes and frameless state also matched; raw pointer-marker bytes differ. A dedicated `RAD:` volume completed successfully while mutating its own `Disk.info`. [Remaining baseline comparisons](ITIDY_AREXX_API.md#remaining-baseline-comparisons)

## 3. Prove the noninteractive processing path through CLI

**Status.** In progress. The working tree exposes the synchronous CLI `TIDY`, strict
per-operation option/preset resolution, headless target metrics and native terminal result/RC handling. Protected
backup/recovery mechanisms exist but are not enabled or advertised: the
identity requirement is not yet verified, so release builds reject `BACKUP=YES`
on every filesystem before target mutation with `DEPENDENCY_UNAVAILABLE`.

### Protected work completed

- Added structured protected failure categories, a version 2 run manifest,
  per-path original identity, repeated INTENT chains and verified PUBLISHED
  records.
- Added exact LhA member extraction and CRC/protection checks, immutable
  archives, checked staging and publication, target/run scope validation,
  and checked temporary protection unwind.
- Routed layout, geometry, parent-side/volume icons, image saves and
  DefIcons creation/replacement through the protected boundary.
- Added guarded WINDOWS/ICONS restore with explicit quiescence confirmation,
  strict journal parsing, torn-tail handling and a separate `recovery.txt`
  evidence journal for interrupted restore retries.
- Added a standalone 68000 identity probe plus disposable-only `TESTFAULTS`
  attestations and retained fault points. These strings are absent from the
  release executable.

No filesystem is allowlisted. Native copied-guest tests now cover identity,
backup/publication faults, restore interruptions and retry, delete-protected
originals and both restore modes. On the tested DH1 handler, an exclusive
target lock blocks competitors but prevents iTidy's own rename, while an
exclusive parent lock does not prevent competing pathname replacement. Release
BACKUP and protected restore therefore remain fail-closed pending a real
conditional guard.

- Route a processing CLI invocation before GUI-only startup. Audit the current Workbench version check, ReAction startup, library initialisation, preference resolution and requester paths. Keep the supported OS requirements explicit. Verify plain disk-only processing without a Workbench screen or RexxMast.
- Resolve target screen dimensions, depth and actual icon-label font metrics without changing Workbench. Share target overrides, dependency checks and result formatting with the future ARexx dispatcher. The one-shot CLI prints its result before returning and does not register the incoming host.
- Implement protected backup handling at the shared write boundary and integrate restore with the existing backup reader. Cover layout writes and DefIcons paths before the first mutation. Keep the existing legacy restore route. Treat protected backup as a release capability only after the final filesystem and recovery tests pass. If a protected write cannot be guaranteed, reject it before target mutation. [Startup](../../src/main_gui.c#L641) · [Protected backup contract](ITIDY_AREXX_API.md#agreed-scripted-guarantee-for-backupyes)

**Exit check.** The noninteractive CLI has completed synchronously with saved
empty-drawer geometry and one-icon output, a machine-readable result and native
RC. Invalid settings, missing resources and `BACKUP=YES` currently fail before
mutation and cannot fall through to a requester. Phase 3 remains open because
the protected filesystem identity/interruption/restore release cases have not
passed and live Workbench synchronisation remains out of scope.

## 4. Register the incoming ARexx host and prove its lifecycle

**Status.** Implemented; the Phase 4 discovery and lifecycle exit checks have
targeted host and disposable 68000 runtime evidence. The incoming `ITIDY` port and optional `PORT`
override, six discovery/lifecycle commands, main-loop signal and queue-draining
shutdown are present. No settings, processing, recovery, cancellation, progress
or live-sync command is advertised. Nested GUI/modal loops and processing defer
incoming requests until the main loop resumes. Native GUI regressions covered
tidying, DefIcons and Workbench Info. A test-only host harness exercised
allocation and dependency failure paths and synchronized registration; it did
not remove shared guest dependencies. Thirty measured cycles had no continuing
decrease. See [runtime report](../../tests/Phase4/phase4_runtime_report.txt)
and [DEV-022](../DevLog.md#11-december-2026). Phase 3 and section 18 remain open.

- Add the GUI-hosted public port with default name `ITIDY` and the optional approved override. Register without taking over an occupied name. If hosting fails, the regular GUI remains usable and the host failure is diagnosable.
- Integrate the port signal with the GUI event loop and audit secondary windows and modal waits. Start with `VERSION`, `HELP`, `CAPABILITIES`, `GETSTATUS` and the empty state of `GETRESULT`. Validate incoming command messages and ARexx result ownership before adding writes. Handle `QUIT` when idle and send its reply before shutdown.
- Test with ordinary `ADDRESS ITIDY` scripts and `OPTIONS RESULTS`. Exercise malformed messages, occupied port names, unsupported commands and orderly close while messages are queued. Stop accepting new messages during shutdown, settle received messages and reply exactly once. Keep outgoing reply handling separate from incoming dispatch. [ReAction event loop](../../src/GUI/main_window.c#L1038) · [ARexx library AutoDocs](../AutoDocs/rexxsyslib.doc)

**Exit check.** The host is event-driven while idle. ARexx scripts receive predictable RC and result strings. Opening, closing and port conflicts preserve GUI operation and message ownership.

## 5. Add synchronous settings, tidy and recovery commands

**Status.** Planned. Phase 2 supplies internal processing and preset interfaces that these commands can call.

- Implement `SETOPTION`, `GETOPTION`, `RESETOPTIONS`, `LOADPRESET` and `SAVEPRESET` with the agreed validation and precedence. A `TIDY` call with inline `PRESET=` and overrides builds its own snapshot without changing staged settings. Reject unsupported options or values before writes.
- Dispatch `TIDY` through the same operation as CLI. Hold the incoming message until disk processing and any attempted live refresh finish. Update the last-result record before replying. Keep parse, unsupported and busy rejections from replacing it. Integrate backup listing and confirmed `RESTORE` through the shared recovery path only as the relevant capabilities are ready.
- Reuse safe engine checkpoints for optional `GETPROGRESS` and `CANCEL`. Service only the permitted commands while busy and reply `BUSY` to other requests encountered at a checkpoint. Audit the paths that cannot service messages until a long call returns. Verify with two callers that cancellation is cooperative, that a client timeout does not cancel processing, and that settings and shutdown cannot reenter the engine. Check separately how GUI and CLI instances writing to the same drawer are coordinated. [Progress and cancellation checkpoints](../../src/layout_processor.c#L147)

**Exit check.** An ARexx script can discover support, load settings, process a drawer and retrieve the terminal outcome. The host services permitted requests at supported checkpoints and replies once on success, failure, cancellation and orderly shutdown.

## 6. Validate, release and backport

**Status.** Planned. Protected backup release testing, live synchronisation, Tools menu integration and the original iTidy backport remain future work.

1. Run the [API acceptance cases](ITIDY_AREXX_API.md#acceptance-cases) in WinUAE and on supported hardware. Compare GUI, CLI and ARexx results on the same fixtures. Include a stock or equivalent 68000, missing dependencies, distinct target and running screen metrics, and native script error handling.
2. Run the [protected backup release tests](ITIDY_AREXX_API.md#16-protected-backup-release-tests) at the end of implementation. Verify file identity, interrupted writes and restores, LhA member verification, both restore modes and legacy compatibility before advertising protected support for an edition or filesystem.
3. Add the optional Workbench Tools menu wrapper and remaining advanced commands in later increments. Publish command examples and capabilities for the tested build. Backport the applicable contract to original iTidy using its own GUI and engine, then run the same scripts on Workbench 3.0/3.1 and iTidy2 on Workbench 3.2.x. Keep edition-specific functionality discoverable and return the documented unsupported status where appropriate.
