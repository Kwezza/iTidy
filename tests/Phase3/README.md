# Phase 3 CLI fixtures and checks

The scripts in this directory use disposable `Work:` fixtures. Do not point
them at the repository's `TestsIcons/` source.

## Fixture recipe

Copy a parent drawer icon and one `.info`/object pair from
`TestsIcons/test-icons/` into a disposable drawer. The pair used by the
contract script must be named `alpha`/`alpha.info` and the successful tidy must
be allowed to write. A space-containing drawer
must be passed as one native AmigaDOS argument:

```text
iTidy2 TIDY "DRAWER=Work:iTidyP3/Space Drawer" RECURSIVE=NO BACKUP=NO
```

Use explicit screen and font values when the Workbench screen is unavailable:

```text
SCREENWIDTH=800 SCREENHEIGHT=600 SCREENDEPTH=4 FONTNAME=topaz.font FONTSIZE=8
```

## Disposable protected identity probe

Build the standalone 68000 probe:

```text
make test-identity-amiga
```

The probe refuses to run unless the fourth argument is exactly
`ITIDY_DISPOSABLE`. It must only target a copied disk in the dedicated
WinUAE guest. The basic test covers hard-link creation, `SameLock`,
rename, a different replacement object and cleanup:

```text
Execute pc1:Programming/iTidy2/iTidy/Tests/Phase3/identity_probe.script EXE=DH1:Tests/iTidyIdentityProbe DRAWER=DH1:iTidy-Disposable/Identity
```

Reboot/remount validation deliberately cannot be folded into this
script. Run `CREATE`, reset only the disposable guest, run `CHECK`, then
run `REPLACE` and `CLEAN`. Preserve all redirected reports and the guest
filesystem/handler identity.

The current protected implementation still has no approved filesystem
allowlist. A passing host build or standalone link call alone does not
enable `BACKUP=YES`; the release must continue to reject the option until
the complete API section 16 matrix passes for that handler/version.

The 11 December 2026 disposable DH1 run verified MakeLink/SameLock across
rename, different replacement, byte-identical replacement, in-place edit and a
clean guest reboot/remount. The probe also retains:

- `identity_probe_failure.script`, which proves the wrapper returns failure
  and omits its success conclusion for a failing prerequisite;
- reboot-before/reboot-after scripts, used across the actual disposable guest
  reset;
- `publication_guard.script`, which records why exclusive target locking is
  not a usable present-path publication guard and how the absent-destination
  rename conflict preserves its unexpected occupant.

## Protected fault points

[protected_fault_matrix.txt](protected_fault_matrix.txt) documents the
compile-time-isolated points in a `TESTFAULTS=1` build. The matrix applies
only after a disposable filesystem has been approved for protected
testing.

The retained `protected_valid.script` creates a valid fault-build run for
release restore-gate checks and the restore interruption GUI tests. The
current matrix completed on copied DH1 storage, including all capture,
LhA, intent, protection, publication and terminal points. This evidence
does not approve release support because the present-path conditional guard
was not established.

## Native contract script

Run:

```text
Execute pc1:Programming/iTidy2/iTidy/Tests/Phase3/cli_contract.script EXE=pc1:Programming/iTidy2/iTidy/Bin/Amiga/iTidy2/iTidy2 DRAWER=Work:iTidyP3-20261210/Empty3
```

The chosen drawer must contain `alpha.info`; `Empty3` is the disposable
fixture that was prepared with that pair for the retained run.

`FAILAT 100` keeps execution below the shell abort threshold and uses the
native `IF WARN` and `IF ERROR` branches. The script redirects each result
line, asserts the exact `STATUS`, `RC`, `RCNAME` and `COMMITTED` fields, and
compares `alpha.info` byte-for-byte before and after each rejected request.
The script expects:

- successful synchronous tidy: RC 0;
- duplicate option: RC 10 and the native `ERROR` branch;
- requested protected backup while the target identity capability is
  unavailable: RC 12 and no target mutation.

## Final verified Phase 3 build

The native contract script passed against the clean 68000 release:

```text
520,100 bytes
SHA-256 12BDF7BFFAF0A70ED3699563E3276AD9C9088AECFC029DD511490D95873EDB14
```

The corresponding isolated fault build is:

```text
522,412 bytes
SHA-256 ABE3D3D81912C6F062907FAC289F830E4BB15879B1083FCCBC1396B08D27ECED
```

The final 11 December 2026 source-current builds are a 539,104-byte release
SHA-256 `458AE8B3F4740DCC4068ED79D6E6512C6A604ECABB32AB5CAD72639B747C94BA`
and 542,924-byte isolated fault SHA-256
`5053826A144168DB878CA340A1ACEC8941EF7B3D7E87C43CB68574B52A85A812`.
The 14,340-byte standalone probe is SHA-256
`92632ED990FA274F7B4E29D58C8A60CE7EFA080771DE26C5816E1D778E04568F`.
Release `BACKUP=YES` and protected restore remain rejected on every
filesystem. See [the runtime report](phase3_protected_runtime_report.txt).

## Preset fixture

Build the Amiga-only fixture generator:

```text
make test-preset-amiga
```

It writes a v3 preset with `SORTBY=DATE` and `RECURSIVE=YES`. The tested
generator output is 8,958 bytes and SHA-256
`469805D59F288B0555114EC5748E1D9B2FAD839CD038630277D99943FC0E8597`.
Use `SORTBY=NAME RECURSIVE=NO` after `PRESET=phase3.prefs` to verify that
per-operation overrides win.

## GUI semantic comparison

Build the comparator and compare matching `.info` pairs:

```text
make test-semantic-compare
```

The committed [GUI comparison report](gui_comparison_report.txt) records the
30-pair Phase 2/Phase 3 WinUAE result.
