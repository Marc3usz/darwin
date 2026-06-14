#pragma once

#include "simulation.hpp"

namespace evo {

class Renderer {
public:
    void draw(const Simulation& simulation, const SimulationOptions& options) const;

private:
    void draw_tiles(const Simulation& simulation) const;
    void draw_creatures(const Simulation& simulation) const;
    void draw_grid(const Simulation& simulation) const;
    void draw_panel(const Simulation& simulation, const SimulationOptions& options) const;
    void draw_viability_overlay(const SimulationOptions& options) const;
};

} // namespace evo
