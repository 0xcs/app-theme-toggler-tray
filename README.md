# App Theme Toggler Tray

A small Windows 11 Windhawk tool mod. Click its sun/moon tray icon to toggle
**Choose your default app mode**, while **Choose your default Windows mode**
and taskbar colors stay as selected. Version **0.3.0** has no scheduling.

![App Theme Toggler Tray in the Windows 11 notification area](docs/images/tray-0.3.0.png)

## How this differs

Theme Toggler Tray 1.2.2 changes both Windows and app mode. This fork changes
apps only: Windows Dark + apps Light becomes Windows Dark + apps Dark after one
click. Applications with their own theme overrides may ignore the preference.

| Behavior | App Theme Toggler Tray | Reviewed upstream 1.2.2 |
|---|---|---|
| Default app mode | Toggles Light/Dark | Toggles Light/Dark |
| Default Windows mode | Preserved | Changes with apps |
| Tray icon | Sun/moon shows app mode | Fixed icon |
| External preference changes | Event-driven synchronization | No registry watch |

Catalog submission: [Windhawk PR #8313](https://github.com/ramensoftware/windhawk-mods/pull/8313).
An app-only option is being offered to the original author; this separate mod
has not been accepted into the catalog. Source installation remains available.

## Install or update

1. Use Windows 11 and Windhawk 1.7.3 or a compatible later release. The source
   builds for x86 and x64; physical ARM64 validation remains outstanding.
2. Disable the original Theme Toggler Tray or other automatic theme switchers
   while evaluating this mod.
3. In Windhawk, choose **Create a new mod**, replace the template with
   [the complete source](mods/app-theme-toggler-tray.wh.cpp), compile and enable.
   To update an existing local copy, replace its code in the editor and compile.
4. Keep the include rule as `windhawk.exe`. Windhawk runs it in a dedicated tool
   process; do not add Explorer, games, or wildcard targets.
5. Look under the **^ hidden-icons arrow** and drag the sun/moon beside the clock,
   or enable its entry in **Taskbar settings > Other system tray icons**. Windows
   may label it **Windhawk**; identify the App Theme Toggler Tray hover tooltip.

Windhawk 2.0 also provides an official CLI for updating a local copy:

```powershell
& 'C:\Program Files\Windhawk\windhawk-cli.exe' mod install local@app-theme-toggler-tray --file .\mods\app-theme-toggler-tray.wh.cpp --strict
```

The mod does not request elevation. It accepts the privileges of its host;
a portable Windhawk started as administrator can pass on that elevated token.
No Explorer restart is needed. The original stable GUID preserves tray visibility
where Windows accepts it. If Windows rejects that identity after a host-path
change, HWND/uID fallback keeps the icon usable, but visibility may need to be
set again. The mod does not force pinning or edit shell promotion settings.

## Use

- **Sun:** apps currently Light. **Moon:** apps currently Dark. Icon color follows
  the separate Windows mode for contrast. Invalid settings show a gray icon.
- **Click or keyboard activation:** toggle app mode once.
- **Right-click:** choose Light apps, Dark apps, refresh the theme notification
  once without changing values, or open Windows color settings.
- **External changes:** Windows Settings changes update the icon without polling.
- **Contrast themes:** switching is refused until the contrast theme is disabled.
- **Scheduling:** removed in 0.3.0. Startup, resume, time changes and settings
  callbacks never select an app mode. Old schedule settings have no effect.

## Behavior and limits

The only writable preference is the current user's `AppsUseLightTheme` DWORD
under `HKCU\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize`.
The value must already exist as REG_DWORD 0 or 1. Writes are checked and read back;
errors and observed competing edits are reported. `SystemUsesLightTheme` is
read-only context and is never written or restored.

**The last selected app mode remains after disabling or uninstalling the mod.**
This intentionally changes the user's Windows preference. Hooking registry reads
in every application would require broad injection and would not be equivalent
to changing that global preference. The catalog maintainer must approve this
exception to Windhawk's normal no-persistent-changes rule.

The registry watch covers only the `Themes` subtree, including deletion and
recreation of `Personalize`. Events trigger a read, not another write or desktop
broadcast. There is no continuous polling. If the shell is absent, at most five
delayed retries run; a later `TaskbarCreated` event rebuilds the icon.

Theme notifications have a 100 ms per-window timeout and a 3-second total budget.
Unresponsive apps may miss a notification; the menu provides a manual refresh.
Windows registry preference names and `ImmersiveColorSet` remain compatibility
conventions, not a documented Windows-wide theme-setting contract.

**Upstream issue #5893 remains unverified.** App-only switching preserves Windows
mode and does not fix the reported secondary-taskbar theme-switching bug. The
user confirmed working app-only transitions and readable taskbars across their
monitors; the full mixed-DPI, hot-plug and logoff matrix remains outstanding.

## Logging and troubleshooting

Use Windhawk's own logging switch. Logs cover initialization, observed preference
changes, checked writes, notification results, tray identity fallback, shell
recovery and cleanup. There is no second logging setting. Window titles and
personal file paths are not logged. Error balloons are best-effort.

If app mode is unavailable, select it in Windows Settings first. If the entire
`Themes` ancestor was removed, re-enable the mod after restoring that key. For
taskbar contrast issues with custom styles, preserve the style settings and
compare with Taskbar Styler disabled; see [the investigation](docs/INVESTIGATION.md).

Disable or remove this mod through Windhawk to uninstall. Its threads are joined,
pending retry timers canceled, and its icon, window and owned handles released.

## Build and test

```powershell
.\scripts\build.ps1 -Test
.\scripts\build.ps1 -WindhawkPath 'D:\Tools\Windhawk-1.7.3' -Test
```

The build uses the selected installation's compiler/engine and available x86/x64
architectures, with warnings as errors. The beta engine can be linked directly
when it has no import library. Explicitly request `-Architecture x86,x64` when
both engine architectures are present. Outputs stay in ignored `build/`.

The test adapter compiles unchanged feature code extracted before the canonical
launcher; production DLL builds compile the whole source. Tests mock Shell calls,
token results and personalization writes. Native Windows APIs verify icon alpha,
resource cleanup, message timeouts and registry notifications in a disposable
volatile fixture. They never write the real personalization preference, show
tray icons, broadcast to desktop apps, or restart Explorer. Some native tests
require running outside a restricted execution sandbox, not UAC elevation.

See [validation evidence](docs/VALIDATION.md) and the
[multi-monitor test plan](docs/TEST-PLAN.md) for results and remaining limits.

## Attribution and licensing

Maintained by **[Cole Shaffer](https://github.com/0xcs)**. Derived from
**[Husam-Abdulraheem's Theme Toggler Tray](https://github.com/Husam-Abdulraheem)**,
with the unmodified official Windhawk tool-mod launcher. The original credit and
MIT notice remain in the single-file source, [NOTICE.md](NOTICE.md) and
[LICENSE](LICENSE). Retain them when redistributing.
