#pragma once

#include <cstdint>
#include <random>

#include <raylib.h>

namespace evo {

class Random {
public:
    explicit Random(std::uint32_t seed = std::random_device{}());

    [[nodiscard]] bool chance(float probability);
    [[nodiscard]] int range(int min, int max);
    [[nodiscard]] float range(float min, float max);
    [[nodiscard]] Color color();

private:
    std::mt19937 engine_;
};

} // namespace evo
