# MyFPS — Game Plan

A wacky 4v4 arena shooter. First mode: Team Deathmatch. First map: a zoo.

## Done
- First Person template + Arena Shooter variant (rifle, pistol, grenade launcher, enemy AI)
- V key: first/third-person toggle
- Backed up to GitHub (private, Git LFS)

## Phase 1 — Feel of the character (single player, against bots)
1. Crosshair (works in first and third person; bullets go where it points)
2. Sprint (hold Shift) and crouch (Ctrl / C)
3. Wall bounce: while sprinting at a wall, press a key to kick off it and change direction quickly, keeping momentum

## Phase 2 — Wacky weapons
4. Egg grenade: thrown, cracks and explodes in a splash of yolk (damage + yellow decal)
5. Coffee mug incendiary: shatters, spills coffee that burns anyone standing in it for a few seconds
6. Free weapon models (CC0 sources such as Quaternius / Kenney / Poly Pizza), cleaned up in Blender, imported to Unreal

## Phase 3 — Characters
7. Random roster of silly characters (free CC0 models, retargeted to the Unreal mannequin animations)
8. Character select screen before a match

## Phase 4 — Zoo map
9. Blockout (grey boxes) of the zoo layout built for 4v4: enclosures, gift shop, aquarium tunnel, food court
10. Art pass with free zoo assets (fences, trees, animal statues)

## Phase 5 — 4v4 Team Deathmatch
11. Teams, spawns, score to win, match timer, scoreboard
12. Multiplayer (see decisions below); bots fill empty slots

## Decisions (2026-12-04)
- Multiplayer: friends online via Steam (host + invite), bots fill empty slots
- C++ enabled: Visual Studio 2026 Community installed by the user; gameplay systems (movement, wall bounce, grenades, teams, networking) written in C++, tuning/visuals in Blueprints
- Everything built network-ready (replicated) from the start
