# Undress Everything - Take Off Single Clothing Pieces

Two small plugins for GTA VI story mode on PC, game build 1.0.2.1. Contains nudity.

- **Undress Everything 0.4.1** takes any single piece of clothing off in the wardrobe, with the game's own button. Nothing is added back.
- **Undress Jacket Fix 0.10** repairs the holes in Lucia's body under open biker jackets and the missing bust under some cropped tanks.

Both only change the running game, no game file is touched. Not tested in missions.

## Install

You need [VISE](https://github.com/letilav0/VISE). Copy the two `.asi` and the two `.ini` files into the `plugins` folder next to `vise_core.dll`.
The settings are explained in the `.ini` files.

## Build

Needs Windows and Python.

```
pip install ziglang
cd undress-everything
python build.py          builds it and runs its tests
cd ../undress-jacket-fix
python build.py          builds it
python build.py test     and runs its tests
```

The tests run against a stand-in for ViceHook and the game (`mock.cpp`).

Three files from your own copy of the game are not included and must not be shared. Building works without them. They go into `tools/data`:

| File | From | For |
|---|---|---|
| `catalogue.pso` | `packs.rpf`, entry `f06b207fe115dd02`, type 11 | tests of the Jacket Fix |
| `lucia.bin` | `packs.rpf`, `f06b207fe115dd02/6b13b6b43f959856` | tests of the Jacket Fix |
| `wardrobe.sco` | `story000_script.rpf`, `6f50e302767e8a04/973ba46b8bfc304b` | `noted.py`, which writes `noted.h` |

## License

GPL-3.0-or-later with an additional permission for the game, its runners and plugin loaders. See `LICENSE.txt`, the parts by others are listed there too.

Fan-made, not connected to Rockstar Games or Take-Two Interactive.
