# MyFPS: a wacky 4v4 arena shooter

A goofy team shooter I'm building in **Unreal Engine 5.8**. First mode: **4v4 Team Deathmatch**. First map: **a zoo**. Weapons include an egg grenade that explodes in a splash of yolk and a coffee mug that spills burning coffee.

## How I'm building it
I'm not a game developer. I'm building this with AI as my pair programmer:
- **Claude Code** writes and refactors the C++ gameplay code
- **Unreal MCP server** lets Claude work directly inside the Unreal Editor
- **Blender + free CC0 assets** (Quaternius, Kenney, Poly Pizza) for models
- **Git + Git LFS** for version control of code and large assets

Gameplay systems (movement, weapons, teams, networking) are in C++. Tuning and visuals are in Blueprints. Everything is built network-ready from the start.

## Done so far
- First Person template + Arena Shooter variant (rifle, pistol, grenade launcher, enemy AI)
- First/third-person camera toggle (V key)
- Converted project to C++ with a custom sprint/crouch component
- Wall bounce: kick off walls mid-sprint and keep your momentum
- Camera-correct crosshair aim that works in both views

## Roadmap
1. **Character feel:** movement polish against bots
2. **Wacky weapons:** egg grenade, coffee mug incendiary
3. **Characters:** a roster of silly characters plus a character select screen
4. **Zoo map:** enclosures, gift shop, aquarium tunnel, food court
5. **4v4 Team Deathmatch:** teams, scoring, timer, and online play with friends via Steam (bots fill empty slots)

See [GAME_PLAN.md](GAME_PLAN.md) for the full plan.
