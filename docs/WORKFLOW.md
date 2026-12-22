# Agent workflow

Applies to both `quarrel-game` and `squabble`.

1. Every task has a Linear ticket in project **Quarrel Decomp** (team Decomp Projects).
   Move it to *In Progress* when you start and comment on it at each milestone.
2. Work in your own git worktree on your own branch:
   ```sh
   git fetch origin main
   git worktree add ../wt-<ticket> -b <ticket-lowercase>-<topic> origin/main
   ```
   Never work in another agent's worktree or push to another agent's branch.
3. Open a draft PR early. Its description links the Linear ticket (e.g. `DECOMP-12`).
   Push progress there as you go.
4. Before merging, rebase on the latest `main` at least once (`git fetch origin main && git rebase origin/main`),
   build and run the tests again, then force-push your own branch with `--force-with-lease`.
5. Merge with a squash merge once the Windows build and its tests are green. Then move the ticket to *Done*
   and comment with the PR link and a summary.

## Platforms

Windows is the only platform to build and test for now. Porting to the others comes later. Pull
requests and `main` run only the Windows job, so don't wait for or fix other platforms. Their jobs
are still there for porting: start them by hand in squabble under Actions > CI > Run workflow, or
Test builds > Run workflow for Android. Keep code portable all the same: platform code stays in
`src/platform/` and the render and audio backends.

## Asset rule

Original game data (art, models, audio, text, scripts, shaders, executable) is only ever
committed to `quarrel-game`. `squabble` must never contain any of it, not even in tests:
tests that need data skip themselves when no imported assets are present.

## Keep what the project owner asked for

Squabble differs from the original on purpose in a few places. They are listed in squabble's
`docs/DIFFERENCES.md`: read it before you replace behaviour with the original's. A listed difference
stays, even if the original code contradicts it, until the project owner agrees to change it. Note the
contradiction there and carry on. Values marked `ESTIMATE` in the source may always be replaced.

## Finishing the decomp

Decisions, estimates and cited constants are checked by `tools/coverage/check.py` in quarrel-game.
Run it before you merge. quarrel-game's `docs/decomp-status.md` says how, and which piece of work
owns which squabble files. Only edit files your piece owns. In a shared file, only add.
