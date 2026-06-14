#pragma once

namespace evo::config {

inline constexpr int world_width = 200;
inline constexpr int world_height = 120;
inline constexpr int tile_size = 5;
inline constexpr int panel_width = 280;

inline constexpr int screen_width = world_width * tile_size + panel_width;
inline constexpr int screen_height = 720;

inline constexpr int initial_creatures = 300;
inline constexpr int initial_food = 1200;
inline constexpr int max_creatures = 5000;

inline constexpr int start_energy = 80;
inline constexpr int max_energy = 200;
inline constexpr int reproduction_threshold = 115;
inline constexpr int reproduction_cost = 60;
inline constexpr int child_energy = 70;
inline constexpr int max_age = 3000;

inline constexpr int food_energy = 45;
inline constexpr int metabolism_cost = 1;
inline constexpr int move_cost = 2;
inline constexpr int turn_cost = 1;
inline constexpr int look_cost = 1;
inline constexpr int eat_cost = 1;
inline constexpr int wait_cost = 1;
inline constexpr int failed_reproduction_cost = 2;
inline constexpr int low_energy_threshold = 45;
inline constexpr int high_cortisol_threshold = 45;
inline constexpr int cortisol_danger_spike = 35;
inline constexpr int cortisol_decay_per_tick = 3;
inline constexpr int hazard_damage = 22;

inline constexpr int max_instructions_per_tick = 8;
inline constexpr int autoreroll_warmup_ticks = 3000;
inline constexpr int autoreroll_ticks_per_frame = 250;
inline constexpr int min_genome_length = 4;
inline constexpr int max_genome_length = 64;

inline constexpr int scenario_count = 5;

inline constexpr float opcode_mutation_rate = 0.02f;
inline constexpr float argument_mutation_rate = 0.05f;
inline constexpr float insertion_mutation_rate = 0.01f;
inline constexpr float deletion_mutation_rate = 0.01f;

} // namespace evo::config
