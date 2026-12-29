# Agent Memory — LightAPO

Floating memory: newest entries first. Format: `date | user intent | summary of work done | commit`.
Keep at most 30 entries; archive older entries under `docs/agents/history/`.

- 2026-12-28 | Fast LightLink command polling | `TIMER_LINK` 1000→150 ms so Suite controls apply immediately (publish_state stays change-gated with 2 s heartbeat); full build green, v1.4.4 setup installed hash==build (`7FCCC9C5…C70E`), PID 26304 | pending
- 2026-12-28 | Public v1.4.4 release | Full build/tests/package green; commit 77dc664 + docs entry, annotated tag v1.4.4, GitHub release assets | 77dc664
- 2026-12-28 | Center Updates buttons + one-row readiness buttons + UAC-free Repair task | `kUpdateBtn/kDiagBtn` centered (749..789); `kMicNav/kConnNav/kRepairBtn` on one row (588..916, y116..152) with text width 532; `LightAPO-Repair` task (`Uninstall.exe --quiet --relaunch`, highest, user-run ACL) created by install/uninstall cleanup; GUI validates task action then Run; fallback runas only if missing; tested unelevated `schtasks /run` -> Last Result 0 + app relaunched PID 17128; installed hash == build `3411103...099` | pending
- 2026-12-28 | UAC task, in-app updater, readiness/repair, clean install + v1.4.4 | Added setup-created MPO tasks + GUI asInvoker/PerMonitorV2 manifest, quiet setup self-elevation/self-delete/relaunch, Settings readiness + Repair, download->SHA-256->install updater, all-users shortcuts/legacy cleanup/InstallLocation, static runtime guard; engine/com/installer/render(50)/flows(18) green | pending
- 2026-12-28 | Remove Recordings row marker line on click | Dropped copied/playing left accent bar and copied state; updated flow checks; build/tests/render/flows green; release-local packaged but UAC cancelled | pending
- 2026-12-28 | Recordings window: double-click play, F2 inline rename (replace confirm), Delete inline confirm in-place refresh | Added logic helpers + flow harness steps 06-08; test_engine/test_com exit 0, render 48/0 failures, flow recordings 8/0 failures; release-local package OK but local install UAC cancelled | pending
- 2026-12-28 | Docs/harness sweep | Removed legacy handoff/todo/history docs; trimmed pending; baseline green: test_engine/test_com exit 0, render failures=0, FLOW_DONE flows=17 failures=0 | pending
- 2026-12-27 | Create repo-specific agent rules after global rules reset | Added `AGENTS.md` and `docs/agents/memory.md`; legacy handoff docs removed later | pending
