# iTidy ARexx Phase 1 baseline

**Executed 10 December 2026.**

## Scope and evidence classes

This document covers Phase 1 of the ARexx implementation plan only:

1. Review of the proposed discovery, preset, synchronous `TIDY`, and terminal-result workflow.
2. Native ARexx and AmigaDOS transport probes.
3. Current iTidy2 GUI Start baselines on disposable fixtures.
4. Current backup/restore comparison.
5. Safe outgoing Workbench ARexx investigation.

No production source was changed. The incoming `ITIDY` port, shared processing entry point, CLI, protected backup format, and live-synchronisation implementation were not implemented.

Evidence is labelled as:

- **Source-reviewed:** directly traced in the current checkout.
- **Native-runtime:** observed with ARexx or AmigaDOS independently of iTidy.
- **Workbench-runtime:** observed through the Workbench ARexx port or a live Workbench window.
- **iTidy-runtime:** observed through the tested iTidy2 executable and its GUI.

## Tested build and environment

### Runtime

- **Host:** Amiga WinUAE, 68030 with 68882 FPU.
- **OS:** AmigaOS 3.2.
- **Kickstart:** 47.111; `exec.library` 47.10.
- **Workbench:** 47.5.
- **Workbench screen:** 800 x 600 x 16.
- **Filesystem/fixture volume:** `Work:` with 4 KB blocks and 8.5 GB free at the start.
- **Dependencies:**
  - `icon.library` 47.5.
  - `rexxsyslib.library` 47.2.
  - LhA 2.15, 68000+.
  - RexxMast/ARexx active.
  - Workbench and `DEFICONS` ARexx ports active.
- **Public ports before iTidy launch:** `WORKBENCH`, `DEFICONS`, `REXX`, `AREXX`, `AMIGENT`, `AssignWedge.port`, `BarClock`, `DOPUS.1`, `ConClip.rendezvous`, and `deficons`. No `ITIDY` port was present.

### Executable identity

- **Amiga path:** `PC:Programming/iTidy2/Bin/Amiga/iTidy2/iTidy2`
- **Host path:** `Bin/Amiga/iTidy2/iTidy2`
- **Version command:** `iTidy 2.0 (Aug 15 2026)`
- **Size:** 486,596 bytes.
- **Host timestamp:** 2026-12-10 13:19:56.
- **SHA-256:** `6FF05C9FEEAD46784255DC041B2C9C5A8F81C364D89D360E74E1C7AAFB507DE3`
- **Repository revision:** `8470ee4`.

The older copied executable at `PC:itidy2/iTidy2/iTidy2` reported `iTidy 2.0 (Mar 06 2026)` and was not used.

## 1. First-command workflow review

### Behaviour matrix

| Proposed command or behaviour | Phase 1 status | Current evidence |
|---|---|---|
| `VERSION` reports application, edition, and API version | Unavailable in current executable | No incoming command port or dispatcher exists. The executable's AmigaDOS `Version` string reports application version 2.0 only. |
| `CAPABILITIES` | Unavailable | Proposal only; no current command host. |
| `GETSTATUS` | Unavailable | Proposal only; current processing is driven by a GUI progress window. |
| `LOADPRESET <file>` | Current GUI equivalent exists; command unavailable | The GUI loaded v3 presets from `PROGDIR:userdata/Settings/<name>`. There is no ARexx `LOADPRESET` command. |
| Synchronous `TIDY <drawer> ...` | Unavailable | The GUI Start handler synchronously calls `ProcessDirectoryWithPreferencesAndProgress()`, but the processing engine reads global GUI preferences and no CLI/ARexx wrapper exists. |
| `GETRESULT` | Unavailable | The GUI produces progress-window text and internal counters only. No terminal result string is stored for a host query. |
| One processing operation per instance | Source-reviewed intent for future host; current GUI equivalent | The modal Start progress loop owns the GUI operation. This is not a tested incoming-port busy policy. |
| `OPTIONS RESULTS` | Native ARexx behaviour tested | Must be used when querying future string-returning commands, but a normal AmigaDOS command did not populate `RESULT`. |
| Proposed RC 0/5/10/11/12/20/21/22/23 | Proposal | Native shell thresholds were tested, but no iTidy command currently maps to these values. |

### Agreement candidates

The following parts are consistent with the source and are suitable first-command decisions:

- **Workflow shape:** discover support, load or choose a preset, make one explicit synchronous tidy request, then retrieve a terminal result.
- **Synchronous boundary:** processing should not return until disk work and any attempted refresh has reached a terminal outcome.
- **Explicit target:** every scripted processing request must name a drawer.
- **Separate query/processing lifecycle:** `VERSION`, `CAPABILITIES`, `GETSTATUS`, `GETRESULT`, `LOADPRESET`, and `TIDY` have distinct dispatch roles.
- **Preset location:** the current GUI already resolves a relative load name under `PROGDIR:userdata/Settings/`. The Phase 1 presets were loaded there by simple filename and synchronised to the GUI.
- **Separate settings state:** the future host needs a staged scripted configuration rather than mutating the GUI preference singleton permanently.

### Proposals, not tested iTidy behaviour

- The API-version literal. The draft requires reporting one, but no numeric value is specified.
- The exact command-token escaping and reversible result-string encoding.
- Duplicate-option rejection and malformed-quoting policy.
- Simple-name versus explicit absolute/assigned preset syntax for the ARexx/CLI surfaces.
- The proposed numeric RC mapping and its exact installer behaviour after `FAILAT`.
- Target environment overrides, inline option precedence, and operation-result attribution.

### Source findings relevant to Phase 2

- The current GUI Start action writes the selected controls back to the global preferences before processing: [main_window.c](../../src/GUI/main_window.c).
- Processing is synchronous, but `ProcessDirectoryWithPreferences()` reads global preferences and GUI progress/cancellation state: [layout_processor.c](../../src/layout_processor.c).
- DefIcons creation runs before the per-drawer layout archive and can warn and continue if ARexx or templates are unavailable.
- Backup session initialisation and per-folder backup failures are non-gating. Current processing continues without backup or after an unsuccessful folder archive.
- The zero-icon path resizes a drawer and returns before `BackupFolder()` is called.
- Existing restore reports success after at least one archive restores, even if other catalog entries fail.
- The executable contains outgoing ARexx clients for DefIcons and Workbench `INFO`, not an incoming `ITIDY` host dispatcher.

## 2. Native ARexx and AmigaDOS probes

These are transport observations only. None is an iTidy command test.

### ARexx

The basic probe was:

```rexx
OPTIONS RESULTS
SAY "ARexx active"
ADDRESS COMMAND 'Echo "quoted native path probe"'
SAY "RC=" || RC || "; RESULT=" || RESULT
```

Observed:

- `RC=0`.
- `RESULT` was still an undefined literal (`RESULT`) after an ordinary `Echo` command.
- `OPTIONS RESULTS` therefore does not guarantee a string from a host that does not return one.

Path probes used:

```rexx
OPTIONS RESULTS
path = 'T:Phase 1/a file.txt'
ADDRESS COMMAND 'List "' || path || '"'
SAY "constructed_rc=" || RC
ADDRESS COMMAND 'List ' || 'T:Phase 1/a file.txt'
SAY "unquoted_rc=" || RC
```

Results:

- Quoted path: `RC=0`.
- Unquoted path: `LIST: Could not get information for "T:Phase"` and `RC=20`.
- Constructing `List "<path>"` round-tripped the space-containing path.
- A missing quoted path returned `RC=20`; `RESULT` remained undefined.

### AmigaDOS return-code handling

`T:phase1_rc5`:

```text
Echo "probe rc5"
Quit 5
```

`IF` probe:

```text
Echo "BEGIN"
Execute T:phase1_rc5
IF WARN
    Echo "WARN branch"
ELSE
    Echo "NOT WARN"
ENDIF
Execute T:phase1_rc5
IF ERROR
    Echo "ERROR branch"
ELSE
    Echo "NOT ERROR"
ENDIF
Execute T:phase1_rc5
IF FAIL
    Echo "FAIL branch"
ELSE
    Echo "NOT FAIL"
ENDIF
Quit
```

Observed output:

```text
BEGIN
probe rc5
WARN branch
probe rc5
NOT ERROR
probe rc5
NOT FAIL
```

Therefore RC 5 is `WARN` under this shell, not `ERROR` or `FAIL`.

`FAILAT 5` aborted during the nested `Execute`:

```text
FAILAT5 BEGIN
probe rc5
Quit failed returncode 5
```

The host tool observed script RC 5.

With `FAILAT 6`, the same RC 5 was below the threshold and the wrapper continued to its next `Echo`. This confirms that an installer cannot assume an explicit post-command RC branch will run under a stricter `FAILAT` inherited or selected by the script.

## 3. Fixture recipes and GUI options

All fixtures were copied, not moved, from existing test material.

### Common fixture root

```text
Work:iTidyP1-20261210
```

The source icon set was:

```text
PC:Programming/iTidy2/TestsIcons/test-icons/
PC:Programming/iTidy2/TestsIcons/test-icons.info
```

Untouched controls were retained at:

```text
Work:iTidyP1-20261210/Controls/
```

Presets were native GUI v3 preset files under:

```text
PROGDIR:userdata/Settings/
```

The baseline presets were exact copies of the application default structure with only the recorded fields changed.

Common GUI values:

- Grouping: Folders First.
- Sort By: Name.
- Window Position: Center Screen.
- Logging: Disabled.
- Advanced settings: factory defaults.
- No command-line or future ARexx/CLI path was used.

### Single-drawer recipe

Fixture:

```text
Work:iTidyP1-20261210/Single
```

Settings:

```text
Include Subfolders = OFF
Back Up Layout Before Changes = OFF
Create Icons During Tidy = OFF
```

The drawer contained eight root-level icon-bearing objects copied from `TestsIcons/test-icons`, plus their copied subdrawers.

Before and after evidence:

| File | Before X,Y | After X,Y | Before MD5 | After MD5 |
|---|---:|---:|---|---|
| `alpha.info` | 8,23 | 10,8 | `A7EC8E0E968CFA28F6A9E5BB99DD3881` | `DD879C9A0A9AE091D3C8ED8E8CA03473` |
| `AQUARIUMBACKGROUND.HAM.info` | 100,4 | 136,96 | `4806E946BC91A410700B1F2FCCA700E7` | `43FD45156ADB63DF407816F2B9A32505` |
| `ColorIcons.info` | 199,23 | 140,8 | `D433E813FE6121C4B9DF31F559C99428` | `1A848A3F75CD386A561B230110CD731D` |
| `MUI.info` | 272,23 | 266,8 | `03F1E79E0ADEB707B01EE7129D4AE0CB` | `EC0D4F1C92A58C86ADEB1EBBFBFF637E` |
| `Newicons.info` | 8,64 | 12,52 | `A10BC21E4A7DA8492C9C1913B6709982` | `A42678FA30732187EAED0228E841A919` |
| `OS1.3.info` | 103,64 | 138,52 | `9B34C5E471F65435856416E41DF2B2AD` | `05E17ED2E5CADBF7D2B6D083D309B931` |
| `OS3.info` | 199,64 | 266,52 | `F1C9C6B7248F65F4FDC2528E4C5053DE` | `FD8695F2493DB40B8C32D80ECCD9B897` |
| `OS4.info` | 272,64 | 10,105 | `FBC5EECBCF15F419BC1BC99F0741FDCF` | `2E3D3A0652443604841864FB6F29F2A0` |

iTidy GUI progress:

```text
Found 8 icons
Layout: 3 cols x 3 rows
Folders processed: 1
Icons processed: 8
Icon processing completed successfully!
```

The parent-side `Single.info` changed from `E5E70FAB9CB67C94C1D2D14F89D8671B` to `3EFB0C1215C4473935C2E40F9AEB39BD`, confirming saved window data was rewritten as well as child icon positions.

### Recursive parent/child recipe

Fixture:

```text
Work:iTidyP1-20261210/Recursive/Parent/Child
```

Both parent and child received copied icon sets. Settings were the same as the single-drawer case except:

```text
Include Subfolders = ON
```

Observed:

```text
Folders processed: 16
Icons processed: 55
Total time: 2 seconds
Icon processing completed successfully!
```

The child drawer icon is represented in the parent as `Parent/Child.info`. It changed from no stored icon position (`0x80000000` for both coordinates) to position `81,8`.

The parent-side `Parent.info` MD5 changed from `E5E70FAB9CB67C94C1D2D14F89D8671B` to `2F6BC3C68E9E1EE74A20A7B25BD71931`.

### Empty-drawer recipe

Fixture:

```text
Work:iTidyP1-20261210/Empty
Work:iTidyP1-20261210/Empty.info
```

The drawer had no contents. Its existing parent-side `.info` was present.

Settings:

```text
Include Subfolders = OFF
Back Up Layout Before Changes = OFF
Create Icons During Tidy = OFF
```

Observed:

```text
Scanning for icons...
No icons found in directory
Resizing to default empty folder size...
Folders processed: 0
Icons processed: 0
Icon processing completed successfully!
```

`Empty.info` changed from `E5E70FAB9CB67C94C1D2D14F89D8671B` to `093AD304EC101EFEF1E30F9FA105DBC6`.

This is an actual Phase 1 limitation finding: a saved geometry write occurred even though the backup path was disabled, and source review shows that this zero-icon return occurs before a per-folder backup would be made if backup were enabled.

### DefIcons creation and replacement

Fixture:

```text
Work:iTidyP1-20261210/DefIcons
```

Initial files:

```text
notes.txt
readme
script.rexx
```

Creation run settings:

```text
Create Icons During Tidy = ON
DefIcons replacement = OFF
Back Up Layout Before Changes = OFF
```

Observed:

```text
--- ascii ---
Rendering icon for: notes.txt
--- doc ---
Rendering icon for: readme
--- rexx ---
Rendering icon for: script.rexx
Created 3 icon(s) in current folder
```

The run then found three icons, laid them out at `2 cols x 2 rows`, and completed successfully.

For replacement, the second preset enabled both iTidy thumbnail replacement and iTidy text-preview replacement. Each existing icon contained the `ITIDY_CREATED` marker, so this was a valid replacement case rather than replacement of an arbitrary user icon.

All three files were replaced:

| File | Created-run MD5 | Replacement-run MD5 | `ITIDY_CREATED` after |
|---|---|---|---|
| `notes.txt.info` | `AD2AF7FF8D401EF6D2E9B86B25F764AD` | `1496862271068DD275D1FD88BF2599B0` | Yes |
| `readme.info` | `27296EDAFE4515406DFB4EB1D21FDA65` | `11A8084ECE5FF34E678E2651F1B9C590` | Yes |
| `script.rexx.info` | `6929E72F7A80B3FA5717A42A6290E478` | `2C931EE62C2877EE6CE3B35AF26A5631` | Yes |

No backup was enabled for this creation/replacement run. The current source risk remains: replacement can delete an existing marked icon before the new output is successfully prepared and is logged as created rather than as an original-present replacement.

### Saved geometry, backup, and restore recipe

Fixture:

```text
Work:iTidyP1-20261210/Geometry
Work:iTidyP1-20261210/Geometry.info
```

The geometry fixture used the same eight-icon root content as the single fixture.

Settings:

```text
Include Subfolders = OFF
Back Up Layout Before Changes = ON
Create Icons During Tidy = OFF
```

The GUI created:

```text
PROGDIR:Backups/Run_0007
```

Run 0007 reported:

- 8 icons.
- 1 folder backed up.
- 5,380 archived bytes.
- 1 archive: `000/00001.lha`.
- 0 failed backups.

The catalog recorded the pre-tidy saved geometry:

```text
425x159+146+193
View mode: 0
```

The archive contained exactly the eight root-level `.info` files. It did not contain the target drawer's own parent-side `Geometry.info`.

#### Restore With Windows

Observed GUI status:

```text
Successfully restored Run_0007
1 folder(s) restored
0 failed
```

All eight archived child icons were restored byte-for-byte to their pre-run MD5 values.

On a fresh open, the Geometry drawer reopened at:

```text
Left 146, Top 193, Width 425, Height 159
```

This matches the catalogued rectangle.

The parent-side `Geometry.info` did not return to its original bytes:

```text
Original:       E5E70FAB9CB67C94C1D2D14F89D8671B
After tidy:     AD517CFF2ADC507A5A4D076ABDD20DE8
With Windows:   AD19A2BA95C6541085643CDD825589D5
```

The catalog view mode was 0 before Run 0007, but a following backup created by the same executable recorded VM 1 immediately after this restore. The restored rectangle was correct, but saved view-mode restoration was not.

#### Restore Icons Only

Starting from a fresh re-tidy state, Run 0007 was restored with Icons Only. It again recovered all eight archived icons byte-for-byte.

The subsequent backup (`Run_0009`) showed that the saved rectangle remained `425x159+146+193`. The parent-side `Geometry.info` checksum was `20278663BBACFDAA9A6DAAF37CB10B37`, distinct from the original and from the post-tidy file; byte-level parent-icon preservation was not achieved.

### Backup conclusion

The current legacy backup can recover the selected archive's `.info` bytes and the catalogued rectangle in this simple fixture. It does not meet the proposed protected `BACKUP=YES` contract because:

- The target drawer's own parent-side `.info` is outside the archive.
- The empty-drawer geometry path can mutate before any per-folder archive.
- DefIcons runs before layout backup and replacement is not recorded as original-present.
- Backup creation and archive/catalog/manifest failures can be non-gating.
- Restore success can be reported from partial archive success.
- With Windows did not restore the catalog view mode.
- No original protection metadata or file identity is part of the current guarantee.

## 4. Outgoing Workbench ARexx findings

### Discovery

`HELP` on the running `WORKBENCH` port returned:

```text
ACTIVATEWINDOW CHANGEWINDOW DELETE FAULT GETATTR HELP ICON INFO KEYBOARD LOCKGUI
MENU MOVEWINDOW NEWDRAWER RENAME RX SIZEWINDOW UNLOCKGUI UNZOOMWINDOW VIEW WINDOW
WINDOWTOBACK WINDOWTOFRONT ZOOMWINDOW
```

The local `REXX:AutoArrangeIcons.rexx` confirmed the native command forms:

```rexx
GETATTR OBJECT WINDOWS.ACTIVE
MENU WINDOW "<active-window>" INVOKE WINDOW.UPDATE
```

The discovery was completed before any refresh or geometry command was used.

Opening a known drawer by full path was also tested. This Workbench 47.5 accepts:

```text
WINDOW "<full-drawer-path>" OPEN
```

The command returned RC 0 and opened the requested drawer. No cleanup or snapshot menu item was invoked.

### Active window lookup

With a non-Workbench window active, `GETATTR OBJECT WINDOWS.ACTIVE` returned an empty result.

With the test drawer active, it returned:

```text
Work:iTidyP1-20261210/Geometry
```

This is usable for explicit path resolution only when a Workbench drawer is actually active.

### `CHANGEWINDOW`

Keyword-style probes returned RC 10:

```text
CHANGEWINDOW NAME "<path>" LEFT ... TOP ... WIDTH ... HEIGHT
CHANGEWINDOW WINDOW "<path>" LEFT ... TOP ... WIDTH ... HEIGHT
```

The tested Workbench 47.5 / `workbench.library` 47.42 form was positional:

```text
CHANGEWINDOW "<path>" <left> <top> <width> <height>
```

The command:

```text
CHANGEWINDOW "Work:iTidyP1-20261210/Geometry" 250 210 390 170
```

Moved the open live drawer exactly to 250,210 with 390 x 170 dimensions.

The parent-side `.info` MD5 immediately before and after this live move was identical:

```text
A910FAE77E23835AA5100EAECEC4CD60
```

Saved geometry and live geometry are therefore independently mutable in this environment.

### `WINDOW.UPDATE`

Creating a missing root drawer icon and sending:

```text
MENU WINDOW "Work:" INVOKE WINDOW.UPDATE
```

caused the `iTidyP1-20261210` icon to appear in the already-open `Work:` window. That is an observed parent-content refresh.

For the live Geometry window, one child `.info` was copied externally from the untouched control, leaving the live Workbench cache at its previous iTidy position. Sending:

```text
MENU WINDOW "Work:iTidyP1-20261210/Geometry" INVOKE WINDOW.UPDATE
```

reloaded the saved child position: the alpha label moved from screen Y 257 to Y 272. The live Geometry window stayed at 250,210 and 390 x 170.

This confirms:

- Disk content and Workbench live state can be independently observed.
- `WINDOW.UPDATE` refreshed content.
- The tested update preserved live geometry.

### Actual iTidy writes with open drawers

While the Geometry drawer was open, a subsequent GUI Start changed the disk icon positions and the live labels showed the new three-column layout without a separate manual update in the recorded observation. The open drawer stayed at its pre-existing live rectangle.

Saved geometry later measured by the backup catalog was:

```text
369x195+215+202
```

The live drawer had separately been moved by `CHANGEWINDOW`, proving the saved `.info` geometry was not overwritten from live Workbench state.

### Both-open recursive parent/child and restore

After the first WinUAE session failed to answer Amigent, the emulator was terminated and restarted by the user. On reconnect, Workbench 47.5, the Workbench/ReAction ports, and Amigent all reported the original environment again. The following case was then completed on a fresh fixture:

```text
Work:iTidyP1-20261210/Live/Parent
Work:iTidyP1-20261210/Live/Parent/Child
```

Both drawers were open before the recursive GUI Start:

- Parent live rectangle: 146,193 and 425 x 159.
- Child live rectangle: 146,193 and 425 x 159.
- Parent contained the Child drawer icon in addition to its copied test icons.
- GUI settings: recursion on, backup on, DefIcons off, Folders First, Name, Center Screen.

The run created a follow-up `Run_0007` containing 16 successful archive entries for the Parent tree and reported 0 failed backups. Its first two catalog rows were:

```text
Parent: 9 icons, 425x159+146+193, VM 0
Child:  8 icons, 425x159+146+193, VM 0
```

After the actual iTidy writes:

- The open Child window immediately displayed the tidied three-column icon layout without an explicit update command.
- The open Parent window immediately displayed Child at screen position 248,240.
- The disk `Parent/Child.info` position changed from no stored position to 81,8.
- Both open window rectangles remained 146,193 and 425 x 159.

#### Parent cache with both windows open

The original `Child.info` was then copied back externally, without a Workbench snapshot or cleanup command.

While Child remained open:

- Parent still displayed Child at 248,240.
- `WINDOW.UPDATE` on Parent still left Child at 248,240.
- The open Child window remained at its live geometry.

After Child was closed, sending the same Parent update moved the cached Child icon to screen position 486,236. Reopening Child used that parent icon and opened the child at 146,193 and 425 x 159.

This is a measured cache dependency: Parent refresh did not replace the open child object's cached icon state, but refreshed it after the child window closed.

#### Restore with both windows open

The follow-up Run 0007 was restored With Windows while Parent and Child were both open. The GUI reported:

```text
Successfully restored Run_0007
16 folder(s) restored
0 failed
```

Immediately after restore, without an explicit update command:

- Child displayed the original pre-tidy icon positions.
- Parent displayed Child at 486,236 and the other original positions.
- Both live window rectangles remained 146,193 and 425 x 159.

Explicit `WINDOW.UPDATE` calls to Child and Parent then completed without a further visible content or geometry change. Amigent remained online, and its status after these calls showed approximately nine minutes uptime with normal memory and ports.

Disk checks confirmed that original icon coordinates were restored:

| File | Before tidy | After tidy | After restore |
|---|---:|---:|---:|
| `Parent/Child.info` | no stored position | 81,8 | no stored position |
| `Parent/alpha.info` | 8,23 | 10,8 | 8,23 |

The restored `.info` files were not byte-identical to the originals. Later catalog geometry writes still changed the bytes of drawer icons:

```text
Parent/Child.info
  original: E5E70FAB9CB67C94C1D2D14F89D8671B
  restored: 81FB3B683B29434EB5D163FC20239BB6

Parent/alpha.info
  original: A7EC8E0E968CFA28F6A9E5BB99DD3881
  restored: 75E42F4EB91846E72940B99FDB2AB131
```

This completes the requested disk, live-window, parent-cache, and restore/refresh separation. The observable restore was successful for positions and rectangles in this fixture, but it did not establish byte-level protected recovery of drawer icons.

### WinUAE stability follow-up

In the first session, immediately after the successful Geometry `WINDOW.UPDATE` observation, the Amigent connection dropped while a following evidence-file transfer was attempted. WinUAE remained present, but `amigentd` was no longer reachable and the emulator registers showed execution at PC `0x6672616D` with ASCII/data-like register contents. Resuming and pausing WinUAE did not restore the agent, and WinUAE had no configured power-cycle control.

After the emulator restart, the same update command, an actual recursive tidy, a both-open parent/cache test, and a 16-folder restore were repeated successfully. Amigent remained reachable after the explicit Child and Parent updates.

The first failure therefore remains an isolated emulator/session event; causality was not reproduced and there is no current Phase 1 blocker on `WINDOW.UPDATE`.

## 5. Reproduction summary

1. Create `Work:iTidyP1-20261210`.
2. Copy `TestsIcons/test-icons.info` to `Work:iTidyP1-20261210.info` if the fixture root must be visible in an open Workbench window.
3. Copy `TestsIcons/test-icons/#?` into `Single`, `Recursive/Parent`, `Recursive/Parent/Child`, and `Geometry`.
4. Copy `test-icons.info` to `Single.info`, `Recursive/Parent.info`, `Recursive/Parent/Child.info`, `Empty.info`, and `Geometry.info`.
5. Keep an untouched `Controls` copy of each fixture.
6. Create `DefIcons/notes.txt`, `DefIcons/readme`, and `DefIcons/script.rexx` without companion `.info` files.
7. Save a default GUI preset, copy it, and change only the native v3 structure fields needed for the target path, recursion, backup, DefIcons creation, and replacement switches.
8. Load each preset with **Presets > Open Preset**, verify the GUI controls, and press **Start**.
9. Capture the progress window, `.info` bytes/checksums, parsed `CurrentX`/`CurrentY`, and saved/live geometry before and after.
10. For the both-open case, create `Live/Parent/Child`, copy the same source set into both levels, and open both with `WINDOW "<full-drawer-path>" OPEN`.
11. Run the recursive preset on Parent with backup enabled while both windows remain open, then copy the original `Child.info` externally to create a deliberate parent-cache mismatch.
12. Update Parent first with Child open, then after closing Child; reopen Child and record the resulting live geometry and parent icon position.
13. For restore, select the matching Run 0007 in **Restore backups** and choose With Windows or Icons Only. The exact run number depends on which earlier disposable backup runs remain.
14. For Workbench, use `HELP`, `GETATTR OBJECT WINDOWS.ACTIVE`, `CHANGEWINDOW`, and `MENU WINDOW "<path>" INVOKE WINDOW.UPDATE` only. Do not use cleanup or snapshot commands.

The original copied icon set already contains deliberate non-grid positions, so no fixture-specific icon-coordinate editor is required.

## 6. Open decisions and blockers for Phase 2

### Public contract

1. Assign an explicit API-version value.
2. Freeze command escaping and result encoding after round-trip native tests, including printable delimiters and paths with spaces.
3. Decide whether simple preset names are the only cross-edition form and how external preset paths are required to identify a device or assign.
4. Confirm whether `RC=5` is acceptable as the unsupported status given its native `WARN`/`FAILAT 5` interaction.
5. Define exactly what `RESULT` is before and after a nonzero host command.

### Current executable availability

The following are unavailable now and must not be described as tested:

- Incoming `ITIDY` port.
- All incoming commands.
- CLI `TIDY`.
- Machine-readable terminal results.
- Scripted preset staging and precedence.
- Busy, cancel, and last-result ownership.

### Backup

1. The current backup is a useful legacy baseline only, not the proposed protected guarantee.
2. Empty drawers, parent-side drawer icons, volume icons, and DefIcons replacement need protection before the first write.
3. View mode, flags, protection bits, file identity, manifest flushing, and partial restore status require a shared write/recovery boundary.

### Workbench

1. Decide how `LIVESYNC=AUTO` proves compatibility and how an update that succeeds for content but fails for geometry is reported.
2. Define the parent-cache policy when the child remains open: a Parent update alone did not replace the open child's cached icon.
3. Decide whether live synchronisation should close/reopen, defer, or explicitly report a still-open parent/child cache conflict.

## Bottom line

Phase 1 established the GUI baseline successfully for the ordinary drawer, recursion, empty drawer, DefIcons creation/replacement, backup, both restore modes, saved versus live geometry, both-open parent/child caching, and restore followed by outgoing `WINDOW.UPDATE` calls. The first incoming iTidy command workflow remains wholly proposed and unavailable in the tested executable. The most important Phase 2 inputs are the legacy backup's lack of protected-write semantics, the view-mode restore mismatch, and Workbench's dependency on closing an open child before a Parent update reloads that child's cached icon.
