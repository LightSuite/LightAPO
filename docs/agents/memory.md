# Agent Memory — LightAPO

Floating memory: newest entries first. Format: `date | user intent | summary of work done | commit`.
Keep at most 30 entries; archive older entries under `docs/agents/history/`.

- 2026-12-28 | Release v1.4.3 | Bumped version 1.4.2→1.4.3, committed recordings fixes; release-local package, unattended elevated install and GitHub release tag v1.4.3 | pending
- 2026-12-28 | Remove Recordings row marker line on click | Dropped copied/playing left accent bar and copied state; updated flow checks; build/tests/render/flows green; release-local packaged but UAC cancelled | pending
- 2026-12-28 | Recordings window: double-click play, F2 inline rename (replace confirm), Delete inline confirm in-place refresh | Added logic helpers + flow harness steps 06-08; test_engine/test_com exit 0, render 48/0 failures, flow recordings 8/0 failures; release-local package OK but local install UAC cancelled | pending
- 2026-12-28 | Docs/harness sweep | Removed legacy handoff/todo/history docs; trimmed pending; baseline green: test_engine/test_com exit 0, render failures=0, FLOW_DONE flows=17 failures=0 | pending
- 2026-12-27 | Create repo-specific agent rules after global rules reset | Added `AGENTS.md` and `docs/agents/memory.md`; legacy handoff docs removed later | pending
