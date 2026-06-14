#include "renderer.hpp"

#include <algorithm>
#include <string>

#include "config.hpp"

namespace evo {

void Renderer::draw(const Simulation& simulation, const SimulationOptions& options) const
{
    draw_tiles(simulation);
    draw_creatures(simulation);

    if (options.show_grid) {
        draw_grid(simulation);
    }

    if (options.show_stats) {
        draw_panel(simulation, options);
    }

    if (options.finding_viable_universe) {
        draw_viability_overlay(options);
    }
}

void Renderer::draw_tiles(const Simulation& simulation) const
{
    const auto& tiles = simulation.tiles();

    for (int y = 0; y < simulation.height(); ++y) {
        for (int x = 0; x < simulation.width(); ++x) {
            const TileType tile = tiles[index(x, y, simulation.width())];
            Color color = BLANK;

            switch (tile) {
            case TileType::Empty:
                continue;
            case TileType::Food:
                color = GREEN;
                break;
            case TileType::Wall:
                color = GRAY;
                break;
            case TileType::Hazard:
                color = ORANGE;
                break;
            }

            DrawRectangle(x * config::tile_size, y * config::tile_size, config::tile_size, config::tile_size, color);
        }
    }
}

void Renderer::draw_creatures(const Simulation& simulation) const
{
    for (const auto& creature : simulation.creatures()) {
        DrawRectangle(
            creature.x * config::tile_size,
            creature.y * config::tile_size,
            config::tile_size,
            config::tile_size,
            creature.color);
    }

    if (const Creature* selected = simulation.selected_creature()) {
        DrawRectangleLines(
            selected->x * config::tile_size,
            selected->y * config::tile_size,
            config::tile_size,
            config::tile_size,
            WHITE);
    }
}

void Renderer::draw_grid(const Simulation& simulation) const
{
    const Color grid_color{255, 255, 255, 32};
    const int width_pixels = simulation.width() * config::tile_size;
    const int height_pixels = simulation.height() * config::tile_size;

    for (int x = 0; x <= width_pixels; x += config::tile_size) {
        DrawLine(x, 0, x, height_pixels, grid_color);
    }

    for (int y = 0; y <= height_pixels; y += config::tile_size) {
        DrawLine(0, y, width_pixels, y, grid_color);
    }
}

void Renderer::draw_panel(const Simulation& simulation, const SimulationOptions& options) const
{
    const int panel_x = simulation.width() * config::tile_size;
    DrawRectangle(panel_x, 0, config::panel_width, config::screen_height, Color{24, 24, 28, 255});

    const auto& stats = simulation.stats();
    int y = 16;

    auto draw_text = [&](const std::string& text) {
        DrawText(text.c_str(), panel_x + 16, y, 18, RAYWHITE);
        y += 24;
    };

    draw_text("Opcode Evolution");
    y += 8;
    draw_text("Tick: " + std::to_string(stats.tick));
    draw_text("Population: " + std::to_string(stats.population));
    draw_text("Food: " + std::to_string(stats.food_count));
    draw_text("Births: " + std::to_string(stats.births));
    draw_text("Repro tries: " + std::to_string(stats.reproduction_attempts));
    draw_text("Scenario: " + std::string{scenario_name(simulation.scenario())});
    draw_text("VM: " + std::string{vm_mode_name(simulation.vm_mode())});
    draw_text("Avg energy: " + std::to_string(static_cast<int>(stats.average_energy)));
    draw_text("Avg genome: " + std::to_string(static_cast<int>(stats.average_genome_length)));
    draw_text(std::string{"Paused: "} + (options.paused ? "yes" : "no"));
    draw_text(std::string{"CRISPR: "} + (options.crispr_mode ? "on" : "off"));
    draw_text(std::string{"Autoreroll: "} + (options.autoreroll_on_extinction ? "on" : "off"));
    if (options.finding_viable_universe) {
        draw_text("Epoch: " + std::to_string(options.viability_epoch));
        draw_text("Warmup left: " + std::to_string(options.warmup_ticks_remaining));
    }
    draw_text("Savefile: slot_" + std::to_string(options.snapshot_slot) + ".txt");
    draw_text("Ticks/frame: " + std::to_string(options.ticks_per_frame));

    if (!options.status_message.empty()) {
        y += 8;
        DrawText(options.status_message.c_str(), panel_x + 16, y, 13, SKYBLUE);
        y += 24;
    }

    if (const Creature* creature = simulation.selected_creature()) {
        y += 16;
        draw_text("Selected #" + std::to_string(creature->id));
        draw_text("Parent: " + std::to_string(creature->parent_id));
        draw_text("Energy: " + std::to_string(creature->energy));
        draw_text("Age: " + std::to_string(creature->age));
        draw_text("Children: " + std::to_string(creature->children_produced));
        draw_text("Food eaten: " + std::to_string(creature->food_eaten));
        draw_text("Cortisol: " + std::to_string(creature->cortisol));
        draw_text("Genome: " + std::to_string(creature->genome.size()));
        draw_text("IP: " + std::to_string(creature->instruction_pointer));

        y += 8;
        const int visible_instructions = std::min(static_cast<int>(creature->genome.size()), 14);
        for (int i = 0; i < visible_instructions; ++i) {
            const Instruction& instruction = creature->genome[static_cast<std::size_t>(i)];
            const bool vm_current = i == creature->instruction_pointer;
            const bool crispr_current = options.crispr_mode && i == options.crispr_instruction;
            const std::string line = std::string{crispr_current ? "* " : (vm_current ? "> " : "  ")}
                + std::to_string(i) + ": "
                + std::string{opcode_name(instruction.op)} + " "
                + std::to_string(instruction.arg);
            DrawText(line.c_str(), panel_x + 16, y, 13, crispr_current ? PINK : (vm_current ? YELLOW : LIGHTGRAY));
            y += 17;
        }
    }

    y += 12;
    DrawText("1-9 savefile  K save  L load", panel_x + 16, y, 13, GRAY);
    y += 17;
    DrawText("X reroll  V scenario  M VM", panel_x + 16, y, 13, GRAY);
    y += 17;
    DrawText("A autoreroll  C CRISPR", panel_x + 16, y, 13, GRAY);
    y += 17;
    DrawText("O/P opcode  +/- arg", panel_x + 16, y, 13, GRAY);
    y += 17;
    DrawText("I insert  Del delete", panel_x + 16, y, 13, GRAY);
}

void Renderer::draw_viability_overlay(const SimulationOptions& options) const
{
    DrawRectangle(0, 0, config::screen_width, config::screen_height, Color{5, 8, 18, 210});

    const std::string title = "Finding viable universe (epoch " + std::to_string(options.viability_epoch) + ")";
    const std::string subtitle = "Computing " + std::to_string(config::autoreroll_warmup_ticks) + " warmup ticks in memory";

    const int title_size = 34;
    const int subtitle_size = 18;
    const int title_width = MeasureText(title.c_str(), title_size);
    const int subtitle_width = MeasureText(subtitle.c_str(), subtitle_size);
    const int center_x = config::screen_width / 2;
    const int center_y = config::screen_height / 2;

    DrawText(title.c_str(), center_x - title_width / 2, center_y - 70, title_size, RAYWHITE);
    DrawText(subtitle.c_str(), center_x - subtitle_width / 2, center_y - 24, subtitle_size, SKYBLUE);

    const int bar_width = 420;
    const int bar_height = 18;
    const int bar_x = center_x - bar_width / 2;
    const int bar_y = center_y + 24;
    DrawRectangle(bar_x, bar_y, bar_width, bar_height, Color{30, 38, 60, 255});
    DrawRectangle(bar_x, bar_y, bar_width, bar_height, Color{80, 210, 255, 255});
    DrawRectangleLines(bar_x, bar_y, bar_width, bar_height, RAYWHITE);
}

} // namespace evo
