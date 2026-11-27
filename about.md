# Layout Builder

Builds a playable level layout for you inside the editor.

Press the **Layout** button in the editor, pick a difficulty, game modes, length and start position, and hit **Generate Layout**.

## What it builds
- **Cube** sections: spike groups sized from the real jump distance at the current speed, platforms, stairs, yellow pads over spike fields and yellow-orb chains
- **Ship / UFO / Wave** sections: block corridors that wander up and down with slopes each mode can follow
- **Ball** sections: a tunnel with spikes alternating between floor and ceiling
- **Speed portals** (up to 4x on harder difficulties) and automatically stacked exit portals so you are never left in the wrong mode

Every layout comes from a seed, so you can regenerate the exact same one. One undo removes the whole generated layout.

> Layouts are a starting point: playtest them, then add your own decoration and polish.
