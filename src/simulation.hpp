#pragma once

#include <optional>
#include <string>
#include <vector>

#include "random.hpp"
#include "types.hpp"

namespace evo {

struct SimulationOptions {
    bool paused = false;
    bool show_grid = false;
    bool show_stats = true;
    bool fast_forward = false;
    bool crispr_mode = false;
    bool autoreroll_on_extinction = false;
    bool finding_viable_universe = false;
    int ticks_per_frame = 1;
    int crispr_instruction = 0;
    int snapshot_slot = 1;
    int viability_epoch = 0;
    int warmup_ticks_remaining = 0;
    std::string status_message;
    std::optional<int> selected_creature_id;
};

class Simulation {
public:
    Simulation();

    void reset();
    void update();
    void select_at_pixel(int pixel_x, int pixel_y);
    void next_scenario();
    void toggle_vm_mode();
    [[nodiscard]] bool save_snapshot(const std::string& savefile, std::string& message) const;
    [[nodiscard]] bool load_snapshot(const std::string& savefile, std::string& message);
    void reroll_all_genomes();
    void crispr_cycle_opcode(int instruction_index, int direction);
    void crispr_adjust_argument(int instruction_index, int delta);
    void crispr_insert_random(int instruction_index);
    void crispr_delete(int instruction_index);

    [[nodiscard]] int width() const noexcept;
    [[nodiscard]] int height() const noexcept;
    [[nodiscard]] const std::vector<TileType>& tiles() const noexcept;
    [[nodiscard]] const std::vector<Creature>& creatures() const noexcept;
    [[nodiscard]] const SimulationStats& stats() const noexcept;
    [[nodiscard]] const Creature* selected_creature() const noexcept;
    [[nodiscard]] Scenario scenario() const noexcept;
    [[nodiscard]] VmMode vm_mode() const noexcept;

private:
    void place_border_walls();
    void place_scenario_features();
    void populate_initial_food();
    void spawn_food();
    void spawn_initial_creatures();
    void rebuild_creature_grid();
    void update_creature(Creature& creature, int creature_index);
    void update_linear_creature(Creature& creature, int creature_index);
    void update_event_creature(Creature& creature, int creature_index);
    bool run_instruction(Creature& creature, int creature_index, const Instruction& instruction, int current_ip, int genome_size, bool& jumped);
    void sense(Creature& creature, Direction direction);
    void move_forward(Creature& creature, int creature_index);
    void eat(Creature& creature);
    [[nodiscard]] bool reproduce(Creature& creature);
    void mutate_genome(std::vector<Instruction>& genome);
    void ensure_reproductive_genome(std::vector<Instruction>& genome);
    void compact_dead();
    void update_stats();

    [[nodiscard]] std::vector<Instruction> random_genome();
    [[nodiscard]] Instruction random_instruction();
    [[nodiscard]] Instruction mutate_instruction_opcode(Instruction instruction);
    [[nodiscard]] Creature* selected_creature_mutable() noexcept;
    [[nodiscard]] int food_spawn_attempts() const noexcept;
    [[nodiscard]] bool can_move_to(int x, int y) const noexcept;
    [[nodiscard]] bool in_bounds(int x, int y) const noexcept;
    [[nodiscard]] bool is_empty_for_creature(int x, int y) const noexcept;

    int width_ = 0;
    int height_ = 0;
    int next_creature_id_ = 1;
    Scenario scenario_ = Scenario::Balanced;
    VmMode vm_mode_ = VmMode::Linear;
    Random rng_;
    std::vector<TileType> tiles_;
    std::vector<float> pheromones_;
    std::vector<int> creature_grid_;
    std::vector<Creature> creatures_;
    SimulationStats stats_;
    std::optional<int> selected_creature_id_;
};

} // namespace evo
