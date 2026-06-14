#include "random.hpp"

#include <algorithm>

namespace evo {

Random::Random(std::uint32_t seed)
    : engine_{seed}
{
}

bool Random::chance(float probability)
{
    const auto clamped = std::clamp(probability, 0.0F, 1.0F);
    std::bernoulli_distribution distribution{clamped};
    return distribution(engine_);
}

int Random::range(int min, int max)
{
    if (min > max) {
        std::swap(min, max);
    }

    std::uniform_int_distribution distribution{min, max};
    return distribution(engine_);
}

float Random::range(float min, float max)
{
    if (min > max) {
        std::swap(min, max);
    }

    std::uniform_real_distribution distribution{min, max};
    return distribution(engine_);
}

Color Random::color()
{
    return Color{
        static_cast<unsigned char>(range(64, 255)),
        static_cast<unsigned char>(range(64, 255)),
        static_cast<unsigned char>(range(64, 255)),
        255,
    };
}

} // namespace evo
