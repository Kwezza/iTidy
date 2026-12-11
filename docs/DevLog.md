# iTidy2 developer log

Record each new development here, identifying it as a **Bug fix** or **New feature**. Keep the newest dated section first. Record pending work explicitly; an entry does not mean a fix has been implemented or verified.

For each entry, include its status, the problem or purpose, the implementation, validation evidence, and whether original iTidy needs a backport assessment. Link the relevant source, commits and supporting documentation when available. Update pending entries with the actual outcome when work is completed.

Backport decisions must be based on checking original iTidy's source and behaviour. Shared ancestry alone does not establish that a fault exists in both editions.

## 11 December 2026

### DEV-022 - Prove Phase 4 failure and regression paths

- **Type:** New feature
- **Author:** Copilot
- **Status:** Focused Phase 4 follow-up checks passed; protected Phase 3 remains open
- **Implementation:** Added compile-time-only host fault and registration-barrier seams, a native harness and a non-hanging ARexx concurrency wrapper. Strengthened repeated-cycle sampling and added a RAM-only GUI fixture preset.
- **Personally executed checks:** Injected missing library, missing RexxMast, port allocation and QUIT result allocation failures without modifying shared system dependencies. A failed QUIT returned RC 20, preserved its input argument, left the host usable for VERSION and allowed a later QUIT; three replies and result ownership were checked. Two independent processes released at the registration boundary produced exactly one winner, one occupied-name error and complete port cleanup. The replacement wrapper returned RC 0.
- **GUI and cycles:** The 551,296-byte D9AF candidate completed a real GUI tidy and produced changed icon hashes. It then used outgoing DefIcons to identify an uniconed RAM file and created its icon. Its template manager opened Workbench Information for a RAM-only icon. Thirty measured start/stop cycles showed a one-time 2,064-byte decrease followed by an exactly flat result on every measured cycle; this is not proof of no leaks.
- **Build and evidence:** A clean 68000 release rebuild with test hooks disabled passed; the 551,296-byte result, SHA-256 `94593792897C525B9390743C84C370860933416C447B1B3410BC08F83F7621B4`, differs from the runtime-tested D9AF candidate only in embedded build-time strings. Existing release and fault binaries were preserved. Exact fixture outcomes, harness identity, commands and limitations are in the [runtime report](../tests/Phase4/phase4_runtime_report.txt) and [cycle results](../tests/Phase4/cycles_30_results.txt).
- **Remaining:** Real removal of shared system dependencies was not attempted; injected failures exercised the host's real cleanup branches. Modal waits still delay requests, and protected restore refusal was not rerun in this follow-up. API section 18, Phase 3 and both protected release gates remain open.
- **Original iTidy backport:** Independently assess GUI startup, font and ARexx ownership before adapting this work; no original-edition change was made.

### DEV-021 - Validate the incoming discovery host

- **Type:** New feature
- **Status:** Historical intermediate status; superseded by DEV-022
- **Implementation:** Completed the discovery dispatcher and made planned option lists explicitly unavailable. Recognised future commands with more than five tokens remain distinguishable from unknown verbs. Added native message, queue, CLI and memory checks.
- **Personally executed checks:** A clean isolated VBCC 68000 build produced 551,296 bytes, SHA-256 `D9AF81758817AB319998B29BC18BAEB186D09F5C4A62458FBAA734D6253DD74D`; guest readback matched. GCC dispatcher tests, native discovery, controlled malformed messages, queued shutdown, five measured cycles, CLI protected-backup rejection, GUI close, Ctrl-C, duplicate and invalid names, Workbench ToolType and a secondary-window delay passed. The previous candidate also passed near-simultaneous launch observations; its race wrapper did not exit and is not proof of an exactly simultaneous race. See the [runtime report](../tests/Phase4/phase4_runtime_report.txt) for commands, evidence, configuration and limitations.
- **Release gates:** Protected backup and restore remain closed; Phase 3 and API section 18 remain open. The existing release and fault binaries were not overwritten.
- **Remaining at this stage:** Allocation and missing-dependency injection, a synchronised race, GUI processing and outgoing-client regressions, and additional modal coverage. The focused follow-up outcomes are recorded in DEV-022.
- **Original iTidy backport:** Inspect its own GUI event loop, process cleanup, library bindings and font ownership before adapting this host; no original-edition changes were made.

### DEV-020 - Investigate GUI shutdown resource loss

- **Type:** Bug fix
- **Status:** Implemented; targeted native lifecycle checks passed
- **Problem:** Repeated starts and stops exhausted the disposable guest's free memory before the fifth cycle, despite no remaining iTidy tasks or public ports.
- **Investigation:** The GUI shutdown path called `RemTask(NULL)` before returning from `main`, bypassing normal VBCC/DOS process termination. Simply returning caused a guest restart during the cycle test. The font-preference cleanup also freed a `malloc` allocation using `FreeVec`, while startup and font loading each discarded another allocated font. The current source matches the allocation/free pair, avoids the discarded allocations, and returns normally so VBCC can finish its process and Workbench cleanup.
- **Personally executed checks:** The intermediate DEV-019 binary passed native idle QUIT, GUI close, Ctrl-C, conflict and queued-message cases, but the cycle script failed RC 13 and the guest reported approximately 855 KB free versus approximately 8.16 MB after startup. The return-only candidate caused a guest restart; its failure must not be treated as a successful test. With the font allocation fix, candidate SHA-256 `ACFAFB23809226E4EA94FDFE031ABDA98111121082C99ACC8FADFA2ABB9108D7` completed one idle QUIT and then five scripted start/stop cycles. Free memory was 6,939,440 bytes after the first run and 6,934,104 after the five cycles. A Workbench-launched RAM icon with `PORT=ITIDY.PHASE4WB` registered that port, replied to QUIT and left no iTidy task or port. An unrelated-looking `PC:` volume requester was observed and dismissed; its origin was not established. The final candidate later passed five measured cycles with 1,040 bytes less free memory than after warm-up.
- **Relevant source:** [GUI shutdown](../src/main_gui.c), [cycle script](../tests/Phase4/cycles.rexx), [Exec AutoDocs](AutoDocs/exec.doc).
- **Original iTidy backport:** Inspect its own shutdown path and runtime before making any backport decision.

### DEV-019 - Start the GUI ARexx discovery host

- **Type:** New feature
- **Status:** Initial source and targeted tests in progress; Phase 4 is not complete
- **Purpose:** Register a separate incoming GUI host without changing the one-shot CLI or enabling protected processing and restore.
- **Implementation so far:** Added a named port, a main-loop signal, bounded discovery dispatch and orderly removal/draining. The command inventory currently rejects future mutation commands and exposes the initial `STATUS=NONE` result. Existing nested GUI loops do not dispatch the port.
- **Personally executed checks:** Amigent reconnected to the authorised 68000 guest. Windows Restart Manager identified the running WinUAE process as holding `MyAmiga600Image-disposable.hdf`, not `MyAmiga600Image.hdf`. `pc1:` was confirmed to expose the host tree; guest writes were restricted to a new `RAM:Phase4` directory. A clean isolated 68000 build produced a 551,060-byte intermediate executable, SHA-256 `BB2F0714039ADE2DBC31BA3BFCF75F978FF5EAE6CE3B047B4A33052559E173DE`. Host dispatcher tests passed. On that exact build, native `tests/Phase4/discovery.rexx` passed, idle QUIT replied `OK` and removed `ITIDY`, and `PORT=ITIDY.PHASE4` registered the override.
- **Remaining:** Complete malformed-message, allocation, conflict, simultaneous startup, queued shutdown, close/Ctrl-C, modal, repeated-cycle and missing-dependency tests; check CLI and GUI regressions, review the public contract and rebuild/retest the final source. These intermediate observations are not a Phase 4 exit check.
- **Relevant source:** [Host](../src/itidy_arexx_host.c), [dispatcher](../src/itidy_arexx_commands.c), [main loop](../src/GUI/main_window.c), [native discovery script](../tests/Phase4/discovery.rexx).
- **Original iTidy backport:** Assess its GUI and message ownership separately after iTidy2 passes the lifecycle tests.

### DEV-018 - Bind outgoing ARexx calls to their opened library

- **Type:** Bug fix
- **Status:** Implemented and cross-compiled; native runtime checks pending
- **Problem:** Both outgoing ARexx clients opened and closed a private `rexxsyslib.library` handle, but VBCC's inline calls used the separate global `RexxSysBase`. This could pull the auto-open library base into startup and did not use the handle whose lifetime the client controlled.
- **Implementation:** The DefIcons client now binds its inline calls to its own retained handle, and the Workbench Info client uses its locally opened handle for its calls. The clients retain their existing private reply ports; no incoming host or dispatcher has been added.
- **Personally executed checks:** A clean, isolated `make OUT_DIR=phase4build BIN_DIR=phase4bin` 68000 release build succeeded. Its intermediate executable was 538,920 bytes, SHA-256 `2EC735A92F6376D8BC106E8684A5D9E6BF78CAAAB14FE201206A744E387BF31F`. `strings` found no external `_RexxSysBase` reference in either newly compiled client object; the corresponding pre-existing objects each had one. The pre-existing release and fault executable hashes remained unchanged, and `git diff --check` passed. This does not prove GUI or CLI startup without the library, outgoing behavior, or the Phase 4 host lifecycle.
- **Remaining audit:** The existing Workbench Info client waits synchronously for its outgoing reply, and the DefIcons client has a Ctrl-C path that can release an in-flight outgoing message. These are pre-existing outgoing-client lifecycle risks, not evidence that an incoming host is safe. The host implementation must not introduce a dependency on waiting for either reply.
- **Relevant source:** [DefIcons client](../src/deficons/deficons_identify.c), [Workbench Info client](../src/GUI/deficons/text_templates_window.c), [VBCC build rules](../Makefile).
- **Original iTidy backport:** Assess its compiler bindings and outgoing clients separately; no original-edition change has been made.

### DEV-017 - Investigate incoming ARexx host lifecycle

- **Type:** New feature
- **Status:** Investigation in progress; incoming host not yet implemented or validated
- **Purpose:** Add the Phase 4 GUI-hosted discovery interface without opening the Phase 3 protected-backup or restore release gates.
- **Investigation:** The main ReAction loop waits for its window signal and Ctrl-C. Secondary windows, requesters and processing run nested waits or calls, so Phase 4 requests must remain queued until the main loop resumes. Existing DefIcons and Workbench clients use separate outgoing reply ports. The prescribed ReAction agent guides and `docs/DEVELOPMENT_LOG.md` are absent in this checkout; the existing GUI source and local AutoDocs are the available references.
- **Personally executed checks:** `git status --short` showed substantial pre-existing Phase 3 changes, which remain in place. HEAD was `6e70645`. The starting `Bin/Amiga/iTidy2/iTidy2` is 539,104 bytes with SHA-256 `458AE8B3F4740DCC4068ED79D6E6512C6A604ECABB32AB5CAD72639B747C94BA`. Amigent reported the authorised `Amiga` guest as 68000, AmigaOS 3.2, Workbench 47.5 and rexxsyslib 47.2. The disk enumeration tool requires a newer daemon and the emulator debugger is not configured. The saved WinUAE configuration maps `pc1:` to the host's `C:\Amiga` tree; this is not disposable. A separately named disposable HDF exists, but the live process did not expose its configuration in the command line. Active disk mappings still require independent confirmation before guest writes. Subsequent read-only Amigent status calls timed out; no guest runtime test was executed in this session.
- **Relevant source:** [Main loop](../src/GUI/main_window.c), [startup](../src/main_gui.c), [rexxsyslib AutoDocs](AutoDocs/rexxsyslib.doc), [Phase 4 plan](AREXX/ITIDY_AREXX_IMPLEMENTATION_PLAN.md#4-register-the-incoming-arexx-host-and-prove-its-lifecycle).
- **Original iTidy backport:** Assess its startup, GUI loop and port ownership independently after iTidy2 has passed lifecycle testing; no original-edition change is authorised here.

### DEV-016 — Prove protected publication guard availability

- **Type:** Bug fix
- **Status:** Runtime limitation confirmed; release remains fail-closed
- **Problem:** Protected publication repeated SameLock and content checks by pathname and then performed SetProtection and Rename without a conditional or atomic filesystem guard. A competing process could replace the pathname between those operations.
- **Confirmed cause:** An exclusive directory lock did not prevent another process from replacing a child object. An exclusive target lock blocked the competitor, but also blocked the publisher's own Rename. Rename to an initially absent destination remained conditional, but no equivalent identity-conditional rename was available for present objects on the tested handler.
- **Implementation:** Removed the ineffective directory-lock attempt, retained immutable pre-state and post-state evidence, kept the release filesystem decision closed, and added a disposable competing-writer probe for occupied and absent destinations. The probe confirms occupied-target lock rejection and verifies that an absent-target competitor remains intact while publication reports the conflict.
- **Validation to date:** Native DH1 testing returned IoErr 202 for a competing occupied-target rename while the target lock was held, then the holder's own rename failed. The absent-target race published the competitor and the holder reported CONFLICT without deleting the occupant. The standalone probe and its retained script complete on the disposable 68000 AmigaOS 3.2 guest.
- **Relevant source:** [Protected publication](../src/backups/protected_backup.c), [identity and guard probe](../src/tests/amiga/protected_identity_probe.c), [guard script](../tests/Phase3/publication_guard.script).
- **Original iTidy backport:** Not applicable until an edition and filesystem can provide an actually verified conditional guard. Shared ancestry does not establish one.

### DEV-015 — Preserve native identity-probe return codes

- **Type:** Bug fix
- **Status:** Implemented; native runtime-verified
- **Problem:** `identity_probe.script` ran TYPE after each probe before checking IF WARN or IF ERROR, so a failed probe could be hidden by TYPE's successful return status.
- **Confirmed cause:** Native AmigaDOS status belongs to the immediately preceding command; the diagnostic output command replaced the probe status before the branch test.
- **Implementation:** Every retained probe status is now checked immediately and diagnostics are printed only after the branch is captured. A separate negative wrapper case proves that the wrapper returns failure and does not print its success conclusion. The protected fault assertion was also changed from MD5Sum CHECK return-code assumptions to its machine-readable mismatch output.
- **Validation to date:** The corrected script completed RC 0 on DH1, including hard link creation, SameLock, rename, different and byte-identical replacement, pathname swap, in-place edit and expected probe failure. The negative wrapper completed RC 0 only after observing the nested wrapper fail without a success line. Reboot persistence completed after a clean disposable-guest reset.
- **Relevant source:** [Identity wrapper](../tests/Phase3/identity_probe.script), [negative wrapper](../tests/Phase3/identity_probe_failure.script), [probe](../src/tests/amiga/protected_identity_probe.c), [protected fault script](../tests/Phase3/protected_fault.script).
- **Original iTidy backport:** Review equivalent AmigaDOS scripts separately before reusing these wrappers.

### DEV-014 — Gate protected restore before staging or mutation

- **Type:** Bug fix
- **Status:** Implemented, build-verified and runtime-verified for fail-closed release restore
- **Problem:** Protected restore checked GUI/user quiescence but never applied the release filesystem capability decision. Protected runs were also displayed as NoCAT runs and could not be selected for restoration, so the protected route was not consistently exercised.
- **Confirmed cause:** The protected backup capability predicate was private to backup creation, while restore proceeded after journal parsing and created restore staging based only on quiescence. The restore window classified every run without catalog.txt as orphaned and disabled its restore action.
- **Implementation:** Exposed the shared filesystem predicate, applied it to every parsed protected destination before restore staging, retained the quiescence condition as an additional requirement, and made manifest-backed protected runs selectable without enabling catalog-only folder viewing. Protected archives still require the enclosing manifest and cannot use legacy marker extraction.
- **Validation to date:** The fault build created a valid Run_0001 protected run on copied DH1 storage. The release GUI selected that run, confirmed quiescence, and refused restoration with a Restore Failed requester. The target alpha.info MD5 remained e0fdff8ac9ace14cafbb8ad9819a1244, the restore journal MD5 remained e849413612ecad8005bda114c9afc541, the protection listing did not change, and no restore-stage directory was created.
- **Related integration fixes:** Protected LhA add/test now expand PROGDIR before a CurrentDir change; private extracted/staged copies clear only their own delete protection for cleanup; protected backup failures no longer masquerade as user cancellation, and pre-mutation failure preserves COMMITTED=NONE.
- **Relevant source:** [Protected gate and restore](../src/backups/protected_backup.c), [restore routing](../src/backups/backup_restore.c), [restore run discovery](../src/GUI/RestoreBackups/restore_window.c), [LhA integration](../src/backups/backup_lha.c).
- **Original iTidy backport:** Assess the corresponding protected format separately. Legacy restore behavior remains a compatibility path, not a substitute for protected recovery.

### DEV-012 — Complete the protected transaction and recovery source

- **Type:** New feature
- **Status:** Source and build verified; fault-only runtime coverage advanced; release capability remains blocked
- **Purpose:** Replace the dormant protected backup sketch with a checked transaction format and guarded recovery path while retaining the fail-closed release gate.
- **Implementation:** Added structured protected errors, version 2 `restore.txt` records, immutable original archives, private same-volume before/after identity references, repeated write-intent chains, exact LhA member verification and flushed publication records. Protected restore now constrains targets and evidence to recorded roots, requires explicit quiescence confirmation, implements both WINDOW/ICONS modes, recognises exact temporary protection states and uses `recovery.txt` identity plus hold records for interrupted restore retry. The release filesystem decision remains false on every handler.
- **Validation to date:** Clean sequential VBCC 68000 release and isolated fault builds completed. The current release is 539,104 bytes with SHA-256 `458AE8B3F4740DCC4068ED79D6E6512C6A604ECABB32AB5CAD72639B747C94BA`; the isolated fault build is 542,924 bytes with SHA-256 `5053826A144168DB878CA340A1ACEC8941EF7B3D7E87C43CB68574B52A85A812`. Host path, result, image, icon, ColorIcon and unified decode suites passed, and the test/fault tokens were absent from release output.
- **Runtime status:** The disposable 68000 guest completed hard-link identity, rename, replacement, byte-identical replacement, in-place edit and reboot/remount checks. The retained fault matrix completed capture, LhA, intent, protection, publication and terminal faults. Protected restore fault/retry checks completed for parsed, hold, protection and post-publication boundaries, including a delete-protected original and ICONS-mode geometry preservation. The release gate still rejects BACKUP and release restore because the strict present-file publication guard is unavailable on the tested DH1 handler.
- **Relevant source:** [Protected transaction](../src/backups/protected_backup.c), [protected API](../src/backups/protected_backup.h), [restore route](../src/backups/backup_restore.c), [identity probe](../src/tests/amiga/protected_identity_probe.c), [fault matrix](../tests/Phase3/protected_fault_matrix.txt).
- **Original iTidy backport:** Not assessed. Do not backport until the iTidy2 per-filesystem identity and recovery release matrix passes.

### DEV-013 — Harden protected permission and LhA boundaries

- **Type:** Bug fix
- **Status:** Implemented; build and fault-build runtime verified
- **Problem:** The dormant implementation could invalidate hard-link evidence by changing the destination's protection externally, accept command startup as LhA success, perform check-then-unguarded destructive restore, or leave a geometry object pointer uninitialised on protection failure.
- **Confirmed cause:** Protection and identity were evaluated in different layers; `Execute()` explicitly reports shell startup rather than command return code; dormant restore used pathname operations without an explicit quiescence assertion.
- **Implementation:** Protected icon permission changes now occur inside the publisher after a flushed intent and are rolled forward or back for exact temporary states. Restore persists hold provenance before a move, verifies and restores protection on rollback, and uses a separate recovery-evidence record. The LhA wrapper now uses synchronous `SystemTagList` and rejects a nonzero command RC before exact-member verification. Geometry cleanup initialises all owned state. Protected staging suppresses the Workbench notification tag for its temporary pathname.
- **Validation to date:** Both 68000 variants in DEV-012 compiled and the retained fault points ran on copied DH1 storage. A source-current LhA failure exposed and fixed missing PROGDIR expansion after CurrentDir changes. Delete-protected archive copies now clear protection only on uniquely owned temporary copies. Native scripts verify result/RC and changed-versus-unchanged state, and the restore protection retry restored both original bytes and delete protection.
- **Relevant source:** [LhA execution](../src/backups/backup_lha.c), [icon and geometry saves](../src/file_directory_handling.c), [restore confirmation](../src/GUI/RestoreBackups/restore_window.c), [fault script](../tests/Phase3/protected_fault.script).
- **Original iTidy backport:** Review the corresponding original-iTidy protection and legacy LhA paths separately before considering any backport.

## 10 December 2026

### DEV-006 — Start Phase 3 from the verified Phase 2 worktree

- **Type:** New feature
- **Status:** In progress
- **Problem:** The Phase 3 implementation needs an identifiable, independently hashed executable baseline before the release build is replaced, and its protected CLI work must not be confused with the existing legacy GUI backup path.
- **Implementation:** Treated the existing uncommitted DEV-001 through DEV-005 changes as the authoritative checkout state rather than the repository `HEAD`. Preserved the verified executable at [Bin/Amiga/phase2-baseline/iTidy2](../Bin/Amiga/phase2-baseline/iTidy2) before changing any build output. Confirmed that the WinUAE `Amiga` target reports AmigaOS 3.2, Workbench 47.5, Kickstart 47.102, 68000, and LhA 2.15.
- **Validation to date:** The preserved Phase 2 executable is 497,120 bytes and SHA-256 `1E30FA6A9C17DA7DDDAE89AC0805C7C9EF3D8B04F5698772DCADBA7F89C45B6C`, matching the documented final Phase 2 identity. The connected guest has writable `Workbench:`, `Work:`, `pc1:` and RAM volumes. No runtime Phase 3 executable has yet been built.
- **Relevant source:** [Build rules](../Makefile), [shared Phase 2 operation](../src/layout_processor.c).
- **Original iTidy backport:** Not assessed during this setup entry. The Phase 3 common contract and each protected/recovery mechanism require separate review against original iTidy after iTidy2 validation.

### DEV-007 — Make headless startup memory-safe

- **Type:** Bug fix
- **Status:** Implemented and runtime-verified
- **Problem:** The first headless CLI calls that reached environment resolution crashed the 68000 guest with `81000005`, a corrupt exec memory-list guru.
- **Confirmed cause:** The headless path exposed two existing startup ownership errors. `read_font_prefs()` read the 12-byte IFF `FORM` header into an 8-byte stack buffer. The log cleaner also allocated its `AnchorPath` through `whd_malloc()` but freed it with `FreeVec()` and advertised zero bytes for the appended 512-byte match buffer.
- **Implementation:** Increased the font header buffer to 12 bytes, set `ap_Strlen` to 512, and release the matcher with `whd_free()`. The CLI again owns a normal logging lifecycle rather than silently disabling logging.
- **Validation to date:** The repaired release completed an explicit missing-font probe with RC 12 and no guru, then a valid headless environment with a missing drawer with RC 20. An empty-drawer geometry write completed with RC 0 and `COMMITTED=YES`; a one-icon scan/save completed with RC 0, `ICONS=1` and `SAVED=1`. These runs used the WinUAE `Amiga` guest, Workbench 47.5, 68000, and no GUI startup.
- **Relevant source:** [IControl font preference reader](../src/Settings/IControlPrefs.c), [log cleanup](../src/writeLog.c).
- **Original iTidy backport:** Assessment required. Search the original preference reader for the same header-buffer mismatch before backporting any Phase 3 code.

### DEV-008 — Add the synchronous noninteractive TIDY CLI

- **Type:** New feature
- **Status:** Implemented; core native runtime-verified, protected guarantees pending
- **Purpose:** Prove the Phase 2 shared synchronous operation through an unattended AmigaDOS command before adding the incoming ARexx host.
- **Implementation:** `TIDY` is routed before GUI-only startup. Factory defaults, a v3 preset when supplied, and operation overrides are applied without persisting GUI settings. The command validates duplicates and option values, resolves explicit or AUTO screen/font metrics, creates a private metric RastPort, suppresses DOS requesters, runs the shared operation, emits one bounded `ITIDY RESULT=1` line, and returns the documented numeric RC. GUI and Workbench launch remain on the prior path; no `ITIDY` port is registered.
- **Validation to date:** On the 68000 WinUAE guest, the tested release completed an empty drawer with no change as RC 0, an empty-drawer geometry save with `COMMITTED=YES`, a one-icon save with `ICONS=1/SAVED=1`, and a path containing a space when the complete `DRAWER=...` argument was quoted. Duplicate options and invalid ranges returned RC 10; `LIVESYNC=YES` returned RC 5; a missing explicit font returned RC 12; a missing drawer returned RC 20. `PRESET=phase3.prefs` loaded a v3 preset and `SORTBY=NAME RECURSIVE=NO` overrides produced one folder/one icon instead of the preset's recursive two-folder result. [cli_contract.script](../Tests/Phase3/cli_contract.script) completed RC 0 and exercised native `IF WARN`/`IF ERROR` branches after `FAILAT 100`.
- **Validation to date:** On the 68000 WinUAE guest, the tested release completed an empty drawer with no change as RC 0, an empty-drawer geometry save with `COMMITTED=YES`, a one-icon save with `ICONS=1/SAVED=1`, and a path containing a space when the complete `DRAWER=...` argument was quoted. Duplicate options and invalid ranges returned RC 10; `LIVESYNC=YES` returned RC 5; a missing explicit font returned RC 12; a missing drawer returned RC 20. `PRESET=phase3.prefs` loaded a v3 preset and `SORTBY=NAME RECURSIVE=NO` overrides produced one folder/one icon instead of the preset's recursive two-folder result. [cli_contract.script](../Tests/Phase3/cli_contract.script) completed RC 0 and exercised native `IF WARN`/`IF ERROR` branches after `FAILAT 100`. A disposable text file completed DefIcons creation and replacement with `CREATED=1`, and the corresponding preflight dependency path was corrected to the engine's actual `ENV:deficons.prefs` and `ENVARC:/ENV:` template locations. Fault output returned the expected RC/state pairs for pre-write failure `20/FAILED/NONE`, short write `20/FAILED/UNKNOWN`, post-write cancellation `22/CANCELLED/YES`, pre-write cancellation `22/CANCELLED/NONE`, and a confirmed first save followed by a second failure `23/PARTIAL/YES`.
- **Build identity:** The clean source-current Phase 3 release tested by the contract script is 520,100 bytes, SHA-256 `12BDF7BFFAF0A70ED3699563E3276AD9C9088AECFC029DD511490D95873EDB14`. The isolated fault build is 522,412 bytes, SHA-256 `ABE3D3D81912C6F062907FAC289F830E4BB15879B1083FCCBC1396B08D27ECED`; the tested fault strings are absent from release output. The preserved Phase 2 baseline remains 497,120 bytes and `1E30FA6A9C17DA7DDDAE89AC0805C7C9EF3D8B04F5698772DCADBA7F89C45B6C`.
- **GUI smoke regression:** Both the preserved Phase 2 executable and the Phase 3 release opened the same `iTidy v2.0 - Icon Cleanup Tool` window at 413x162 and closed cleanly on the same guest. Identical-fixture semantic GUI layout comparison remains pending; the completed Phase 2 semantic evidence in DEV-001 through DEV-005 is retained.
- **GUI semantic regression:** Identical timestamp-preserving copies of the eight-icon corpus were loaded through GUI presets and processed with the same recursive, Date sort, Center Screen settings. Both builds reported eight folders, 27 icons and six seconds. Thirty matching `.info` pairs, including the parent drawer icon, were compared through the host semantic comparator; DiskObject metadata, positions, geometry, ToolTypes, classic images and decoded enhanced images/palettes matched with zero mismatches. See [the report](../Tests/Phase3/gui_comparison_report.txt).
- **Test-safety incident:** An earlier direct-click GUI automation attempt did not focus the ReAction string gadget and therefore processed the displayed `SYS:` value rather than the disposable path. Sixteen Workbench root `.info` files were written at 23:47; no prior Amigent disk backup or protected GUI backup existed, so this session cannot provide an automatic byte-for-byte restoration of those system icons. No further GUI run was started until a loaded preset visibly displayed the disposable target and the safe recursive comparison above was completed.
- **Relevant source:** [CLI startup](../src/itidy_cli.c), [option table](../src/itidy_script_options.c), [headless metrics](../src/itidy_headless_environment.c), [result formatter](../src/itidy_terminal_result.c), [startup routing](../src/main_gui.c).
- **Original iTidy backport:** Assessment required after the common option and return-code contract is final. The startup route must be reviewed against original iTidy's older Workbench 3.0/3.1 GUI requirements rather than copied verbatim.

### DEV-009 — Gate unverified protected backup identity

- **Type:** New feature
- **Status:** Fault-build behavior runtime-verified; release remains closed and unadvertised
- **Purpose:** Implement the protected `BACKUP=YES` write/journal/recovery plumbing without allowing the CLI to silently use the legacy unprotected backup behaviour.
- **Implementation:** Added a versioned protected run format and shared writer boundary for layout, geometry and DefIcons publication, with original/absence records, LhA member verification, CRC/protection metadata, same-volume evidence intents and protected-run detection ahead of legacy restore. Current source includes strict restore scope, explicit quiescence, temporary-state recovery and retry evidence. Direct release `BACKUP=YES` is still rejected with RC 12 on every filesystem before run allocation or target probing. Protected restore cannot fall through to legacy catalog, `_PATH.txt`, or `created_icons.txt` deletion.
- **Validation to date:** Release BACKUP=YES still returns RC 12 before run allocation or target mutation, and release protected restore is rejected before staging. Fault-only valid runs, identity, LhA/member, publication and restore interruption cases completed on the cloned DH1 volume. The final CLI contract passed against the exact final release hash.
- **Remaining gaps:** The strict present-file publication guard is not available on the tested handler. Exclusive target locking blocks a competing writer but prevents iTidy's own rename; an exclusive parent lock does not guard pathname replacement. Therefore no filesystem is approved and Phase 3 protected support is not complete. Legacy compatibility and the remaining unrelated section 16 matrix cases cannot substitute for that missing guarantee.
- **Relevant source:** [Protected backup module](../src/backups/protected_backup.c), [shared write boundary](../src/file_directory_handling.c), [restore format selection](../src/backups/backup_restore.c).
- **Original iTidy backport:** Do not backport the protected mechanism until the iTidy2 guarantee and per-filesystem support are verified.

### DEV-010 — Close unattended preset and result-format review findings

- **Type:** Bug fix
- **Status:** Implemented and runtime/build-verified
- **Problem:** Preset loading occurred before requester suppression, and terminal value escaping could silently stop at a 512-byte output buffer. A formatting failure after processing also used the preflight fallback shape, which could report no committed changes.
- **Implementation:** Set the CLI process window pointer to `-1` before parsing or loading a preset and restore it on every exit. Explicit preset devices/assigns are now checked in the DOS list before any handler access. Terminal values use tested 3-byte worst-case expansion with explicit overflow failure; the actual operation has a separate fallback that preserves status, committed state and counts. The native contract script now asserts exact result fields and verifies an icon's MD5 through rejected duplicate/backup requests.
- **Validation to date:** A missing `NOPE:` preset returned RC 10 immediately without a requester. The 255-space terminal escape test produced 765 encoded bytes, and an undersized buffer was rejected. `cli_contract.script` completed RC 0 with exact `RC=10`/`RC=12`, `COMMITTED=NONE` and unchanged-file MD5 assertions.
- **Relevant source:** [CLI startup](../src/itidy_cli.c), [preset resolver](../src/itidy_script_options.c), [terminal escaping](../src/itidy_terminal_escape.c), [result formatting](../src/itidy_terminal_result.c), [contract script](../Tests/Phase3/cli_contract.script).
- **Original iTidy backport:** Apply the same requester-before-I/O and bounded result-encoding rules if the common CLI is backported.

### DEV-011 — Resolve the process-local PROGDIR preset namespace

- **Type:** Bug fix
- **Status:** Implemented and runtime-verified
- **Problem:** The explicit preset-device preflight required every prefix to appear in the DOS list, but `PROGDIR:` is resolved by the process and is not required to be a DOS-list entry.
- **Implementation:** Bypass the DOS-list lookup only for `PROGDIR:` (case-insensitive); retain the fail-before-open check for ordinary explicit devices and assigns.
- **Validation to date:** A retained WinUAE preset copied beside the executable loaded successfully through `PRESET=PROGDIR:phase3-explicit.prefs`, returning RC 0 with one processed folder/two icons and the inline `RECURSIVE=NO SORTBY=NAME` overrides.
- **Relevant source:** [Preset resolver](../src/itidy_script_options.c).
- **Original iTidy backport:** Apply the same special handling if original iTidy uses the process program directory for preset-relative paths.

### Closed transient investigation — Explicit pc1 preset probe

- **Type:** Bug fix
- **Status:** Closed as non-reproducible; no iTidy diagnosis
- **Command:** `pc1:Programming/iTidy2/iTidy/Bin/Amiga/iTidy2/iTidy2 TIDY DRAWER=Work:iTidyP3-20261210/Empty3 PRESET=pc1:Programming/iTidy2/iTidy/Tests/Phase3/phase3.prefs RECURSIVE=NO SORTBY=NAME LIVESYNC=NO SCREENWIDTH=800 SCREENHEIGHT=600 SCREENDEPTH=4 FONTNAME=topaz.font FONTSIZE=8`
- **Build:** 520,076-byte release, SHA-256 `E6A34CEA884DA8312F0C9569ADF0F611639A8DAD6F21460BCD865595DD05636E`.
- **Observed:** Amigent reported no answer in time and the guest remained unreachable through the next wait; no result line or Amiga trace was obtained. This evidence did not establish that the preset path caused the failure.
- **Resolution:** The same command form was rerun against both a preset beside the executable and the retained `Tests/Phase3/phase3.prefs`. Both `pc1:` loads completed with RC 0, one folder/two icons, and the expected inline overrides. The transient guest failure is not reproducible after recovery and requires no source change.

The following issues were identified during review of the Phase 2 shared synchronous processing operation. They concern the current engine, preset handling or build process, and must be resolved before CLI and incoming ARexx integration. None of the fixes below has been implemented as part of creating this log.

See the [ARexx handover](AREXX/ITIDY_AREXX_HANDOVER.md) and [Phase 2 review findings and acceptance checks](AREXX/ITIDY_AREXX_API.md#17-outstanding-phase-2-issues) for supporting context.

### DEV-001 — Bound recursive geometry paths

- **Type:** Bug fix
- **Status:** Implemented and runtime-verified for host boundaries, recursive traversal, rejection behaviour, and volume-root geometry
- **Problem:** The starting drawer is bounded, but recursive descendants can exceed the geometry reader and writer buffers. Volume roots also need space for the `Disk` suffix. Unchecked construction risks buffer overflow or an incorrect target path.
- **Confirmed cause:** The recursive layout and DefIcons walkers built descendants and `.info` paths independently with 512/520-byte locals, while the operation, geometry, and icon paths are bounded at 256 bytes. `SaveFolderSettings` also changed protection bits before proving that its derived `folder.info` or root `Disk.info` target fit and existed. Geometry fallback code could truncate by `snprintf` and then inspect a different path.
- **Implementation:** Added no-truncation join, suffix, `.info`, and disk-object path helpers in [itidy_path_validate.c](../src/itidy_path_validate.c). The layout traversal, DefIcons traversal, icon scanner, pre-scan, near-parent geometry lookup, and `SaveFolderSettings`/`GetFolderWindowSettings` now reject unrepresentable targets. Root geometry consistently uses `Disk` for `GetDiskObject` and `Disk.info` for filesystem preflight/protection.
- **Validation to date:** The GCC `test-path` target passed exact 255-byte storage, one-byte-over rejection, descendant joins, ordinary `.info`, and volume-root `Disk.info`. On the 68000 WinUAE target, a 250-byte starting path (255-byte `.info` target) completed `SUCCESS/NONE`, while the 251-byte starting path was rejected as `FAILED/NONE`; no `.info` appeared and directory protection remained unchanged. A recursive 248-byte parent accepted its 250-byte child and completed `SUCCESS/NONE` with resizing disabled. Adding a 251-byte child was rejected before the geometry write, returning `FAILED/NONE` with no derived `.info`. A dedicated `RAD:` volume with a genuine WBDISK `Disk.info` completed with `Icon processing completed successfully`. Its `Disk.info` changed from SHA-256 `B45AA9D52E7B465615D7DD5C11712D634FCBB60595B6C2827CBA889042678FDA` to `8EE79B72B766381BC2E65C5E9F4A541D7AD6F10CFB14D03633A06375D4484756`, proving both the geometry target and the full successful terminal result.
- **Relevant source:** [Traversal](../src/layout_processor.c), [geometry reading and writing](../src/file_directory_handling.c).
- **Original iTidy backport:** Assessment required. Inspect the original traversal and geometry path construction for the same bounds problem.

### DEV-002 — Preserve replacement failures and uncertain geometry outcomes

- **Type:** Bug fix
- **Status:** Implemented and runtime-verified
- **Problem:** Failure to delete an icon selected for DefIcons replacement can leave the operation reporting success. After a potentially mutating geometry failure, a failed icon lookup can incorrectly classify the write as a harmless skip.
- **Confirmed cause:** A failed `DeleteFile` in replacement mode logged a warning but left the directory result successful. In geometry handling, every non-success save performed a second `Lock`; a target that disappeared after an uncertain `PutDiskObject` could therefore be downgraded to a no-icon skip. The global committed-state aggregation also allowed a later successful write to hide an earlier `UNKNOWN`.
- **Implementation:** Required replacement deletion failures now set the DefIcons error result while preserving completed counts and outcomes. Added an explicit failed-before-write outcome. `SaveFolderSettings` verifies the fully bounded `.info` target before protection changes and reserves `NONE` for confirmed absence; a failed or uncertain established target remains an error. `repoistionWindow` no longer performs a second-path absence check. Global outcome merging now lets `UNKNOWN` remain conservative.
- **Validation to date:** The isolated source-current fault build used for these cases was 499,448 bytes with SHA-256 `04E793ABC35338BBB6CCACF13D86CFA0CE1091D44BAB53F0BF42B73D2533E151`. A one-icon pre-write fault returned `FAILED/NONE`, `icons_saved=0`; the icon remained byte-identical to the pristine fixture (`AC066FD55F57CBF8752CB97C94C208ED9A09FD87D35970E625671C6233967F59`). A second-icon failure returned `PARTIAL/YES`, with seven root icons changed and the failed icon unchanged. A protected required replacement reported `Icon creation had errors (0 created)` and terminal `PARTIAL/YES` while the later icon layout write persisted. A geometry `SHORT_WRITE` left the disposable drawer icon at one byte and returned `FAILED/UNKNOWN` with `icons_saved=8`, proving that uncertainty was retained instead of converted to a skip. A real empty drawer with no `.info` returned `SUCCESS/NONE`.
- **Relevant source:** [DefIcons replacement](../src/deficons/deficons_creation.c), [geometry outcome handling](../src/window_management.c), [operation results](../src/layout_processor.c).
- **Original iTidy backport:** Assessment required per code path. The structured terminal result is part of the iTidy2 extraction; check whether the underlying replacement and geometry error handling also exists in original iTidy.

### DEV-003 — Honour cancellation before post-order drawer icon creation

- **Type:** Bug fix
- **Status:** Implemented and runtime-verified
- **Problem:** A recursive child can finish its last write successfully without another checkpoint. The parent can then create the child's drawer icon before observing cancellation.
- **Confirmed cause:** The checkpoint after recursion ran only when the child returned failure. A successful child fell directly into the parent's post-order `.info` creation.
- **Implementation:** The recursive parent now merges the complete child result first and then calls the shared processing checkpoint unconditionally before any post-order drawer-icon decision. Existing counts and write outcomes therefore survive cancellation.
- **Validation to date:** With `ITIDY_TEST_CANCEL_AFTER_WRITE=1`, recursive DefIcons processed a child `hello.txt`, persisted `Child/hello.txt.info`, reported `CANCELLED/YES`, zero errors and `icons_created=1`, and did not create the parent-side `CancelRoot/Child.info`. This is the intended post-child merge boundary.
- **Relevant source:** [Recursive DefIcons creation](../src/deficons/deficons_creation.c).
- **Original iTidy backport:** Assessment required if the original edition has an equivalent recursive creation and cancellation path.

### DEV-004 — Recover legacy harmonised GlowIcons presets

- **Type:** Bug fix
- **Status:** Implemented and runtime-verified
- **Problem:** Older iTidy2 presets can store the harmonised palette flag with a colour value of 256. Loading does not recover the intended 29-colour GlowIcons selection.
- **Confirmed cause:** General palette validation treated harmonised `256` as invalid and reset the colour count without first recognising the historical representation.
- **Implementation:** v3 preset loading now converts exactly harmonised `256` to `29` before general validation. Flagged `29` remains valid, while unflagged `29` continues through the existing invalid-combination policy and ordinary unflagged `256` remains valid.
- **Validation to date:** On the 497,120-byte runtime release `1520FF70D10F24963B3FD843D50C17BE3DECCFA01A8C7C161FBFAF1B316C7733`, loading and re-saving disposable v3 presets produced: harmonised `256` became `29/flagged`, harmonised `29` remained `29/flagged`, and unflagged `29` followed existing validation and reset to `256/unflagged`. An ordinary unflagged `256` preset remained valid.
- **Relevant source:** [Preset loading](../src/layout_preferences_io.c).
- **Original iTidy backport:** Assessment required only if the original edition supports the same palette option and persisted representation; this may be specific to iTidy2.

### DEV-005 — Separate fault-enabled and release build outputs

- **Type:** Bug fix
- **Status:** Implemented and runtime/build-verified
- **Problem:** Toggling `TESTFAULTS` shares object and executable paths and does not force recompilation. An incremental release build can therefore reuse fault-enabled objects. This is a build risk; it does not establish that the current release executable contains fault hooks.
- **Confirmed cause:** `TESTFAULTS=1` changed compile flags only; all variants used `build/amiga` and `Bin/Amiga/iTidy2/iTidy2`, so make dependency timestamps could retain a fault-enabled object or link into the release destination.
- **Implementation:** Release retains `build/amiga` and `Bin/Amiga/iTidy2`; `TESTFAULTS=1` now uses `build/amiga-faults` and `Bin/Amiga/iTidy2-faults`. The Makefile help and test targets expose the isolated configuration.
- **Validation to date:** The authoritative clean release is 497,120 bytes with SHA-256 `1E30FA6A9C17DA7DDDAE89AC0805C7C9EF3D8B04F5698772DCADBA7F89C45B6C`; the clean isolated fault build is 499,448 bytes with SHA-256 `0FAA45B77180A1A41585CA47EB55C05C9DB923DE627114A74EF63E6225387DDC`. Both release-to-fault and fault-to-release no-clean builds preserved those hashes. The clean release contained neither fault string tested; the isolated fault executable contained them. The clean release also completed an ordinary eight-icon GUI run successfully.
- **Relevant source:** [Build rules](../Makefile), [processing fault hooks](../src/layout_processor.c).
- **Original iTidy backport:** Assessment required if equivalent fault hooks or build switches are present. Output isolation may also be useful when introducing future fault tests.

### Validation follow-up

The Phase 1 binary at commit `8470ee4` (`6FF05C9FEEAD46784255DC041B2C9C5A8F81C364D89D360E74E1C7AAFB507DE3`, 486,596 bytes), the source-current intermediate release `1520FF70D10F24963B3FD843D50C17BE3DECCFA01A8C7C161FBFAF1B316C7733`, and the authoritative clean release `1E30FA6A9C17DA7DDDAE89AC0805C7C9EF3D8B04F5698772DCADBA7F89C45B6C` were compared on disposable fixtures using the same 686x538x4 Workbench environment, font metrics and v3 preset.

For ordinary layout, all eight icon coordinates and the drawer geometry matched. The eight rewritten root `.info` files had different SHA-256 values, so their contents were parsed and decoded rather than classified from hashes alone. DiskObject type/size/flags/activation, current coordinates, stack size, ToolTypes, default-tool and tool-window strings, drawer data, classic planar data, decoded ColorIcon/GlowIcon/NewIcons pixels and palettes, transparency and frameless state matched. The differing bytes were confined to ignored serialized pointer marker fields used to indicate that linked blobs follow; 33 ordinary/DefIcons/root semantic pairs were checked with zero failures.

For DefIcons, pristine Phase 1 and fixed inputs were made timestamp-identical before the run. Both completed successfully and created `Child.info`, `root.txt.info`, and `Child/child.txt.info`. The positions matched (`Child` 10,19; `root.txt` 81,8; `child.txt` 10,8), as did source size/date ToolTypes, iTidy version/kind markers, classic images, decoded ColorIcon pixels/palettes and frameless state. Raw bytes again differ only in ignored serialized pointer markers; semantic failures were zero. No additional layout or DefIcons regression was found.
