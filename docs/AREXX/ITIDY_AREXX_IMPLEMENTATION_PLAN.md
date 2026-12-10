# iTidy ARexx implementation plan

**Proposed sequence · 10 December 2026**

Implement the incoming `ITIDY` ARexx host in iTidy2 first, then backport the supported common commands to original iTidy. The [ARexx and CLI specification](ITIDY_AREXX_API.md) defines the proposed public behaviour. Use synchronous command execution and keep one active processing operation per instance. The first useful workflow is discovery, preset selection, one `TIDY` call and retrieval of its terminal result.

## 1. Agree the first command set and capture the GUI baseline

- Review API version, command grammar and quoting, preset resolution, result encoding and return codes from the specification. Probe the agreed syntax with native ARexx and AmigaDOS, including paths with spaces and installer handling of nonzero return codes. Run the full iTidy examples once the commands exist.
- Capture disposable fixtures and expected outputs for an ordinary drawer, recursion, an empty drawer, DefIcons creation or replacement, and a drawer with saved geometry. Record which workflows require protected backups and which Workbench versions support outgoing live refresh. Use the fixtures to compare saved output after introducing the shared processing entry point.
- Keep incoming iTidy commands and outgoing `WORKBENCH` commands distinct. Complete the outgoing investigation on the actual writer and restore path before enabling live refresh. A disk-only development milestone can proceed independently. Use the existing DefIcons ARexx client and Workbench Info request as source references for transport and lifecycle behaviour. [DefIcons client](../../src/deficons/deficons_identify.c#L253) · [Workbench Info request](../../src/GUI/deficons/text_templates_window.c#L1240)

## 2. Extract a shared, synchronous processing entry point

- Keep the existing layout, icon saving and DefIcons processing code. Make the operation accept a validated snapshot of settings, a target drawer and resolved environment metrics. Where the engine still consumes global state, bound its lifetime to the call and restore the previous state on every exit. Keep GUI preferences separate from staged ARexx settings.
- Reuse the existing preset loader and serializer through a small callable interface. Validate the complete snapshot before processing. Load a staged preset atomically and enforce explicit persistence for `SAVEPRESET`. Keep the command and option definitions in one place per edition so validation, `HELP` and `CAPABILITIES` agree.
- Return a small operation result with the terminal status, counts, committed changes, backup reference and separate live-sync outcome. Audit early returns, recursive child failures and cancelled paths so the result matches what persisted and cleanup runs consistently. Have the existing GUI Start action use the same processing entry point and compare it against the baseline. [GUI Start and preset handling](../../src/GUI/main_window.c) · [Processing engine](../../src/layout_processor.c)

**Exit check.** GUI processing follows the same layout and write paths on the baseline fixtures. Validation and cleanup work with or without a progress window.

## 3. Prove the noninteractive processing path through CLI

- Route a processing CLI invocation before GUI-only startup. Audit the current Workbench version check, ReAction startup, library initialisation, preference resolution and requester paths. Keep the supported OS requirements explicit. Verify plain disk-only processing without a Workbench screen or RexxMast.
- Resolve target screen dimensions, depth and actual icon-label font metrics without changing Workbench. Share target overrides, dependency checks and result formatting with the future ARexx dispatcher. The one-shot CLI prints its result before returning and does not register the incoming host.
- Implement protected backup handling at the shared write boundary and integrate restore with the existing backup reader. Cover layout writes and DefIcons paths before the first mutation. Keep the existing legacy restore route. Treat protected backup as a release capability only after the final filesystem and recovery tests pass. If a protected write cannot be guaranteed, reject it before target mutation. [Startup](../../src/main_gui.c#L641) · [Protected backup contract](ITIDY_AREXX_API.md#agreed-scripted-guarantee-for-backupyes)

**Exit check.** A noninteractive CLI call completes synchronously with the expected saved output and exit status. Invalid settings, missing dependencies and backup failures cannot fall through to unprotected writes or a requester.

## 4. Register the incoming ARexx host and prove its lifecycle

- Add the GUI-hosted public port with default name `ITIDY` and the optional approved override. Register without taking over an occupied name. If hosting fails, the regular GUI remains usable and the host failure is diagnosable.
- Integrate the port signal with the GUI event loop and audit secondary windows and modal waits. Start with `VERSION`, `HELP`, `CAPABILITIES`, `GETSTATUS` and the empty state of `GETRESULT`. Validate incoming command messages and ARexx result ownership before adding writes. Handle `QUIT` when idle and send its reply before shutdown.
- Test with ordinary `ADDRESS ITIDY` scripts and `OPTIONS RESULTS`. Exercise malformed messages, occupied port names, unsupported commands and orderly close while messages are queued. Stop accepting new messages during shutdown, settle received messages and reply exactly once. Keep outgoing reply handling separate from incoming dispatch. [ReAction event loop](../../src/GUI/main_window.c#L1038) · [ARexx library AutoDocs](../AutoDocs/rexxsyslib.doc)

**Exit check.** The host is event-driven while idle. ARexx scripts receive predictable RC and result strings. Opening, closing and port conflicts preserve GUI operation and message ownership.

## 5. Add synchronous settings, tidy and recovery commands

- Implement `SETOPTION`, `GETOPTION`, `RESETOPTIONS`, `LOADPRESET` and `SAVEPRESET` with the agreed validation and precedence. A `TIDY` call with inline `PRESET=` and overrides builds its own snapshot without changing staged settings. Reject unsupported options or values before writes.
- Dispatch `TIDY` through the same operation as CLI. Hold the incoming message until disk processing and any attempted live refresh finish. Update the last-result record before replying. Keep parse, unsupported and busy rejections from replacing it. Integrate backup listing and confirmed `RESTORE` through the shared recovery path only as the relevant capabilities are ready.
- Reuse safe engine checkpoints for optional `GETPROGRESS` and `CANCEL`. Service only the permitted commands while busy and reply `BUSY` to other requests encountered at a checkpoint. Audit the paths that cannot service messages until a long call returns. Verify with two callers that cancellation is cooperative, that a client timeout does not cancel processing, and that settings and shutdown cannot reenter the engine. Check separately how GUI and CLI instances writing to the same drawer are coordinated. [Progress and cancellation checkpoints](../../src/layout_processor.c#L147)

**Exit check.** An ARexx script can discover support, load settings, process a drawer and retrieve the terminal outcome. The host services permitted requests at supported checkpoints and replies once on success, failure, cancellation and orderly shutdown.

## 6. Validate, release and backport

1. Run the [API acceptance cases](ITIDY_AREXX_API.md#acceptance-cases) in WinUAE and on supported hardware. Compare GUI, CLI and ARexx results on the same fixtures. Include a stock or equivalent 68000, missing dependencies, distinct target and running screen metrics, and native script error handling.
2. Run the [protected backup release tests](ITIDY_AREXX_API.md#16-protected-backup-release-tests) at the end of implementation. Verify file identity, interrupted writes and restores, LhA member verification, both restore modes and legacy compatibility before advertising protected support for an edition or filesystem.
3. Add the optional Workbench Tools menu wrapper and remaining advanced commands in later increments. Publish command examples and capabilities for the tested build. Backport the applicable contract to original iTidy using its own GUI and engine, then run the same scripts on Workbench 3.0/3.1 and iTidy2 on Workbench 3.2.x. Keep edition-specific functionality discoverable and return the documented unsupported status where appropriate.
