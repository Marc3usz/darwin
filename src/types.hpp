#pragma once

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

#include <raylib.h>

namespace evo {

enum class TileType : std::uint8_t {
    Empty,
    Food,
    Wall,
    Hazard,
};

enum class Direction : std::uint8_t {
    Up,
    Right,
    Down,
    Left,
};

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
    Jump,
    Eat,
    Reproduce,
    HandlerIdle,
    HandlerDanger,
    HandlerFood,
    HandlerCreature,
    IfCortisolHigh,
    SpikeCortisol,
    LowerCortisol,
};

constexpr std::string_view opcode_name(OpCode opcode) noexcept
{
    switch (opcode) {
    case OpCode::Nop:
        return "NOP";
    case OpCode::MoveForward:
        return "MOVE_FORWARD";
    case OpCode::TurnLeft:
        return "TURN_LEFT";
    case OpCode::TurnRight:
        return "TURN_RIGHT";
    case OpCode::TurnRandom:
        return "TURN_RANDOM";
    case OpCode::Wait:
        return "WAIT";
    case OpCode::LookForward:
        return "LOOK_FORWARD";
    case OpCode::LookLeft:
        return "LOOK_LEFT";
    case OpCode::LookRight:
        return "LOOK_RIGHT";
    case OpCode::IfFood:
        return "IF_FOOD";
    case OpCode::IfEmpty:
        return "IF_EMPTY";
    case OpCode::IfWall:
        return "IF_WALL";
    case OpCode::IfHazard:
        return "IF_HAZARD";
    case OpCode::IfCreature:
        return "IF_CREATURE";
    case OpCode::IfEnergyLow:
        return "IF_ENERGY_LOW";
    case OpCode::Jump:
        return "JUMP";
    case OpCode::Eat:
        return "EAT";
    case OpCode::Reproduce:
        return "REPRODUCE";
    case OpCode::HandlerIdle:
        return "HANDLER_IDLE";
    case OpCode::HandlerDanger:
        return "HANDLER_DANGER";
    case OpCode::HandlerFood:
        return "HANDLER_FOOD";
    case OpCode::HandlerCreature:
        return "HANDLER_CREATURE";
    case OpCode::IfCortisolHigh:
        return "IF_CORTISOL_HIGH";
    case OpCode::SpikeCortisol:
        return "SPIKE_CORTISOL";
    case OpCode::LowerCortisol:
        return "LOWER_CORTISOL";
    }

    return "UNKNOWN";
}

struct Instruction {
    OpCode op = OpCode::Nop;
    int arg = 0;
};

enum class Scenario : std::uint8_t {
    Balanced,
    Maze,
    Minefield,
    ScarceFood,
    Garden,
};

enum class VmMode : std::uint8_t {
    Linear,
    Event,
};

constexpr std::string_view vm_mode_name(VmMode mode) noexcept
{
    switch (mode) {
    case VmMode::Linear:
        return "Linear VM";
    case VmMode::Event:
        return "Event VM";
    }

    return "Unknown VM";
}

constexpr std::string_view scenario_name(Scenario scenario) noexcept
{
    switch (scenario) {
    case Scenario::Balanced:
        return "Balanced";
    case Scenario::Maze:
        return "Maze";
    case Scenario::Minefield:
        return "Minefield";
    case Scenario::ScarceFood:
        return "Scarce Food";
    case Scenario::Garden:
        return "Garden";
    }

    return "Unknown";
}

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
    float last_pheromone = 0.0F;
    int cortisol = 0;
    bool alive = true;
    Color color = WHITE;
    int children_produced = 0;
    int food_eaten = 0;
    std::vector<Instruction> genome;
};

struct SimulationStats {
    int tick = 0;
    int population = 0;
    int births = 0;
    int deaths = 0;
    int reproduction_attempts = 0;
    int reproduction_failures = 0;
    int food_count = 0;
    float average_energy = 0.0F;
    float average_genome_length = 0.0F;
};

constexpr int index(int x, int y, int width) noexcept
{
    return y * width + x;
}

} // namespace evo
