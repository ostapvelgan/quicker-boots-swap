# Installing Quicker Boots Swap (no installer needed)

HSML must be installed first, separately: https://gamebanana.com/mods/741559 (Windows) and https://github.com/ClaudioSchmidt/hsml
(its native Linux loader, HSML 2.1 or newer). This mod's ZIP holds a `Quicker Boots Swap` folder with `hsml/QuickerBootsSwap.dll`
(Windows) and `hsml/QuickerBootsSwap.so` (Linux); the loader picks the one for its platform. Download the ZIP from the project's GitHub
releases.

## Linux (Triforce, HSML)
1. Close the game. 2. Install HSML's native Linux loader once, following its own Linux steps: extract its Linux zip into the port's
folder, the one holding `bin/`. 3. Extract this mod's ZIP and copy its `Quicker Boots Swap` folder into the game's `mods/` folder
(giving `mods/Quicker Boots Swap/hsml/QuickerBootsSwap.so`). 4. Start the game the way HSML's Linux steps say (`sh hsml/hsml-start.sh`;
HSML is injected by `LD_PRELOAD` through that script). `hsml.log` in the game folder lists the mod as loaded, and the game log has
`[quicker-boots-swap]` lines.

## Windows (Longshot / Hookshot, HSML)
1. Close the game. 2. Install the HSML loader once, by extracting it into the folder that holds `bin\` and the game's executable.
3. Copy this mod's `Quicker Boots Swap` folder into `<game>\mods\` (giving `mods\Quicker Boots Swap\hsml\QuickerBootsSwap.dll`).
4. Start the game; `hsml.log` lists the mod as loaded.

## Using it
Play as adult Link and hold D-pad Down: see `README.md`. It works alongside Hyrule Masquerade and Hyrule Armory Sync.

**Uninstall:** delete the `Quicker Boots Swap` folder from `mods` (or rename it to start with `_`). Do **not** remove HSML to uninstall one mod.
