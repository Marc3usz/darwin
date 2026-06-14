#include <algorithm>
#include <iostream>
#include <string>

#include <raylib.h>

#include "config.hpp"
#include "renderer.hpp"
#include "simulation.hpp"

namespace {

std::string snapshot_filename(int slot)
{
    return "slot_" + std::to_string(slot) + ".txt";
}

void start_viability_search(evo::Simulation& simulation, evo::SimulationOptions& options)
{
    ++options.viability_epoch;
    options.finding_viable_universe = true;
    options.warmup_ticks_remaining = evo::config::autoreroll_warmup_ticks;
    options.crispr_mode = false;
    options.crispr_instruction = 0;
    simulation.reset();
    options.status_message = "Finding viable universe (epoch " + std::to_string(options.viability_epoch) + ")";

    const auto& stats = simulation.stats();
    std::cout << "[autoreroll] starting epoch " << options.viability_epoch
              << " after reset: population=" << stats.population
              << " food=" << stats.food_count
              << " tick=" << stats.tick << '\n';

    if (stats.population == 0) {
        std::cout << "[autoreroll] WARNING: reset created zero creatures before warmup\n";
    }
}

void compute_viability_epoch(evo::Simulation& simulation, evo::SimulationOptions& options)
{
    options.warmup_ticks_remaining = evo::config::autoreroll_warmup_ticks;

    const auto& before = simulation.stats();
    std::cout << "[autoreroll] computing epoch " << options.viability_epoch
              << ": before warmup population=" << before.population
              << " food=" << before.food_count
              << " tick=" << before.tick << '\n';

    if (before.population == 0) {
        std::cout << "[autoreroll] ERROR: no creatures exist at warmup start\n";
    }

    for (int tick = 0; tick < evo::config::autoreroll_warmup_ticks; ++tick) {
        simulation.update();
    }

    options.warmup_ticks_remaining = 0;

    const auto& after = simulation.stats();
    std::cout << "[autoreroll] finished epoch " << options.viability_epoch
              << ": after " << evo::config::autoreroll_warmup_ticks
              << " ticks population=" << after.population
              << " food=" << after.food_count
              << " tick=" << after.tick
              << " births=" << after.births
              << " deaths=" << after.deaths
              << " reproduction_attempts=" << after.reproduction_attempts
              << " reproduction_failures=" << after.reproduction_failures << '\n';

    if (simulation.stats().population == 0) {
        std::cout << "[autoreroll] epoch " << options.viability_epoch << " rejected: extinction\n";
        start_viability_search(simulation, options);
    } else {
        options.finding_viable_universe = false;
        options.status_message = "Viable universe found (epoch " + std::to_string(options.viability_epoch) + ")";
        std::cout << "[autoreroll] epoch " << options.viability_epoch << " accepted\n";
    }
}

} // namespace

int main()
{
    InitWindow(evo::config::screen_width, evo::config::screen_height, "Opcode Evolution Simulator");
    SetTargetFPS(60);

    evo::Simulation simulation;
    evo::SimulationOptions options;
    evo::Renderer renderer;

    while (!WindowShouldClose()) {
        if (IsKeyPressed(KEY_SPACE)) {
            options.paused = !options.paused;
        }
        if (IsKeyPressed(KEY_R)) {
            simulation.reset();
            options.finding_viable_universe = false;
            options.warmup_ticks_remaining = 0;
            options.status_message = "Reset simulation";
        }
        if (IsKeyPressed(KEY_F)) {
            options.fast_forward = !options.fast_forward;
            options.ticks_per_frame = options.fast_forward ? 10 : 1;
        }
        if (IsKeyPressed(KEY_G)) {
            options.show_grid = !options.show_grid;
        }
        if (IsKeyPressed(KEY_S)) {
            options.show_stats = !options.show_stats;
        }
        for (int slot = 1; slot <= 9; ++slot) {
            if (IsKeyPressed(static_cast<KeyboardKey>(KEY_ZERO + slot))) {
                options.snapshot_slot = slot;
                options.status_message = "Selected " + snapshot_filename(slot);
            }
        }
        if (IsKeyPressed(KEY_C)) {
            options.crispr_mode = !options.crispr_mode;
            options.paused = options.crispr_mode || options.paused;
            options.status_message = options.crispr_mode ? "CRISPR enabled" : "CRISPR disabled";
        }
        if (IsKeyPressed(KEY_K)) {
            [[maybe_unused]] const bool saved = simulation.save_snapshot(snapshot_filename(options.snapshot_slot), options.status_message);
        }
        if (IsKeyPressed(KEY_L)) {
            [[maybe_unused]] const bool loaded = simulation.load_snapshot(snapshot_filename(options.snapshot_slot), options.status_message);
            options.crispr_instruction = 0;
        }
        if (IsKeyPressed(KEY_X)) {
            simulation.reroll_all_genomes();
            options.status_message = "Rerolled all genomes";
        }
        if (IsKeyPressed(KEY_V)) {
            simulation.next_scenario();
            options.crispr_instruction = 0;
            options.status_message = "Scenario: " + std::string{scenario_name(simulation.scenario())};
        }
        if (IsKeyPressed(KEY_M)) {
            simulation.toggle_vm_mode();
            options.crispr_instruction = 0;
            options.status_message = "VM mode: " + std::string{vm_mode_name(simulation.vm_mode())};
        }
        if (IsKeyPressed(KEY_A)) {
            if (options.finding_viable_universe) {
                options.autoreroll_on_extinction = false;
                options.finding_viable_universe = false;
                options.warmup_ticks_remaining = 0;
                options.status_message = "Autoreroll cancelled";
                std::cout << "[autoreroll] cancelled by user at epoch " << options.viability_epoch << '\n';
            } else {
                options.autoreroll_on_extinction = !options.autoreroll_on_extinction;
                options.status_message = options.autoreroll_on_extinction ? "Autoreroll enabled" : "Autoreroll disabled";
                std::cout << "[autoreroll] " << (options.autoreroll_on_extinction ? "enabled" : "disabled") << '\n';
            }
        }

        const evo::Creature* selected = simulation.selected_creature();
        if (options.crispr_mode && selected != nullptr) {
            const int genome_size = std::max(1, static_cast<int>(selected->genome.size()));
            if (IsKeyPressed(KEY_LEFT)) {
                options.crispr_instruction = (options.crispr_instruction + genome_size - 1) % genome_size;
            }
            if (IsKeyPressed(KEY_RIGHT)) {
                options.crispr_instruction = (options.crispr_instruction + 1) % genome_size;
            }
            if (IsKeyPressed(KEY_O)) {
                simulation.crispr_cycle_opcode(options.crispr_instruction, -1);
            }
            if (IsKeyPressed(KEY_P)) {
                simulation.crispr_cycle_opcode(options.crispr_instruction, 1);
            }
            if (IsKeyPressed(KEY_EQUAL)) {
                simulation.crispr_adjust_argument(options.crispr_instruction, 1);
            }
            if (IsKeyPressed(KEY_MINUS)) {
                simulation.crispr_adjust_argument(options.crispr_instruction, -1);
            }
            if (IsKeyPressed(KEY_I)) {
                simulation.crispr_insert_random(options.crispr_instruction);
            }
            if (IsKeyPressed(KEY_DELETE) || IsKeyPressed(KEY_BACKSPACE)) {
                simulation.crispr_delete(options.crispr_instruction);
                if (const evo::Creature* edited = simulation.selected_creature()) {
                    options.crispr_instruction = std::min(options.crispr_instruction, std::max(0, static_cast<int>(edited->genome.size()) - 1));
                }
            }
        }

        if (!options.crispr_mode && IsKeyPressed(KEY_UP)) {
            options.ticks_per_frame = std::min(options.ticks_per_frame + 1, 100);
        }
        if (!options.crispr_mode && IsKeyPressed(KEY_DOWN)) {
            options.ticks_per_frame = std::max(options.ticks_per_frame - 1, 1);
        }
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            const Vector2 mouse = GetMousePosition();
            simulation.select_at_pixel(static_cast<int>(mouse.x), static_cast<int>(mouse.y));
            options.crispr_instruction = 0;
        }

        if (options.finding_viable_universe) {
            compute_viability_epoch(simulation, options);
        }

        const bool step_once = options.paused && !options.crispr_mode && !options.finding_viable_universe && IsKeyPressed(KEY_RIGHT);
        if (!options.finding_viable_universe && (!options.paused || step_once)) {
            const int ticks = step_once ? 1 : options.ticks_per_frame;
            for (int i = 0; i < ticks; ++i) {
                simulation.update();
                if (options.autoreroll_on_extinction && simulation.stats().population == 0) {
                    start_viability_search(simulation, options);
                    break;
                }
            }
        }

        BeginDrawing();
        ClearBackground(Color{12, 12, 16, 255});
        renderer.draw(simulation, options);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
