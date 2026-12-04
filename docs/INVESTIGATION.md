# Investigation: secondary taskbar theme lag

Status as reviewed on **2026-12-03: not reproduced here; no confirmed fix**.

**Current scope, version 0.2.1:** at the user's request the mod now toggles only
the default app mode. It never writes `SystemUsesLightTheme`. The upstream
investigation below concerns switching Windows/taskbar mode; preserving that
mode is a change of scope, not evidence that #5893 is fixed.

## Reviewed upstream evidence

| Item | Revision / observation |
|---|---|
| [Theme Toggler Tray source](https://github.com/ramensoftware/windhawk-mods/blob/4859d479f73c86feed28cd9e3b9f50d98c8b5a8b/mods/theme-toggler-tray.wh.cpp) | Version 1.2.2; file blob `9e532b22cde705e15e710fe2f777c3db618a8051` |
| [Latest file commit reviewed](https://github.com/ramensoftware/windhawk-mods/commit/4859d479f73c86feed28cd9e3b9f50d98c8b5a8b) | Changed a message-only window to a hidden top-level window to receive shell-recreation broadcasts |
| [Issue #5893](https://github.com/ramensoftware/windhawk-mods/issues/5893) | Open, zero comments at retrieval; first toggle leaves the secondary taskbar unchanged, following toggles leave it one state behind |
| [Repository policy](https://github.com/ramensoftware/windhawk-mods/blob/main/README.md) | Mods without an explicit license default to MIT; updates to another author's mod go through that author or use a new mod ID |

The issue supplies no exact Windows build, monitor topology, trace, or controlled
comparison against Windows Settings. It establishes the reported symptom, not
its internal Explorer cause.

## What source inspection establishes

Upstream reads `SystemUsesLightTheme`, writes its inverse to both system/app
values, then synchronously broadcasts `WM_SETTINGCHANGE` with
`L"ImmersiveColorSet"`. It ignores both write results and the notification result;
the read does not validate DWORD type/length. It has no external-change watch,
uses a fixed icon, returns from initialization before window creation is known
to succeed, and can close the worker handle after a two-second unload wait
without proving the worker stopped. Those are concrete reliability problems.

**It already uses `HWND_BROADCAST`.** It is incorrect to diagnose #5893 simply as
"the code only sends to the primary taskbar." Windows documents broadcast
delivery to top-level windows; this does not promise that every child/XAML island
has refreshed its theme cache before the call returns. A five-second broadcast
timeout is also per window, not a five-second total bound.
[SendMessageTimeoutW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-sendmessagetimeoutw)
describes those semantics; [WM_SETTINGCHANGE](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-settingchange)
describes the application notification mechanism.

The upstream shell-recovery change concerns **receipt of `TaskbarCreated` by the
mod's own hidden window**, not secondary taskbar theme propagation. A
message-only window would not receive that broadcast. This fork retains a hidden
top-level window. Microsoft's [taskbar documentation](https://learn.microsoft.com/en-us/windows/win32/shell/taskbar)
requires recreating icons when the shell announces taskbar creation.

## Root-cause assessment: hypothesis, not proof

If both registry values and the primary taskbar are correct while the secondary
taskbar consistently displays the previous state, the strongest working
hypothesis is **stale Explorer theme state or notification ordering across shell
components**. The expected value has reached persistent configuration but has
not been adopted by every rendering component. An ordinary repaint need not
refresh the cached theme. A missing checked write is a real defect, but by itself
does not explain why only one taskbar regularly lags after the other one updates.

Microsoft's [XAML resource/theming design notes](https://github.com/microsoft/microsoft-ui-xaml/blob/main/docs/design-notes/resources.md)
describe separate theme-change propagation and resource reevaluation. They are
architectural context, **not evidence of the specific implementation or defect
in Windows 11 Explorer**. Notification timing, another shell mod, a Windows-build
regression, and interactions with custom system/app modes remain alternatives.

We did not inspect or instrument Explorer's private theme cache, and cannot name
the exact stale field, missing internal event, or responsible thread. Calling
this a confirmed root cause would exceed the evidence.

## How to discriminate the causes

1. Reproduce the upstream sequence on a machine with two visible taskbars,
   beginning in Windows Settings with both modes Light. Capture the initial
   image, both registry values, and the first two clicks. Repeat from Dark.
2. Verify both DWORDs after each click. An incorrect/missing value supports a
   configuration-write failure. Correct values plus stale rendering move the
   investigation toward shell notification/cache propagation.
3. Repeat using Windows Settings, then upstream alone, then this fork alone on
   the same Windows build and topology. If Settings also fails, investigate a
   broader Windows/shell problem. If only other taskbar mods make it fail,
   identify that interaction before changing this mod's notification strategy.
4. Enable diagnostic logs in this fork. Record `Shell_TrayWnd` and
   `Shell_SecondaryTrayWnd` delivery order, timeout results, and screenshots after
   the first notification. These class names are observations, not supported
   shell programming contracts.
5. While the values remain unchanged, invoke **Refresh theme notification once**.
   If the secondary taskbar catches up, that supports an ordering/event-handling
   hypothesis. It does not prove a reliable fix or identify the exact internal
   failure. If delivery timed out, distinguish that from successful delivery
   followed by stale rendering.
6. Only on a disposable diagnostic build, compare controlled delivery orders
   with a message trace. Do not promote a primary-first ordering assumption or
   timed duplicate broadcast into a supported fix without repeated evidence.
   See [the full matrix and acceptance gate](TEST-PLAN.md).

Do not use `RegFlushKey` as a visual refresh: persistence is not theme-cache
invalidation. Do not infer a fix from registry readback, from a broadcast return
value, from moving a window, or from restarting Explorer.

## Implementation choices and compatibility boundaries

| Area | Choice and reason |
|---|---|
| Process scope | `@include windhawk.exe`, using Windhawk's default x86 and x86-64 architectures. The catalog requires tool mods to omit explicit architecture tags. Windhawk 1.7.3 uses an x86 host even on Windows 11 x64; the earlier x64-only restriction prevented loading. Session-0/service contexts are excluded. Existing host privileges are supported without an elevation request. Version 0.1.2 corrects both host architecture and elevated-token compatibility. |
| Bootstrap | Adapted official 1.7.3 snippet; added fail-closed session-query and entry-point-hook checks. It still uses private `CreateProcessInternalW` and a hook in its own dedicated Windhawk process. This is a compatibility exception, not a documented Windows API. Replacing the launcher requires separate host-integration tests. |
| Theme backend | Documented registry functions operate on conventional personalization values. The values and `ImmersiveColorSet` payload are not a documented public setter contract for Windows-wide light/dark mode. No stable public global setter was identified in the reviewed documentation. Per-app dark-mode APIs cannot set all taskbars. |
| Checked writes | Version 0.2.0 writes only `AppsUseLightTheme`, validates its type/size/value, checks the result, and reads it back. Manual and scheduled paths share this app-only writer. Windows mode is optional read-only context. The earlier two-value writer and rollback have been removed. |
| Notification | A worker enumerates top-level windows and sends the same setting notification with per-window timeout and total delivery budget. Enumeration is for bounded delivery and diagnostics, not a claimed taskbar fix. No synthesized `WM_THEMECHANGED`, private theme ordinal, arbitrary sleeps, forced redraw, or automatic duplicate notification. |
| Synchronization | One persistent window thread waits for registry events and its message queue. Re-arm the one-shot watch before reading. Watch `CurrentVersion` recursively so replacing `Themes`/`Personalize` is visible. App mode determines sun/moon shape; read-only Windows mode determines icon contrast. Never broadcast just because the watch fired. |
| Recovery | `TaskbarCreated` causes icon re-add and callback version setup; finite add retries handle shell startup races. Display/DPI events regenerate the bitmap. Elevated hosts allow the two pointer-free tray messages on the owner window with documented `ChangeWindowMessageFilterEx`, so Explorer can deliver callbacks across integrity levels. |
| Lifetime | Ready/failure handshake, synchronized callback access to event handles, stop event, cancel an open context menu, join both workers, then release window/icons/class/registry/event handles. No detach-and-unload timeout. |
| Scheduling | Disabled by default; one-shot absolute timer. Validated local times, DST gap/fold handling, resume/clock/time-zone reconciliation; no periodic scan, network, location API, or scheduled task. |

The bootstrap architecture is described in
[Windhawk's official tool-mod guide](https://github.com/ramensoftware/windhawk/wiki/Mods-as-tools:-Running-mods-in-a-dedicated-process).
Host architecture declarations follow
[Windhawk's metadata reference](https://github.com/ramensoftware/windhawk/wiki/Creating-a-new-mod#architecture).
The inherited-elevated host's owner-window callback handling uses
[ChangeWindowMessageFilterEx](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-changewindowmessagefilterex)
only for `TaskbarCreated` and its tray callback, not a process-wide filter change.
The registry watch follows [RegNotifyChangeKeyValue](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regnotifychangekeyvalue):
one registration per pending notification, on a persistent thread, closed before
its event. Tray callback versioning follows
[Shell_NotifyIconW](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shell_notifyiconw)
and [NOTIFYICONDATAW](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/ns-shellapi-notifyicondataw).
Scheduling uses documented
[UTC/local conversion](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-tzspecificlocaltimetosystemtimeex)
and [one-shot waitable timers](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-setwaitabletimer).

## Conclusion supported by current evidence

The fork addresses observable mod-level reliability defects and provides better
diagnostics. **The exact Explorer root cause and the outcome for #5893 remain
unverified.** A physical multi-monitor reproduction and controlled before/after
test are required before changing that status.

## Tray visibility with TranslucentTaskbar

On 2026-12-03 the user reported that version 0.1.2 changed the theme setting,
but tray text and icons appeared to disappear. Installed settings showed
Windows 11 Taskbar Styler 1.11.2 enabled with `TranslucentTaskbar`, using its
default fixed dark blur tint (`#25323232`). The theme changes the taskbar and
overflow backgrounds without providing a corresponding foreground override.

Temporarily disabling only Taskbar Styler, without removing its saved settings,
made the tray readable through Light → Dark and Dark → Light according to the
user. An initial experiment set this style constant and re-enabled Taskbar Styler:

```text
CommonBgBrush=<WindhawkBlur BlurAmount="18" TintColor="{ThemeResource SystemChromeMediumColor}" TintOpacity="0.75" />
```

The user confirmed readability, but rejected this experiment because the 75%
tint compromised the desired translucency. **That background override is no
longer applied and is not the accepted solution.** It had already been cleared
from saved settings when we inspected the user's follow-up.

The accepted adjustment preserves the original `TranslucentTaskbar` background
and applies one control style to the clock and system-tray glyphs. In **Windows
11 Taskbar Styler → Settings → Control styles**, the target is:

```text
TextBlock#TimeInnerTextBlock, TextBlock#DateInnerTextBlock, SystemTray.AdaptiveTextBlock#Base > TextBlock#InnerTextBlock, SystemTray.AdaptiveTextBlock#LanguageInnerTextBlock > TextBlock#InnerTextBlock, TextBlock#BatteryTextBlock
```

Its style is:

```text
Foreground=White
```

The targets and foreground setting follow the
[upstream text-color guide](https://github.com/ramensoftware/windows-11-taskbar-styling-guide#text-color).
They keep this lettering white in both Windows modes, appropriate to the user's
dark translucent desktop background. This is a local visual preference, not
automatic contrast adaptation to arbitrary wallpapers, and does not recolor
third-party bitmap tray icons or the toggler's generated sun/moon.

Registry readback verified the empty background override, exact foreground
rule, and `Disabled=0`. The user repeated light/dark switching and confirmed
both the translucency and readability now looked right. Other mod settings were
preserved. To undo the foreground adjustment, clear the added target and style
and save; keep Taskbar Styler enabled. Original settings were backed up locally
to `build/taskbar-styler-before-contrast.reg`, which is excluded from the source
package.

This supports a style/contrast interaction on this setup. No Explorer renderer
internals were traced, and it is not a reproduction or fix of #5893. No toggler
code or theme-notification strategy changed, and Explorer was not restarted.
