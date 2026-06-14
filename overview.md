# Opcode Evolution Simulator

## Goal

Build a C++20/raylib desktop simulation where creatures evolve behavior through executable genomes. A genome is a short bytecode-like program, not a bag of numeric traits. Creatures survive by sensing food, moving, eating, reproducing, and passing mutated programs to children.

The project should demonstrate mutation, inheritance, selection pressure, virtual-machine execution, emergent behavior, and grid-based simulation.

## Technical Direction

- Use C++20 with small value types, `enum class`, `constexpr` configuration, RAII, and standard containers.
- Use raylib only for windowing, input, timing, and rendering.
- Keep simulation logic independent from rendering where practical.
- Prefer contiguous storage: `std::vector<T>` for tiles, pheromones, and creatures.
- Avoid polymorphism for opcodes and tiles. Use enums and `switch` dispatch.
- Avoid allocation in tight update loops.
- Keep all important constants centralized in `config.hpp`.
- Use target-based CMake and let CMake fetch raylib when it is not installed.

## Project Layout

```text
.
├── CMakeLists.txt
├── README.md
├── overview.md
├── assets/
└── src/
    ├── config.hpp
    ├── main.cpp
    ├── random.cpp
    ├── random.hpp
    ├── renderer.cpp
    ├── renderer.hpp
    ├── simulation.cpp
    ├── simulation.hpp
    └── types.hpp
```

This layout is intentionally small. Split into more files only when implementation size justifies it.

## World Model

The world is a 2D grid stored as one-dimensional arrays.

```cpp
enum class TileType : std::uint8_t {
    Empty,
    Food,
    Wall,
    Hazard,
};
```

Use separate layers instead of one object per tile:

- `tiles`: terrain and food/hazard state.
- `pheromones`: floating-point intensity per tile.
- `creature_grid`: index of the creature occupying each tile, or `-1`.
- `creatures`: contiguous creature storage.

Indexing should be explicit and bounds-checked at call sites:

```cpp
constexpr int index(int x, int y, int width) noexcept {
    return y * width + x;
}
```

## Creature Model

Creatures are plain data owned by the simulation.

```cpp
enum class Direction : std::uint8_t {
    Up,
    Right,
    Down,
    Left,
};

struct Creature {
    int id = 0;
    int parent_id = -1;
    int x = 0;
    int y = 0;
    Direction direction = Direction::Up;
    int energy = 0;
    int age = 0;
    int instruction_pointer = 0;
    std::array<int, 4> memory{};
    TileType last_seen = TileType::Empty;
    bool last_saw_creature = false;
    float last_pheromone = 0.0f;
    bool alive = true;
    Color color = WHITE;
    int children_produced = 0;
    int food_eaten = 0;
    std::vector<Instruction> genome;
};
```

Keep raylib's `Color` here only because color is presentation state attached to lineage. If the simulation is later made headless, replace it with a small project-owned RGB struct.

## Genome VM

Each gene is one instruction.

```cpp
enum class OpCode : std::uint8_t {
    Nop,
    MoveForward,
    TurnLeft,
    TurnRight,
    TurnRandom,
    Wait,
    LookForward,
    LookLeft,
    LookRight,
    IfFood,
    IfEmpty,
    IfWall,
    IfHazard,
    IfCreature,
    IfEnergyLow,
    IfPheromone,
    Jump,
    JumpRandom,
    Eat,
    Reproduce,
    Attack,
    LayPheromone,
    FollowPheromone,
    SetMem,
    IncMem,
    DecMem,
    IfMemZero,
};

struct Instruction {
    OpCode op = OpCode::Nop;
    int arg = 0;
};
```

Execution rules:

- Run at most `max_instructions_per_tick` instructions per creature per tick.
- A creature may perform only one major action per tick.
- Major actions are move, eat, reproduce, attack, lay pheromone, and wait.
- Jumps must wrap safely with modulo and must handle empty genomes.
- The instruction pointer advances after non-jump instructions.

Minimum MVP opcodes:

- `MoveForward`
- `TurnLeft`
- `TurnRight`
- `TurnRandom`
- `LookForward`
- `IfFood`
- `IfWall`
- `Jump`
- `Eat`
- `Reproduce`
- `Wait`

Add pheromones, memory, attack, hazards, and seasons after the MVP is stable.

## Energy And Selection

Do not compute a separate fitness score. Selection should emerge from survival and reproduction.

Recommended defaults:

```cpp
inline constexpr int start_energy = 80;
inline constexpr int max_energy = 200;
inline constexpr int reproduction_threshold = 140;
inline constexpr int reproduction_cost = 70;
inline constexpr int child_energy = 70;
inline constexpr int max_age = 3000;
inline constexpr int food_energy = 30;
inline constexpr int move_cost = 2;
inline constexpr int turn_cost = 1;
inline constexpr int look_cost = 1;
inline constexpr int eat_cost = 1;
inline constexpr int wait_cost = 1;
```

A creature dies when energy is `<= 0` or age reaches `max_age`.

## Mutation

Mutation copies the parent genome and changes it in small ways.

Recommended defaults:

```cpp
inline constexpr float opcode_mutation_rate = 0.02f;
inline constexpr float argument_mutation_rate = 0.05f;
inline constexpr float insertion_mutation_rate = 0.01f;
inline constexpr float deletion_mutation_rate = 0.01f;
inline constexpr int min_genome_length = 4;
inline constexpr int max_genome_length = 64;
```

Mutation types:

- Opcode mutation: replace an opcode with a random opcode.
- Argument mutation: change the instruction argument.
- Insertion: insert a random instruction when below max length.
- Deletion: remove an instruction when above min length.
- Optional duplication: copy one instruction or a short block.

Use deterministic random utilities owned by the simulation, not global random state.

## Update Order

Each tick should run in a consistent order:

1. Spawn or grow food.
2. Decay pheromones.
3. Rebuild or maintain the creature occupancy grid.
4. Execute each living creature's genome for a bounded number of instructions.
5. Apply energy costs, aging, death, and reproduction.
6. Compact dead creatures and rebuild `creature_grid`.
7. Update statistics and history buffers.

When compacting creatures, do it outside the per-creature update loop. Rebuild `creature_grid` after compaction so stored indices remain valid.

## Rendering

Use raylib for a clear visual presentation:

- Draw a dark background.
- Draw non-empty tiles: food, walls, hazards.
- Draw pheromones as translucent blue overlays when enabled.
- Draw creatures as small rectangles using lineage colors.
- Draw selected creature outline.
- Draw a stats panel with tick, population, food count, average energy, and average genome length.

Default world sizing:

```cpp
inline constexpr int world_width = 200;
inline constexpr int world_height = 120;
inline constexpr int tile_size = 5;
inline constexpr int panel_width = 280;
```

At this size, the simulation area is 1000 by 600 pixels, leaving space for a UI panel in a 1280 by 720 window.

## Controls

- `Space`: pause/resume.
- `Right`: step once while paused.
- `R`: reset simulation.
- `F`: toggle fast-forward.
- `G`: toggle grid lines.
- `P`: toggle pheromones.
- `S`: toggle stats panel.
- `Up`: increase ticks per frame.
- `Down`: decrease ticks per frame.
- Left mouse: select creature.
- `Esc`: exit.

## Failure Cases To Handle

The simulation must not crash when:

- A genome is empty.
- A jump target is negative or outside the genome.
- A creature tries to move out of bounds.
- A creature tries to eat where there is no food.
- A creature tries to reproduce with no empty neighboring tile.
- Population reaches zero.
- Population reaches the configured cap.

## Build

Configure and build with CMake:

```sh
cmake -S . -B build
cmake --build build
```

Run the app from the build output. CMake fetches raylib with `FetchContent` if a package install is not available.

## MVP Scope

Implement this first:

- C++20/raylib window.
- Grid world with food and border walls.
- Creatures with energy and age.
- Opcode genome execution.
- Asexual reproduction with mutation.
- Lineage colors.
- Pause, step, reset, and fast-forward controls.
- Basic stats panel.
- Mouse selection and genome display.

Then add:

- Pheromones.
- Hazards.
- Attack behavior.
- Seasonal food changes.
- Species clustering.
- Save/load.

## Presentation Explanation

Use this biological mapping:

```text
Genome      -> sequence of instructions
Gene        -> one opcode instruction
Mutation    -> instruction or argument changes
Expression  -> executing the genome VM
Phenotype   -> behavior in the world
Selection   -> survival and reproduction
Environment -> food, hazards, competition, seasons
Lineage     -> descendants sharing inherited code
```

The important point is that the program does not assign a creature a score. The genome creates behavior, behavior affects survival, survival affects reproduction, and reproduction spreads successful genomes.
