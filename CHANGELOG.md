# [ReSemiclip](https://github.com/cofyye/resemiclip) Changelog

---

## [`2.5.1`](https://github.com/cofyye/resemiclip/releases/tag/2.5.1) - 2026-12-22

For Linux servers. To update, stop the server, replace `addons/resemiclip/resemiclip_mm_i386.so` and start it again. `config.ini` stays as it is.

### Fixed
All three are about `crouch = 1`, the default: a player can jump onto the head of a crouching teammate.

- A player on the head of a teammate could fall through him when he jumped and that one stood up or crouched again. The longer the ping, the more often. The module compared the place of one with the place where the other had been a moment ago.
- Two teammates could lock each other when one was above the other and both held the crouch key. They became solid for each other while their bodies still overlapped, and under a low ceiling neither of them could move any more.
- Who jumped from beside a crouching teammate and pressed crouch late fell to the floor, for the same reason. He lands on the head now, as in the normal game.

**Full Changelog**: [2.5.0...2.5.1](https://github.com/cofyye/resemiclip/compare/2.5.0...2.5.1)

---

## [`2.5.0`](https://github.com/cofyye/resemiclip/releases/tag/2.5.0) - 2026-12-21

For Linux servers. To update, stop the server, replace `addons/resemiclip/resemiclip_mm_i386.so`, set `penetfire = 1;` in `addons/resemiclip/config.ini` and start it again.

A teammate whom a player sees transparent counts as not there now, for his shots, his knife, his grenades, for flashes, doors and lifts.

### Changed
- `penetfire = 1` is the default. A shot and a knife pass through every transparent teammate and hit the enemy behind him once, with full damage. Before, most weapons hit that enemy twice, and three times behind two teammates.
- `penetfire = 0` lets them pass through the teammate the player stands in. Every other teammate is in their way as in the normal game. Before, the one he stood in was in their way, too, although the player looks right through him.

### Fixed
- A flashbang behind a transparent teammate exploded at the eyes of that teammate, for everybody whom the game handled after him: enemies who looked at it saw everything, and others were blinded for too long.
- Two players who stood in each other stopped a turning door, and a lift did not move or killed one of them.
- The name on the screen ("Friend: ...") was the one of the teammate the player stood in, not of the one he looked at.
- `semiclip_option`: a second `time` ended the server, `semiclip 0` could not be undone with `semiclip 1`, a time typed during a round ended at once, and with a time every other option switched the semiclip off until the next round.
- An enemy who got the slot of a teammate who had left could be passed through for a while, by grenades for example.
- An entity without private data near a player ended the server.
- A line of `config.ini` that was switched off with `;` counted all the same.
- With `effects = 1` a teammate more than 255 units away became invisible.

### Added
- An error in the console, at every map start and in `semiclip_option`, when the engine never asks the module what collides, so that only walking works. That is so when `liblist.gam` has a line `gamedll_linux` for `dlls/cs.so` before the one of Metamod.

It also has the changes of [rehlds/ReSemiclip](https://github.com/rehlds/ReSemiclip) up to e62ad5e, which came after 2.4.3 and had no release: `mp_freeforall` makes everybody an enemy for the semiclip, too, and an entity on a transparent player keeps its own way of rendering.

**Full Changelog**: [e62ad5e...2.5.0](https://github.com/cofyye/resemiclip/compare/e62ad5e...2.5.0)

---

## [`2.4.3`](https://github.com/rehlds/ReSemiclip/releases/tag/2.4.3) - 2023-10-10

### Changed
- Improved initialization of `rehlds api`.
- Prefer `Sys_GetModuleHandle` over `Sys_LoadModule` to avoid unnecessary reference count increase.

**Full Changelog**: [2.3.9...2.4.3](https://github.com/rehlds/ReSemiclip/compare/2.3.9...2.4.3)

---

# Legacy releases

## [`2.3.9`](https://github.com/rehlds/ReSemiclip/releases/tag/2.3.9) - 2019-10-26

### Changed
- Removed `flashfix` and `noteamflash` settings.
  - `noteamflash` functionality has been removed from the module, use an alternative on a plugin (for example, on `ReAPI`)
- Code Refactoring

**Full Changelog**: [2.3.8...2.3.9](https://github.com/rehlds/ReSemiclip/compare/2.3.8...2.3.9)

## [`2.3.8`](https://github.com/rehlds/ReSemiclip/releases/tag/2.3.8) - 2019-10-26

### Changed
- Public release

**Full Changelog**: [2.3.8](https://github.com/rehlds/ReSemiclip/commits/2.3.8)