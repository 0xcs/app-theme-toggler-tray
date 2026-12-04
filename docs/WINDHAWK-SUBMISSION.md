# Windhawk submission

Submitted: [PR #8313](https://github.com/ramensoftware/windhawk-mods/pull/8313).
Status at submission: open, awaiting checks and maintainer review. Submission
does not mean acceptance into the catalog.

Target: `ramensoftware/windhawk-mods`, base branch `main`.
Proposed title: **Add App Theme Toggler Tray: switch apps while preserving Windows mode**.
Submit exactly one added file: `mods/app-theme-toggler-tray.wh.cpp`.
The PR author must be `0xcs`, matching the source's `@github` metadata.
Catalog acceptance is subject to maintainer review.

## Submitted pull request body

App Theme Toggler Tray changes only **Choose your default app mode**. For example,
Windows Dark + apps Light becomes Windows Dark + apps Dark after one click.
It never writes `SystemUsesLightTheme`, including scheduled and error paths.

The reviewed upstream Theme Toggler Tray 1.2.2 switches both settings. This new
mod ID offers a distinct app-only behavior for users who want to preserve their
taskbar appearance. The sun/moon shows current app mode, external changes are
observed without polling, and optional scheduling is off by default. It uses a
stable notification-icon GUID and recovers its icon after `TaskbarCreated`.
The larger sun/moon shapes and thick rays improve visibility at tray sizes;
foreground color follows the separately selected Windows mode for contrast.

Runs only in a dedicated Windhawk tool process; no game/Explorer injection by
this mod, no elevation request, and no Explorer restart. The original upstream
author credit and MIT notice are retained. The Windhawk 1.7.3 tool bootstrap still
uses the upstream private `CreateProcessInternalW` entry point; the registry
preference and `ImmersiveColorSet` are compatibility conventions, not a public
Windows-wide theme-setter contract.

Validation: compiled x86 and x64 against Windhawk 1.7.3 with warnings as errors;
1,245 isolated assertions passed per architecture. Tests cover mixed modes,
Windows-mode preservation, app-write/readback failures, icon shape/tooltip,
stable icon identity, scheduling, lifecycle failures, and notification timeouts.
An installed-host click was verified by registry readback and user observation.
The user also confirmed the 0.2.1 icon beside the clock after enabling its Windows
tray visibility setting, and found the larger 0.2.2 icons much clearer after the
installed update. The promotion preference survived that mod reload.
Offline upstream source/style/settings checks passed;
the GitHub workflow remains authoritative for full submission validation.
The tester reports no multi-monitor issues on their setup; the full display/DPI
matrix has not been executed. This does **not** claim to fix upstream issue #5893.

Source, tests, and investigation: https://github.com/0xcs/app-theme-toggler-tray

<!-- ⚠️ Please keep the template below intact and fill in the relevant sections. Any additional content can be placed above the template. -->

## Changelog

If this pull request updates an existing mod, describe the changes inside the changelog markers. Don't include the version number:

<!-- changelog:start -->

* New mod: toggle default app mode while preserving Windows mode.

<!-- changelog:end -->

## Mod authorship

If this pull request introduces a new mod, please complete the section below.

This mod was created by:

- - [ ] The submitter, without AI assistance
- - [x] The submitter, with AI assistance
- - [ ] Claude
- - [x] ChatGPT
- - [ ] Gemini
- - [ ] Another AI (please specify):
- - [ ] Other (please specify):

Please select the options that best apply. Your selection does not affect the acceptance criteria, but it helps reviewers understand the context of the code and provide relevant feedback.
