# App Theme Toggler Tray

A small Windhawk tool mod with a sun/moon notification-area icon and single-click
switching of **Choose your default app mode**. Version **0.2.2** changes only
app mode; **Choose your default Windows mode** and the taskbar stay as selected.
The icon shows the current app mode. For example, Windows Dark + apps Light
becomes Windows Dark + apps Dark after one click.

## How this differs

The reviewed upstream **Theme Toggler Tray 1.2.2** switches both Windows and app
mode. **App Theme Toggler Tray switches apps only.** Keep your Windows mode,
translucent taskbar, and taskbar colors while changing applications that follow
the default app preference. The optional schedule also changes apps only.

| Setting | App Theme Toggler Tray | Reviewed upstream 1.2.2 |
|---|---|---|
| Default app mode | Toggles Light/Dark | Toggles Light/Dark |
| Default Windows mode | Preserved | Changes with apps |
| Tray icon | Sun/moon follows app mode | Fixed icon |
| External app-mode changes | Event-driven synchronization | No registry watch |

The tester reports **no multi-monitor issues on their Windows 11 setup** with
app-only switching. This is a user-reported result on one setup, not a guarantee
for every display configuration. App-specific theme overrides still take precedence.

**Issue #5893 has not been reproduced here, and this fork does not claim to fix it.**
The implementation is compiled and locally tested. Version 0.2.0 was installed
and a user-observed click changed apps Light → Dark while Windows stayed Dark.
Earlier versions switched both modes; their visibility results are recorded separately.
App-only switching avoids changing taskbar mode and does not fix the upstream
secondary-taskbar theme-switching bug. Full multi-monitor acceptance remains
outstanding.

## Install from source

Catalog submission: [Windhawk PR #8313](https://github.com/ramensoftware/windhawk-mods/pull/8313).
It is awaiting maintainer review; use the source installation below for now.

1. Use Windows 11 x64 and Windhawk 1.7.3 or a compatible later version. This local
   build supports both its 32-bit tool host and x64 hosts. Windows 11 being
   64-bit does not mean that Windhawk 1.7.3's host is 64-bit. ARM64 is not declared supported.
2. Disable the original **Theme Toggler Tray**, the earlier local
   `theme-toggler-tray-safe` build, and other automatic theme switchers
   while evaluating this fork.
3. Open your existing Windhawk installation. In its local mod editor, choose **Create a
   new mod**, replace the template with the entire contents of
   [mods/app-theme-toggler-tray.wh.cpp](mods/app-theme-toggler-tray.wh.cpp), then
   compile and enable it. Follow the editor's local-mod compile/save controls.
4. Keep the process include rule exactly `windhawk.exe`. Do not add Explorer,
   wildcard rules, or games. The bootstrap launches a dedicated Windhawk process.
5. Look under the **^ hidden-icons arrow**. Hover the sun/moon to identify
   **App Theme Toggler Tray**, then drag it onto the visible tray beside the clock.
   In **Settings → Personalization → Taskbar → Other system tray icons**, Windows
   may group or label it as **Windhawk** because that is its host executable.
   Version 0.2.1 gives this icon a stable GUID and descriptive tooltip. Windows
   controls visibility; the mod does not force pinning or alter shell registry settings.

Windows Settings can show several entries named **Windhawk**. On the tested PC,
turning on this mod's entry moved the sun/moon beside the clock. The name in
Windhawk and the hover tooltip is **App Theme Toggler Tray**; the Settings list
uses the host executable's name. There is no separate Settings display-name
field in the documented notification-icon API. Avoid enabling unrelated entries.

The mod does not request or require elevation. It supports the privileges its
Windhawk host already has, including the elevated daemon used by installed
Windhawk 1.7.3. Installing Windhawk itself is separate from running this mod.
No system files, services, startup tasks, or machine-wide settings are installed
by this project. The generated validation DLL is not an installer: let Windhawk
compile the source and manage its compiler runtime dependencies.

Windhawk's authoring workflow is documented in
[Creating a new mod](https://github.com/ramensoftware/windhawk/wiki/Creating-a-new-mod).

## Use and settings

- **Sun:** current app mode is light. **Moon:** current app mode is dark.
  Version 0.2.2 uses a larger sun, thicker rays, and a broader crescent. Icons
  are bright white on dark Windows mode and near-black on light Windows mode;
  contrast themes use the Windows system foreground color.
  An unavailable state uses a gray icon and explanatory tooltip.
- **Single click / keyboard activation:** toggle the default app mode only.
  Version-4 selection callbacks are handled without also toggling on mouse-up.
- **Right click:** explicit Light apps/Dark apps, send one theme notification without
  changing values, or open Windows color settings.
- **External changes:** the icon follows registry and Windows theme events.
  Windows mode is read only for icon contrast and tooltip context. A Windows-mode
  change never makes the mod rewrite it. The mod does not continually enforce
  its preferred app mode.
- **Contrast themes:** toggling is refused; scheduled writes are skipped while a
  contrast theme is active. The icon uses a Windows system color.

| Setting | Default | Meaning |
|---|---|---|
| `schedule_enabled` | `false` | Enable optional daily app-mode switching |
| `light_at` | `07:00` | Light app mode starts; local 24-hour `HH:MM` |
| `dark_at` | `19:00` | Dark app mode starts; local 24-hour `HH:MM` |
| `diagnostic_logging` | `false` | Add observed-state and taskbar-recipient logs |

Equal or malformed times disable scheduling with a log entry. An enabled schedule
reconciles on initialization, settings reload, resume, clock/time-zone changes,
and its next boundary. Manual changes otherwise persist until the next boundary.
It uses an absolute UTC one-shot waitable timer, does not wake a sleeping PC, and
does not poll the clock. A time inside the spring DST gap advances to the first
valid minute (gaps up to three hours). A repeated fall time uses its first
occurrence. If both boundaries normalize to the same instant, dark wins.

## Behavior and limits

The mod uses documented Win32 APIs for its window, icons, event waits, registry
access, time conversion, and notifications. Two unavoidable compatibility areas
are described in [the investigation](docs/INVESTIGATION.md): the personalization
registry conventions, and the upstream Windhawk 1.7.3 tool-process bootstrap's
private process-creation entry point. No private theme exports or Explorer hooks
are used for theme changes.

The only writable preference is the current user's `AppsUseLightTheme` DWORD under
`Software\Microsoft\Windows\CurrentVersion\Themes\Personalize`.
It must already exist with value 0 or 1. Missing, malformed, inaccessible, or
conflicting app values produce an error rather than guessed defaults. Select a
default app mode in Windows Settings to establish a valid value if needed.
`SystemUsesLightTheme` is never written, including during scheduled changes and
error handling. A missing/invalid system value does not block app switching.

Each app-mode write is checked, read back, and logged. A concurrent writer can
still race a read and write; an observed readback mismatch is reported. There
is no second Windows-mode write or rollback. A failure does not trigger endless
write retries, and the icon is refreshed from the actual app-mode value.

There is no idle polling timer. A registry ancestor watch also detects deletion
and recreation of the personalization key. Ordinary unrelated changes under
that ancestor can wake the worker, but do not cause theme writes or broadcasts.
Shell unavailability triggers at most five delayed tray-add retries per recovery
cycle, then waits for another shell/display event. `TaskbarCreated` rebuilds the
icon and renegotiates its callback version. The mod never restarts Explorer.

Theme notifications run on a second, sleeping-when-idle worker: at most 100 ms
per recipient, with a 3-second delivery budget checked between recipients and
cancellation during shutdown. Some recipients can be skipped or time out; logs
report this. Message delivery and correct registry values do not confirm rendered
taskbar colors. Some applications also require their own theme support.

## Logging and troubleshooting

Enable Windhawk debug logging in the mod's editor/advanced controls. Normal logs
cover initialization, scheduling state, requested app values, registry errors,
notification counts, icon failures, shell recovery, and cleanup.
Turn on `diagnostic_logging` to include theme observations and taskbar HWND/PID,
class, delivery order, result, and elapsed time. No window titles or personal file
paths are logged. Error balloons are best-effort; Windows may suppress them.

- No icon: update to 0.1.2 or newer; earlier builds had an incorrect x64-only
  target, and 0.1.0 also incorrectly rejected elevated hosts.
  Check the overflow and the log. Registry watch failures and worker
  initialization errors are explicit. Re-enable after correcting
  the cause; do not broaden the include rule.
- Wrong icon: check the app-mode value and whether another theme tool is
  changing it. Re-enable if the watch ancestor itself was removed and no normal
  Windows event has arrived to reconnect it.
- Tray text/icons appear to disappear: compare with Taskbar Styler temporarily
  disabled, keeping its settings. A fixed dark translucent background can hide
  light-mode foreground glyphs. On the tested `TranslucentTaskbar` setup,
  keeping tray lettering white restored readability in both modes while
  preserving the original translucent background. See the
  [tested foreground adjustment and rollback](docs/INVESTIGATION.md#tray-visibility-with-translucenttaskbar).
- Secondary taskbar wrong: preserve the log and screenshots, follow the
  [reproduction protocol](docs/TEST-PLAN.md), and keep the status **unverified**.
  The menu's single notification refresh is a diagnostic experiment, not a fix.

Disable or remove this local mod in Windhawk to uninstall. Cleanup removes its
icon, cancels waits/timers, joins workers, destroys its window/class, and releases
owned resources. The last selected Windows theme remains in place; this is a
user preference, not an installation artifact.

## Build and verification

From the repository root in PowerShell:

```powershell
.\scripts\build.ps1 -Test
# For a different installed/portable Windhawk location:
.\scripts\build.ps1 -WindhawkPath 'D:\Tools\Windhawk' -Test
```

The script uses Windhawk's bundled Clang and installed x86/x64 SDKs, enables warnings
as errors, restores temporary environment changes, and writes only to `build/`.
Tests exercise the production implementation. Registry writes are in-memory
fault injections; the Shell icon and token elevation result are mocked for
lifecycle tests. Hidden-window/event/GDI behavior uses native Windows APIs. A
separate hidden test child validates notification timeouts. Tests do not change
your real theme, install a tray icon, broadcast theme messages to the desktop, or
restart Explorer. The lifecycle tests register a read-only real registry watch.

See [validation results](docs/VALIDATION.md) for executed checks and limits, and
[the multi-monitor plan](docs/TEST-PLAN.md) for the remaining release gate.

## Attribution and licensing

This fork is maintained by **[Cole Shaffer](https://github.com/0xcs)**, whose name
and profile appear in the mod's displayed author metadata. It derives from
**Husam-Abdulraheem's Theme Toggler Tray 1.2.2**, with the Windhawk tool-mod
bootstrap from the upstream file/wiki. The original author's credit and profile
remain in the source comments, alongside the MIT notice. Keep those credits
when publishing. See [NOTICE.md](NOTICE.md) and [LICENSE](LICENSE).
