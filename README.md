# ReDox

ReDox is an experimental C++23 3D game engine and gameplay sandbox, developed from HelloDynamics. It combines OpenGL rendering, Dear ImGui interfaces, and Jolt physics while exploring scene ownership, terrain interaction, and inventory systems.

The current CMake version is **0.1.0** with the prerelease label **alpha**. The next proposed milestone is **0.2.0-alpha.1**; it has not been tagged or declared in CMake. See [CHANGELOG.md](CHANGELOG.md).

## Current features

- OBJ and GLB static-model import through Assimp, material base colors, and base-color textures, including embedded GLB images.
- Imported terrain and procedural pit geometry, with rendering and Jolt collision meshes.
- Terrain placement anchored to a central mesh vertex and terrain-height sampling for container placement.
- Jolt `CharacterVirtual` player movement, gravity, grounded jumping, and static container collisions.
- Keyboard movement, orbit camera controls, and terrain double-click movement with model-facing updates.
- Ray-based container selection and inventory windows.
- Gold hover outlines with a layered glow for containers, suppressed over UI and terrain-obscured targets.
- JSON item catalog, stack-aware inventories, and icon grids with stack-count overlays.
- Drag-and-drop whole-stack transfers between recognized inventories and movement into empty slots within one inventory.
- Equipment inventory storage for head, torso, hands, legs, and feet; the head slot is connected to the equipment UI.
- CPU skeletal idle playback for player and NPC models, with independent random NPC start phases and a zero-time player start.

## Build and run

Development and runtime testing currently target macOS. Other platforms have not been verified, and the current CMake configuration includes a Homebrew-specific Assimp dependency workaround.

Requirements:

- A C++23-capable compiler, CMake 3.20 or newer, and Git.
- GLFW, GLM, Assimp, Boost.JSON, zlib, and OpenGL development support.
- The Jolt Physics Git submodule. GLAD, Dear ImGui, and stb_image sources are included under `external/`.

Clone with the submodule:

```sh
git clone --recurse-submodules https://github.com/jfell13/Redox.git
cd Redox
```

For an existing checkout:

```sh
git submodule update --init --recursive
```

On macOS with Homebrew:

```sh
brew install cmake glfw glm assimp boost
```

Configure, build, and run from the project root:

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="$(brew --prefix)" -DCMAKE_BUILD_TYPE=Debug
cmake --build build --target ReDox --parallel 4
./build/ReDox.exe
```

Alternatively, `sh BuildMyGame.sh` configures, builds, and launches the application. That script currently assumes Homebrew is installed at `/opt/homebrew`; adjust its prefix for another installation. The `.exe` suffix is explicitly configured even on macOS.

ReDox uses CPU Jolt physics. Optional DirectX, Vulkan, and Metal compute backends are disabled, so a Vulkan SDK or `dxc` installation is not required by the current configuration.

CMake generates `build/compile_commands.json`; regenerate it by configuring CMake rather than editing it manually. Asset paths are currently compiled as absolute paths into the source checkout. Reconfigure after moving the checkout; distribution packaging is not implemented.

## Controls

| Input | Action |
| --- | --- |
| W / S | Move forward / backward relative to camera heading |
| Shift + W | Run forward; diagonal Q/E movement is allowed |
| A / D | Rotate the player and camera |
| Q / E | Strafe left / right |
| Left / Right arrows | Orbit the camera horizontally |
| Up / Down arrows | Adjust camera elevation |
| Comma / Period | Zoom in / out |
| Space | Request a grounded jump; holding does not repeatedly jump |
| I | Toggle the player window |
| Left-click a container | Open its inventory |
| Double left-click terrain | Set a movement destination |
| Drag an inventory item | Move its entire stack to an accepted slot |
| T | Toggle the animation inspector |
| Escape | Exit |

Keyboard movement cancels a click-movement destination. World mouse interactions are skipped when ImGui captures the mouse. Inventory single-click transfers are currently disabled.

## Animation playback

NPCs loop the first idle clip in source-file order, each starting at an independent random point. The player starts idle at time zero, then selects the first idle/walk/run clip according to movement state. Matching is case-insensitive and accepts exporter names such as `Idle.001` and `Armature|Idle`.

`Player::movementState()` reports Idle, Walking, or Running based on horizontal displacement after the Jolt character update. Shift + W requests running (S cancels that request); diagonal running is allowed. Tiny movement thresholds reduce contact jitter, and a stationary character stays idle even when running is requested. Vertical movement alone does not select walk/run; airborne status is still separate. External horizontal motion can currently count as walking.

Clip time resets only when the selected clip changes and loops continuously otherwise. Missing run clips fall back to walk, then idle; missing walk clips fall back to idle. Without an idle clip, a stationary model uses its rest pose. Transitions switch directly with no blending yet. Stride-speed matching and dedicated airborne/backward/strafe animations remain future work.

Animated models preserve the source mesh vertices, bone weights, inverse-bind matrices, and node hierarchy. Position/scale keys are linearly interpolated and rotations use quaternion slerp. CPU skinning evaluates node transforms and updates the position buffer during fixed-step character updates. Unweighted vertices follow their mesh node. Static models continue to use Assimp's baked geometry path.

Gameplay origins, rest bounds, and Jolt capsules stay independent of the posed vertices, so animation does not move the physics character or shift its model origin each frame. `Model::vertices()` remains rest geometry; `posedVertices()` exposes the current render geometry. Picking bounds and colliders do not deform with limbs. CPU skinning is intended for the current small character count; GPU skinning is a future scaling improvement.

Each `Model` owns its `AnimationAsset`, exposed through `animationData()` and `hasAnimations()`. Key times use seconds; files without a timebase use an explicit 25-ticks-per-second fallback. Mesh/morph channels are counted, but morph-target playback is not implemented. Skeleton coordinates are kept consistent with imported mesh coordinates rather than mixing them with statically baked vertices.

Press **T** to open the Animation Inspector from the menu or gameplay. It initially reads `assets/models/NPCs/raccoon.glb`. It has its own file-loading asset and timeline: changing its clip or cursor does not control live player/NPC animation. Use it to inspect durations and key counts or load another animation source.

## Source layout and ownership

| Location | Responsibility |
| --- | --- |
| `src/main.cpp` | Application setup, frame loop, player lifetime, and subsystem coordination |
| `src/Gameplay/` | Player controls, scene objects, picking coordination, and inventory transfers |
| `src/Rendering/` | Model loading, GPU resources, camera helpers, and drawing |
| `src/Physics/` | Jolt integration and intersection/collision utilities |
| `src/Inventory/` | Items, JSON catalog, inventory storage, and equipment storage |
| `src/UI/` | Main menu, logger, player/equipment layout, and reusable inventory widgets |
| `assets/` | Models, item data, and icons |
| `external/` | Third-party sources and the Jolt submodule |

`Player` and containers own their models and inventories. Inventory widgets report move requests; `Scene::processInventoryMove()` validates ownership and performs transfers. The renderer owns shared drawing resources, while models own their mesh buffers and material textures. OpenGL resources must be released before the graphics context closes.

The world uses **Z-up** coordinates. The current terrain import path expects assets prepared for that convention; use a consistent Blender export orientation. Translating terrain positions leaves texture UVs unchanged.

## Known limitations and next steps

- Click movement follows a direct heading and does not find routes around obstacles.
- Picking uses model bounds for containers and triangle intersections for terrain; terrain occlusion of container selection is not yet resolved.
- Terrain ray queries scan triangles directly. Large meshes may benefit from spatial acceleration or physics ray queries.
- Container placement samples one terrain point; slope alignment and multi-point support checks are not implemented.
- Equipment transfers do not yet enforce item categories, single-item equipment limits, or stat effects. Most equipment slots remain placeholder buttons.
- Internal inventory movement rejects occupied slots. Cross-inventory transfers can merge compatible stacks only when the complete incoming stack fits; swaps and stack splitting are not implemented.
- Rendering supports base-color textures, but does not yet implement normal-map lighting or metallic/roughness shading. Animation blending, stride-speed matching, and morph playback are not implemented.
- Save/load persistence and portable asset packaging remain future work.

## Manual regression checks

After gameplay or inventory changes, verify:

1. New game loads the player, terrain, and containers without rendering errors.
2. Movement, camera controls, grounded jumping, and collision response work together.
3. Double-click movement stops near its destination and keyboard movement cancels it.
4. Container clicks open the intended window; UI clicks do not move the player.
5. Internal moves and player/container transfers preserve total item counts; rejected drops preserve the source.
6. Head-slot equipping and unequipping work, and closing the application releases graphics resources without warnings.
7. Player switches between idle/walk/run as actual movement changes, blocked movement returns to idle, and Shift + W + Q/E runs diagonally. NPCs retain independent idle phases.

## Asset and dependency licensing

Third-party dependencies retain their respective licenses. Asset attribution and redistribution permissions still need to be recorded for each downloaded model, texture, and icon before distributing an asset bundle. Do not assume assets share the source code's licensing terms.

### Models


### Sounds
- Forest_Floor_Foley_Vol_1 by Benjamin Kirk obtained from https://benjaminkirk.itch.io/forest-floor-foley-vol-1
"Sounds by Benjamin Kirk"
- 

