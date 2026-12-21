# ReSemiclip

A Metamod module for Counter-Strike 1.6 servers: teammates see each other transparent and walk through each other. A transparent teammate counts as not there: he stops no shots, knives, grenades or flashes, and two teammates who stand in each other do not block doors and lifts.

This is a fork of [rehlds/ReSemiclip](https://github.com/rehlds/ReSemiclip) for Linux servers. What it changed is in the [changelog](CHANGELOG.md).

## Requirements

- [ReHLDS](https://github.com/rehlds/ReHLDS) and [ReGameDLL_CS](https://github.com/rehlds/ReGameDLL_CS)
- [Metamod-R](https://github.com/rehlds/Metamod-R)

## Installation

1. Unpack the zip of the [latest release](https://github.com/cofyye/resemiclip/releases/latest) into `cstrike/`.
2. Add the line `linux addons/resemiclip/resemiclip_mm_i386.so` to `cstrike/addons/metamod/plugins.ini`.
3. Leave exactly one line `gamedll_linux` in `cstrike/liblist.gam`, the one of Metamod. When a line for `dlls/cs.so` stands before it, the engine never asks the module what collides, and only walking works. The module says so in the console.
4. Set `mp_kill_filled_spawn 0`. Otherwise the game kills whoever stands on a spawn place when it finds no free one for the next player.

## Settings

`addons/resemiclip/config.ini` has every setting with a comment. `addons/resemiclip/maps/` holds what is different on one map (`de_dust2.ini`) or on all maps with the same prefix (`prefix_de.ini`).

`semiclip_option` in the server console shows the settings, and `semiclip_option <setting> <value>` changes one until the next map.

## Build

```
docker run --rm -v "$PWD:/src" debian:10-slim bash /src/build-release.sh
```

The zip is in `release/`. GitHub does the same with every push to `master` and publishes the version if it has no release yet.
