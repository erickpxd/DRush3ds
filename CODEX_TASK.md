# Codex mission — DiamondRush3DS (Old 3DS first)

You are working in a local user-owned workspace. The user authorizes downloading open-source toolchains, dependencies and open-source reference repositories **onto their computer**. Do not download copyrighted commercial game binaries from unauthorized sources; ask for legitimately obtained files before analyzing the actual game.

## Priorities
1. Real .3dsx that runs on an **Old 3DS**. New 3DS remains supported, but do not require New-only features.
2. Stable, predictable behavior; measured performance and low memory overhead.
3. Reproducible builds, small changes, documentation, and logs. No mocks presented as real game behavior.
4. Port novelty: search for existing Diamond Rush 3DS ports first, and avoid duplicating an existing maintained project.

## Phase 0: research and toolchain validation
- Inspect upstream `devkitPro/3ds-examples` template and actual current package names; adapt this scaffold if needed.
- Install/verify devkitPro + devkitARM + libctru + citro2d/citro3d; record exact versions.
- Read these as references: `rohit746/diamond-rush-web`, `palaceswitcher/Diamond-Rush-Decomp`, `VuqarAhadli/DRVM`. Record licenses, provenance, game versions and architecture. Do not copy third-party source without appropriate rights.
- Write `docs/RESEARCH.md` with evidence and an explicit port-method decision: native C/C++ gameplay reconstruction, or compatibility runtime. Compare feasibility and note unknowns.

## Phase 1: diagnostic build
- Fix the provided build scaffold against current 3DS toolchain.
- Produce `DiamondRush3DS.3dsx` (or report exact error with logs).
- Ensure init/exit, input, rendering, memory cleanup and no undefined behavior.
- Add a debug build and a release build; release targeting Old 3DS baseline.
- User will test on physical Old 3DS. Request actual screen/error/console logs; NEVER claim hardware testing without results.

## Phase 2: original-game file reader (only with legitimate user-supplied JAR)
- Inspect JAR manifest/MIDlet-Info, viewport profile, paths, sprite packaging, and class dependencies; compare v1.1.6 vs v1.2.0 when legitimately available.
- Build a desktop-only report tool: class count, texture dimensions, raw/compressed sizes, asset format inventory, estimated peak memory. Keep original assets private and out of repo.
- Research legality and license terms before distributing any modified/decompiled code or assets.

## Phase 3: actual game port
- Preserve original mechanics only as permitted; build a maintainable native platform abstraction.
- Render tiles/sprites via batched Citro2D; load or convert textures offline; avoid heap allocation in per-frame loop; atlas textures where feasible.
- Use fixed-step logic (e.g. 30 Hz initially, adjust based on correct gameplay timing), drawing interpolation only if necessary.
- Avoid per-frame filesystem I/O, full-screen texture uploads and redraws for unchanged UI. Cache loaded assets and re-use GPU objects.
- Measure memory high-water mark and CPU/GPU frame cost on real Old 3DS; optimize only after profiling.
- Implement authentic logic incrementally: splash, title, player, one genuine map, collision, events, save, sound, then remaining content.

## Deliverables each iteration
- Source + .3dsx when build passes, commit diff, `docs/BUILD.md`, `docs/TESTS.md`, `docs/PERFORMANCE.md`, known issues.
- Do not invent performance numbers or successful tests.
- No commercial assets in public Git history or releases.
