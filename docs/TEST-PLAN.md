# Windows 11 multi-monitor acceptance plan

Status: the full acceptance matrix below remains **not executed**. Individual
user-observed checks and automated coverage are recorded separately in
[VALIDATION.md](VALIDATION.md).

## Current acceptance: app-only mode, version 0.2.1

1. In Windows Settings choose Custom, Windows Dark, apps Light. Record both
   registry values. Click the sun once: apps must become Dark, Windows must
   remain Dark, and the icon must become a moon. Click again: only apps return
   to Light. Repeat with Windows Light and both starting app modes.
2. Test right-click Light apps/Dark apps, keyboard activation, and 50 alternating
   clicks. After every activation verify `SystemUsesLightTheme` is unchanged;
   inspect all taskbars, tray text/icons, and the user's translucent styling.
3. Change only app mode through Windows Settings: the icon and tooltip must
   follow it. Change only Windows mode: preserve that choice and keep icon
   shape tied to app mode. Apps with their own theme override may not follow.
4. Enable a short test schedule: only apps change at boundaries, initialization,
   resume, and schedule reconciliation. Disable scheduling after the test.
5. Repeat across the topology matrix below. Missing/corrupt app values and
   write/readback failures belong in the isolated harness. Missing/corrupt
   Windows-mode data must not prevent a valid app-only write.

The historical upstream reproduction protocol and #5893 gate below are research
for a Windows-mode toggler. They do not apply as a claim that 0.2.0 fixes that bug.

## Record the environment

Record the exact `winver` version/build plus cumulative-update revision, GPU and
driver version, Windhawk version, source revision/hash, monitor models/connections,
scaling, resolution, refresh rates, arrangement and primary monitor. Record
taskbar-on-all-displays, autohide, transparency, accent-on-taskbar, contrast theme,
system/app modes, third-party shell tools, and enabled Windhawk mods.

Use the normal desktop session. Test both a standard-user portable host and the
already-elevated daemon of an installed Windhawk 1.7.3 host. The mod must launch
without requesting elevation in either case. Keep the target rule `windhawk.exe`.
Initially disable other theme/shell customizers and leave this mod's schedule off.
Use a disposable test account/VM where corrupt-value and access-failure tests are
needed; do not change ACLs or corrupt the daily-use personalization key.

## Topology and build matrix

| Dimension | Required coverage |
|---|---|
| Windows | Each supported Windows 11 release/build intended for distribution; include the exact build that reproduces #5893 and latest installed cumulative update |
| Baseline | One monitor; then two; three or more if available |
| Scaling | Equal DPI, then mixed 100% / 150% / 200%; change the primary screen |
| Layout | Secondary left/right/above primary; include negative desktop coordinates |
| Connections | Internal + HDMI/DisplayPort; dock/hotplug; disconnect/reconnect secondary |
| Taskbars | All displays on/off; autohide on/off; normal and overflow tray icon |
| Appearance | Light, Dark, both mixed custom modes; transparency/accent combinations; contrast theme |
| Session | Lock/unlock, sleep/resume, logoff/logon, remote-desktop reconnect if supported |
| Coexistence | Clean baseline first; re-enable shell/theme mods individually afterward |

## Reproduce #5893 before evaluating a fix

1. With this fork disabled, run upstream 1.2.2 at the pinned revision in
   [INVESTIGATION.md](INVESTIGATION.md). In Windows Settings set both system and
   app mode to Light. Wait for all taskbars to stabilize.
2. Capture all taskbars and an app on each screen. Record both registry DWORDs.
3. Click upstream once. At approximately 0.5 s, 2 s, and 10 s, record the primary
   and every secondary taskbar independently, plus both values. A taskbar still
   Light while the system/app values and main taskbar are Dark reproduces the
   reported first transition.
4. Click again and record the same evidence. A secondary taskbar that becomes
   Dark while the rest becomes Light reproduces the reported one-toggle lag.
5. Repeat from Dark and repeat the sequence at least five times. Preserve any
   failure instead of toggling repeatedly until it happens to look correct.
6. Repeat a comparable Light/Dark sequence using Windows Settings as the control.
7. Disable upstream, enable this fork with diagnostic logging, and repeat on the
   **same** account/build/topology without restarting Explorer between toggles.

Evidence for each run: timestamp, source hash, initial state, trigger, requested
state, actual registry values, primary/secondary visual state, per-recipient
notification results, screenshots/video, and elapsed time. Registry readback and
tray tooltip agreement alone do not satisfy the visual observation.

If the first notification leaves a secondary taskbar stale, capture that failure,
then use **Refresh theme notification once** without rewriting the registry.
Record whether it catches up. Record the run as requiring a diagnostic refresh;
it is not a clean pass for ordinary single-click switching.

## Functional, reliability, and performance checks

### Tray text/icon visibility and other taskbar mods

For the reported disappearance of tray text and icons, record the transition
direction and whether the elements are absent or merely have poor contrast.
Inspect the clock/date, volume/network glyphs, hidden-icons arrow, colored
third-party tray icons, and this mod's sun/moon separately. Test both the visible
tray and overflow panel against a dark and a light desktop background.

1. Save the enabled-mod list and taskbar-style settings. Reproduce with the
   existing setup and capture both modes without restarting Explorer.
2. Temporarily disable only Windows 11 Taskbar Styler and repeat Light → Dark
   and Dark → Light. Keep its saved configuration intact. Restore it after the
   comparison; do not silently leave unrelated customizations disabled.
3. Compare the same transitions through Windows Settings. A fixed translucent
   background can make otherwise correctly recolored foreground glyphs blend
   into the desktop. If Settings reproduces the same effect, investigate style
   contrast before adding more notifications to the toggler.
4. If disabling the styler makes no difference, restore it and isolate other
   tray mods one at a time, including primary-taskbar relocation, clock
   customization, icon spacing, and system-icon tweaks. Record each comparison.
5. If a foreground or background style adjustment is proposed, re-enable the
   styler and repeat both directions with that adjustment. Verify the user's
   desired translucency as well as readability; an opaque tint that hides the
   wallpaper is not an acceptable fix when translucency must be preserved.
   A passing unstyled taskbar alone does not establish that the user's styled
   configuration is fixed.

This visibility report is separate from issue #5893 until its one-toggle-late
secondary-taskbar behavior is demonstrated.

| Check | Procedure | Acceptance |
|---|---|---|
| First click | App Light → Dark, Dark → Light, then 50 alternating isolated clicks | One app toggle per activation; app DWORD correct and Windows DWORD unchanged; icon/tooltip agree; taskbar appearance preserved |
| Input | Keyboard activate, right-click then Esc, choose each menu action, rapid clicks, double click | No mouse-up plus selection double handling; right-click does not toggle; last intended state settles; no unresponsive UI |
| External synchronization | Use Windows Settings and a second process to change each value separately; test mixed modes | Icon/tooltip follow actual values; observer does not rewrite them or broadcast endlessly |
| Key replacement | In an isolated test account remove/recreate Personalize, then restore valid values | Gray unavailable state while invalid; recovery from ancestor notification; no busy loop |
| Write errors | Use fault-injection harness; optionally test read-only settings in disposable account | App write/readback failures reported; no Windows-mode write, rollback, or false success |
| Contrast | Enable a Windows contrast theme; try manual and scheduled changes | No theme writes until contrast is disabled; icon remains legible |
| DPI | Move primary display, change scaling, open overflow | Sun/moon remain recognizable, transparent, appropriately sized; no duplicate icon |
| Tray preference | Promote the named sun/moon from overflow, toggle app mode, disable/re-enable the mod, then log off/on | Visibility preference persists with the stable GUID at the same host path; no collision with Windhawk's own icon |
| Shell recovery | Separately test a natural shell restart, or explicitly restart Explorer once for this recovery test | Icon returns once, callback version restored, click still works; theme switching itself never restarts Explorer |
| Startup race | Enable before shell ready; enable/disable immediately and repeatedly | Readiness failures logged; at most five retry timers per cycle; no orphan process/icon |
| Unload | Disable during a registry event, notification, pending retry, and with the context menu open | Menu canceled; workers joined; no callbacks into unloaded code, stuck process, residual icon, or increasing handle/GDI counts |
| Hung receiver | Controlled test receiver delays its window procedure | Tray remains responsive; recipient bounded; total deadline/cancellation logged; no multi-window timeout multiplication |
| Idle | Schedule off; normal desktop quiet for 10 minutes, then schedule on between boundaries | No periodic timer wakeups or recurring writes; no sustained CPU use attributable to the mod; record measured CPU/RSS/handles rather than assuming zero |
| Processes | Inspect loaded modules/target configuration | Mod only in allowed Windhawk launcher/tool processes; no mod DLL in Explorer or games; no UAC prompt or elevation request |
| Exit | Close Windhawk/log off with mod active | Owned resources cleaned; no post-exit activity; last selected theme remains |

An Explorer restart in the recovery test is a test stimulus only. It must never
be needed to make a theme toggle take effect, and was not performed during this
development session.

## Optional schedule checks

1. Confirm `schedule_enabled=false` after installation and no mode change on
   startup or any time boundary with that default.
2. Enable with near-future, distinct local times. Check immediate reconciliation,
   one application at each boundary, and an overnight light interval.
3. Test invalid strings, equal times, `00:00`, and `23:59`. Invalid settings disable
   scheduling and log the cause; they do not start a fast retry loop.
4. Make a manual/external change between boundaries. It persists until the next
   boundary unless settings are reloaded or a documented resume/time change
   reconciliation occurs.
5. Sleep across one or several boundaries. No forced wake; on resume apply the
   current scheduled mode once, not a backlog of missed transitions.
6. In a VM, test forward/backward clock changes, time-zone changes, spring DST
   gaps, repeated fall hours, year rollover, and leap day. Confirm the policy
   stated in the README. Disabling the schedule cancels its timer.

## Gate for claiming #5893 fixed

Do not mark the bug fixed unless the original symptom is first reproducible,
the candidate succeeds repeatedly on the same setup, and all taskbars are
visually verified in both directions. Require at least 50 transitions across
multiple fresh sessions on the reproducing setup, mixed-DPI testing, and a second
independent Windows 11 setup. State the tested builds/topologies and residual
failures. A candidate that needs manual refresh or an Explorer restart fails.

If the original cannot be reproduced, report **"not reproduced on these tested
systems"**, not "fixed." If only some configurations pass, report that scope and
keep the others open. Attach the exact reproducer and trace before proposing a
root-cause explanation to upstream.
