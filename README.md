# Opcode Evolution Simulator

C++20/raylib scaffold for an opcode-based evolution simulator.

## Build

```sh
cmake -S . -B build
cmake --build build
```

If raylib is not installed, CMake fetches raylib 5.0 with `FetchContent`.

## Controls

- `Space`: pause/resume
- `Right`: step one tick while paused
- `R`: reset
- `F`: toggle fast-forward
- `G`: toggle grid
- `S`: toggle stats panel
- `1`-`9`: select savefile slot
- `K`: save selected slot to `~/.local/share/darwin/snapshots/slot_N.txt`
- `L`: load selected slot
- `X`: reroll all genomes
- `V`: cycle scenario and reset the world
- `M`: toggle VM mode. Mode 1 is the original linear VM; mode 2 is event based.
- `A`: toggle autoreroll after extinction. Autoreroll searches for a viable universe by simulating 3000 ticks numerically before returning to normal rendering.
- `C`: toggle CRISPR editor for the selected creature
- `Left`/`Right` in CRISPR: select genome instruction
- `O`/`P` in CRISPR: previous/next opcode
- `-`/`+` in CRISPR: decrement/increment instruction argument
- `I` in CRISPR: insert random instruction
- `Delete`/`Backspace` in CRISPR: delete instruction
- `Up`/`Down`: adjust ticks per frame
- Left mouse: select creature
- `Esc`: exit

## Current Opcode Rules

- Every creature pays one metabolism energy per tick before running its genome.
- `JUMP` and `IF_*` arguments are relative instruction offsets, not absolute indices.
- A zero branch offset falls through by one instruction to avoid permanent `JUMP 0` stalls.
- `NOP` only advances the instruction pointer; it does not consume the whole tick.
- `WAIT` intentionally consumes the creature's action for the tick.
- Failed reproduction costs energy but does not end instruction execution.
- Generated, rerolled, and mutated genomes are forced to contain at least one `REPRODUCE` instruction.
- Mutating an opcode now usually stays inside a related family, so similar genes are more likely to mutate into each other than into unrelated behaviour.

## VM Modes

- `Linear VM`: the original single instruction-pointer genome execution.
- `Event VM`: genomes evolve event handlers marked by `HANDLER_IDLE`, `HANDLER_DANGER`, `HANDLER_FOOD`, and `HANDLER_CREATURE`. The idle handler is evaluated every tick before event-specific handlers.
- Event-mode creatures have cortisol. Danger sensed ahead spikes cortisol, cortisol decays every tick, `IF_CORTISOL_HIGH` lets handlers branch on it, and event-mode reproduction fails while cortisol is high.

## Scenarios

- `Balanced`: mixed food, scattered walls, and scattered hazards.
- `Maze`: vertical wall barriers with gaps and light hazards.
- `Minefield`: many hazards and reduced food pressure.
- `Scarce Food`: lower food spawn rate with more walls/hazards.
- `Garden`: abundant food with very few dangers.

Hazards damage creatures that move onto them. Walls block movement. New logic opcodes include `IF_HAZARD` and `IF_CREATURE`, and random genomes now favor cheap sensing/branching instructions over major actions.
