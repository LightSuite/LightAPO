# LightAPO - Floating Memory

Short internal handoff between models, chats and sessions. Newest entry first. Add date, commit/tag, files touched, summary, verification and open follow-ups. No secrets or machine-specific data.

Governance: this file is a non-normative log. Only the newest/current handoff entries are operative reading; older entries are history and may describe superseded behavior. Current truth lives in `AGENTS.md`, skills and code — promote any lasting invariant learned here into those files instead of leaving it only in an entry. When entries accumulate, archive superseded ones rather than leaving contradictions in place. Entries before 2026-12-26: `docs\history\memory-2026-12-25-and-earlier.md`.
Complete pre-purge original of this file (2026-12-27): `docs\history\memory-pre-purge-2026-12-27.md`.

## 2026-12-27 - rules/docs purge: one home per rule, history split

- Files: `AGENTS.md`, `skills/lightapo-{engineering,ui,release}/SKILL.md`, `docs/memory.md`, `docs/todo.md`, `docs/pending.md`, `docs/testing-checklist.md`, `docs/history/*`. Not committed. Docs/rules-only, phase 1: static review + code spot-checks only, no build/install/GUI run; the copy the user launches was not touched.
- `AGENTS.md` condensed to standalone commands/map/condensed safety+delivery (≤8 KB, delivery per repo recipe, no hardcoded launched-copy path); full duplicated Safe/QA/diagnosis text replaced by one-line pointers to the canonical workspace/global homes. Engineering now owns invariants + the shared-state enumeration; UI owns tables with one measures table (no measures repeated in prose); release checklist unchanged in sense. Pre-2026-12-26 memory entries and the completed `todo.md` moved to `docs\history\`; `memory.md` is now a short recent index. Module map corrected from `src\` (added `presets_logic`, `diagnostics*`, `update_check`, `preset_utils`, `hit_test`, `ui_theme`, `flat_fallback`); stale GUI lib list dropped in favor of `scripts\build.bat` (current link line also has `winhttp`/`dwrite`/`mmdevapi`). Open doubts: `docs\pending.md`.

## 2026-12-26 - rules alignment: UI single home, test cadence, precedence wording

- Files: `AGENTS.md`, `skills/lightapo-ui/SKILL.md`, `skills/lightapo-engineering/SKILL.md`, this file. Not committed. Docs/rules-only, no code/build/install/GUI run.
- Moved the duplicated UI normative block out of `AGENTS.md` into `skills/lightapo-ui/SKILL.md` (layout foundation, header order, tray icon states, tray menu/quick panel, 6-level text hierarchy) and dropped the 8 px scrollbar-gutter contradiction in favor of the skill's standardized 12 px; `AGENTS.md` UI section is now a pointer. Engineering skill's copied UI summaries replaced by a pointer; test cadence aligned to the by-phase rule (full `build.bat` + `test_engine` + `test_com` gate at phase-2 delivery/release); portable-block precedence wording aligned with the global chain.
- Verified: static review only (phase 1). Installed copy untouched.

## 2026-12-26 - agent-driven Windows UI QA profile aligned in engineering skill

- Files: `skills/lightapo-engineering/SKILL.md`, this file. Not committed. Skills/docs-only alignment, no code/build/install/GUI run.
- Refined the `Agent-driven Windows UI QA` section as a LightAPO profile (owner-drawn `PrintWindow`/`PostMessage`, phase-2-only elevated `release-local.ps1`, deterministic asserts: `test_engine`/`test_com` exit 0, installed SHA256 vs `build\`, window title/version, `BLOCKED` never `PASS`) and added an optional, not-vendored external-skills pointer (`microsoft/winappcli@winapp-ui-automation` only when `winapp` exists and real UIA controls exist; `find-skills` discovery-only with candidate verification). Global canonical QA method stays the normative home; this entry records the repo profile, it does not fork the method.
- Verified: static review only (phase 1). External candidates checked on skills.sh/GitHub (installs, stars, audits, actual `SKILL.md`); rejected candidates were not adopted. Open follow-up: parent session decides commit and any phase-2 live QA; installed copy untouched.

