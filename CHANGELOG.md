# Changelog

This changelog records development milestones. Entries below summarize the current project state; they are not a reconstructed history of tagged releases.

## Unreleased — proposed 0.2.0-alpha.1

CMake currently declares version `0.1.0` and prerelease label `alpha`. The proposed milestone has not been tagged or published.

### Added

- Player movement state derived from post-Jolt horizontal motion, connected to idle/walk/run clips with stable playback clocks and missing-clip fallbacks.
- Shift + W running with normalized diagonal movement and a read-only run-request accessor.

- Visible CPU-skinned idle playback with automatic first-idle selection; independent random NPC phases and player playback starting at time zero.

- Per-model ownership of animation hierarchy and clips, retained alongside imported mesh data, with read-only access through `Model::animationData()` and `hasAnimations()`.

- CPU-only animation importer retaining hierarchy, rest transforms, and node keyframes without static geometry baking.
- Animation inspector (currently T) with an independent clip timeline, looping, speed, scrubbing, and per-node key counts.

- Container hover highlighting with a gold stencil outline and layered halo, UI capture checks, and terrain occlusion filtering.

- Static OBJ/GLB model loading with material colors and base-color texture support, including embedded GLB images.
- Procedural pit terrain and imported terrain collision geometry for Jolt.
- Terrain anchoring and downward ray sampling for terrain-aware container placement.
- Jolt virtual-character movement, gravity, grounded jumping, and container collision support.
- Mouse-ray terrain selection, double-click movement, keyboard cancellation, and model-facing updates.
- JSON-backed item catalog, reusable inventory grids, item icons, and stack-count overlays.
- Drag-and-drop internal rearrangement and whole-stack transfers between player and container inventories.
- Equipment inventory storage and initial head-slot drag-and-drop integration.
- Main menu, player window, container inventory windows, and logger UI.

### Changed

- Organized code into gameplay, rendering, physics, inventory, and UI directories, with assets under `assets/`.
- Moved reusable slot drawing into `InventoryWindow::drawSlot()` for grid and equipment layouts.
- Centralized drop processing in `Scene::processInventoryMove()` with inventory-ownership and slot-index validation.
- Moved model-bound picking into `Model`, using each object's placement transform.
- Kept inventory single-click transfers disabled while drag-and-drop is the active transfer interface.

### Fixed

- Material texture sampling and terrain vertex/UV buffer bindings.
- Incomplete texture binding during solid-color rendering through a valid white fallback texture.
- ImGui ID/style stack mismatches introduced during inventory layout extraction.
- Optional-slot access and rejected-transfer handling to preserve complete source stacks.
- Container picking transform propagation and early returns that prevented inventory windows from opening.
- Unused-code build warnings and duplicate library links.

### Build and documentation

- Disabled unused Jolt GPU backends, removing optional Vulkan and `dxc` configuration messages.
- Expanded the README with setup, controls, ownership, limitations, licensing reminders, and manual regression checks.

### Remaining work

- Equipment category restrictions, one-item equipment rules, and stat effects.
- Remaining equipment UI slots, stack splitting, and occupied-slot swaps.
- Navigation around obstacles, terrain-aware selection occlusion, and accelerated ray queries.
- Lighting/normal maps, animation blending, stride-speed matching, GPU skinning, persistence, and portable packaging.
