# Development

Run commands from the repository root.

## Runtime structure

The player is native C++17. Reverse-engineering tools and original DOS execution
are development oracles, not runtime dependencies. Original data is supplied by
the player and decoded at startup.

| Responsibility | Implementation |
| --- | --- |
| Installed entry, data/profile validation | `reimpl/src/main.cpp`, `native_player_entry.cpp`, `gameplay_asset_loader.cpp`, `resource_file.cpp` |
| Startup and retained gameplay/audio handoff | `native_startup_adoption.cpp`, `include/stellar7/native_startup.hpp`, `include/stellar7/native_session.hpp` |
| Campaign coordination and sample-clock deliveries | `native_playable_campaign.cpp` and the other `native_*` session modules |
| Simulation state and ordered frame dispatch | `gameplay.cpp`, `include/stellar7/gameplay.hpp` |
| Lifecycle, loading and physical record reuse | `playable_campaign_lifecycle.cpp`, `playable_campaign_loader.cpp`, `campaign_entity_pools.cpp`, `campaign_enemy_projectiles.cpp` |
| Frame retirement, effect allocation and reward placement | `campaign_allocation.cpp`, `campaign_reward.cpp`; borrowed retirement bookkeeping in `campaign_allocation.hpp` |
| Ordinary/guardian behavior | `ordinary_behavior.cpp`, `campaign_guardian.cpp`, `campaign_guardian_children.cpp`, `level5_guardian.cpp` |
| Behavior adapters and physical writeback | `campaign_ordinary_adapter.cpp`, `campaign_guardian_adapter.cpp` |
| Contact geometry and ordered hit application | `campaign_combat.cpp` |
| Player, player-shot and actor/hostile-shot contact passes | `campaign_player_contact.cpp`, `campaign_projectile_hits.cpp`, `campaign_actor_contact.cpp` |
| Presentation snapshots and animation callbacks | `campaign_presentation.cpp` |
| Indexed rasterization, clipping and enhanced scene observation | `gameplay_renderer.cpp`; small shared helpers in `gameplay_render_support.cpp` |
| Enhanced/spatial/XR views | `world_presentation.cpp`, `spatial_scene.cpp`, `spatial_view.cpp`, `chase_view.cpp`, `xr_presentation.cpp` |
| Host input, output and OpenXR lifecycle | `frontend_sdl.cpp`, SDL adapters, GL presenter and `openxr_*` modules |
| Audio synthesis, driver semantics and device timing | `sound_blaster.cpp` behind `SoundBlasterSynth`, clock/work modules and bundled ymfm |

Unqualified C++ filenames are in `reimpl/src/`; `include/...` paths are relative
to `reimpl/`.

`GameplayModel` keeps one owner for actor records, physical slots, incarnations,
ordered lists and simulation timers. `NativeGameplaySession` retains its model,
audio owner and presentation clock across frames, level changes, failure/Continue
and ending/title transitions. Rendered views must not replace these owners.

Presentation is not uniformly passive. Snapshot creation writes live fixed records
and retains callback membership; main/radar callbacks advance some animations.
Preserve their existing order and call count. Additional camera renders and head
poses observe held snapshots without advancing simulation or audio.

The root presentation packet carries projected cockpit pixels. Its chase child
also contains the spatial world used by desktop spatial views and OpenXR; an XR
cockpit view does not require a second simulation. The native 25-updates/s control
is separate from presentation refresh and audio pitch.

Enhanced/XR installed players also enable `NativeMenuFeatures::nativeTitlePacing`:
the full Stellar 7 title stays visible for at least one second before credits.
Escape and held pointer/controller buttons dismiss it. Native idle work advances
the retained devices and music while waiting; it does not recover original loading
costs. The recovered `releaseMenus` feature set keeps its original two title polls.

Recovered addresses, work descriptors and identity checks document original
widths, aliases, callback order and supported domains. Keep the driver mechanics
inside their existing adapters. Do not replace work with average frame costs,
copy later original state into a retained run, or suppress an unsupported-path
exception to make a test pass.

`campaign_frame_boundary.cpp` contains source-prefix qualification/renderer
handoffs, expiry of the previous display's effect records, inherited pool identity
capture/remapping and end-of-update distance sorting. `gameplay.cpp` retains their
call order. Effect expiry must
precede callback identity capture; distance sorting keeps the original strict
comparison and swap order and runs only when pool membership permits it. Boundary
identities remain a frame-local value; remapping reads the live pool maps after
compaction instead of retaining stale compact indices.

`campaign_combat.cpp` keeps the inclusive box-contact predicate, physical identity
lookup and ordered hit-action application behind private `GameplayModel` methods.
Hit effects borrow synchronous retirement/effect/reward callbacks from the current
frame. They cannot escape it. Retirement remaps the physical identity again after
effect allocation; a cached compact index can refer to a different record then.
The caller's shadow preserves the hit record across allocation/retirement.
Keep damage, bonus, effect, retirement, counts, audio, score, sort and reward/victory
in the existing action order. The hit sort uses cached presenter distances and
unconditional swaps; it is not the boundary's recomputed distance sort.

The three private contact passes borrow boundary membership and pre-movement
positions/order through `campaign_contact.hpp`. Player contact responds to the
last solid overlap before projectile lifetime/movement. Player shots select the
first eligible target after movement. Actor/hostile-shot traversal retains the
inherited physical order, including retired fixed-pool Bomb pointers, and stops
after the first hostile source retirement. Do not combine these selection rules.

`advanceLevel2` still owns allocation callbacks, movement/presentation stages and
their order. Pass results carry only suspension/deferred Type-48 and guardian
contact observations into later stages. Reward/ending returns suspend the caller
at the original point; they do not execute the rest of the frame. No pass retains
the borrowed views or introduces another actor/pool owner.

`campaign_allocation.cpp` owns the retirement/effect operations on the same model
storage. Retirement preserves the physical record before compact-vector removal,
uses swap-back allocation-list order, then remaps compact contacts without changing
encoded retired fixed contacts. Non-effect removals and presenter-only effect
retirements have different rebuild/sort consequences. Their temporary counters and
borrowed behavior target live in one frame-local `CampaignRetirement`; no additional
actor/pool owner is created. The resource-free allocation test covers retirement
and effect reuse. Projectile lifetime advancement uses frame-start membership.
The dispatcher retires Level 5 terminal-shot slots after motion and player-shot
contact, using the same retirement bookkeeping as early expiry.

`campaign_reward.cpp` retains collision clearance, pool-full fallback, RNG and
nested reward order. The dispatcher still chooses when to deploy the reward.

`campaign_ordinary_adapter.cpp` connects the typed behavior helpers to projectile
allocation and writes live actor shadows back through their physical slots. It
also holds the ground-riding and Type-13/48 updates used by live and retired actors.
The Type 12 callback consumes the shared contact before advancing behavior and
resolves its physical slot again after firing can move compact indices. Type 10
and Type 12 name the packed behavior byte without changing its layout. The
Type 10 callback keeps its shot and cooldown sequence in the adapter and
retargets the offset shot through the newly occupied projectile pool slot.
`campaign_guardian_adapter.cpp` binds inherited projectile records, contacts, RNG,
damage, retirement and attack callbacks. Preserve the physical Level 2 emission's
allocation-before-origin-read order: the new actor can reuse the source slot.
Adapters borrow the existing model and context. `campaign_actor_walk.cpp` visits
inherited callbacks in their frame-start order. The physical walk resolves each
slot at its turn, including retired records. The legacy walk uses the remapped
compact order. The dispatcher consumes the walk's deferred requests after the
main-view refresh and retains control of the final visibility rebuild.

The Type 7 arrival craft callback reports deployment or retirement when its
state machine requests it. The dispatcher captures the deployment pose during
the actor walk and handles both requests at their existing deferred stages.

The Level 3 guardian update returns a source snapshot when its timer requests a
Type-47 burst. The snapshot precedes animation selector writeback. The actor walk
keeps the latest request and deploys it at the deferred emission stage. Each of
the two launches checks capacity before consuming its initializer RNG draws.

### Maintainability assessment

Pool/contact operations now have private, named interfaces and reproducible fast
contracts plus a retained campaign gate. The remaining concentration is in
`GameplayModel::advanceLevel2` (movement, effect presentation and deferred work),
`campaign_actor_walk.cpp` (inherited traversal and legacy behavior branches),
`Level1State::advanceTickImpl` (older source-path update ordering), and the optional
`diagnostic_main.cpp` command chain. These still require substantial context.

Split diagnostic command groups through the existing internal command interface
separately. Raw state-byte offsets and
historical Level2 names remain readability debt; use private typed accessors in
bounded steps. Width casts, source-address comments and unsupported-domain guards
often encode recovered semantics and should not be removed as cosmetic cleanup.
Finite regression coverage does not establish global DOS equivalence.

Developer trace/replay commands are available in the optional `stellar7-tools`
target (`STELLAR7_BUILD_DIAGNOSTICS=ON`). It is off by default and excluded from
runtime installation. Its internal `diagnostic_commands.hpp` interface routes
Sound Blaster work commands to `diagnostic_sound_blaster_work.cpp`. Unmatched
commands or argument counts retain the original CLI fallback. These adapters
compile only into `stellar7-tools`. Developer warnings and GCC/Clang ASan/UBSan
are also opt-in;
see [BUILDING.md](../BUILDING.md). Tests include controlled entries and retained
routes; neither finite coverage nor a showcase video qualifies every input,
difficulty, original timing behavior or physical headset/controller combination.

## Build organization

`reimpl/CMakeLists.txt` sets the language/toolchain policy and includes modules
from `reimpl/cmake/`. `Runtime.cmake` defines player libraries, host adapters and
the optional diagnostic executable. `Tests.cmake` and `EnhancedTests.cmake`
register tests only when standard CMake `BUILD_TESTING` is enabled (the default).
Developer checks and packaging apply after target creation. These modules share
the project directory scope, preserving source paths and sanitizer coverage.

## Contributing

Build from `reimpl/` using [BUILDING.md](../BUILDING.md). Keep the simulation,
resource decoding and audio independent of SDL, platform code and the optional
OpenXR host. Enhanced presentation must not silently alter original-presentation
behavior. Use separate build directories for different modes/dependencies.

For a bug report, include the release version, OS, launcher, level, view,
difficulty/speed, exact error and reproduction steps. State whether the issue
also occurs with a fresh `--user-dir`. Never attach original resources, saves,
memory dumps or private machine logs without reviewing their contents.

Run the focused build/CTest targets relevant to a change. The resource-free
tests in BUILDING run without original data; resource-backed tests require your
own supported data and should stay outside the source tree. A passing component
test does not certify a complete campaign or physical audio/controller behavior.

Do not commit original game files, decoded art/audio, personal profiles, release
archives, SDKs, build directories, editor settings or CMakeUserPresets.json.
Pass local dependency paths as configure arguments or environment variables.
Retain third-party copyright/licence notices. Project-authored contributions use
the MIT licence in LICENSE; this does not license the original game assets.

SOURCE_MANIFEST.json binds the prepared source snapshot. Its assetsBundled field
tracks original runtime resources. The showcaseMedia list identifies the two
repository videos separately. A source edit requires
a new reviewed source manifest and matching release metadata before distribution.
Use `python tools/prepare_source.py --check` to audit the checkout; after reviewing
changes, `--write-manifest` refreshes it and `--archive PATH` creates a new source
ZIP. This optional maintainer tool requires Python 3.9+; builds and players do not.
Its resource-free regression checks run with
`python -B -m unittest discover -s tools/tests -v` from the repository root.
The current manifest is not a claim that a later edited checkout is unchanged.
.gitattributes preserves the snapshot's bytes across Git line-ending settings.
No hosted CI service is required to build or contribute.

## Repository and release preparation

Keep game resources, private captures, saves, SDKs and machine-specific
configuration out of Git and release downloads. The source tree includes
two reviewed recordings in `media/`. Keep the project and third-party
licences with their respective distributions.

1. Review the source changes and update the changelog, setup instructions
   and [test record](TESTING.md#release-readiness).
2. Refresh and audit the source snapshot from the repository root.

   ```sh
   python tools/prepare_source.py --write-manifest
   python tools/prepare_source.py --check
   git diff --check
   ```

3. Review the staged files including `SOURCE_MANIFEST.json`. Commit the
   reviewed tree. Run the [build and campaign checks](../BUILDING.md).
   Record any checks skipped and the commit used for each result.
4. Prepare one ZIP per platform with the Enhanced player, desktop and XR
   launchers, platform OpenXR loader, notices and manifest. Validate the
   extracted packages with `--verify-install`, check the `sourceCommit` and
   file hashes in each manifest and generate `CHECKSUMS.sha256`. Keep release
   archives outside Git. Rebuild if the runtime sources change.
5. After review, push the source and target the verified commit when creating
   the GitHub prerelease. Use tag `v0.1.0-rc.3`, title `OpenStellar7 0.1.0-rc.3`
   and the matching changelog entry. Attach both ZIPs and the checksums.
   GitHub supplies the source archives for the tag.

Record physical results separately. Automation cannot establish speech
quality, input latency, controller comfort or a human campaign completion.
Apply the [release checklist](TESTING.md#release-readiness) before promoting
a desktop build to stable. XR can remain experimental.
