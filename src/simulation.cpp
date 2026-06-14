#include "simulation.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <numeric>
#include <optional>
#include <string>
#include <utility>

#include "config.hpp"

namespace evo {

namespace {

std::vector<Instruction> starter_genome()
{
    return {
        {OpCode::LookForward, 0},
        {OpCode::IfFood, 5},
        {OpCode::IfWall, 2},
        {OpCode::IfEmpty, 2},
        {OpCode::TurnRandom, 0},
        {OpCode::MoveForward, 0},
        {OpCode::Eat, 0},
        {OpCode::Reproduce, 0},
        {OpCode::Jump, -8},
    };
}

std::vector<Instruction> event_starter_genome()
{
    return {
        {OpCode::HandlerIdle, 0},
        {OpCode::IfCortisolHigh, 4},
        {OpCode::LookForward, 0},
        {OpCode::IfFood, 5},
        {OpCode::Reproduce, 0},
        {OpCode::HandlerDanger, 0},
        {OpCode::TurnRandom, 0},
        {OpCode::MoveForward, 0},
        {OpCode::LowerCortisol, 12},
        {OpCode::HandlerFood, 0},
        {OpCode::Eat, 0},
        {OpCode::MoveForward, 0},
        {OpCode::HandlerCreature, 0},
        {OpCode::TurnRandom, 0},
        {OpCode::MoveForward, 0},
    };
}

void step_forward(int& x, int& y, Direction direction)
{
    switch (direction) {
    case Direction::Up:
        --y;
        break;
    case Direction::Right:
        ++x;
        break;
    case Direction::Down:
        ++y;
        break;
    case Direction::Left:
        --x;
        break;
    }
}

Direction turn_left(Direction direction)
{
    return static_cast<Direction>((static_cast<int>(direction) + 3) % 4);
}

Direction turn_right(Direction direction)
{
    return static_cast<Direction>((static_cast<int>(direction) + 1) % 4);
}

Direction relative_direction(Direction direction, int turn_delta)
{
    const int raw = (static_cast<int>(direction) + turn_delta) % 4;
    return static_cast<Direction>(raw < 0 ? raw + 4 : raw);
}

int wrap_index(int value, int size)
{
    if (size <= 0) {
        return 0;
    }

    const int wrapped = value % size;
    return wrapped < 0 ? wrapped + size : wrapped;
}

std::filesystem::path snapshot_path(const std::string& savefile)
{
    const char* home = std::getenv("HOME");
    if (home == nullptr) {
        home = std::getenv("USERPROFILE");
    }

    const std::filesystem::path root = home == nullptr ? std::filesystem::current_path() : std::filesystem::path{home};
    return root / ".local" / "share" / "darwin" / "snapshots" / savefile;
}

int opcode_count()
{
    return static_cast<int>(OpCode::LowerCortisol) + 1;
}

bool is_handler(OpCode opcode)
{
    return opcode == OpCode::HandlerIdle || opcode == OpCode::HandlerDanger || opcode == OpCode::HandlerFood
        || opcode == OpCode::HandlerCreature;
}

Scenario wrapped_scenario(int value)
{
    return static_cast<Scenario>(wrap_index(value, config::scenario_count));
}

OpCode wrapped_opcode(int value)
{
    return static_cast<OpCode>(wrap_index(value, opcode_count()));
}

bool has_reproduce(const std::vector<Instruction>& genome)
{
    return std::any_of(genome.begin(), genome.end(), [](const Instruction& instruction) {
        return instruction.op == OpCode::Reproduce;
    });
}

bool has_handler(const std::vector<Instruction>& genome, OpCode handler)
{
    return std::any_of(genome.begin(), genome.end(), [handler](const Instruction& instruction) {
        return instruction.op == handler;
    });
}

const std::array movement_opcodes{OpCode::MoveForward, OpCode::TurnLeft, OpCode::TurnRight, OpCode::TurnRandom, OpCode::Wait};
const std::array sense_opcodes{OpCode::LookForward, OpCode::LookLeft, OpCode::LookRight};
const std::array branch_opcodes{OpCode::IfFood, OpCode::IfEmpty, OpCode::IfWall, OpCode::IfHazard, OpCode::IfCreature, OpCode::IfEnergyLow, OpCode::IfCortisolHigh, OpCode::Jump};
const std::array action_opcodes{OpCode::Eat, OpCode::Reproduce};
const std::array hormone_opcodes{OpCode::SpikeCortisol, OpCode::LowerCortisol};
const std::array handler_opcodes{OpCode::HandlerIdle, OpCode::HandlerDanger, OpCode::HandlerFood, OpCode::HandlerCreature};

} // namespace

Simulation::Simulation()
{
    reset();
}

void Simulation::reset()
{
    width_ = config::world_width;
    height_ = config::world_height;
    next_creature_id_ = 1;
    selected_creature_id_.reset();

    tiles_.assign(width_ * height_, TileType::Empty);
    pheromones_.assign(width_ * height_, 0.0F);
    creature_grid_.assign(width_ * height_, -1);
    creatures_.clear();
    creatures_.reserve(config::max_creatures);
    stats_ = {};

    place_border_walls();
    place_scenario_features();
    populate_initial_food();
    spawn_initial_creatures();
    rebuild_creature_grid();
    update_stats();
}

void Simulation::update()
{
    ++stats_.tick;
    spawn_food();
    rebuild_creature_grid();

    const std::size_t initial_count = creatures_.size();
    for (std::size_t i = 0; i < initial_count; ++i) {
        if (creatures_[i].alive) {
            update_creature(creatures_[i], static_cast<int>(i));
        }
    }

    compact_dead();
    rebuild_creature_grid();
    update_stats();
}

void Simulation::select_at_pixel(int pixel_x, int pixel_y)
{
    const int x = pixel_x / config::tile_size;
    const int y = pixel_y / config::tile_size;

    if (!in_bounds(x, y)) {
        selected_creature_id_.reset();
        return;
    }

    const int creature_index = creature_grid_[index(x, y, width_)];
    if (creature_index < 0) {
        selected_creature_id_.reset();
        return;
    }

    selected_creature_id_ = creatures_[static_cast<std::size_t>(creature_index)].id;
}

int Simulation::width() const noexcept
{
    return width_;
}

int Simulation::height() const noexcept
{
    return height_;
}

const std::vector<TileType>& Simulation::tiles() const noexcept
{
    return tiles_;
}

const std::vector<Creature>& Simulation::creatures() const noexcept
{
    return creatures_;
}

const SimulationStats& Simulation::stats() const noexcept
{
    return stats_;
}

const Creature* Simulation::selected_creature() const noexcept
{
    if (!selected_creature_id_) {
        return nullptr;
    }

    const auto it = std::find_if(creatures_.begin(), creatures_.end(), [id = *selected_creature_id_](const Creature& creature) {
        return creature.id == id;
    });

    return it == creatures_.end() ? nullptr : &*it;
}

Scenario Simulation::scenario() const noexcept
{
    return scenario_;
}

VmMode Simulation::vm_mode() const noexcept
{
    return vm_mode_;
}

void Simulation::next_scenario()
{
    scenario_ = wrapped_scenario(static_cast<int>(scenario_) + 1);
    reset();
}

void Simulation::toggle_vm_mode()
{
    vm_mode_ = vm_mode_ == VmMode::Linear ? VmMode::Event : VmMode::Linear;
    reroll_all_genomes();
}

bool Simulation::save_snapshot(const std::string& savefile, std::string& message) const
{
    const auto path = snapshot_path(savefile);
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    if (error) {
        message = "Save failed: " + error.message();
        return false;
    }

    std::ofstream out{path, std::ios::trunc};
    if (!out) {
        message = "Save failed: could not open " + path.string();
        return false;
    }

    out << "DARWIN_SNAPSHOT 3\n";
    out << width_ << ' ' << height_ << ' ' << stats_.tick << ' ' << next_creature_id_ << ' '
        << stats_.births << ' ' << stats_.deaths << ' ' << stats_.reproduction_attempts << ' '
        << stats_.reproduction_failures << ' ' << static_cast<int>(scenario_) << ' ' << static_cast<int>(vm_mode_) << '\n';

    for (TileType tile : tiles_) {
        out << static_cast<int>(tile) << ' ';
    }
    out << '\n';

    out << creatures_.size() << '\n';
    for (const auto& creature : creatures_) {
        out << creature.id << ' ' << creature.parent_id << ' ' << creature.x << ' ' << creature.y << ' '
            << static_cast<int>(creature.direction) << ' ' << creature.energy << ' ' << creature.age << ' '
            << creature.instruction_pointer << ' ' << creature.children_produced << ' ' << creature.food_eaten << ' '
            << creature.cortisol << ' '
            << static_cast<int>(creature.color.r) << ' ' << static_cast<int>(creature.color.g) << ' '
            << static_cast<int>(creature.color.b) << ' ' << creature.genome.size() << '\n';

        for (const auto& instruction : creature.genome) {
            out << static_cast<int>(instruction.op) << ' ' << instruction.arg << ' ';
        }
        out << '\n';
    }

    message = "Saved " + path.string();
    return true;
}

bool Simulation::load_snapshot(const std::string& savefile, std::string& message)
{
    const auto path = snapshot_path(savefile);
    std::ifstream in{path};
    if (!in) {
        message = "Load failed: could not open " + path.string();
        return false;
    }

    std::string magic;
    int version = 0;
    in >> magic >> version;
    if (magic != "DARWIN_SNAPSHOT" || (version != 1 && version != 2 && version != 3)) {
        message = "Load failed: unsupported snapshot";
        return false;
    }

    int tick = 0;
    int births = 0;
    int deaths = 0;
    int reproduction_attempts = 0;
    int reproduction_failures = 0;
    int scenario = 0;
    int vm_mode = 0;

    in >> width_ >> height_ >> tick >> next_creature_id_ >> births >> deaths;
    if (version >= 2) {
        in >> reproduction_attempts >> reproduction_failures >> scenario;
    }
    if (version >= 3) {
        in >> vm_mode;
    }
    if (!in || width_ <= 0 || height_ <= 0) {
        message = "Load failed: corrupt header";
        return false;
    }

    scenario_ = wrapped_scenario(scenario);
    vm_mode_ = static_cast<VmMode>(wrap_index(vm_mode, 2));

    tiles_.assign(static_cast<std::size_t>(width_ * height_), TileType::Empty);
    pheromones_.assign(static_cast<std::size_t>(width_ * height_), 0.0F);
    creature_grid_.assign(static_cast<std::size_t>(width_ * height_), -1);

    for (auto& tile : tiles_) {
        int raw_tile = 0;
        in >> raw_tile;
        tile = static_cast<TileType>(std::clamp(raw_tile, 0, static_cast<int>(TileType::Hazard)));
    }

    std::size_t creature_count = 0;
    in >> creature_count;
    creatures_.clear();
    creatures_.reserve(config::max_creatures);

    for (std::size_t i = 0; i < creature_count && i < static_cast<std::size_t>(config::max_creatures); ++i) {
        Creature creature;
        int direction = 0;
        int r = 255;
        int g = 255;
        int b = 255;
        std::size_t genome_size = 0;

        in >> creature.id >> creature.parent_id >> creature.x >> creature.y >> direction >> creature.energy >> creature.age
            >> creature.instruction_pointer >> creature.children_produced >> creature.food_eaten;
        if (version >= 3) {
            in >> creature.cortisol;
        }
        in >> r >> g >> b >> genome_size;

        creature.direction = static_cast<Direction>(wrap_index(direction, 4));
        creature.color = Color{
            static_cast<unsigned char>(std::clamp(r, 0, 255)),
            static_cast<unsigned char>(std::clamp(g, 0, 255)),
            static_cast<unsigned char>(std::clamp(b, 0, 255)),
            255,
        };
        creature.genome.reserve(std::min<std::size_t>(genome_size, config::max_genome_length));

        for (std::size_t gene = 0; gene < genome_size; ++gene) {
            int raw_opcode = 0;
            int arg = 0;
            in >> raw_opcode >> arg;
            if (gene < static_cast<std::size_t>(config::max_genome_length)) {
                creature.genome.push_back({wrapped_opcode(raw_opcode), arg});
            }
        }

        if (!in) {
            message = "Load failed: corrupt creature data";
            reset();
            return false;
        }

        creature.alive = in_bounds(creature.x, creature.y);
        creatures_.push_back(std::move(creature));
    }

    selected_creature_id_.reset();
    stats_ = {};
    stats_.tick = tick;
    stats_.births = births;
    stats_.deaths = deaths;
    stats_.reproduction_attempts = reproduction_attempts;
    stats_.reproduction_failures = reproduction_failures;
    rebuild_creature_grid();
    update_stats();

    message = "Loaded " + path.string();
    return true;
}

void Simulation::reroll_all_genomes()
{
    for (auto& creature : creatures_) {
        do {
            creature.genome = random_genome();
        } while (!has_reproduce(creature.genome));
        creature.instruction_pointer = 0;
    }
}

void Simulation::crispr_cycle_opcode(int instruction_index, int direction)
{
    Creature* creature = selected_creature_mutable();
    if (creature == nullptr || creature->genome.empty()) {
        return;
    }

    const int gene = wrap_index(instruction_index, static_cast<int>(creature->genome.size()));
    auto& instruction = creature->genome[static_cast<std::size_t>(gene)];
    instruction.op = wrapped_opcode(static_cast<int>(instruction.op) + direction);
}

void Simulation::crispr_adjust_argument(int instruction_index, int delta)
{
    Creature* creature = selected_creature_mutable();
    if (creature == nullptr || creature->genome.empty()) {
        return;
    }

    const int gene = wrap_index(instruction_index, static_cast<int>(creature->genome.size()));
    auto& instruction = creature->genome[static_cast<std::size_t>(gene)];
    instruction.arg = std::clamp(instruction.arg + delta, -config::max_genome_length, config::max_genome_length);
}

void Simulation::crispr_insert_random(int instruction_index)
{
    Creature* creature = selected_creature_mutable();
    if (creature == nullptr || static_cast<int>(creature->genome.size()) >= config::max_genome_length) {
        return;
    }

    const int gene = creature->genome.empty() ? 0 : wrap_index(instruction_index + 1, static_cast<int>(creature->genome.size() + 1));
    creature->genome.insert(creature->genome.begin() + gene, random_instruction());
}

void Simulation::crispr_delete(int instruction_index)
{
    Creature* creature = selected_creature_mutable();
    if (creature == nullptr || static_cast<int>(creature->genome.size()) <= config::min_genome_length) {
        return;
    }

    const int gene = wrap_index(instruction_index, static_cast<int>(creature->genome.size()));
    if (creature->genome[static_cast<std::size_t>(gene)].op == OpCode::Reproduce
        && std::count_if(creature->genome.begin(), creature->genome.end(), [](const Instruction& instruction) {
               return instruction.op == OpCode::Reproduce;
           }) == 1) {
        return;
    }

    creature->genome.erase(creature->genome.begin() + gene);
    creature->instruction_pointer = wrap_index(creature->instruction_pointer, static_cast<int>(creature->genome.size()));
}

void Simulation::place_border_walls()
{
    for (int x = 0; x < width_; ++x) {
        tiles_[index(x, 0, width_)] = TileType::Wall;
        tiles_[index(x, height_ - 1, width_)] = TileType::Wall;
    }

    for (int y = 0; y < height_; ++y) {
        tiles_[index(0, y, width_)] = TileType::Wall;
        tiles_[index(width_ - 1, y, width_)] = TileType::Wall;
    }
}

void Simulation::place_scenario_features()
{
    auto scatter = [&](TileType type, int count) {
        int placed = 0;
        int attempts = 0;
        while (placed < count && attempts < count * 25) {
            ++attempts;
            const int x = rng_.range(2, width_ - 3);
            const int y = rng_.range(2, height_ - 3);
            const int tile_index = index(x, y, width_);
            if (tiles_[tile_index] == TileType::Empty) {
                tiles_[tile_index] = type;
                ++placed;
            }
        }
    };

    switch (scenario_) {
    case Scenario::Balanced:
        scatter(TileType::Wall, (width_ * height_) / 120);
        scatter(TileType::Hazard, (width_ * height_) / 180);
        break;
    case Scenario::Maze:
        for (int x = 12; x < width_ - 12; x += 16) {
            for (int y = 4; y < height_ - 4; ++y) {
                if (y % 24 > 5) {
                    tiles_[index(x, y, width_)] = TileType::Wall;
                }
            }
        }
        scatter(TileType::Hazard, (width_ * height_) / 240);
        break;
    case Scenario::Minefield:
        scatter(TileType::Hazard, (width_ * height_) / 45);
        scatter(TileType::Wall, (width_ * height_) / 260);
        break;
    case Scenario::ScarceFood:
        scatter(TileType::Wall, (width_ * height_) / 90);
        scatter(TileType::Hazard, (width_ * height_) / 120);
        break;
    case Scenario::Garden:
        scatter(TileType::Wall, (width_ * height_) / 260);
        scatter(TileType::Hazard, (width_ * height_) / 500);
        break;
    }
}

void Simulation::populate_initial_food()
{
    int placed = 0;
    int attempts = 0;
    int target_food = config::initial_food;
    switch (scenario_) {
    case Scenario::Balanced:
    case Scenario::Maze:
        break;
    case Scenario::Minefield:
    case Scenario::ScarceFood:
        target_food /= 2;
        break;
    case Scenario::Garden:
        target_food *= 2;
        break;
    }

    const int max_attempts = target_food * 30;

    while (placed < target_food && attempts < max_attempts) {
        ++attempts;
        const int x = rng_.range(1, width_ - 2);
        const int y = rng_.range(1, height_ - 2);
        const int tile_index = index(x, y, width_);

        if (tiles_[tile_index] == TileType::Empty) {
            tiles_[tile_index] = TileType::Food;
            ++placed;
        }
    }
}

void Simulation::spawn_food()
{
    const int attempts = food_spawn_attempts();
    for (int i = 0; i < attempts; ++i) {
        const int x = rng_.range(1, width_ - 2);
        const int y = rng_.range(1, height_ - 2);
        const int tile_index = index(x, y, width_);

        if (tiles_[tile_index] == TileType::Empty && creature_grid_[tile_index] == -1) {
            tiles_[tile_index] = TileType::Food;
        }
    }
}

void Simulation::spawn_initial_creatures()
{
    for (int i = 0; i < config::initial_creatures; ++i) {
        Creature creature;
        creature.id = next_creature_id_++;

        do {
            creature.x = rng_.range(1, width_ - 2);
            creature.y = rng_.range(1, height_ - 2);
        } while (!is_empty_for_creature(creature.x, creature.y));

        creature.direction = static_cast<Direction>(rng_.range(0, 3));
        creature.energy = config::start_energy;
        creature.color = rng_.color();
        creature.genome = rng_.chance(0.5F) ? (vm_mode_ == VmMode::Linear ? starter_genome() : event_starter_genome()) : random_genome();
        creatures_.push_back(std::move(creature));
        rebuild_creature_grid();
    }
}

void Simulation::rebuild_creature_grid()
{
    std::fill(creature_grid_.begin(), creature_grid_.end(), -1);

    for (std::size_t i = 0; i < creatures_.size(); ++i) {
        const auto& creature = creatures_[i];
        if (creature.alive && in_bounds(creature.x, creature.y)) {
            creature_grid_[index(creature.x, creature.y, width_)] = static_cast<int>(i);
        }
    }
}

void Simulation::update_creature(Creature& creature, int creature_index)
{
    ++creature.age;
    creature.energy -= config::metabolism_cost;
    creature.cortisol = std::max(0, creature.cortisol - config::cortisol_decay_per_tick);

    if (creature.genome.empty()) {
        creature.energy -= config::wait_cost;
    } else {
        if (vm_mode_ == VmMode::Linear) {
            update_linear_creature(creature, creature_index);
        } else {
            update_event_creature(creature, creature_index);
        }
    }

    if (creature.energy <= 0 || creature.age >= config::max_age) {
        creature.alive = false;
        ++stats_.deaths;
    }
}

void Simulation::update_linear_creature(Creature& creature, int creature_index)
{
    bool acted = false;
    for (int i = 0; i < config::max_instructions_per_tick && !acted; ++i) {
        const int genome_size = static_cast<int>(creature.genome.size());
        creature.instruction_pointer = wrap_index(creature.instruction_pointer, genome_size);
        const int current_ip = creature.instruction_pointer;
        const Instruction instruction = creature.genome[static_cast<std::size_t>(creature.instruction_pointer)];
        bool jumped = false;
        acted = run_instruction(creature, creature_index, instruction, current_ip, genome_size, jumped);

        if (!jumped) {
            ++creature.instruction_pointer;
        }
    }
}

void Simulation::update_event_creature(Creature& creature, int creature_index)
{
    sense(creature, creature.direction);
    if (creature.last_seen == TileType::Hazard || creature.last_seen == TileType::Wall || creature.last_saw_creature) {
        creature.cortisol = std::min(100, creature.cortisol + config::cortisol_danger_spike);
    }

    auto run_handler = [&](OpCode handler) {
        const auto start = std::find_if(creature.genome.begin(), creature.genome.end(), [handler](const Instruction& instruction) {
            return instruction.op == handler;
        });
        if (start == creature.genome.end()) {
            return false;
        }

        int ip = static_cast<int>(std::distance(creature.genome.begin(), start)) + 1;
        bool acted = false;
        for (int i = 0; i < config::max_instructions_per_tick && !acted; ++i) {
            const int genome_size = static_cast<int>(creature.genome.size());
            ip = wrap_index(ip, genome_size);
            creature.instruction_pointer = ip;

            const Instruction instruction = creature.genome[static_cast<std::size_t>(ip)];
            if (is_handler(instruction.op)) {
                break;
            }

            bool jumped = false;
            acted = run_instruction(creature, creature_index, instruction, ip, genome_size, jumped);
            ip = jumped ? creature.instruction_pointer : ip + 1;
        }
        return acted;
    };

    bool acted = run_handler(OpCode::HandlerIdle);
    if (!acted && (creature.last_seen == TileType::Hazard || creature.last_seen == TileType::Wall)) {
        acted = run_handler(OpCode::HandlerDanger);
    }
    if (!acted && creature.last_saw_creature) {
        acted = run_handler(OpCode::HandlerCreature);
    }
    if (!acted && creature.last_seen == TileType::Food) {
        acted = run_handler(OpCode::HandlerFood);
    }
    if (!acted) {
        creature.energy -= config::wait_cost;
    }
}

bool Simulation::run_instruction(Creature& creature, int creature_index, const Instruction& instruction, int current_ip, int genome_size, bool& jumped)
{
    auto branch_to = [&](int offset) {
        const int safe_offset = offset == 0 ? 1 : offset;
        creature.instruction_pointer = wrap_index(current_ip + safe_offset, genome_size);
        jumped = true;
    };

    switch (instruction.op) {
    case OpCode::MoveForward:
        move_forward(creature, creature_index);
        return true;
    case OpCode::TurnLeft:
        creature.direction = turn_left(creature.direction);
        creature.energy -= config::turn_cost;
        return false;
    case OpCode::TurnRight:
        creature.direction = turn_right(creature.direction);
        creature.energy -= config::turn_cost;
        return false;
    case OpCode::TurnRandom:
        creature.direction = static_cast<Direction>(rng_.range(0, 3));
        creature.energy -= config::turn_cost;
        return false;
    case OpCode::LookForward:
        sense(creature, creature.direction);
        creature.energy -= config::look_cost;
        return false;
    case OpCode::LookLeft:
        sense(creature, relative_direction(creature.direction, -1));
        creature.energy -= config::look_cost;
        return false;
    case OpCode::LookRight:
        sense(creature, relative_direction(creature.direction, 1));
        creature.energy -= config::look_cost;
        return false;
    case OpCode::IfFood:
        if (creature.last_seen == TileType::Food) {
            branch_to(instruction.arg);
        }
        return false;
    case OpCode::IfEmpty:
        if (creature.last_seen == TileType::Empty && !creature.last_saw_creature) {
            branch_to(instruction.arg);
        }
        return false;
    case OpCode::IfWall:
        if (creature.last_seen == TileType::Wall) {
            branch_to(instruction.arg);
        }
        return false;
    case OpCode::IfHazard:
        if (creature.last_seen == TileType::Hazard) {
            branch_to(instruction.arg);
        }
        return false;
    case OpCode::IfCreature:
        if (creature.last_saw_creature) {
            branch_to(instruction.arg);
        }
        return false;
    case OpCode::IfEnergyLow:
        if (creature.energy <= config::low_energy_threshold) {
            branch_to(instruction.arg);
        }
        return false;
    case OpCode::IfCortisolHigh:
        if (creature.cortisol >= config::high_cortisol_threshold) {
            branch_to(instruction.arg);
        }
        return false;
    case OpCode::SpikeCortisol:
        creature.cortisol = std::min(100, creature.cortisol + std::max(1, std::abs(instruction.arg)));
        return false;
    case OpCode::LowerCortisol:
        creature.cortisol = std::max(0, creature.cortisol - std::max(1, std::abs(instruction.arg)));
        return false;
    case OpCode::Jump:
        branch_to(instruction.arg);
        return false;
    case OpCode::Eat:
        eat(creature);
        return true;
    case OpCode::Wait:
        creature.energy -= config::wait_cost;
        return true;
    case OpCode::Reproduce:
        return reproduce(creature);
    case OpCode::Nop:
    case OpCode::HandlerIdle:
    case OpCode::HandlerDanger:
    case OpCode::HandlerFood:
    case OpCode::HandlerCreature:
        return false;
    }

    return false;
}

void Simulation::sense(Creature& creature, Direction direction)
{
    int x = creature.x;
    int y = creature.y;
    step_forward(x, y, direction);

    if (!in_bounds(x, y)) {
        creature.last_seen = TileType::Wall;
        creature.last_saw_creature = false;
        return;
    }

    const int tile_index = index(x, y, width_);
    creature.last_seen = tiles_[tile_index];
    creature.last_saw_creature = creature_grid_[tile_index] != -1;
}

void Simulation::move_forward(Creature& creature, int creature_index)
{
    int target_x = creature.x;
    int target_y = creature.y;
    step_forward(target_x, target_y, creature.direction);

    creature.energy -= config::move_cost;

    if (!can_move_to(target_x, target_y)) {
        return;
    }

    creature_grid_[index(creature.x, creature.y, width_)] = -1;
    creature.x = target_x;
    creature.y = target_y;
    creature_grid_[index(creature.x, creature.y, width_)] = creature_index;

    if (tiles_[index(creature.x, creature.y, width_)] == TileType::Hazard) {
        creature.energy -= config::hazard_damage;
    }
}

void Simulation::eat(Creature& creature)
{
    creature.energy -= config::eat_cost;

    const int tile_index = index(creature.x, creature.y, width_);
    if (tiles_[tile_index] == TileType::Food) {
        tiles_[tile_index] = TileType::Empty;
        creature.energy = std::min(config::max_energy, creature.energy + config::food_energy);
        ++creature.food_eaten;
        return;
    }

    int target_x = creature.x;
    int target_y = creature.y;
    step_forward(target_x, target_y, creature.direction);
    if (!in_bounds(target_x, target_y)) {
        return;
    }

    const int target_index = index(target_x, target_y, width_);
    if (tiles_[target_index] == TileType::Food) {
        tiles_[target_index] = TileType::Empty;
        creature.energy = std::min(config::max_energy, creature.energy + config::food_energy);
        ++creature.food_eaten;
    }
}

bool Simulation::reproduce(Creature& creature)
{
    ++stats_.reproduction_attempts;

    if (creatures_.size() >= config::max_creatures) {
        creature.energy -= config::failed_reproduction_cost;
        ++stats_.reproduction_failures;
        return false;
    }

    if (creature.energy < config::reproduction_threshold) {
        creature.energy -= config::failed_reproduction_cost;
        ++stats_.reproduction_failures;
        return false;
    }

    if (vm_mode_ == VmMode::Event && creature.cortisol >= config::high_cortisol_threshold) {
        creature.energy -= config::failed_reproduction_cost;
        ++stats_.reproduction_failures;
        return false;
    }

    std::array<std::pair<int, int>, 4> neighbors{{
        {creature.x, creature.y - 1},
        {creature.x + 1, creature.y},
        {creature.x, creature.y + 1},
        {creature.x - 1, creature.y},
    }};

    for (int i = static_cast<int>(neighbors.size()) - 1; i > 0; --i) {
        std::swap(neighbors[static_cast<std::size_t>(i)], neighbors[static_cast<std::size_t>(rng_.range(0, i))]);
    }

    const auto empty_neighbor = std::find_if(neighbors.begin(), neighbors.end(), [this](const auto& position) {
        return is_empty_for_creature(position.first, position.second);
    });

    if (empty_neighbor == neighbors.end()) {
        creature.energy -= config::failed_reproduction_cost;
        ++stats_.reproduction_failures;
        return false;
    }

    creature.energy -= config::reproduction_cost;

    Creature child;
    child.id = next_creature_id_++;
    child.parent_id = creature.id;
    child.x = empty_neighbor->first;
    child.y = empty_neighbor->second;
    child.direction = static_cast<Direction>(rng_.range(0, 3));
    child.energy = config::child_energy;
    child.color = creature.color;
    child.genome = creature.genome;
    mutate_genome(child.genome);
    ensure_reproductive_genome(child.genome);

    ++creature.children_produced;
    ++stats_.births;
    creatures_.push_back(std::move(child));
    creature_grid_[index(empty_neighbor->first, empty_neighbor->second, width_)] = static_cast<int>(creatures_.size() - 1);
    return true;
}

void Simulation::mutate_genome(std::vector<Instruction>& genome)
{
    if (genome.empty()) {
        genome.push_back(random_instruction());
    }

    for (auto& instruction : genome) {
        if (rng_.chance(config::opcode_mutation_rate)) {
            instruction = mutate_instruction_opcode(instruction);
        }

        if (rng_.chance(config::argument_mutation_rate)) {
            instruction.arg = rng_.range(-static_cast<int>(genome.size()), static_cast<int>(genome.size()));
        }
    }

    if (static_cast<int>(genome.size()) < config::max_genome_length && rng_.chance(config::insertion_mutation_rate)) {
        const auto insert_at = genome.begin() + rng_.range(0, static_cast<int>(genome.size()));
        genome.insert(insert_at, random_instruction());
    }

    if (static_cast<int>(genome.size()) > config::min_genome_length && rng_.chance(config::deletion_mutation_rate)) {
        const auto erase_at = genome.begin() + rng_.range(0, static_cast<int>(genome.size()) - 1);
        genome.erase(erase_at);
    }

    ensure_reproductive_genome(genome);
}

void Simulation::ensure_reproductive_genome(std::vector<Instruction>& genome)
{
    if (genome.empty()) {
        genome.push_back({OpCode::Reproduce, 0});
        return;
    }

    if (!has_reproduce(genome)) {
        genome[static_cast<std::size_t>(rng_.range(0, static_cast<int>(genome.size()) - 1))] = {OpCode::Reproduce, 0};
    }

    if (vm_mode_ == VmMode::Event && !has_handler(genome, OpCode::HandlerIdle)) {
        genome[static_cast<std::size_t>(rng_.range(0, static_cast<int>(genome.size()) - 1))] = {OpCode::HandlerIdle, 0};
    }
}

void Simulation::compact_dead()
{
    const auto old_size = creatures_.size();
    creatures_.erase(
        std::remove_if(creatures_.begin(), creatures_.end(), [](const Creature& creature) {
            return !creature.alive;
        }),
        creatures_.end());

    if (old_size != creatures_.size() && selected_creature_id_ && selected_creature() == nullptr) {
        selected_creature_id_.reset();
    }
}

void Simulation::update_stats()
{
    stats_.population = static_cast<int>(creatures_.size());
    stats_.food_count = static_cast<int>(std::count(tiles_.begin(), tiles_.end(), TileType::Food));

    if (creatures_.empty()) {
        stats_.average_energy = 0.0F;
        stats_.average_genome_length = 0.0F;
        return;
    }

    const int total_energy = std::accumulate(creatures_.begin(), creatures_.end(), 0, [](int sum, const Creature& creature) {
        return sum + creature.energy;
    });
    const int total_genome_length = std::accumulate(creatures_.begin(), creatures_.end(), 0, [](int sum, const Creature& creature) {
        return sum + static_cast<int>(creature.genome.size());
    });

    stats_.average_energy = static_cast<float>(total_energy) / static_cast<float>(creatures_.size());
    stats_.average_genome_length = static_cast<float>(total_genome_length) / static_cast<float>(creatures_.size());
}

std::vector<Instruction> Simulation::random_genome()
{
    const int genome_length = rng_.range(7, 16);
    std::vector<Instruction> genome;
    genome.reserve(static_cast<std::size_t>(genome_length));

    if (vm_mode_ == VmMode::Event) {
        genome = event_starter_genome();
        while (static_cast<int>(genome.size()) < genome_length) {
            genome.push_back(random_instruction());
        }
        mutate_genome(genome);
        return genome;
    }

    for (int i = 0; i < genome_length - 2; ++i) {
        genome.push_back(random_instruction());
    }

    genome.push_back({OpCode::Reproduce, 0});
    genome.push_back({OpCode::Jump, -genome_length + 1});
    ensure_reproductive_genome(genome);

    return genome;
}

Instruction Simulation::random_instruction()
{
    const std::array weighted_linear_opcodes{
        OpCode::LookForward,
        OpCode::LookForward,
        OpCode::LookForward,
        OpCode::LookLeft,
        OpCode::LookLeft,
        OpCode::LookRight,
        OpCode::LookRight,
        OpCode::IfFood,
        OpCode::IfFood,
        OpCode::IfEmpty,
        OpCode::IfEmpty,
        OpCode::IfWall,
        OpCode::IfHazard,
        OpCode::IfHazard,
        OpCode::IfCreature,
        OpCode::IfEnergyLow,
        OpCode::MoveForward,
        OpCode::MoveForward,
        OpCode::TurnLeft,
        OpCode::TurnRight,
        OpCode::TurnRandom,
        OpCode::Eat,
        OpCode::Jump,
    };

    const std::array weighted_event_opcodes{
        OpCode::HandlerIdle,
        OpCode::HandlerIdle,
        OpCode::HandlerDanger,
        OpCode::HandlerFood,
        OpCode::HandlerCreature,
        OpCode::LookForward,
        OpCode::LookForward,
        OpCode::LookLeft,
        OpCode::LookRight,
        OpCode::IfFood,
        OpCode::IfHazard,
        OpCode::IfCreature,
        OpCode::IfEnergyLow,
        OpCode::IfCortisolHigh,
        OpCode::IfCortisolHigh,
        OpCode::MoveForward,
        OpCode::MoveForward,
        OpCode::TurnLeft,
        OpCode::TurnRight,
        OpCode::TurnRandom,
        OpCode::Eat,
        OpCode::LowerCortisol,
        OpCode::LowerCortisol,
        OpCode::SpikeCortisol,
        OpCode::Reproduce,
        OpCode::Jump,
    };

    const OpCode op = vm_mode_ == VmMode::Linear
        ? weighted_linear_opcodes[static_cast<std::size_t>(rng_.range(0, static_cast<int>(weighted_linear_opcodes.size()) - 1))]
        : weighted_event_opcodes[static_cast<std::size_t>(rng_.range(0, static_cast<int>(weighted_event_opcodes.size()) - 1))];

    return Instruction{op, rng_.range(-8, 8)};
}

Instruction Simulation::mutate_instruction_opcode(Instruction instruction)
{
    auto choose_from = [this](const auto& opcodes) {
        return opcodes[static_cast<std::size_t>(rng_.range(0, static_cast<int>(opcodes.size()) - 1))];
    };

    if (rng_.chance(0.8F)) {
        switch (instruction.op) {
        case OpCode::MoveForward:
        case OpCode::TurnLeft:
        case OpCode::TurnRight:
        case OpCode::TurnRandom:
        case OpCode::Wait:
            instruction.op = choose_from(movement_opcodes);
            return instruction;
        case OpCode::LookForward:
        case OpCode::LookLeft:
        case OpCode::LookRight:
            instruction.op = choose_from(sense_opcodes);
            return instruction;
        case OpCode::IfFood:
        case OpCode::IfEmpty:
        case OpCode::IfWall:
        case OpCode::IfHazard:
        case OpCode::IfCreature:
        case OpCode::IfEnergyLow:
        case OpCode::IfCortisolHigh:
        case OpCode::Jump:
            instruction.op = choose_from(branch_opcodes);
            return instruction;
        case OpCode::Eat:
        case OpCode::Reproduce:
            instruction.op = choose_from(action_opcodes);
            return instruction;
        case OpCode::SpikeCortisol:
        case OpCode::LowerCortisol:
            instruction.op = choose_from(hormone_opcodes);
            return instruction;
        case OpCode::HandlerIdle:
        case OpCode::HandlerDanger:
        case OpCode::HandlerFood:
        case OpCode::HandlerCreature:
            instruction.op = choose_from(handler_opcodes);
            return instruction;
        case OpCode::Nop:
            break;
        }
    }

    instruction.op = random_instruction().op;
    return instruction;
}

Creature* Simulation::selected_creature_mutable() noexcept
{
    if (!selected_creature_id_) {
        return nullptr;
    }

    const auto it = std::find_if(creatures_.begin(), creatures_.end(), [id = *selected_creature_id_](const Creature& creature) {
        return creature.id == id;
    });

    return it == creatures_.end() ? nullptr : &*it;
}

int Simulation::food_spawn_attempts() const noexcept
{
    const int base = std::max(1, (width_ * height_) / 2000);
    switch (scenario_) {
    case Scenario::Balanced:
    case Scenario::Maze:
        return base;
    case Scenario::Minefield:
        return std::max(1, base / 2);
    case Scenario::ScarceFood:
        return std::max(1, base / 3);
    case Scenario::Garden:
        return base * 3;
    }

    return base;
}

bool Simulation::can_move_to(int x, int y) const noexcept
{
    if (!in_bounds(x, y)) {
        return false;
    }

    const int tile_index = index(x, y, width_);
    return tiles_[tile_index] != TileType::Wall && creature_grid_[tile_index] == -1;
}

bool Simulation::in_bounds(int x, int y) const noexcept
{
    return x >= 0 && y >= 0 && x < width_ && y < height_;
}

bool Simulation::is_empty_for_creature(int x, int y) const noexcept
{
    if (!in_bounds(x, y)) {
        return false;
    }

    const int tile_index = index(x, y, width_);
    return tiles_[tile_index] == TileType::Empty && creature_grid_[tile_index] == -1;
}

} // namespace evo
