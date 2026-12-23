====================================================================
STAR WARS OPEN BATTLEFRONT PROJECT (SWOBP)
NATIVE SOURCE CODE — DEVELOPER README
====================================================================

Project:        Star Wars Open Battlefront Project
Source package: V38 / Update 2
Documentation:  23 December 2026
Editions:       Standard and Expanded (common native source)
Reference:      supplied sourcelatest.zip
History:        SWOBP_Updates.txt (separate release and development log)

PURPOSE
-------
This README describes the source code, its architecture, dependencies,
build procedure, gameplay systems, configuration, integration and
maintenance. It is not a chronological release log. For every recorded
public and development update, consult SWOBP_Updates.txt.

The native OBP engine is derived from the OpenJK/Jedi Academy multiplayer
engine lineage and the OJP project. OBP implements both the local
Singleplayer campaign and multiplayer modes within one native engine and
matching gameplay modules. Standard and Expanded share the same executable,
source architecture and gameplay logic; they differ in the external content,
including their available character skins, bot catalogues and map packages.

CONTENTS
--------
  1. Source package and directory structure
  2. Compilation and native modules
  3. Runtime installation and asset packages
  4. Engine, network and native module compatibility
  5. Gameplay architecture and game modes
  6. AI, navigation, armies and vehicles
  7. Weapons, Force powers, equipment and presentation
  8. Menus, HUD, localization and resource manifests
  9. Campaign, cinematics and native save system
 10. Configuration and large-battle performance
 11. Developer maintenance and packaging workflow
 12. Current source inspection and final build checks
 13. Licensing and third-party material


1. SOURCE PACKAGE AND DIRECTORY STRUCTURE
====================================================================

The source is located in GameData/Source. CMake selects the root game/,
cgame/ and ui/ implementations as the active OBP gameplay modules rather
than building the stock parallel gameplay implementations located under
codemp/. Do not delete the inherited codemp/ tree: it supplies the engine,
renderers, libraries, integration headers and other required code.

PATH                            RESPONSIBILITY
------------------------------  ------------------------------------------
CMakeLists.txt                  Root build configuration, target selection,
                                platform options and deployment locations.
cmake/                          Dependency detection, installation modules
                                and common build support.
BUILD_OBP.cmd                   Windows CMake/Visual Studio build entry.
Open Battlefront Project.sln    Visual Studio solution.
OpenBattlefrontProjectEngine
 .vcxproj                       Root Visual Studio engine project.
game/                           Authoritative server-side game logic,
                                NPCs, bots, weapons, Force powers, items,
                                game rules, movement, vehicles, campaign,
                                saves and shared gameplay definitions.
cgame/                          Client-game prediction, rendering of
                                actors, weapons and effects, HUD,
                                scoreboard, loading, camera and events.
ui/                             Native menu VM, menu parser/drawing,
                                profiles, skills, lobby/army selection,
                                menu controls and user actions.
ui/jamp/                        Editable menu definitions for the
                                multiplayer/local campaign interface.
strings/english/                Editable StringEd entries: names,
                                labels, descriptions, messages and
                                other localized interface text.
codemp/client/                  Client engine, networking, input,
                                sound, client VM and renderer interfaces.
codemp/server/                  Dedicated/listen server, game VM,
                                client connections and snapshots.
codemp/qcommon/                 Common engine services, commands,
                                filesystem and network serialization.
codemp/rd-vanilla/              Classic renderer backend.
codemp/rd-rend2/                Alternate Rend2 renderer backend.
codemp/rd-common/               Shared renderer-side services.
codemp/rd-dedicated/            Dedicated-renderer interfaces and stubs.
codemp/ghoul2/                  Skeletal model support and attachments.
codemp/icarus/                  Cinematic/script execution support.
codemp/botlib/                  Engine-side bot library.
botlib/, qcommon/, ghoul2/,
icarus/, server/, win32/         Root support headers and compatibility
                                interfaces retained by the source layout.
shared/qcommon/                 Cross-module compatibility, limits,
                                save contracts and runtime UI manifests.
shared/sys/, shared/sdl/        Platform, window/input and system code.
shared/icons/                   Engine/application icons and resources.
lib/                            Bundled SDL2, compression, image and
                                other native dependency headers/libraries.
tools/                          Developer maintenance scripts.
examples/                       Example client/server configurations and
                                network-field diagnostics.
performance_presets/            Optional large-battle graphics profiles.
LICENSE.txt                     Project license; keep other dependency
                                licenses and notices with their code.

Other inherited headers, .def, .vcxproj, .filters, animation tables,
configuration, resources and checked-in generated headers are expected
parts of the build. Do not remove files merely on the basis of extension:
CMakeLists.txt, .cfg, .menu, .str, .inc and other text-based inputs can
be compilation or gameplay data.

The reference source ZIP contains an existing generated build/ tree and
some IDE user files. These are local outputs/settings, not source inputs.
For a fresh distributable source tree, retain the native and resource
trees above and exclude generated build trees, debug artifacts, object
files, old CMake caches, machine-specific paths and local IDE logs/user
settings. Never delete the bundled dependency libraries or mandatory
third-party licenses. Keep the original ZIP as a backup.


2. COMPILATION AND NATIVE MODULES
====================================================================

2.1 Supported Windows workflow

Prerequisites:
- Visual Studio 2022 with the Desktop development with C++ workload
  (compiler, MSBuild and Windows SDK for the intended architectures).
- CMake available in PATH.
- The supplied native build dependency libraries. The reference archive
  contains the required SDL2 x86/x64 import libraries and runtime DLLs;
  legacy Win32 OpenAL32.dll and EaxMan.dll are also present.

Close the game, server and any processes holding generated output files.
Back up GameData/Source, existing binaries, config files and saved games.
Extract the source so that BUILD_OBP.cmd is directly inside GameData/Source,
not in an additional nested Source directory.

Open a Windows Command Prompt in GameData/Source. For the recommended
64-bit Release build:

    BUILD_OBP.cmd x64 Release --clean

For a 64-bit Debug build:

    BUILD_OBP.cmd x64 Debug --clean

For a 32-bit Release build, when that architecture is required:

    BUILD_OBP.cmd Win32 Release --clean

The script accepts x86 as an alias for Win32. Omit --clean only when a
valid generated CMake tree already exists for the same configuration.
A clean build regenerates the selected architecture's CMake build
directory (build/engine-vs2022-x64 or build/engine-vs2022-x86).
The root Visual Studio solution remains available for development;
the integrated build script builds the full matching component set.

The normal CMake configuration enables the OBP MP-derived engine,
dedicated server, game, cgame, UI, classic and Rend2 renderers, and
disables the separate stock SP/JK2 SP targets. OBP Singleplayer mode is
implemented through the selected OBP engine/game rules, not a second
stock Singleplayer executable.

2.2 Outputs and deployment

The x64 Release build targets are:

  openbattlefrontproject      -> GameData/openbattlefrontproject.exe
  openbattlefrontprojectded   -> GameData/openbattlefrontprojectded.exe
  jampgamex86_64              -> mod directory/jampgamex86_64.dll
  cgamex86_64                 -> mod directory/cgamex86_64.dll
  uix86_64                    -> mod directory/uix86_64.dll
  rd-vanilla_x86_64           -> GameData/rd-vanilla_x86_64.dll
  rd-rend2_x86_64             -> GameData/rd-rend2_x86_64.dll

For Win32, the engine and dedicated executable names remain the same;
use the x86-suffixed game/client/UI libraries and renderer DLLs. The
mod directory is GameData/openbattlefrontproject. The script installs
the matching SDL2 runtime and, for Win32, the legacy OpenAL/EaxMan DLLs.
The executable names and shared runtime dependencies are not
architecture-suffixed: keep independent x64 and Win32 installations
or deliberately package the correct files for each architecture, rather
than accidentally overwriting one with the other.

The server-side module exports the game VM entry points. The client
module exports the client-game VM and the UI module the menu VM. All
are native shared libraries; engine/module compatibility is checked
through the OBP_GetModuleCompatibility export. Rebuild and deploy the
engine, dedicated server, game, cgame, UI and both renderers together.
Do not mix older DLLs, different architectures, or independently
compiled binaries merely because their filenames match.

2.3 Build troubleshooting

- Missing SDL2.lib or SDL2.dll: check lib/SDL2/lib/<arch>/SDL2.lib
  and lib/SDL2/bin/<arch>/SDL2.dll. Missing legacy x86 audio dependencies:
  check codemp/OpenAL32.dll and codemp/EaxMan.dll. If absent, install
  the original matching build-resource archive into Source, not in PK3.
- Missing source/header: verify the source was extracted with directory
  names intact; do not generate a dummy header or drop its include.
- Compiler or linker failures: read the first reported error. Regenerate
  the build directory rather than relying on stale CMake absolute paths.
- Startup module mismatch: confirm architecture and compatibility values
  and replace all matching binaries. A successful compilation alone is
  not a substitute for in-game verification.
- Missing UI resources or wrong menu layout: verify the runtime asset
  manifest and the effective menu/string files (Section 8), rather than
  changing native rendering code unnecessarily.


3. RUNTIME INSTALLATION AND ASSET PACKAGES
====================================================================

The native source is not the complete installed game. The game expects
the applicable original game data and authorized OBP runtime content.
A normal installation has the following structure:

    GameData/
        Source/                         native development tree
        openbattlefrontproject.exe       matching engine
        openbattlefrontprojectded.exe    matching dedicated server
        renderer and dependency DLLs
        base/                           original game assets
        openbattlefrontproject/
            matching game, cgame and UI DLLs
            OBPS_Assets.pk3               common runtime materials
            OBP_UI.pk3                    current matching UI package
            applicable engine/companion, bot/skin and map packages
            OBPConfig.cfg
            OBPServer.cfg
            campaign media and other required runtime data

Keep Standard and Expanded runtime data separate according to the
edition. Do not treat the standalone source ZIP as a substitute for
models, textures, sounds, maps, bots, skins, weapon effects, strings,
menus and campaign scripts.

Package formats and path conventions:
- A PK3 is a ZIP-format game resource package with the expected internal
  paths; model, shader, effect and audio references depend on those paths.
- Preserve ext_data vehicle/NPC/weapon/Siege files, model configs, menus,
  StringEd files, bot definitions and bot routes. A text file can be
  essential runtime data.
- Prefer one coherent effective version of each resource. An old PK3
  that overrides a correct current path may cause misleading rendering,
  collision or gameplay problems even when native source is correct.
- Install the final canonical OBP_UI.pk3 and all required content;
  editable files under Source are not automatically installed by CMake.
- The earlier clean-source delivery retained
  R221_RUNTIME/zzzz_OBP_R221_Original_Jetpack_FX.pk3 and two loose
  runtime/siege_class_skills descriptors. They are absent from the
  newly supplied source archive; ensure the equivalent final runtime
  content is already installed or included in the consolidated assets.
  Their absence in native source is not proof that those runtime
  resources are unnecessary. Do not stack old companion versions.

3.1 If using the previous two-part clean asset delivery

OBPS_Assets_CLEAN_Independent_Part1.zip and
OBPS_Assets_CLEAN_Independent_Part2.zip are independent normal ZIPs.
Extract both separately into the SAME empty directory. Run the
REBUILD_OBPS_ASSETS.cmd included in Part 1. It checks part lengths,
joins the chunks and verifies the intended PK3 SHA-256. Install the
resulting OBPS_Assets.pk3 in the active mod folder, replacing the older
asset pack (keep the backup elsewhere). Do not install the wrapper ZIPs
or their chunk files as game assets. This applies to the earlier clean
asset baseline, not to an independently consolidated newer release.

3.2 Campaign and other external assets

Use the supplied deployment helpers only with the intended input data:
    INSTALL_CAMPAIGN_VIDEOS.cmd "C:\path\to\scripts.zip"
    IMPORT_OUTCAST_SUPPORT.cmd "C:\path\to\original\Outcast\base"

They require the corresponding original provided media or owned game
data. The native build does not automatically supply campaign videos,
authored map scripts, cinematics, levelshots, bot routes, or all model
dependencies. Keep those resources matching the installed release.


4. ENGINE, NETWORK AND NATIVE MODULE COMPATIBILITY
====================================================================

The authoritative shared definitions are in
shared/qcommon/obp_limits.h. In sourcelatest.zip, the values are:

                        COMPILE-TIME VALUE
                        ------------------
Package release         V38 (38)
Wire protocol           47
Native module revision  194
Maximum clients         128
Maximum game entities   8192
Snapshot entity slots   8192
Maximum models          4096
Maximum sounds          2048
Network effect indices  2048
Configstrings           10240
Gamestate chars         1048576
Maximum message size    4194304 bytes
Reliable commands       1024
Maximum client rate     8000000
FX templates            4096
Active FX primitives    32768
Local cgame entities    32768
Render entities         32768
Raw dynamic lights      512
Draw surfaces           262144
Renderer model/skin/
  image capacities      32768 each
Ghoul2 instances        16384
Sound channels          512
Loop sounds             2048

These are capacity definitions, not performance or occupancy guarantees.
The 512-actor battle target comprises up to 128 client slots (human
players and bots combined) and 384 squad NPCs, not 512 network clients.
Other entities, projectiles, vehicles, effects and scripts also use
resources. The renderer and sound system have separate local limits.

The package release, wire protocol, native ABI compatibility revision
and development revision labels serve different purposes. Do not
substitute one for another or increment a limit in a single module
without checking engine, game, client prediction, snapshot serialization,
memory allocation, index widths and compatibility handling. The
matching engine and local modules must agree on every shared type.

shared/qcommon/obp_savegame.h is the native save contract; the runtime
UI inventory is in shared/qcommon/obp_runtime_ui_manifest.h.
Package naming, manifest schema and fingerprint length are specified
in obp_limits.h. Use the actual final checked-in definitions when
building a later consolidated source, rather than copying the numerical
values in this document.


5. GAMEPLAY ARCHITECTURE AND GAME MODES
====================================================================

5.1 Server and client responsibility

The server game module owns authoritative entity state, positions, combat
results, damage, resource state, item/vehicle ownership, AI and game
rules. The client-game module receives snapshots, predicts player
movement, interpolates entities and displays the HUD, effects, weapons,
models, sounds and camera. Shared bg_* files implement rules that must
remain consistent between modules. Preserve server authority when
changing prediction or player feedback.

Main locations:
  game/g_main.c, g_active.c, g_client.c, g_cmds.c, g_combat.c
  game/bg_public.h, bg_misc.c, bg_pmove.c, bg_slidemove.c
  cgame/cg_main.c, cg_snapshot.c, cg_predict.c, cg_playerstate.c,
        cg_ents.c, cg_event.c, cg_view.c
  codemp/server/ and codemp/client/

5.2 Game-type definitions

game/bg_public.h defines gametype_t as:

  ID  MODE
   0  GT_SINGLEPLAYER
   1  GT_FFA
   2  GT_HOLOCRON
   3  GT_JEDIMASTER
   4  GT_DUEL
   5  GT_POWERDUEL
   6  GT_COOPERATIVE
   7  GT_TEAM
   8  GT_SIEGE
   9  GT_CTF
  10  GT_CTY

The local Singleplayer identifier is intended for New Game and the
campaign, one human and no multiplayer bot roster. Multiplayer Solo
and Create Game include Cooperative as a selectable game type;
multiplayer bots, team/spectator flow and appropriate respawn behavior
are managed there. Team membership and campaign treatment are
determined through explicit shared helpers such as
BG_IsCooperativeGametype and BG_IsTeamGametype, not by comparing enum
order. Maintain consistent arena metadata, UI gametype selectors and
server-side validation if the mode system is edited.

Rules for the mod's skills, factions, weapons, NPCs and vehicles are
implemented in one shared native source; edition-specific lists and
content remain external.


6. AI, NAVIGATION, ARMIES AND VEHICLES
====================================================================

6.1 Bot and NPC systems

Client bots use the native bot library, waypoint navigation and game
rules. NPCs and owned SquadTeams use server-side NPC behavior, movement,
goals, collision and support queries. They are separate from client
slots. SquadTeams belong to players/bots, but share navigation and
combat systems with ordinary NPCs.

Code entry points:
  game/ai_main.c, ai_wpnav.c, ai_util.c, g_bot.c
  game/g_nav.c, g_navnew.c, g_navigator.cpp, NPC_move.c, NPC_goal.c
  game/NPC.c, NPC_behavior.c, NPC_spawn.c, NPC_AI_*.c
  game/g_mover.c, g_active.c, g_ai_ordnance.c
  codemp/botlib/

The navigation systems account for collision, floor support, routes,
crowds, elevator staging/boarding, waiting/avoidance and physical
stalls. Preserve traversal ownership and script-controlled moves;
do not bypass physical safety or use unconditional teleports to conceal
routing failures. Revalidate large battles, tight corridors, route
detours and elevator entry/exit after changing movement behavior.

Army selection and roster loading involve ui/ui_main.c,
ui/ui_botarmies.inc, game/g_bot.c and external botfiles data.
Use the correct edition-specific roster and arms catalogue; do not
assume Expanded character models exist in Standard. Keep faction
membership, classes, bot profiles and localized names consistent.

6.2 Vehicles and stationary defensive turrets

Key native code:
  game/bg_vehicles.h, bg_vehicleLoad.c, bg_pmove.c
  game/NPC_Vehicle.c, NPC_spawn.c, NPC_stats.c, g_vehicles.c,
       g_vehicleTurret.c, FighterNPC.c, SpeederNPC.c, WalkerNPC.c,
       FloaterNPC.c, g_items.c, g_weapon.c
  cgame/cg_players.c, cg_predict.c, cg_turret.c, cg_event.c

Vehicle data is loaded from external vehicle (.veh), vehicle weapon
(.vwp), NPC (.npc), model (.glm/.gla), skin, animation and effects
resources. Preserve consistent spawn IDs, weapon references, physical
muzzle/exhaust bolts, model/skeleton scale, collision dimensions and
client prediction. A visually corrected asset is not necessarily a
correct physical collision or firing implementation; test both.

The supplied source contains a stationary flag in bg_vehicles.h and
a stationary turret think path in g_vehicleTurret.c. Emplacements
are intended to remain fixed and fire only with a valid operator.
NPCs use the boarding/vehicle operation pathways, not a new
autonomous turret AI. The asset-side emplacement definitions and
models are external to Source. Expected identifiers for the six
faction emplacements are:
  republic_turret; cis_turret; rebel_turret; turbolaser_tower;
  mandalorian_turret; pirate_turret.
Test empty and occupied state, boarding, ejection, yaw/pitch,
muzzle alignment, spawn obstruction, collision, death and destruction.
Use the console's npc spawn vehicle <ID> command on an appropriate
test map with the required permissions.

The intended planetary fighter asset IDs are t16_skyhopper and
twin_pod (new obp_cloudcar model). The source contains the T-16
skill-spawn selection. Ensure that the actual available .veh/.npc
and the rest of the model/weapon dependencies implement the intended
selection, rather than merely existing as source strings. For the
final Cloud Car, preserve the correct newly converted vehicle
definition when integrating no-exhaust changes; an older twin_pod
definition must not reactivate the previous geometry or missile
configuration.


7. WEAPONS, FORCE POWERS, EQUIPMENT AND PRESENTATION
====================================================================

Server weapon firing, projectile trajectories, damage, attack cadence,
skills and item/Force behavior are maintained chiefly in:
  game/g_weapon.c, bg_weapons.c, bg_weapons.h, g_missile.c,
       g_combat.c, w_force.c, w_saber.c, bg_saber.c, g_items.c,
       bg_pmove.c, bg_public.h, g_active.c.

Client presentation is maintained chiefly in:
  cgame/cg_weapons.c, cg_weaponinit.c, cg_players.c, cg_event.c,
        cg_effects.c, fx_*.c, cg_draw.c, cg_newDraw.c,
        cg_localents.c, cg_local.h.
  shared/obp_effect_visibility.h, shared/obp_force_charge.h,
  shared/obp_projectile_visibility.h

Weapon balance (primary/secondary, charge thresholds, damage,
fire rates, bursts and skill tiers) is distinct from presentation
(muzzle flashes, bolt core geometry, trails, scope appearance and
sounds). Edit both layers if presentation relies on the authoritative
weapon event, but avoid duplicating damage or spawning projectiles in
client effects. Verify trigger-release behavior for sequential bursts,
full-auto and semi-auto behavior separately, and test physical/energy
projectiles, tracking, scope levels, Force charge and resource use.
Keep the event protocol and prediction consistent with the server.

Jetpacks and other mobility/utility items require shared movement
logic and native ownership/resource handling, as well as model
attachment, exhaust/hardpoint and sound/effect resources. Maintain
the faction/item roster, FLAG bits and equipment selection, and test
activation, shutdown, death, respawn and spectator transitions.
Presentation asset changes alone do not automatically update fuel,
movement thrust or weapon timings.

Large-battle effect admission should protect gameplay-critical bolt,
beam, hit, item and Force effects rather than replacing them with
ordinary cosmetic particles under load. Renderer lighting budgets
are separate from visibility of gameplay projectiles and active powers.


8. MENUS, HUD, LOCALIZATION AND RESOURCE MANIFESTS
====================================================================

Native UI (ui/) manages interface state, actions, menu rendering,
cvars, selection lists, game-mode setup, profiles/skills and local
pause requests. cgame/ owns in-world HUD elements, scoreboard, chat,
the loading screen and presentation linked to server snapshots.

Primary source files:
  ui/ui_main.c, ui_shared.c, ui_local.h, ui_force.c, ui_gameinfo.c,
     ui_saber.c, ui_botarmies.inc
  cgame/cg_draw.c, cg_newDraw.c, cg_scoreboard.c, cg_info.c
  game/obp_localization.h, game/obp_loading_map.h
  ui/jamp/*.menu, ui/*.menu, strings/english/*.str

Menu files define the layout, controls, actions and hover regions.
StringEd files supply localized labels and descriptions. Use matching
@STRING identifiers, preserving placeholders/format fields, team
colour escapes and fallback behavior. Maintain one consistent font
family and the shared title/control/description hierarchy. Native
counterparts must respect the same labels and layout constraints.

The runtime UI inventory and build ID are compiled into
shared/qcommon/obp_runtime_ui_manifest.h. The supplied source still
contains 106 expected UI/localization files and build ID:

  50492e3a05b2e53fd89527fc138ebe168dc5440f071372d088497c98d6f7ced1

This is the inspected header, NOT an assertion that the final R46
UI files match it. Native UI code and the PK3 are independent.
Because later Add Bot menu definitions may differ from the
checked-in menu and manifest, verify the final effective files and
regenerate the manifest/build marker from the complete verified
canonical UI package before release, then rebuild matching modules.

The editable native source tree is not a complete runtime UI pack.
The previous inventory found these runtime data files absent from
the source:
  ui/jamp/gameinfo.txt
  ui/jampingame.txt
  ui/jampmenus.txt
  ui/menutest.txt
They are supplied by the appropriate runtime package. Never regenerate
the manifest from a partial UI tree and accidentally omit them.

For menu-specific development, compare the effective packed UI to the
editable menu data; reconcile source copies where appropriate. Verify
menu openings, hover/click regions, text clipping, roster controls,
profile, Siege Join, load/save, cinematics and pause/menu transitions.
The supplied native UI includes the session-level local pause request
implementation. It preserves actual campaign pre-Join, checkpoint
profile and cinematic/video presentation as exceptions; remote servers
retain their own pause authority.


9. CAMPAIGN, CINEMATICS AND NATIVE SAVE SYSTEM
====================================================================

Campaign state is managed by game/g_campaign.c, g_campaign_entities.c,
g_campaign_rail.c, g_camera.c, g_autosave.c, g_savegame.c and related
headers, with engine script execution in codemp/icarus/ and native
client/UI campaign presentation in cgame/cg_campaign.c and ui/ui_main.c.

The local Singleplayer and Cooperative campaign modes share the
appropriate game logic but have different roster, player identity,
progression, failure and respawn rules. Preserve authored campaign
behavior, checkpoint profile setup, scripting and cinematic ownership,
rather than treating a menu opening or a Cooperative death as an
unconditional map reset.

Native saves:
  shared/qcommon/obp_savegame.h
  game/g_savegame.c, g_savegame.h, g_savegame_functions.c,
       g_savegame_functions.inc, g_campaign.h

The save contract uses the OBPSAVE magic, format 1 in the inspected
source, tagged serialization, payload integrity fields, architecture
and build metadata, map checksum and campaign state. Pointer/function
references require explicit serialization or registration. Native saves
are build/source-layout dependent; a compatible network protocol does
not by itself make saves portable across builds. Preserve backups
and test on a fresh game/map after rebuilding.

Test mission entry, checkpoint save/load, manual save/load, death,
checkpoint restart, full mission restart, mission-completion choices,
cinematic playback/skipping and Cooperative respawns. Do not silently
reuse an old checkpoint after incompatible world or source changes.


10. CONFIGURATION AND LARGE-BATTLE PERFORMANCE
====================================================================

Use the provided .cfg examples as a reference. Store runtime copies
in GameData/openbattlefrontproject rather than relying on the Source
directory to be searched by the game. Back up personal settings.

  examples/OBPConfig.cfg         client input, visuals and client rules
  examples/OBPServer.cfg         dedicated-server settings
  examples/OBP_BattleDefaults.cfg optional one-time battle setup
  performance_presets/obp_512_balanced.cfg
  performance_presets/obp_512_fast.cfg
  performance_presets/obp_512_full_lights.cfg

The example dedicated server configuration is local by default
(net_ip localhost, net_port 29071, sv_maxclients 128, sv_fps 40,
bot_fps 20, g_navPlayerWaypointMsec 100). It intentionally leaves
authoritative server options in the server configuration. Configure
network exposure deliberately when hosting a public game; set an
appropriate server password/rcon password rather than deploying the
example placeholder. The normal client binds and settings should not
overwrite a server's authoritative configuration.

The optional battle defaults set the 128 client limit and match
defaults (fraglimit 50, timelimit 30, capturelimit 10) without being
executed automatically. Use the appropriate game-mode restrictions;
campaign mission conditions remain governed by the campaign.

The balanced and fast large-battle profiles enable adaptive light
selection with nominal budgets of 192 and 128 respectively, keep
fx_countScale 1 and disable dynamic glow; full_lights sets a zero
light budget (unlimited within existing renderer capacity) for visual
comparison. Balanced/fast set com_maxfps 60. These optional profiles
can be copied into the active mod folder and executed, for example:

    exec obp_512_balanced.cfg

They tune local graphics and frame pacing, not the number of weapon
shots or server simulation entities. Measure FPS/frame time and weapon/
Force/item effect visibility separately. Simultaneous 128-client and
384-NPC combat can be CPU/GPU intensive. Compare both renderer backends
and investigate frame time, snapshots, AI scheduling, collision,
effects and audio using real gameplay; increasing an array cap alone
does not guarantee smoothness.


11. DEVELOPER MAINTENANCE AND PACKAGING WORKFLOW
====================================================================

11.1 Source maintenance

Keep changes in the active root native modules and shared interfaces.
Merge overlapping changes against the most recent source, rather
than copying a whole old file from an unrelated branch. When editing
shared limits, new vehicle fields, in-memory structures, netfields
or VM syscalls, review ABI, network layouts, save format and client
prediction. Keep CMake/Visual Studio source lists and required headers
consistent. Do not drop assets, licenses or native dependencies to
reduce archive size.

11.2 Checked-in generated data

tools/generate_runtime_ui_manifest.py builds the runtime UI inventory.
It accepts a verified external packed UI or directory with complete
ui/ and strings/ data:

    python tools/generate_runtime_ui_manifest.py "C:\path\to\OBP_UI.pk3"

Check the tool's arguments, marker and generated header before release.
Only use a verified complete UI package, including required text/list
data, and update the effective asset files alongside the header.
The normal native build uses the checked-in manifest.

tools/generate_save_registry.py maintains the checked-in native save
function registry using a valid compilation database. It is a
development operation, not a normal every-build requirement:

    python tools/generate_save_registry.py --compile-commands "path\to\compile_commands.json" --check

If the checked registry differs, review and regenerate against the actual
source and configuration before changing native-save logic.
tools/build_native_release.py is an optional CMake-based native build
and evidence helper; use its argument help for source/build/runtime/
evidence directories. The campaign import and retarget scripts are
maintenance tools for the relevant supplied media.

11.3 Release packaging

Build and stage the correct engine and modules, combine verified
game assets and the matching UI, then stamp the package metadata
with the supplied release utility:

    STAMP_OBP_PACKAGES.cmd --gamedata "C:\path\to\GameData" --restamp-assets

Consult the script's verify-only option for a non-modifying verification.
Run the package checks after all intended runtime assets and binaries
have been consolidated. Never reuse a stamp after changing PK3 contents
or assume earlier file/member totals describe the final assets.
Keep the same effective assets for matching pure-server clients.
Package separately for Standard and Expanded while sharing the common
native implementation. Update both Contents/Credits as applicable;
retain legal notices and third-party attribution separately.


12. CURRENT SOURCE INSPECTION AND FINAL BUILD CHECKS
====================================================================

Reference: sourcelatest.zip supplied for this documentation review.
The ZIP contains 2,233 members, including 992 entries under the
generated build/ tree. The ZIP CRC check passed. The root source
tree, build scripts, dependency files, native module header and
runtime UI manifest were inspected. No new Windows compilation,
graphical gameplay run or full final asset comparison was performed
as part of this documentation-only task.

Verified status of the reference source:
- Package V38, protocol P47, native compatibility revision 194.
- Stationary turret implementation and T-16 skill spawn selection
  are present.
- ui/ui_main.c matches the delivered R47 native menu-pause file
  after normalizing line endings.
- The later independent mobile-vehicle native changes must not be
  assumed present. The distinctive R31 calibrated exhaust renderer,
  R41 Outrider-specific dismount and StarViper side effects, and R43/R44
  heavy-vehicle rendering paths were not located in the inspected
  source. The independently delivered R195 turret spawn-clearance
  revision also is not the revision declared by the current header.
  Review and merge those exact changes if intended for the release.
  Asset-only corrections cannot be verified solely from native code.
- The UI header still identifies the older 106-file manifest. Check
  against the final canonical UI and late Add Bot menu files.
- R42 supplies a twin_pod definition pointing to the older Cloud Car
  model. Verify the consolidated asset resolves to the intended new
  model and matching vehicle/NPC/weapon definitions.

These observations apply to the supplied ZIP, not to an uninspected
local tree or binaries built elsewhere. Refer to SWOBP_Updates.txt for
the detailed record of delivered independent revisions and their scope.

Final smoke-test checklist:
  [ ] Fresh source extraction / clean x64 build and matching DLLs.
  [ ] Engine/module signature, protocol and asset/UI manifest match.
  [ ] Native source branches integrated where applicable.
  [ ] Final effective asset paths, model/texture/effect/audio
      references, weapons and vehicles match intended release.
  [ ] Both Standard and Expanded roster and faction/army selections.
  [ ] Singleplayer New Game, Cooperative, multiplayer team/FFA/Siege.
  [ ] Campaign entry/cinematics, load/save and checkpoint/restart.
  [ ] Escape-menu/Profile/Siege Join pause behavior and Add Bot controls.
  [ ] Native vehicle spawn, boarding, dismount, movement, weapons,
      gear, exhaust and collision; six occupied/empty emplacements.
  [ ] Final T-16/Cloud Car and AT-AP, WLO-5, MAL-40/Canderous appearance.
  [ ] 128 clients and 384 squad NPCs; navigational clearance, lifts,
      effect visibility, sound and frame pacing.
  [ ] Final package stamping, edition content counts and attribution.

The README is a guide to the native implementation and deployment.
It does not certify that every delivered update has been merged into
the supplied source or that any final distribution has been playtested.


13. LICENSING AND THIRD-PARTY MATERIAL
====================================================================

Keep LICENSE.txt and all source/dependency copyright and license
notices intact. Preserve original game data rights and the credits
for community models, skins, effects, maps, sounds and donor content.
Do not remove asset attribution or licenses simply because they
are text files. The Dark Eye model attribution/license and Droideka II
credit notice require continued retention where the assets are used.

OBP-specific code and integration work must remain consistent with
the relevant upstream licences. The separate Standard and Expanded
Credits documents identify community and donor contributions. Verify
redistribution rights for converted assets before publishing; the
source code alone is not a grant of rights to original game content.

Detailed public update history, historical source changes and the
preserved asset conversion notes are maintained exclusively in the
companion SWOBP_Updates.txt.

====================================================================
END OF NATIVE SOURCE README
====================================================================
