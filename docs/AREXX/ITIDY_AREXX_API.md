# iTidy ARexx and CLI specification

**Review draft · 10 December 2026.** Synchronous processing is an agreed design decision. Command syntax, return codes and the remaining interface choices are proposals for review. The implementation status below distinguishes the current CLI and incoming discovery host from the remaining planned commands.

The interface supports ARexx automation (including Amigent), unattended AmigaDOS scripts, the optional Workbench **Tools > iTidy Folder** action, and installers such as ClassicWB, BestWB and HstWB. Keep the common interface practical on a stock 68000.

**Phase 3 implementation status:** iTidy2 now implements the `TIDY` CLI route,
per-operation preset/override resolution, explicit/AUTO target metrics, DOS
requester suppression, terminal result formatting and native RCs. It does not
yet advertise live synchronisation. Protected `BACKUP=YES` is deliberately fail-closed on every filesystem in the
current build and reports `DEPENDENCY_UNAVAILABLE` until the hard-link identity
and section 16 release cases are verified.

**Phase 4 implementation status:** The iTidy2 GUI registers `ITIDY` by default,
or an uppercase-normalised `PORT` startup override. Port names start with an
ASCII letter, contain only letters, digits, `.`, `_` or `-`, and are at most
63 characters long. Shell accepts `PORT=name` or `PORT name`; a Workbench
`PORT` ToolType is also supported. Registration requires RexxMast and
`rexxsyslib.library`, and failure leaves the GUI available with a diagnostic.
The host implements only `VERSION`, `HELP`, `CAPABILITIES`, `GETSTATUS`,
`GETRESULT` and idle `QUIT`; all options and planned mutation commands are
unavailable. `HELP OPTION` explicitly labels its planned list unavailable.
Before any operation, `GETRESULT` returns `STATUS=NONE`; Phase 4 cannot execute
an operation. Incoming requests are dispatched in the main GUI wait loop and
may remain queued throughout secondary windows, modal requesters, processing
and other nested calls. There is no busy-time dispatch, cancellation or live
synchronisation. Shutdown removes the public port and replies BUSY to queued
valid requests; QUIT replies first. See the [runtime report](../../tests/Phase4/phase4_runtime_report.txt)
for tested coverage and limitations. The focused Phase 4 lifecycle exit checks
have passed; Phase 3 and protected release work remain open.

The feature inventory comes from the [iTidy2 manual](https://github.com/Kwezza/iTidy/blob/main/docs/manual/iTidy2.md) and the local manuals and source reviewed at iTidy2 `6920c46` and original iTidy `3ea93d5` (release branch `v1`). The project overview, backup architecture, original ARexx proposal and Workbench findings provide design and test context. Source observations below apply to those checkouts. Where earlier drafts suggest asynchronous processing, this draft supersedes them.

## 1. Common interface

- iTidy2 is the first implementation. Backport the applicable contract to original iTidy, with identical meanings, option names, arguments and return codes. Maintain shared documentation and conformance scripts. Each edition can use its own small dispatcher and option table. Share C modules where useful.
- Both editions default to the `ITIDY` port. An optional startup `PORT` override permits coexistence. An occupied name causes registration to fail without displacing the other host. Outgoing commands to the OS-owned `WORKBENCH` port have independent availability.
- Command names, option names and enum values are case-insensitive. Preserve the spelling of paths and free-form values. Quote values containing spaces. ARexx uses a positional drawer for `TIDY`; AmigaDOS uses `DRAWER=`. Use `NAME=value` for per-operation overrides on both surfaces, including explicit `RECURSIVE=YES|NO`. Reject duplicate options and malformed quoting. Native AmigaDOS template and escaping rules for both surfaces need round-trip tests.
- First CLI entry point under review is `iTidy TIDY DRAWER=<path> [PRESET=<file>] [NAME=value ...]`. Processing invoked from CLI runs unattended by default. ARexx processing is also noninteractive, even when the host has a GUI. A target drawer is always explicit. CLI and ARexx share options and operation semantics without requiring a CLI equivalent for port or session commands.

### Synchronous execution

Every processing command returns after the operation, including required disk work and any attempted live refresh, has reached a terminal outcome. ARexx retains the incoming processing message until then. AmigaDOS returns control to the calling script at that point. The initial interface excludes asynchronous jobs, IDs, application queues, dedicated workers, background polling, wait commands, completion callbacks and multiple simultaneous operations in one instance.

Integrate the incoming port signal into the existing event loop, with no periodic wakeups for ARexx while idle. iTidy2's main handler already waits on a ReAction signal and Ctrl-C (`src/GUI/main_window.c`). Its processing code pumps progress-window events and checks cancellation at selected boundaries (`src/layout_processor.c`). Those checkpoints are candidates for a lightweight hook usable without a progress window. Audit modal loops and expensive calls before publishing responsiveness or cancellation support.

At a checkpoint, if implemented, service only `VERSION`, `GETSTATUS`, `GETPROGRESS` and `CANCEL`. Other commands serviced during processing return `BUSY`, including settings changes, starting another operation, restore and quit. `CANCEL` acknowledges a cooperative cancellation request. The original processing reply carries the terminal status and reports changes already committed. A different caller must send in-flight status or cancel commands while the initiating script waits. Replies may be delayed until a checkpoint, and a host without checkpoint dispatch may only see a queued message after the operation ends. Optional checkpoint commands must be advertised explicitly. ARexx itself imposes no fixed command deadline. External clients such as Amigent may impose one, and a client timeout does not cancel processing.

Reply exactly once to every received message on normal completion, failure, cancellation or orderly shutdown. While idle, `QUIT` replies before exit. Orderly shutdown stops accepting new messages, replies to messages already received or queued, and keeps any in-flight message and library state valid until ownership is resolved. Outgoing Workbench replies must remain distinct from incoming iTidy commands.

Use the existing `ProcessDirectoryWithPreferences()` path, layout and icon writers, thumbnail kernels, and backup/restore modules. The GUI, CLI and ARexx should feed the same validation and processing logic within each edition. The current engine uses global preferences and GUI progress wiring. A validated per-operation snapshot and an optional progress/cancel hook are design seams to investigate. Also test separate processes targeting the same drawer, since the host's busy state only serialises work inside its own instance.

### Settings lifetime and precedence

In a host, staged script settings start from scripting factory defaults and last until `LOADPRESET`, `RESETOPTIONS`, or host exit. `LOADPRESET` replaces the staged configuration atomically with defaults overlaid by the loaded preset. A failed load leaves the previous configuration intact. `SETOPTION` changes an individual staged option. `RESETOPTIONS` restores the scripting defaults and preserves the staged diagnostic logging level, matching the GUI's reset-all treatment of that setting. A loaded preset and subsequent changes never overwrite GUI preferences. `SAVEPRESET` explicitly writes the staged settings to the chosen file.

For ARexx, `TIDY "<drawer>"` uses staged settings with operation arguments applied last. `TIDY "<drawer>" PRESET=<file>` instead uses factory defaults overlaid by that preset, followed by operation arguments, and leaves the staged state intact. The latter form keeps independent callers from interleaving a shared sequence of `SETOPTION` calls. CLI starts with factory defaults for each invocation, overlays `PRESET` if supplied and applies explicit arguments last. Include the resolved target metrics and distinguish stored, inactive values from effective options in operation results. Cross-option checks run against the final snapshot before processing changes files.

Proposed preset resolution uses simple names (including an explicit filename extension) under `PROGDIR:userdata/Settings/`. Require a device or assign for paths outside that directory so CLI and ARexx resolve them consistently. A preset's internal format may vary by edition. The supported path syntax and cross-edition interchange are review items.

### Return codes and capabilities

The proposed codes below mean the same thing in ARexx `RC` and the CLI exit status. Validate their behaviour with AmigaDOS `IF WARN`, `IF ERROR`, `IF FAIL` and `FAILAT`, including the effect of RC 5 in installation scripts.

| RC | Status | Meaning |
|---:|---|---|
| 0 | OK | Requested work completed. Optional live sync may be skipped or warn. |
| 5 | UNSUPPORTED | Recognised command, option or value absent from this implementation. Request rejected before writes or staged changes. |
| 10 | INVALID_ARGUMENT | Invalid value, unknown option, malformed syntax or conflicting arguments. |
| 11 | UNKNOWN_COMMAND | Unrecognised verb. |
| 12 | DEPENDENCY_UNAVAILABLE | Implemented functionality requires a missing dependency, such as LhA or an explicitly requested font. No processing changes committed. |
| 20 | FAILED | Processing failed with no changes committed, or the host cannot confirm which changes persisted. Report the known state. |
| 21 | BUSY | Request rejected while another operation owns the engine. |
| 22 | CANCELLED | The active operation stopped at a cancellation boundary. Committed changes may remain. |
| 23 | PARTIAL | Processing left committed changes and one or more required steps failed. Inspect the result before retrying. |

Strict validation is the default and sole initial policy. A portable script can query support before requesting an optional feature or handle `UNSUPPORTED` explicitly. The host rejects recognised unsupported settings in command arguments and presets. Unknown preset formats also fail explicitly. Required backup and target overrides follow the same rule. Capability queries report support for the current build. Runtime dependency checks still apply, and an unsupported known feature remains distinguishable from a typo. Defer automatic preset filtering until a concrete interchange use case exists.

Use `OPTIONS RESULTS` for ARexx queries that return strings. Check RC before reading RESULT. A successful `GETRESULT` returns the stored terminal outcome even if the processing command returned a nonzero RC. This follows the successful-reply rules in the [AmigaOS ARexx special variables reference](https://wiki.amigaos.net/wiki/AmigaOS_Manual%3A_ARexx_Special_Variables).

Keep one last-result record per ARexx host for completed scripted processing. A recognised processing command admitted to the engine replaces the record when it finishes, including on preflight failure or cancellation. Parse errors, unsupported requests rejected at dispatch, busy rejections and query commands leave it alone. Before the first accepted operation, `GETRESULT` returns `STATUS=NONE`. Independent callers should serialise their processing and result retrieval when they need reliable attribution. A single CLI invocation emits its own report before returning.

Use bounded, machine-readable `KEY=value` fields in the report, with a fixed encoding for quoted strings and escaped delimiters to be agreed before release. Report operation, terminal status and RC, target, effective settings, folders/icons processed, icons moved/created, errors, warnings, backup reference, committed changes and live-sync status where applicable. Use explicit unknown/unavailable values where the engine cannot provide a trustworthy count. Disk and Workbench outcomes are separate fields. A successful disk run with optional live refresh unavailable still returns RC 0 and records the reason. Required processing failures take precedence over optional refresh warnings.

## 2. Command catalogue

**Core** is the common interface target. **Extended** exposes existing application functionality in a later increment, with edition availability advertised per command or option. **Stretch** is deferred work. Angle brackets denote required arguments and square brackets denote optional arguments.

| Command | Arguments / result | Priority |
|---|---|---|
| VERSION | Application version, edition, API version | Core |
| HELP | `[<command> \| OPTION [<name>]]`; syntax and availability, or option names, values, defaults and dependencies | Core |
| CAPABILITIES | With no arguments, list supported commands and options. `COMMAND <name>` or `OPTION <name> [<value>]` returns `YES` or `NO` for recognised items. Unknown names or values return RC 10. | Core |
| GETSTATUS | `IDLE` or `BUSY` with current operation | Core |
| GETPROGRESS | Most recent checkpoint counters during processing, or `IDLE`. Total may be unknown. | Optional checkpoint support |
| GETRESULT | Last operation summary; disk and live status separately | Core |
| SETOPTION | `<name> <value>`; validate and stage | Core |
| GETOPTION | `<name>`; return staged value | Core |
| RESETOPTIONS | Restore staged defaults, retaining the staged diagnostic logging level | Core |
| LOADPRESET | `<file>`; validate and atomically replace staged options | Core |
| SAVEPRESET | `<file> [OVERWRITE]`; explicit persistence | Core |
| TIDY | `<drawer> [PRESET=<file>] [NAME=value ...]`; process one drawer or tree synchronously | Core |
| QUIT | Exit if idle; reject while busy | Core |
| CANCEL | Request cooperative cancellation at a supported checkpoint | Optional checkpoint support |
| SCANDEFAULTTOOLS | `<drawer> [RECURSIVE=YES/NO]`; use staged recursion or explicit override | Extended |
| LISTDEFAULTTOOLS | `[ALL/VALID/MISSING]` | Extended |
| GETDEFAULTTOOLFILES | `<tool> [OFFSET=n LIMIT=n]` | Extended |
| GETSYSTEMPATH | Return directories searched by tool scanner | Extended |
| CLEARDEFAULTTOOLCACHE | Clear scan cache | Extended |
| LOADDEFAULTTOOLCACHE | `<file>` | Extended |
| SAVEDEFAULTTOOLCACHE | `[file] [OVERWRITE]` | Extended |
| EXPORTDEFAULTTOOLS | `<file> MODE=TOOLS/FILES [OVERWRITE]` | Extended |
| REPLACEDEFAULTTOOL | `<oldtool> <newtool> [BACKUP=YES/NO] CONFIRM=YES`; batch using explicit scan scope | Extended |
| SETDEFAULTTOOL | `<iconpath> <newtool> [BACKUP=YES/NO] CONFIRM=YES`; single icon | Extended |
| REMOVEDEFAULTTOOL | `ICON=<path>` or `TOOL=<oldtool>` with explicit scope, `CONFIRM=YES` | Extended |
| LISTBACKUPS | `[LAYOUT/TOOLS]`; stable IDs and metadata | Core for layout; Extended for tools |
| GETBACKUP | `<id> [TYPE=LAYOUT/TOOLS]`; details | Core/Extended |
| LISTBACKUPFOLDERS | `<layout-run-id>`; catalog data | Extended |
| RESTORE | `<layout-run-id> MODE=WINDOWS/ICONS CONFIRM=YES [LIVESYNC=AUTO/YES/NO]`; synchronous restore | Core |
| RESTOREDEFAULTTOOLS | `<session-id> CONFIRM=YES` | Extended |
| DELETEBACKUP | `<id> TYPE=LAYOUT/TOOLS CONFIRM=YES` | Extended |
| LISTTYPES | `[category]`; DefIcons hierarchy, enablement | Extended |
| SETTYPE | `<type-path> YES/NO`; only selectable second-level types | Extended |
| SETALLTYPES | `YES/NO`; explicit bulk change | Extended |
| GETTYPEDEFAULTTOOL | `<type-path>`; effective template tool | Extended |
| SETTYPEDEFAULTTOOL | `<type-path> <tool> CONFIRM=YES`; persistent ENVARC change | Stretch |
| LISTEXCLUDES | Return icon-creation exclusion paths | Extended |
| ADDEXCLUDE | `<path>` | Extended |
| REMOVEEXCLUDE | `<path>` | Extended |
| MODIFYEXCLUDE | `<oldpath> <newpath>` | Extended |
| RESETEXCLUDES | Restore documented default list | Extended |
| LISTTEMPLATES | `[ALL/CUSTOM/MISSING]` | Extended |
| GETTEMPLATE | `<type>`; status, path, effective path, ToolTypes | Extended |
| VALIDATETEMPLATE | `<type>`; diagnostics | Extended |
| CREATETEMPLATE | `<type> [OVERWRITE]`; copy master | Stretch |
| REVERTTEMPLATE | `<type> CONFIRM=YES`; delete custom template | Stretch |
| SETTEMPLATETOOLTYPE | `<type> <key> <value> CONFIRM=YES`; persistent change | Stretch |
| DELETETEMPLATETOOLTYPE | `<type> <key> CONFIRM=YES` | Stretch |
| GETLOGPATH | Return log directory | Extended |

GUI-only actions such as opening requesters, About, AmigaGuide, sorting a display list or expanding the backup tree need no commands. `HELP OPTION` covers option listing. `CREATEICONS=YES` enables creation within `TIDY`. Revisit creation-only processing or an explicit standalone sync command if a distinct workflow needs them. Menu registration belongs to the optional Workbench script (see §13).

## 3. Main window settings (core)

All options in this and the next table use `SETOPTION`/`GETOPTION`. Values are proposed tokens mapped to documented choices. Default refers to v2.0 factory default, not a mandatory override of presets.

| Option | Accepted values | Documented default | Meaning |
|---|---|---|---|
| GROUPING | FOLDERSFIRST, FILESFIRST, MIXED, BYTYPE | FOLDERSFIRST | BYTYPE groups Drawers, Tools, Projects, Other |
| SORTBY | NAME, TYPE, DATE, SIZE | NAME | Inactive for BYTYPE; groups sorted by name |
| RECURSIVE | YES, NO | NO | Include subfolders |
| CREATEICONS | YES, NO | NO | DefIcons creation during tidy; v2 capability |
| BACKUP | YES, NO | NO | Require a recoverable original state before any scripted icon change. See §11. |
| WINDOWPOSITION | CENTER, KEEP, NEARPARENT, NOCHANGE | CENTER | KEEP resizes, retaining the saved position where it fits and adjusting it to bring the window on-screen. NOCHANGE skips saved window geometry updates. Both still allow icon layout writes. |

`WINDOWPOSITION` semantics follow `src/window_management.c`, which exits before resizing in `NOCHANGE` and clamps the saved position for `KEEP`. The iTidy2 manual's main window description currently says No Change resizes the window. The original v1 source has the same distinction as iTidy2.

## 4. Advanced layout settings (common backport candidates)

| Option | Accepted values | Documented default | Dependency / meaning |
|---|---|---|---|
| LAYOUTASPECT | TALL, SQUARE, COMPACT, CLASSIC, WIDE | WIDE | Ratios 0.75, 1.0, 1.3, 1.0, 2.0 respectively; preserve CLASSIC separately |
| WHENFULL | HORIZONTAL, VERTICAL, BOTH | HORIZONTAL | Expansion direction |
| ALIGNVERTICAL | TOP, MIDDLE, BOTTOM | MIDDLE | Vertical alignment within row |
| HSPACING | 0..20 | 8 | Pixels |
| VSPACING | 0..20 | 8 | Pixels |
| MINICONS | 0..30 | 2 | Minimum columns; 0 gives an effective minimum of one |
| MAXICONS | AUTO, 2..40 | AUTO | AUTO uses the screen-width calculation. The GUI displays 10 as its suggested manual starting value. |
| MAXWINDOWWIDTH | AUTO, 30, 50, 70, 90, 100 | 70 | Percentage of target screen width |
| COLUMNLAYOUT | YES, NO | NO | Strict vertical columns vs free-flow rows |
| GROUPGAP | SMALL, MEDIUM, LARGE | MEDIUM | Active for GROUPING=BYTYPE; skip empty groups |
| AUTOFITCOLUMNS | YES, NO | YES | Fit column to widest icon |
| REVERSESORT | YES, NO | NO | Reverse sort direction |
| STRIPNEWICONBORDERS | YES, NO | NO | Requires icon.library v44+ |
| SKIPHIDDENFOLDERS | YES, NO | YES | Skip drawers without .info in recursive processing |

The ranges match the iTidy2 gadgets in `src/GUI/advanced_window.c`. `src/layout/aspect_ratio_layout.c` treats zero minimum as one and stores automatic maximum as zero. A single `MAXICONS=AUTO` token maps to that existing representation. Validate `MINICONS` against a manual `MAXICONS` before writes. Stored inactive settings may become effective later. In recursive icon creation, `src/deficons/deficons_creation.c` still descends drawers without `.info` in `SMART` and `ALWAYS` modes when `SKIPHIDDENFOLDERS=YES`. `NEVER` skips them. The layout traversal subsequently applies its own hidden-drawer filter.

## 5. Target environment overrides (new core functionality)

These new common options let installation scripts arrange an installed system for its intended Workbench environment before reboot, without changing the running screen mode or font.

| Option | Proposed values | Proposed default | Meaning |
|---|---|---|---|
| SCREENWIDTH | AUTO or positive pixels | AUTO | Target Workbench width |
| SCREENHEIGHT | AUTO or positive pixels | AUTO | Target Workbench height |
| SCREENDEPTH | AUTO or valid target bit depth | AUTO | Target display depth; not thumbnail palette size |
| FONTNAME | AUTO or font name/path | AUTO | Actual target icon label font |
| FONTSIZE | AUTO or positive font pixel height | AUTO | Load and measure actual font |
| LIVESYNC | AUTO, YES, NO | AUTO | Select whether to attempt optional Workbench refresh against a compatible environment |

Resolve each `AUTO` value using existing environment detection where possible. Headless processing with no usable screen requires both dimensions and any remaining metrics the operation needs from valid inputs. Fail before writes if those metrics cannot be resolved. Validate numeric limits against persisted geometry fields, library types and supported deployments. Load an explicitly requested font at the requested size, verify the actual match and measure labels using its real metrics, including proportional widths. A missing font or size is `DEPENDENCY_UNAVAILABLE`. Test font resolution through `FONTS:` and any supported explicit path in an installer environment. Screen depth and the output icon's palette size are independent.

The current iTidy2 executable follows a GUI startup path even when invoked from CLI. `src/main_gui.c` applies the Workbench 3.2 check, reads Workbench settings and opens the main window. `src/GUI/main_window.c` loads ReAction classes and locks the Workbench screen. `src/window_management.c` includes font preference lookup, `OpenDiskFont()` and screen detection. Audit library autoinitialisation, screen/font accesses and DOS/OS requesters before choosing a headless entry point. Plain disk-only CLI tidy must work without a Workbench screen, ReAction GUI or RexxMast on supported system versions. Optional DefIcons and outgoing Workbench requests may require ARexx. Explicitly requested creation must report a missing dependency before writes, even though today's GUI path can log a warning and skip it.

### Live Workbench synchronisation

Disk writes are authoritative. After a successful disk operation, resolve affected open drawers by full path or lock identity. Refresh their contents with `WINDOW.UPDATE`, then apply the same saved geometry where the operation changed it with `CHANGEWINDOW`. Read back geometry and report any discrepancy. Leave closed drawers closed. `NOCHANGE` and an icons-only restore do not require a geometry change. Reuse the mechanism for tidy and restore after validating both.

`NO` always skips live sync. `AUTO` attempts it only when the current Workbench environment is compatible with the resolved target. With `YES`, a known target mismatch is an invalid argument before writes. If compatibility cannot be established, skip the live update and record why. An unavailable Workbench port, no open drawer or an unsupported command remains an optional sync outcome, including on older Workbench 3.0/3.1 installations. Record statuses such as `DISABLED`, `TARGET_MISMATCH`, `UNAVAILABLE`, `NO_OPEN_DRAWER`, `APPLIED` or `INCOMPLETE`. Workbench's clamped or cached geometry must never be written back over the target layout. Do not invoke `WINDOW.SNAPSHOT.ALL`.

The Workbench 3.2.3 WinUAE investigation verified exact live moves/resizes with unchanged drawer `.info` checksums for `CHANGEWINDOW`, and confirmed that `WINDOW.UPDATE` reloads externally saved icon positions while preserving live geometry in the fixture. A parent cached an older version of its child drawer icon. Updating the parent with the child closed fixed the subsequent icon-based reopen. The both-open sequence, actual iTidy writer and restore, and physical A600 remain test items. Compare saved file checksums and record disk, live, and parent-cache outcomes separately.

Target font style, spacing and reserved desktop margins are investigation items. Offline `ScreenMode.prefs`, `Font.prefs` and `Workbench.prefs` import from a target installation and a user-authorised font fallback with actual metrics in the result are stretch goals.

## 6. Icon creation settings (v2 extended)

Source: manual, Icon Creation Settings / Create tab. These features require suitable DefIcons availability. They are off overall unless CREATEICONS is enabled.

| Option | Accepted values | Documented default | Meaning |
|---|---|---|---|
| FOLDERICONS | SMART, ALWAYS, NEVER | NEVER | Create missing drawer icons |
| SKIPWHDLOAD | YES, NO | NO | Skip creating file icons inside drawers containing *.slave; drawer itself may get an icon |
| TEXTPREVIEWS | YES, NO | YES | Text preview icons |
| PICTUREPREVIEWS | YES, NO | YES | Image thumbnail icons |
| PREVIEWILBM | YES, NO | YES | ILBM (IFF) |
| PREVIEWPNG | YES, NO | YES | PNG |
| PREVIEWGIF | YES, NO | YES | GIF |
| PREVIEWJPEG | YES, NO | NO | JPEG; slow on classic hardware |
| PREVIEWBMP | YES, NO | YES | BMP |
| PREVIEWACBM | YES, NO | YES | ACBM |
| PREVIEWOTHER | YES, NO | YES | Other supported image formats |
| REPLACEIMAGETHUMBNAILS | YES, NO | NO | Only iTidy-generated thumbnails |
| REPLACETEXTPREVIEWS | YES, NO | NO | Only iTidy-generated text previews |

Preserve the `ITIDY_CREATED` ownership marker; never replace user-placed icons through these switches. Smart folder creation retains the manual's non-recursive look-ahead and recursive bottom-up behaviour. DefIcons exclusion paths affect icon creation, not necessarily layout traversal; do not broaden their scope without a new explicit option.

## 7. Advanced thumbnail rendering (extended v2 controls)

These are existing iTidy2 controls for later scripting exposure. Preserve their defaults and reuse the shared image-processing kernels.

| Option | Accepted values | Documented default | Meaning |
|---|---|---|---|
| THUMBNAILSIZE | SMALL, MEDIUM, LARGE | MEDIUM | 48x48, 64x64, 100x100 canvas |
| THUMBNAILBORDER | NONE, WORKBENCHSMART, WORKBENCHALWAYS, BEVELSMART, BEVELALWAYS | BEVELSMART | Smart skips transparent images |
| UPSCALESMALLIMAGES | YES, NO | NO | Otherwise centre at original size |
| THUMBNAILCOLOURS | 4, 8, 16, GLOWICONS, 32, 64, 128, 256, ULTRA | 256 | GLOWICONS is fixed 29-colour palette; ULTRA is 256 plus detail boost |
| THUMBNAILDITHER | NONE, ORDERED, FLOYD, AUTO | AUTO | Bayer 4x4, Floyd-Steinberg, or colour-count-based selection |
| LOWCOLOURPALETTE | GREYSCALE, WORKBENCH, HYBRID | GREYSCALE | Hybrid greys plus WB accents |

`src/GUI/deficons/deficons_creation_window.c` disables dithering for `256` and `ULTRA` and exposes low-colour mapping only at `4` or `8`. `ULTRA` sets the maximum to 256, so internal Ultra-plus-reduction branches are outside this contract. `GLOWICONS` selects the dedicated 29-colour palette. `shared/image/image_dither.c` resolves `AUTO` to Floyd at 4, 8 and 29, Ordered at 16 and 32, and None at 64 and above. The datatype preview path in `src/icon_edit/icon_content_preview.c` skips Smart framing when it recognises transparency. The dedicated ILBM/ACBM screen-art path deliberately clears transparency before the border decision. Preserve and test that distinction using masked IFF and alpha-bearing datatype fixtures.

### New automatic and quality controls (later stretch goals)

| Option | Proposed values | Notes |
|---|---|---|
| THUMBNAILSIZE | additionally AUTO | Pick one of the three existing sizes |
| THUMBNAILCOLOURS | additionally AUTO | Resolve against target screen depth and supported icon format |
| LOWCOLOURPALETTE | additionally AUTO | Choose based on target palette availability |
| THUMBNAILDITHERAMOUNT | 0..100 or AUTO | New algorithm parameter; 0 disables effect, 100 full defined strength; test both algorithms independently |
| THUMBNAILPROFILE | AUTO, MANUAL | AUTO selects only unspecified rendering settings; explicit overrides win |
| TARGETPALETTE | AUTO or palette file | New capability, separate from existing standard WB palette |
| ICONFORMAT | AUTO or implemented destination format | Investigate actual writers; do not promise Classic/NewIcons conversion from this manual |

Illustrative AUTO policy (not documented behaviour): 640x256 2-bit target -> SMALL, 4 colours, WORKBENCH palette if appropriate; 640x512 4-bit -> MEDIUM, 16 colours, AUTO dithering; 1920x1080 24-bit RTG -> LARGE, 256 colours, dithering inactive. A 24-bit screen does not imply true-colour icon output. The target screen palette, icon format, shared pen constraints, RAM and performance matter. Do not automatically enable JPEG, replacement or recursion as part of a profile. Return resolved settings for reproducibility. The shared Bayer offset and Floyd-Steinberg interfaces have no strength argument. An adjustable amount would require defining and testing a new algorithm parameter for each method.

## 8. DefIcons categories and exclusions (extended)

`LISTTYPES` should identify selectable second-level entries using unambiguous hierarchical paths. Root categories and deeper subtypes are not individually selectable in the documented UI. Use actual ENV:deficons.prefs tree rather than hard-coded file types. Default disabled groups listed in manual: tool, prefs, iff, key, kickstart; others enabled. Verify how those names map to selectable nodes. SETTYPE and SETALLTYPES stage settings; saving a preset is explicit.

`SETTYPEDEFAULTTOOL` is different: the manual changes the template in ENVARC:Sys/ immediately, cloning parent template when absent. Do not treat this as a temporary setting. Require explicit confirmation and verify backup, ENVARC/ENV synchronisation behaviour before implementation. This is not a command to edit deficons.prefs rules themselves.

Exclusions allow at most 32 paths, each up to 255 characters. Preserve DEVICE: placeholder expansion to the scanned volume. Duplicate add should be a documented no-op (or diagnostic), not add another entry. Reset list:

```text
DEVICE:Fonts
DEVICE:Locale
DEVICE:Classes
DEVICE:Libs
DEVICE:C
DEVICE:Rexxc
DEVICE:T
DEVICE:L
DEVICE:Devs
DEVICE:Resources
DEVICE:System
DEVICE:Storage
DEVICE:Expansion
DEVICE:Kickstart
DEVICE:Env
DEVICE:Envarc
DEVICE:Prefs/Env-Archive
```

## 9. Text preview templates (extended queries, stretch editing)

Source: Text Templates section. Template files in PROGDIR:Icons/; master def_ascii.info; custom def_<type>.info. Master is always shown, even when filtered. Status includes Master, Custom, Using master, Excluded. EXCLUDETYPE in master is a comma-separated list of excluded ASCII subtypes. Template management operates on persistent files, not transient job options. Validate type against known types and reject path traversal; never revert/delete master. Editing a missing custom template should require explicit creation rather than silently editing the master.

| Existing ToolType key | Values / range from manual | Default | Notes |
|---|---|---|---|
| EXCLUDETYPE | comma-separated subtype names | not specified | Master only |
| ITIDY_TEXT_AREA | x,y,w,h rectangle | 4px margin | Output pixel coordinates |
| ITIDY_EXCLUDE_AREA | x,y,w,h rectangle | none | Independent skip zone |
| ITIDY_LINE_HEIGHT | pixel height; positive | 1 | Line band thickness |
| ITIDY_CHAR_WIDTH | 0 auto, 1 narrow, 2 normal; nonzero override | 0 | Auto uses 2 if safe width >=64px, else 1 |
| ITIDY_READ_BYTES | byte count | 4096 | Zero uses the default at render time. Parser stores a `UWORD`. |
| ITIDY_BG_COLOUR | -1 or 0..254 | absent/no fill | 255 reserved; do not expose as colour |
| ITIDY_TEXT_COLOUR | 0..255 or absent/auto | auto | Fixed mode only |
| ITIDY_MID_COLOUR | 0..255 or absent/auto | auto | Fixed mode only |
| ITIDY_DARKEN_PERCENT | 1..100 | 70 | Adaptive even rows |
| ITIDY_DARKEN_ALT_PERCENT | 1..100 | 35 | Adaptive odd rows |
| ITIDY_ADAPTIVE_TEXT | YES, NO | NO | Select rendering mode |
| ITIDY_EXPAND_PALETTE | YES, NO | YES | Adaptive only; palette size 2..127 |
| ITIDY_LINE_GAP | pixels | 1 | Parsed and logged, unused by renderer |
| ITIDY_MAX_LINES | auto or count | auto | Recognised by the template UI. Renderer derives its limit from available height and scale. |

Do not expose reserved keys as functioning renderer controls. Validation should check palette indices against actual palette where possible; distinguish absent/auto from explicit invalid input. The manual documents runtime fallback for out-of-range indices; script writes should reject invalid values rather than rely on fallback. Adaptive mode ignores fixed text/mid colours; fixed mode ignores adaptive percentages and expansion. Solid background fill defeats artwork-dependent adaptive effects. `src/icon_edit/icon_image_access.c` casts line height, character width and read bytes to `UWORD`. The renderer substitutes one pixel for zero line height and the default read size for zero bytes (`src/icon_edit/ASCII/icon_text_render.c`). A storage limit is an upper bound on representation, not a safe public range on a low-memory Amiga. Define script write bounds against canvas geometry, allocation costs and overflow behaviour before enabling persistent template edits.

## 10. Default Tool operations (extended)

Scanning follows `RECURSIVE`. The GUI passes the selected drawer and Include Subfolders setting into the scanner, which chooses recursive or single-folder traversal (`src/GUI/main_window.c` and `src/layout/tool_scanner.c`). Original iTidy v1 also branches on `recursive_subdirs` in `src/layout_processor.c`. The iTidy2 manual's detailed scanner description saying it always recurses conflicts with both checkouts. Query list returns tool path, referencing file count, EXISTS/MISSING, optional version. Manual UI limits displayed references to first 200; paginated API results beyond 200 require verifying the underlying cache contains them.

Default cache path: PROGDIR:userdata/DTools/toolcache.dat. Export tools or files-and-tools reports. Batch replacement must be bound to a validated scan/cache scope and recheck current old tool before writing; no implicit whole-volume operation. Single replacement targets an explicit icon. Replacement executable must not be an .info file. Removal of default tool is an explicit operation rather than an accidentally empty argument. Read-only icons are skipped and reported separately from failures. Tool backup sessions are separate from layout LhA backups: PROGDIR:Backups/tools/YYYYMMDD_HHMMSS/ with session.txt and changes.csv. Exact backup-enable preference/default not specified in manual; propose BACKUP=YES for scripted replacement unless explicitly overridden. After restoration invalidate scan cache. The manual says backup is retained after restore.

## 11. Layout backup and restore (core/extended)

Layout runs live under `PROGDIR:Backups/` and require LhA. Run IDs may have gaps. `LISTBACKUPS` returns stable IDs, date/time, source, folder and icon counts, archive size, format and recovery status. `GETBACKUP` returns location and metadata. `LISTBACKUPFOLDERS` returns the folder inventory from the run's restore records. A legacy `NoCAT` run lacks that inventory. Validate the restore data before reporting recoverability. `RESTORE` requires an explicit run ID, mode and `CONFIRM=YES`. Permanent `DELETEBACKUP` requires the exact ID and type within the configured backup store.

### Current iTidy2 behaviour

Source trace at `8470ee4`. The examples use `Work:Parent/Child` as the target drawer.

- **The target drawer's own icon.** The LhA archive matches `Work:Parent/Child/#?.info`. The drawer's own file is `Work:Parent/Child.info`, outside that archive. A recursive run starting at `Work:Parent` can capture the child's icon in the parent's archive before layout moves it, provided the parent reaches a successful backup. The child catalog row separately records four geometry fields and view mode from its icon as it exists at that point. A run starting at `Child` has no parent archive. At a volume root, `Work:#?.info` includes an existing `Work:Disk.info` if the run reaches and successfully creates the archive. The geometry reader/writer resolves the root through `Work:Disk`. The zero-layout-icons path can resize a drawer before `BackupFolder()`, including a root where `Disk.info` is excluded from the layout scan. See [LhA archive selection](../../src/backups/backup_lha.c#L201), [geometry capture](../../src/backups/backup_session.c#L284), [geometry writer](../../src/file_directory_handling.c#L396) and [empty-drawer handling](../../src/layout_processor.c#L675).
- **New DefIcons icons.** The engine opens a backup session, then runs the DefIcons pass before any per-drawer layout archive. File and drawer icons that copy successfully are appended to `created_icons.txt` after the copy. A later archive can contain those new icons. Full-run restore extracts archives, then deletes the listed paths, using the manifest to approximate pre-run absence. The manifest write and flush results are unchecked and its deletion step uses the path alone. A failed copy can leave a partial destination without a manifest entry. See [DefIcons ordering](../../src/layout_processor.c#L345), [creation and manifest recording](../../src/deficons/deficons_creation.c#L690), [recursive drawer creation](../../src/deficons/deficons_creation.c#L971), [copy error handling](../../src/deficons/deficons_templates.c#L628), and [manifest write](../../src/backups/backup_session.c#L374) and [cleanup](../../src/backups/backup_restore.c#L188).
- **DefIcons replacements.** With replacement enabled, the creation pass can delete an existing iTidy-marked icon before type filtering, template resolution or rendering succeeds. If copying the replacement succeeds, it uses the same created-path log as a previously absent icon. The later archive can hold the replacement, with the original already gone. Full-run restore can extract that replacement and then delete it as newly created. If subsequent creation is skipped or fails, the original can still be lost. `ITIDY_CREATED` identifies an icon eligible for replacement. It does not establish that the path was absent at the start of this run. See [replacement deletion](../../src/deficons/deficons_creation.c#L523), [replacement creation](../../src/deficons/deficons_creation.c#L673) and [full restore cleanup](../../src/backups/backup_restore.c#L589).
- **Restore scope and status.** Full-run restore needs the catalog, extracts each successful entry to its recorded drawer and optionally reapplies the catalog geometry using `SaveFolderSettings()`. That writer also sets the current global view mode and flags, and the restore path does not apply the catalog's saved view mode. The current Icons Only switch skips the separate geometry write, but archive extraction can still overwrite geometry embedded in a child's icon or `Disk.info`. The single-archive helper uses `_PATH.txt` and extracts the archive contents. It applies neither catalog geometry nor created-icon cleanup. The current engine can continue after backup session, manifest-open or folder-archive failures. A failed catalog append can still produce `BACKUP_OK`. Full restore can report success after restoring one archive despite other failures, while geometry writes and manifest deletion failures do not determine that success. See [catalog write handling](../../src/backups/backup_session.c#L311), [backup failure handling](../../src/layout_processor.c#L702), [restore extraction](../../src/backups/backup_restore.c#L85), [geometry restore](../../src/backups/backup_restore.c#L386), [view mode and flags write](../../src/file_directory_handling.c#L415), [single-archive restore](../../src/backups/backup_restore.c#L493) and [full-run status](../../src/backups/backup_restore.c#L617).

### Agreed scripted guarantee for BACKUP=YES

**A run must make each affected icon recoverable to its state before iTidy's first change to that path.** This applies to ordinary layout writes, the target drawer's own parent-side `.info`, child drawer icons that may be moved and later resized, an affected volume's `Disk.info`, and DefIcons creation or replacement. It also applies to an empty drawer if iTidy changes its geometry. The contract is shared by both editions wherever the relevant feature is supported.

1. **Existing file.** Before the first overwrite, deletion, or target metadata change, verify a recoverable copy of the original `.info` bytes and required file protection metadata, with an unambiguous restore destination. Use that same original throughout the run, even if several stages touch the path. Capture original existence at the same boundary as the copy. A replacement always restores that original, even if regeneration was skipped, failed or left an incomplete file. Resolve and prepare the replacement before retiring the existing icon wherever possible.
2. **Absent file.** Before creation, durably record the original absence and intended destination. Track what this run actually wrote, including a partial file from a failed write. Restore removes a file only when it was originally absent and the file can be attributed to this run. A path that is already absent is already restored. If the current file cannot be tied to this run, preserve it and report a conflict. Never classify a replacement as originally absent after deleting it. Temporary permission changes on target files or drawers must be unwound on handled exits, including failed saves.
3. **Backup gate.** Validate required dependencies and the backup destination before processing. Before each protected write, confirm the required original or absence record, the destination mapping and the data needed to restore it. Confirm the relevant archive actually contains readable original data and that the required catalog or manifest records were written and flushed. An empty archive, unchecked command result or failed record write is insufficient. Per-drawer or per-file staging is allowed so a large recursive run need not be pre-archived in full. If iTidy cannot establish coverage, stop before that write and begin no further target changes.
4. **Terminal outcome.** A detected backup failure before any target change returns `DEPENDENCY_UNAVAILABLE` for a missing required dependency or `FAILED` for a backup error. If earlier protected changes remain, return `PARTIAL` and retain their usable backup reference. Cancellation returns `CANCELLED` and reports any remaining changes with their backup reference. A no-op can report that no backup was needed. `BACKUP=YES` provides a restore point for changes, without requiring automatic rollback of the whole tree. The report must distinguish whether a usable restore point exists, which changes were made, and where processing stopped.
5. **Restore acceptance.** `MODE=WINDOWS` restores the original affected icons, including saved window rectangles, view mode, show flags and placement in the parent. `MODE=ICONS` also restores icon data and placement but preserves the saved window rectangle, view mode and show flags on surviving drawer and volume icons when those settings exist at restore time. A run-created drawer icon may still be removed under the absence rule. For backed-up files currently missing, restore the saved file. Keep the run for retry and report any required item that could not be recovered, including conflicts, independently of optional live Workbench refresh. Return success only when all required recovery for the selected scope and mode completed. Do not advertise legacy archives as meeting this stronger guarantee. Legacy full-run and single-archive recovery can remain available under their documented limitations.

### Proposed protected-run format

The existing format has three independent sources of restore information.

- **LhA** holds the `.info` files inside one source directory, using numbered archives grouped under numbered subdirectories. Legacy `_PATH.txt` gives a whole-archive restore destination. The marker reader uses its first line and does not validate the archive index written later in the file. A whole-archive destination does not say which files should be restored, what existed before the run, or which icon outside the selected drawer was changed. See [archive path layout](../../src/backups/backup_paths.c#L59), [archive selection](../../src/backups/backup_lha.c#L223) and [marker reader](../../src/backups/backup_marker.c#L190).
- **`catalog.txt`** identifies the archive and subdirectory, display size, icon count and source drawer. The current writer also includes saved window geometry and view mode. The reader accepts the earlier five-field layout and the seven-field layout, consumes at most seven fields, and does not enforce the version header. Changing the header or appending columns would still allow an older reader to extract the entire archive. See [catalog writer](../../src/backups/backup_catalog.c#L190) and [catalog reader](../../src/backups/backup_catalog.c#L289).
- **`created_icons.txt`** is an unversioned list of paths added after creation, with no original existence, original data or identity of the file left on disk. A legacy reader interprets each non-comment line as a deletion path. Keep the existing filename and grammar exclusively for legacy reads. See [manifest writer](../../src/backups/backup_session.c#L345) and [legacy cleanup](../../src/backups/backup_restore.c#L188).

Reuse the run allocator, `Run_NNNN` IDs and LhA. The unreleased source-current implementation uses `Run_NNNN/protected/restore.txt` as a versioned append-only manifest and stores immutable originals under `Run_NNNN/protected/archives/00001.lha`. It omits legacy `catalog.txt`, `created_icons.txt` and `_PATH.txt`. This gives older readers neither a full-run catalog nor a single-archive marker to act on. Their existing run list can still show the reserved run ID as `NoCAT`; new readers classify an accessible `protected/` directory as protected even when its manifest is damaged or missing, so restore fails explicitly rather than entering legacy recovery. A separate `protected/recovery.txt` records identity evidence for interrupted restore publication without modifying the protected run's original manifest. See [run-number parsing](../../src/backups/backup_runs.c#L69) and [legacy run discovery](../../src/GUI/RestoreBackups/restore_window.c#L372).

**Archive originals by containing directory or bounded group.** A group may hold several original files, so the format needs neither one archive per icon nor a whole-tree archive before processing. Capture `Work:Parent/Child.info` from `Work:Parent` even when the selected drawer is `Child`. Capture `Work:Disk.info` from the volume root if affected. A file initially absent has no archive member. An existing file's original bytes and protection bits are the authority for restore. No additional geometry columns are necessary. The same original covers the later move, resize or replacement of that file. Once an archive is referenced by a committed record, leave it immutable. Use another archive if that would otherwise require rewriting it.

**Current implementation: manifest version 2.** The encoding is source-defined but remains an unreleased format until AmigaDOS path, journal recovery and per-filesystem release tests pass.

- A header identifies version 2, run ID and the hex-encoded source target.
- One **ORIGINAL** record per canonical destination stores `PRESENT` or `ABSENT`. A present record stores a private hard-link identity reference, immutable archive/member, protection bits, size and CRC. Repeated writes reuse the first original state.
- Each **INTENT** record stores a sequence, destination, the immediately preceding `ORIGINAL` or `INTENT`, a private after-state hard link, bytes and protection. INTENT chains preserve a previous published state when the newest intent was flushed but not published.
- A **PUBLISHED** record links a verified destination state to its INTENT. A missing PUBLISHED record does not itself deny recovery when the current identity, bytes and protection still prove that publication occurred.
- A **TERMINAL** record distinguishes complete, cancelled and stopped runs. Records use lengths, CRCs, bounded parsing and strict hex decoding. An incomplete final line is treated as a torn tail; earlier verified records remain available, but corrupt complete records stop destructive recovery.
- Recovery writes a separate **RECOVERY** record and private hard link before publishing reconstructed output. This makes an interrupted `ICONS`-mode restore identifiable and retryable without changing the original restore manifest.

**Verification and restore.** Before writing a protected target, the implementation checks the LhA command, tests the archive, extracts and verifies the exact named member, checks bytes and protection, and flushes the original/intent records. During restore, the parser constrains destinations to the recorded target, private evidence to the destination's parent, and archives to the selected run. It does not bulk-extract archives. A retry treats a path as complete when original-state, run-output or recovery identity plus bytes/protection agree. Runtime validation remains pending; the release gate is still closed for every filesystem. See [protected backup implementation](../../src/backups/protected_backup.c) and [Phase 3 evidence](../../tests/Phase3/README.md).

### Proposed restore rules after interruption

A write intent records what iTidy was about to publish. It may survive a crash before the write starts. A completion record, if added for reporting, can show that the write once finished. Neither record establishes what occupies the pathname at restore time. Restore needs both evidence that the current object is the run's published object and evidence that its content and relevant metadata still match the recorded after state. Compare the two independently. Another application can write newer data into the same object, and a different file can contain exactly the same bytes.

**Establish identity before changing the target.** Stage the complete icon, capture its expected contents and protection bits, and establish object evidence that survives publication and the supported interruption boundary. Record and flush the destination, the expected before and after states, and the reference to that evidence in the intent before publishing. Verify the current volume and parent drawer and guard the comparison and publication against a different writer at the destination. Keep one ordered chain of intents per path. When iTidy creates a drawer icon and later lays it out or resizes it, the newer intent references the previous state and the original remains `ABSENT`. A later intent that was flushed but never published leaves the earlier published state eligible for recovery when that connection can still be proven. A historical content match by itself gives no such authority.

**Candidate evidence.** Prefer a filesystem object identifier with documented or verified lifetime, non-reuse and remount semantics on the supported handler. Do not persist a live DOS lock or assume a raw `fib_DiskKey` is a permanent file identity. A candidate on a tested filesystem is a private same-volume hard link to the staged object, retained across publication and interruption. Reopen both names and require `SameLock()` to return `LOCK_SAME`. A soft link would follow whatever occupies the destination. A hard link shares the object's bytes, so compare the current contents and protection against the separately recorded after state. A private reference must stay valid and attributable to the run. Confirm link creation, rename, remount and cleanup behaviour for each supported filesystem before relying on this approach. Hard links are optional on Amiga filesystems. No new icon ToolType is needed for the proposed contract. See the [AmigaDOS command reference](https://wiki.amigaos.net/wiki/AmigaOS_Manual%3A_AmigaDOS_Command_Reference), [MakeLink AutoDoc](https://developer.amigaos3.net/autodocs/dos.library/MakeLink.html), and [SameLock AutoDoc](https://developer.amigaos3.net/autodocs/dos.library/SameLock.html).

The 11 December 2026 copied-disk DH1 test demonstrated hard-link identity and remount lifetime, but not a conditional publication guard. An exclusive target lock blocked the competing writer and also blocked iTidy's own rename. An exclusive parent lock did not prevent a competing child rename. Rename from a private staged name to an initially absent destination did preserve an unexpected occupant by refusing the existing destination. This is sufficient for an absent-target conflict test, not for safe present-target replacement; the release capability remains closed for this handler.

**Reconcile the recorded path at restore time.**

- **Only an original-state record.** Leave the path alone. Archiving or recording absence did not authorise a write.
- **Originally absent, currently absent.** The requested state already holds. A pending intent and a surviving staged file are insufficient reason to recreate the destination. Clean up only staging files whose ownership is established.
- **Originally absent, current object proven to be this run's unchanged output.** Remove that icon. This applies even when the interruption occurred immediately after publication and before a completion record could be written. Use the latest proven published state in the intent chain.
- **Originally present, current file already in the requested restored state.** Leave it in place. If the current object is proven to be this run's unchanged output, restore the archived original using the chosen restore mode. If the path is genuinely absent and a valid intent exists, recover the original using a create-if-absent operation. A file that appears before publication is a conflict.
- **Unexpected occupant or uncertain state.** Preserve an unrelated file, an edited run-owned icon, a byte-identical replacement with different or unprovable identity, a directory or soft link at the icon path, or a destination whose parent or volume can no longer be confirmed. Report a conflict for that path. A permission error or unavailable volume is not evidence of absence. An incomplete tail can leave earlier records usable when their intent and evidence remain complete. Corruption that makes a path's write history uncertain prevents a destructive action on that path.

**Guard the restore write or deletion.** Hold the required filesystem protection or use a verified conditional operation from the final identity check through the change. A fresh path check followed by an unguarded pathname delete or overwrite leaves a race if another file moves into place. The source-current GUI restore confirmation therefore requires the user to close all applications and Workbench windows using the affected paths and explicitly confirms a quiescent target before protected restore proceeds. Otherwise the restore is blocked. Unattended restore never forces a conflict. Report the path, reason and archive/member reference when one exists, and retain the backup for inspection or retry. Return `PARTIAL` if this restore committed changes and required paths remain unresolved, or `FAILED` when the conflict prevented recovery and this invocation committed no changes. Return `OK` when all required paths were recovered or already satisfied.

Before claiming protected support on a handler, test a failure before the intent is flushed, interruption after flush but before publication, and interruption immediately after publication. Repeat across remount, with an older published state followed by an unpublished intent, with a different and a byte-identical replacement, with an in-place edit of the same object, and with a path swap between verification and mutation. If the handler cannot establish the necessary evidence for a planned write, stop before that write under `BACKUP=YES`. If evidence is later lost or corrupted, preserve the current object and report the conflict. Exact identifier and guard mechanisms remain open pending those tests.

### Legacy restore compatibility

- Leave old runs on disk as written. When `protected/` is absent, retain the existing legacy reader for five- and seven-field catalogs, optional legacy cleanup manifests, and `_PATH.txt` single-archive recovery. A legacy run without a catalog still needs a valid marker for the single-archive route. Identify legacy recovery and report its limitations, including that it cannot determine which creation-list paths were replacements or reconstruct originals that never made it into the archive. The stronger guarantee applies only to protected runs.
- Presence of `protected/` selects the protected reader before any legacy checks. Report an unsupported version or damaged or missing manifest explicitly. Never fall back to legacy bulk extraction or path-only deletion for that run. Preserve the existing numeric run ID space across both formats. Protected restore initially operates on a run ID. Legacy single-archive recovery remains available. A future protected archive-level selection must use the enclosing manifest and explicitly define how to handle absence records.
- Verify by restoring fixtures made with both legacy catalog layouts, a legacy creation list, and a marker-only archive. Also open a protected run in an old build and verify it cannot apply either legacy restore path. In a new build, test both formats in the same backup directory, missing or unsupported manifests, interrupted runs with and without a complete write intent, archived-but-unmodified icons, and retry after partial restore.

## 12. Logging and startup

| Option | Accepted values | Documented default | Notes |
|---|---|---|---|
| DEBUGLEVEL | 0/DEBUG, 1/INFO, 2/WARNING, 3/ERROR, 4/DISABLED | 4 | Existing ToolType overrides loaded preset on startup |
| PERFLOG | YES, NO | NO | Performance timing logs |
| LOADPREFS | file path | none | Existing GUI startup ToolType; relative paths resolve under PROGDIR:userdata/Settings/ |
| PORT | valid port name | ITIDY | Proposed GUI-host startup override |

Logs are stored under `PROGDIR:logs/`. The GUI startup ToolTypes retain their current behaviour. A processing CLI invocation uses `PRESET` and explicit arguments, with no implicit loading of GUI startup ToolTypes. `TIDY` is unattended without an extra `HEADLESS` flag. A separate resident or server-only launcher is outside the initial interface. Unattended processing must never open a log drawer or wait on a requester.

## 13. Proposed examples and Workbench Tools integration

### Installer preparing a different Workbench environment

```text
iTidy TIDY DRAWER="Work:Applications" PRESET="Installer.prefs" RECURSIVE=YES BACKUP=YES SCREENWIDTH=1024 SCREENHEIGHT=768 SCREENDEPTH=8 FONTNAME=topaz.font FONTSIZE=8 LIVESYNC=NO
IF WARN
    Echo "iTidy did not complete the requested layout. See its result report."
    Quit 20
ENDIF
```

The shell's `FAILAT` policy may terminate the script before it reaches the explicit check. Validate the installer wrapper with the target AmigaDOS shell, including any requirement to report the exact application RC after a failed invocation.

### Portable ARexx on a host implementing this specification

```rexx
OPTIONS RESULTS
ADDRESS ITIDY
'LOADPRESET "Installer.prefs"'
IF RC ~= 0 THEN EXIT RC
'SETOPTION SCREENWIDTH 640'
IF RC ~= 0 THEN EXIT RC
'SETOPTION SCREENHEIGHT 256'
IF RC ~= 0 THEN EXIT RC
'SETOPTION SCREENDEPTH 2'
IF RC ~= 0 THEN EXIT RC
'SETOPTION FONTNAME "topaz.font"'
IF RC ~= 0 THEN EXIT RC
'SETOPTION FONTSIZE 8'
IF RC ~= 0 THEN EXIT RC
'SETOPTION LIVESYNC NO'
IF RC ~= 0 THEN EXIT RC
'SETOPTION BACKUP YES'
IF RC ~= 0 THEN EXIT RC

/* Installer.prefs contains only common options. */
'CAPABILITIES OPTION CREATEICONS YES'
IF RC ~= 0 THEN EXIT RC
IF RESULT = 'YES' THEN DO
    'CAPABILITIES OPTION THUMBNAILCOLOURS 4'
    IF RC ~= 0 THEN EXIT RC
    IF RESULT = 'YES' THEN DO
        'SETOPTION CREATEICONS YES'
        IF RC ~= 0 THEN EXIT RC
        'SETOPTION THUMBNAILCOLOURS 4'
        IF RC ~= 0 THEN EXIT RC
    END
END

'TIDY "Work:Pictures" RECURSIVE=YES'
tidyrc = RC
IF tidyrc = 0 | tidyrc = 12 | tidyrc = 20 | tidyrc = 22 | tidyrc = 23 THEN DO
    'GETRESULT'
    IF RC = 0 THEN SAY RESULT
END
EXIT tidyrc
```

The second query checks the specific optional value this script uses. Runtime prerequisites such as DefIcons still apply. For tools sharing a host, use per-operation `PRESET=` and inline settings for an atomic configuration and coordinate access to the last-result record.

### Workbench Tools > iTidy Folder

Offer an opt-in Tools entry alongside Auto-Arrange Icons. Capture the active drawer with Workbench's `GETATTR OBJECT WINDOWS.ACTIVE` before launching anything that takes focus. Check the Workbench reply and resolve a unique, full drawer path. Reject desktop root, an ambiguous window, and a missing or invalid target.

Invoke the CLI on demand with a user-configurable preset. The proposed starting preset tidies one drawer, enables backup and leaves creation and replacement off. The menu uses the same path validation, saved layout and optional refresh as ordinary CLI tidy. Keep iTidy out of memory between uses unless it is already open for another purpose. Surface the processing or dependency error without mandatory GUI interaction. Use the existing Auto-Arrange script as a reference for active-window lookup and registration. Leave out its cleanup, resize-to-fit and snapshot steps. Validate classic Workbench registration, script lookup and active-window behaviour before publishing the menu helper.

## 14. Original iTidy coverage and implementation sequence

Original iTidy's v1 manual documents recursive tidy, layout settings and presets, layout backup/restore, and Default Tool analysis and backups. Its source confirms the same Keep Position/No Change distinction and recursion branch for Default Tool scans. iTidy2's DefIcons creation, image/text preview rendering and template/category management are edition-specific in this draft. Audit individual advanced settings, preset formats and restore modes before marking them supported by the original edition. Publish a per-edition capability only after it passes the common conformance cases. Workbench Tools and live refresh depend separately on the installed OS host.

1. Complete the outgoing Workbench investigation using disposable drawers. Exercise the both-open parent/child sequence, actual iTidy writes, restore and the physical A600.
2. Review and agree this specification before production changes. Then implement and validate live synchronisation in iTidy2 with authoritative disk writes.
3. Add target environment overrides and synchronous headless CLI processing, exercising the same engine and backup paths as the GUI.
4. Add the incoming event-driven `ITIDY` port. Verify synchronous replies and expose checkpoint queries and cancellation only where supported.
5. Add the on-demand Tools menu script. Expose existing advanced settings incrementally, then exercise installer and Amigent workflows.
6. Backport the applicable common contract, run the same tests on both editions and consider stretch goals after the shared interface is stable.

### Acceptance cases

- Compare GUI, CLI and ARexx output on identical fixtures. Verify preview defaults and dependencies, numeric boundaries, hidden drawer handling, paths with spaces, and current/target geometry. Use emulator and real hardware, including stock 68000 and accelerated systems, Workbench 3.0/3.1 and 3.2.x, four-colour low resolution, higher native modes and RTG.
- Exercise headless AmigaDOS with no Workbench screen or RexxMast. Test screen/font resolution, missing DefIcons and LhA, and low memory. Check that DOS and application requesters cannot block an unattended script.
- Verify unsupported commands, options and recognised values versus unknown arguments, strict preset loads, preference isolation, result parsing and shell exit handling. Check supported functions can still run after an optional feature is skipped.
- Exercise long synchronous runs, busy rejection where serviced during processing, cancellation, external-client timeout, modal UI, shutdown and message ownership. Verify one reply per received message, stable last-result behaviour, and no background polling.
- Compare pre-run and restored files and saved window settings for a single drawer, an empty drawer with an existing parent-side icon, a recursive parent/child pair, and a volume with `Disk.info`. Verify both restore modes, including child icons restored from a parent archive. Test new file and drawer icons, an existing preview replaced successfully, regeneration skipped or failed after deletion, a short icon write, and a later unrelated file at a formerly absent path.
- Inject missing LhA, catalog or manifest write/flush failures, a missing archive member, a read-only target, and backup failure before the first change and after earlier drawers were committed. Verify the blocked write, return code and usable recovery reference. Exercise cancellation and interrupted runs, restore conflicts, missing catalogs, partial restore, and repeat restore.
- Check saved files and read-back geometry with live sync available, unavailable or constrained, and a target environment different from the active screen. Repeat on the physical Amiga with the actual writer and restore flow. Verify the live update cannot overwrite saved geometry. Use Amigent for formative WinUAE and hardware tests against disposable drawers.

## 15. Review decisions before implementation

- **Public contract.** Confirm `MAXICONS=AUTO`, the compact discovery and reset surface, strict preset loading, preset path resolution and the proposed CLI verb. Agree argument escaping, printable result encoding and numeric RCs after native Shell and ARexx compatibility checks.
- **Host and concurrency.** Confirm a GUI-hosted incoming port first and a one-shot CLI path for installers and the Tools menu. Decide how to handle overlapping writes by independent instances and which GUI/modal and processing checkpoints can service the port.
- **Headless target.** Audit the minimum OS and library set, metric sources when there is no Workbench screen, font matching and exact numeric bounds. Determine when compatibility with a running Workbench can be proven for `LIVESYNC=AUTO`.
- **Backup and live sync.** Review the protected-run format and legacy compatibility in §11. Keep the journal encoding and filesystem mechanisms provisional until the release tests in §16 pass. Agree any live refresh fallback after both-open and real-writer tests.
- **Manual and edition consistency.** Track corrections to the iTidy2 manual for Default Tool recursion and No Change. Check Smart framing on dedicated IFF artwork and audit original iTidy's individual settings and restore modes. Finalise safe bounds for persistent text-template writes before exposing them.

## 16. Protected backup release tests

Run these tests at the end of the implementation, before advertising protected `BACKUP=YES` support for an edition or filesystem. Use disposable drawers and record the OS and filesystem versions, expected and actual outcomes, and original and restored icon checksums. Source-current tests and fault points are retained under `tests/Phase3/`. The 11 December disposable-guest run supplied identity, LhA, publication, restore interruption and retry evidence, but did not open the release gate because no present-path conditional publication guard was verified.

1. **File identity and safe mutation.** Verify the chosen identity mechanism across rename, reboot and remount on each supported filesystem. Try a different file at the same path, a byte-identical replacement, an in-place edit, and a path swap during restore. Verify that restore preserves unexpected occupants and that protected processing stops before a write if it cannot establish the required evidence.
2. **Interruption and durability.** Interrupt processing before and after flushing the write intent, publishing the icon and finalising the run. Repeat with backup and target on separate volumes. Interrupt restore and retry it. Check the journal, file state, reported status and usable backup reference at each boundary.
3. **LhA verification and cost.** Inject a failed LhA command, a missing archive member and corrupt original bytes. Verify that each failure blocks the protected write. Measure verification time and memory on a stock or equivalent 68000 to choose practical archive group sizes.
4. **Restore fidelity and compatibility.** Test both restore modes with an empty drawer, a parent-side `.info`, `Disk.info`, and an existing DefIcons preview that was replaced. Compare original bytes and protection bits where required and verify saved window settings. Restore fixtures from both legacy catalog layouts and the standalone marker route. Verify that an older build cannot apply either legacy restore path to a protected run.

## 17. Outstanding Phase 2 issues

The five code findings from the review of the shared synchronous processing entry point are implemented and validated with the evidence in [the developer log](../DevLog.md#10-december-2026). The runtime follow-up used disposable fixtures.

- [x] **Bound descendant paths throughout geometry handling.** Derived paths use no-truncation helpers throughout recursive traversal, icon scanning, DefIcons recursion and geometry handling. Volume roots reserve the `Disk`/`Disk.info` suffix. Exact 256-byte storage, one-byte-over host cases, runtime 250/251-byte starting paths, recursive exact/over-boundary descendants, unchanged protection, and a real disposable `Disk.info` root write were checked. [Traversal](../../src/layout_processor.c) · [Geometry writer/reader](../../src/file_directory_handling.c)
- [x] **Preserve replacement and uncertain geometry failures in the terminal result.** Required replacement deletion failures now become terminal errors. A geometry target is preflighted before protection changes; only verified absence is `NONE`, and uncertain writes remain `UNKNOWN`. Fault runs covered `FAILED/NONE`, `PARTIAL/YES` and `FAILED/UNKNOWN` against disk state. [DefIcons replacement](../../src/deficons/deficons_creation.c) · [Geometry result](../../src/window_management.c)
- [x] **Check cancellation before the post-order drawer icon write.** Child counts/outcomes are merged, then the shared checkpoint runs before post-order creation. Cancellation after a child's final file write retained one persisted child icon and did not create the child's drawer icon. [Recursive DefIcons handling](../../src/deficons/deficons_creation.c)
- [x] **Load legacy GlowIcons presets with a harmonised flag and a stored colour value of 256.** Flagged legacy `256` normalises to `29`; flagged `29` remains valid and unflagged `29` retains the existing invalid-combination policy. All three runtime preset cases were re-saved and inspected. [Preset loading](../../src/layout_preferences_io.c)
- [x] **Isolate fault-injection builds from release builds.** Fault objects and executables now use separate paths. Bidirectional no-clean switching preserved both hashes, and fault strings were absent from the release executable. [Build rules](../../Makefile)

### Remaining baseline comparisons

- [x] **Compare Phase 1 and Phase 2 binaries on identical ordinary-layout and DefIcons inputs.** The separately pristine eight-icon fixtures produced identical saved icon positions and drawer geometry. The differing `.info` bytes were parsed and decoded: DiskObject metadata, ToolTypes, classic data, enhanced pixels/palettes and frameless state matched; differences were ignored serialized pointer markers. Timestamp-identical DefIcons fixtures then produced matching drawer/file icon grids, decoded content and ToolTypes on both binaries. [Phase 1 baseline](ITIDY_AREXX_PHASE_1_BASELINE.md#3-fixture-recipes-and-gui-options)
- [x] **Verify volume-root geometry against a disposable volume.** A dedicated `RAD:` volume with a genuine WBDISK `Disk.info` completed with a successful terminal GUI result, and the before/after `Disk.info` hashes confirmed the root target mutation.
- [ ] **Close the restore and Workbench evidence gaps at their planned stages.** The Icons Only baseline needs distinct original and pre-restore rectangles and an immediate on-disk read-back. The both-open parent/child test demonstrated cached icon placement, while live geometry needs a test with distinct saved and live rectangles. Capture `HELP COMMAND CHANGEWINDOW` and compare the tested positional and earlier keyword forms before enabling outgoing geometry sync. [Icons Only baseline](ITIDY_AREXX_PHASE_1_BASELINE.md#restore-icons-only) · [Workbench findings](ITIDY_AREXX_PHASE_1_BASELINE.md#4-outgoing-workbench-arexx-findings)

## 18. Outstanding Phase 3 protected-backup work

**Review follow-up · 11 December 2026.** Phase 3 remains incomplete. The release gates for protected backup and protected restore must remain closed on every filesystem until the applicable guarantees and section 16 tests pass. Phase 4 discovery and host-lifecycle work may proceed independently; it must not enable or advertise protected processing or recovery.

- [ ] **Test the actual absent-destination publication race.** The retained probe detects the competing occupant before calling `Rename` and therefore proves preflight conflict detection, not conditional publication. Synchronise two processes so the competitor publishes after the holder's final absence check and before its attempted rename. Assert the actual rename return code/`IoErr`, preservation of the competitor's identity, bytes and protection, and the holder's terminal result. Correct the runtime report's conditional-rename claim to match the evidence. [Probe](../../src/tests/amiga/protected_identity_probe.c) · [Guard script](../../tests/Phase3/publication_guard.script) · [Runtime report](../../tests/Phase3/phase3_protected_runtime_report.txt)
- [ ] **Establish a usable present-file publication guard and identify its support scope.** The tested exclusive target lock blocks both the competing writer and the holder's own rename; the tested parent-directory lock does not exclude pathname replacement. These results rule out those tested approaches, not every possible filesystem mechanism. Identify the active handler and version, investigate a conditional/exclusive guard through protection changes and publication, and retain synchronised competing-writer evidence. Do not describe the limitation as a proven universal filesystem incapability or replace the agreed strict guarantee with an implicit quiescence assumption. [Publication implementation](../../src/backups/protected_backup.c) · [Identity and guard probe](../../src/tests/amiga/protected_identity_probe.c)
- [ ] **Complete the remaining protected release matrix.** Beyond the publication guard, retain evidence for separate backup/target volumes, full empty-drawer, parent-side icon, genuine WBDISK `Disk.info` and DefIcons creation/replacement recovery, both restore modes, and the complete legacy catalog/marker compatibility matrix. Distinguish injected handled failures from actual interruption/durability tests. Tie all results to the final executable and identified handler/version; the guard is not the only outstanding acceptance requirement. [Section 16](#16-protected-backup-release-tests) · [Runtime report](../../tests/Phase3/phase3_protected_runtime_report.txt)
