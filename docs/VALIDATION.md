# Local validation record

## Current release: 0.3.0 (2026-12-04)

Source SHA-256 (UTF-8, LF): `FD4DA571C2FF75AC39B5D68933B04EC6CEBE77CB5FE23734CE4CDC634DCF86B3`.

Scheduling was removed completely. This release changes app mode only on explicit
click/keyboard activation or Light/Dark menu actions. It also fixes straight-alpha
icon input, narrows the registry watch to Themes, adds GUID-registration fallback,
restores the canonical launcher, removes production test seams and uses only
Windhawk's own logging switch.

### Automated and native checks

- **Windhawk 1.7.3:** x86 and x64 production DLLs compiled with warnings as errors;
  **1,460 assertions passed per architecture, zero failures**. Used the preserved
  official 1.7.3 compiler and engine, without downgrading the live installation.
- **Windhawk 2.0.0-beta.1:** x64 production DLL and the same 1,460-assertion suite
  passed with warnings as errors. The official installed CLI separately compiled
  both x86 and x64 while installing the source with `--strict`.
- Canonical launcher matched the current upstream `explorer-folder-hover-menu`
  launcher exactly, ignoring trailing newlines only.
- Catalog source contains no schedule settings/timer, custom logging setting,
  `RegistryIo` injection struct or `THEME_TRAY_TEST` preprocessor guards.
- Upstream offline submission checks, including the published screenshot,
  passed with zero errors and zero manual-review items. The PR's compile jobs
  for Windhawk 1.6.1, 1.7.3 and 2.0.0-beta.1 passed on commit `9a3586f`.

| Area | Evidence |
|---|---|
| App-only writes | All four app/Windows mode combinations, toggle and explicit targets, missing/type/size/range errors, denied write, failed readback and competing edits. Any Windows-mode write fails the harness. |
| Input and synchronization | One write per version-4 click; follow-up mouse-up ignored; keyboard and legacy activation; external preference updates change the icon without another write. Clock, resume and settings callbacks perform no writes. |
| Icon rendering | Native `CreateIconIndirect` + `DrawIconEx` checks for both shapes, light/dark foreground/background pairs, and 16/20/24/32/48/64 px. Partial-alpha edge brightness is checked numerically. Another 240 generated icons check dimensions/depth and steady-state GDI cleanup. |
| Tray identity | Rejected GUID simulated; HWND/uID retained through modification, error balloon, focus, version negotiation, duplicate recovery, simulated shell recreation and deletion. New worker tries the stable GUID first. |
| Registry events | Native asynchronous notification in a disposable volatile test key: unrelated sibling writes ignored; value changes and Personalize deletion/recreation detected. The real Windows personalization key is never written by tests. |
| Lifecycle | Four event-allocation failure points; both inherited-token branches; filter failure cleanup; repeated start/settings/stop; hidden top-level owner; ready handshake; kernel handle stability. |
| Notifications | Native hidden test receiver timeout, stop cancellation and exhausted total budget. No test desktop broadcast. |

The shell and token results are mocked where failure injection is needed. Native
message-filter tests run outside the restricted execution sandbox; this does
not constitute a separate standard-user account test. Test adapters live outside
the catalog source. The generated test include is rebuilt from production source
on every test build; full DLL builds also compile the canonical launcher.

Local logs: `build/pr8313-review/stable-full.log` and `beta-full.log`.
The preceding sandbox attempt could not exercise an allowed Windows message
filter and failed three assertions; the complete native runs above passed.

### Installed-host and screenshot checks

- Backed up all Windhawk data using the official beta CLI and captured mod/source
  snapshots before the update. Installed local 0.3.0 with the official CLI.
- User confirmed Light → Dark → Light: one app-mode switch per click, icon and
  taskbars readable across their monitors. Final registry readback: apps Light
  (`1`), Windows Dark (`0`). No Explorer restart was requested or performed.
- Captured the real sun icon in the notification area with the eight unrelated
  Windhawk mods temporarily disabled. The 223×48 screenshot contains only the
  tray region. All eight mods were re-enabled immediately; their complete mod
  registry trees matched the backup exactly afterward. All nine mods are enabled.
- Installed implementation matched the tested source after newline normalization;
  the final README screenshot caption is documentation only.

### Remaining limits

The full physical mixed-DPI/hot-plug/logoff/sleep matrix, another Windows account,
actual shell restart recovery and installed/portable host-path changes remain
manual validation items. Mocked GUID rejection and simulated TaskbarCreated are
not those end-to-end scenarios. Physical ARM64 testing is outstanding.
The screenshot alone does not establish switching on an otherwise stock system.
Upstream #5893 has not been reproduced or claimed fixed. See [TEST-PLAN.md](TEST-PLAN.md).

## Historical validation (0.2.2 and earlier)

The following records describe older versions, including the since-removed
scheduler and bootstrap checks. They are retained as development history.

Date: **2026-12-03** (user's America/Los_Angeles date).

## Compilation

- Host-reported Windows version: `10.0.26200.0`.
- Windhawk SDK/import libraries: installed `1.7.3`, x86 and x64.
- Bundled compiler: Clang `20.1.3`; C++23; optimization `-O2`.
- Full shared-library compile and link completed with `-Wall -Wextra -Werror`
  (partial aggregate initialization warnings explicitly disabled).
- Outputs: `build/app-theme-toggler-tray-x86.dll` and
  `build/app-theme-toggler-tray.dll`; source installation is preferred.
- Reproduce with `scripts/build.ps1 -Test`. No binaries are committed.
- Version 0.2.2 source SHA-256 at the functional test run:
  `384255FA9F82911412680BD45603413537D8CA3E56A628FC3D63B75818E8DA0F`.

## Automated checks executed

**1,245 assertions per architecture, zero failures on both x86 and x64** in the
0.2.2 functional test run. Output is saved locally in `build/validation-0.2.2.log`.
Earlier runs passed 1,240 (0.2.0) and 1,136 (0.1.2) assertions per architecture.

| Area | Exercised |
|---|---|
| Registry | All Windows/app mode combinations and toggle/explicit requests; no-op requests; missing/type/size/range errors; failed app write/readback; competing edits. Every attempted non-app write fails the harness. Windows-mode reads are not required by the writer; missing/malformed Windows values do not block app switching. |
| Schedule | Strict parsing, boundaries, overnight intervals, leap day, year rollover, Pacific DST gap and repeated-hour policy |
| Icons | 240 generated sun/moon icons at 16/20/24/32/48/64 px; native bitmap dimensions/depth; no steady-state GDI-count growth. Actual tray icon alpha and tooltip checked in all four Windows/app combinations to ensure shape follows apps. |
| Initialization | Injected failure at each of five event allocations; safe callback after failed init; normal and inherited-elevated host initialization; two scoped tray-message filters; cleanup on filter failure |
| Lifetime | Repeated initialize/settings/uninitialize; ready handshake; real hidden top-level window and read-only registry watch; no steady-state kernel handle-count growth |
| Shell recovery | Simulated `TaskbarCreated`; re-add and version negotiation; initial icon-add failure followed by bounded retry success |
| Tray identity | Every mocked shell call requires `NIF_GUID`, a nonzero GUID, and the same identity across updates, cleanup, shell recovery, and worker restarts. Tooltip includes the public mod name. Initial promotion was user-confirmed; logoff/reboot persistence remains untested. |
| Notifications | Native timeout against a hidden child process whose window deliberately stalls; stop cancellation; already-exhausted 3-second budget; only that test window was messaged |

Registry writes use an in-memory fault-injection backend. Lifecycle tests mock
`Shell_NotifyIconW` and the token elevation query. Both host privilege branches
are exercised without requesting elevation. The per-window message filters use
the real Windows API, with a separate failure injection. The low-integrity
execution sandbox denies that API, so the successful full suite was run outside
that sandbox; this is not claimed as a standard-user Windhawk-host test. Five
native event allocation failures are injected separately. Time-zone tests supply valid Windows
time-zone identifiers. GDI comparisons occur after initializing Windows' process
graphics facilities so their one-time allocations are not mistaken for a leak.

No real personalization writes, desktop theme broadcasts, actual notification
icon installations, Explorer restarts, or game/Explorer injection occurred in
these tests. The hidden helper is a test executable, not a Windhawk-host launch.

## Larger tray icons: version 0.2.2

The user found the original sun/moon too small next to other tray icons. The
updated shapes occupy more of the icon slot: a larger sun disk with thick,
rounded rays, and a broader moon crescent. Dark/light Windows modes use white
and near-black respectively; contrast-theme color handling is unchanged.
Actual `MakeIcon` output was rendered with `DrawIconEx` at 16, 20, 24, 32, and
64 pixels on dark and light backgrounds and visually inspected. The existing
shape, alpha, dimensions, and GDI-lifetime checks pass on both architectures.
This preview is not a physical mixed-DPI display test.

Version 0.2.2 was then compiled and enabled in the installed Windhawk host.
Installed source matched the tested file after normalizing line endings; logging
and scheduling stayed off. The same tray GUID remained promoted beside the
clock after this mod reload. The user confirmed the new icons are **much clearer**
next to the other tray icons. No Explorer restart was used.

## Installed-host verification: version 0.2.1

The public mod identity `app-theme-toggler-tray` was compiled and enabled in
Windhawk. The older `theme-toggler-tray-safe` local mod is disabled. Scheduling
and logging remain off. Windows registered the new stable notification GUID.
The Settings list labels this entry **Windhawk**, despite the distinct mod name
and hover tooltip. Turning on its visibility switch was matched to the GUID by
read-only registry inspection; the user confirmed the icon appeared beside the
clock. No undocumented promotion-registry writes were used. Logoff/reboot
persistence and actual Explorer recovery remain untested.

The final source omits explicit architecture metadata as required by the current
catalog validator; Windhawk's default still includes both x86 and x86-64.
The upstream offline encoding, readme, settings, keyword, line-length,
compactness, and callback-signature/scope validators reported zero errors and
zero manual-review items. This is a subset, not a full GitHub CI run.

## Installed-host verification: version 0.2.0

The app-only version was compiled through the existing Windhawk editor and
enabled. Installed source matched the tested workspace source after normalizing
line endings. Configuration readback showed version 0.2.0, `windhawk.exe` only,
x86/x64 enabled, scheduling off, and logging off. A dedicated tool-mod process
was observed. Installation preserved the initial settings: apps Light (`1`),
Windows Dark (`0`). After the requested sun-icon click, registry readback showed
apps Dark (`0`) and Windows still Dark (`0`). The user confirmed that only app
mode changed and the Windows mode/translucent taskbar stayed unchanged. This is
one installed-host transition, not the full repeated/multi-monitor matrix.

The user subsequently reported no multi-monitor issues with app-only switching.
Exact display count, models, DPI values, and transition count were not supplied;
this report does not replace the full matrix or reproduce/fix upstream #5893.
The reported icon problem was clarified as visibility under the hidden-icons
arrow with difficulty keeping it beside the clock, not a missing/running failure.

## Historical installed-host startup correction: version 0.1.2

The initial build passed its x64 harness but failed to show an icon when installed.
Diagnosis found two compatibility errors in the fork:

1. Installed Windhawk 1.7.3's `windhawk.exe` has PE machine `0x014C` (x86), even on
   this Windows 11 x64 system. The fork's x64-only metadata prevented it from
   loading into that host. Version 0.1.2 explicitly supports x86 and x86-64, and
   the build script checks metadata and compiles/tests both architectures.
2. The installed launcher already runs elevated. Version 0.1.0 rejected that
   inherited token before creating its window. The corrected mod accepts the
   host's privileges without requesting elevation, and permits only its two
   pointer-free shell callback messages on its own window.

Version 0.1.2 was compiled through the user's existing Windhawk editor and enabled.
The real dedicated `-tool-mod "local@theme-toggler-tray-safe"` process was observed.
Its log showed inherited privileges, settings initialization with scheduling off,
and the entry-point hook. `Shell_NotifyIconGetRect` returned `S_OK` for its icon.
The user then confirmed that the moon icon was present under hidden icons.

This verifies host startup and real icon registration/presence. It does not
establish theme switching or multi-monitor rendering correctness. Explorer was
not restarted and no live theme change was made during this correction.

## Review performed

### User-observed tray visibility, 2026-12-03

After the startup correction, the user confirmed that the toggler changed the
setting but reported disappearing tray text/icons. Windows 11 Taskbar Styler
1.11.2 was enabled with its fixed-tint `TranslucentTaskbar` theme.

- With only Taskbar Styler temporarily disabled, the user confirmed tray text
  and icons stayed visible in both light and dark modes.
- A theme-aware `CommonBgBrush` override improved readability but the user
  rejected its reduced translucency. It was removed and is not the final fix.
- With the original background restored and only clock/system-tray foreground
  set to white, the user repeated switching and confirmed that **both the
  translucency and readability looked right**. Exact targets are recorded in
  [INVESTIGATION.md](INVESTIGATION.md#tray-visibility-with-translucenttaskbar).
- Registry readback verified the empty background override, foreground rule,
  and that Taskbar Styler remained enabled. Its original settings were backed
  up. No toggler code changes, extra theme notifications, or Explorer restarts
  were needed for this adjustment.

These are user-observed results on this installed configuration, not automated
pixel checks, a sustained transition stress test, or the #5893 acceptance matrix.

### Source and API review

- Compared upstream 1.2.2 and issue #5893; reviewed primary Windows/Windhawk
  documentation linked in [INVESTIGATION.md](INVESTIGATION.md).
- Kept the upstream dedicated-tool architecture, attribution, MIT terms, and a
  distinct fork ID. Added fail-closed bootstrap checks.
- Checked failure paths for partially created resources, watcher rearming,
  event-handle lifetime, modal-menu shutdown, shell absence, and theme failures.
- Production source contains no theme-change polling loop, Explorer restart
  command, game target, registry flush, or private theme export lookup.

## Not yet validated

- Full repeated unload/reload lifecycle and process-exclusion checks under the
  Windhawk host beyond the startup checks above.
- Standard-user end-to-end switching, broader mouse/keyboard/menu interaction
  coverage beyond the user-observed click, actual Explorer restart recovery,
  visual rendering at mixed DPI, sustained idle performance, sleep/resume, or
  logoff behavior.
- Reproduction or correction of #5893, or any physical multi-monitor acceptance
  case in [TEST-PLAN.md](TEST-PLAN.md).

These are release-validation gaps. Passing unit/native harness checks must not
be presented as visual proof that every taskbar updates.
