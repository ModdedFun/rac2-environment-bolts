// SPDX-License-Identifier: GPL-3.0-or-later
// Scenery gets a smaller share of the streak than enemies get.

#include "openrac/games/rac2.hpp"
#include "openrac/mod.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <type_traits>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace {

constexpr openrac::gaddr kCycleOffset = 0x12u;
constexpr openrac::gaddr kReserveOffset = 0x1Cu;
constexpr openrac::gaddr kStreakOffset = 0x3Au;
constexpr int kUncountedBurst = 0x20;
constexpr std::array<std::int32_t, 7> kDenominations = {1000, 500, 100, 50, 20, 5, 1};
constexpr std::array<float, 4> kRunScale = {2.25f, 3.75f, 6.0f, 9.0f};

enum class BoltScaling { Off, Normal, Generous };
using Pickup = std::remove_pointer_t<openrac::rac2::Bolt_SpawnPickup::fn>;
using Burst = std::remove_pointer_t<openrac::rac2::Bolt_SpawnPickups::fn>;

double scale_for(int cycle, BoltScaling setting) {
    if (cycle <= 0) {
        return 1.0;
    }
    // The stock burst doubles in Challenge Mode. NG++ adds its run scale from cycle 2.
    if (setting == BoltScaling::Off || cycle == 1) {
        return 2.0;
    }
    const double normal = kRunScale[cycle < 5 ? cycle - 2 : 3];
    return normal * (setting == BoltScaling::Generous ? 3.0 : 2.0);
}

BoltScaling ngpp_bolt_setting(openrac::Mod& mod);

double streak_scale(int streak) {
    return std::sqrt(std::max(1, streak));
}

int current_streak(openrac::Memory memory, openrac::gaddr progress) {
#if defined(_WIN32)
    if (const auto module = GetModuleHandleW(L"rac2_challenge_bolt_streak.dll")) {
        using ReadStreak = int (*)();
        const auto read = reinterpret_cast<ReadStreak>(
            GetProcAddress(module, "rac2_challenge_bolt_streak_multiplier_v1"));
        if (read) {
            const int value = read();
            if (value > 0) return value;
        }
    }
#endif
    return memory.read<std::uint8_t>(progress + kStreakOffset);
}

bool scenery_burst(openrac::Memory memory, openrac::gaddr source,
                   int low, int high, int flags, int surface, int maximum) {
    // part_spawn_scaled_bolts uses these arguments. SetDeathBits sets bit 8 and has a budget.
    if (source == 0 || low <= 0 || low != high || (flags != 1 && flags != 3)
        || surface != -1 || maximum != 0) return false;
    const auto id = memory.read<std::uint16_t>(source + 0xAAu);
    if ((id >= 0x1F4 && id <= 0x21C) || id == 0x94C) return false;
    const auto klass = memory.read<openrac::gaddr>(source + 0x24u);
    return klass && memory.read<std::int16_t>(klass + 0x46u) != 5;
}

int scenery_request(int amount, double scale) {
    // The game's uncapped bursts emit one moby per 1,000 bolts.
    const int limit = std::max(amount, 12'000);
    return static_cast<int>(std::lround(std::min(amount * scale, static_cast<double>(limit))));
}

class EnvironmentBolts {
public:
    EnvironmentBolts(openrac::Mod& mod, openrac::gaddr progress) : mod_(mod), progress_(progress) {}

    void spawn_burst(openrac::Original<Burst> original, openrac::gaddr source, int low,
                     int high, int flags, int surface, int maximum, float height) {
        const auto memory = mod_.memory();
        const auto progress = mod_.relocate(progress_);
        if (memory.read<std::int16_t>(progress + kCycleOffset) > 0
            && scenery_burst(memory, source, low, high, flags, surface, maximum)) {
            const int boosted = scenery_request(low, streak_scale(current_streak(memory, progress)));
            if (boosted > low) {
                // The stock uncounted mode exempts the boosted burst from the level's
                // earnings adjustment and keeps the extra bolts out of its score.
                low = high = boosted;
                flags |= kUncountedBurst;
            }
        }
        original(source, low, high, flags, surface, maximum, height);
    }

    std::uint32_t spawn_pickup(
        openrac::Original<Pickup> original,
        std::uint32_t source,
        std::uint32_t position,
        std::uint32_t velocity,
        std::uint32_t flags,
        std::int32_t value,
        std::int32_t counted
    ) {
        const auto first = original(source, position, velocity, flags, value, counted);
        // The two level calls pass zero flags. Stock bursts require nonzero flags and NG++
        // preserves those flags on its replacement coins regardless of load order.
        if (flags || counted || !((value == 5 && mod_.loaded_level() == 2)
                                  || (value == 100 && mod_.loaded_level() == 3))) {
            return first;
        }

        const auto memory = mod_.memory();
        const auto progress = mod_.relocate(progress_);
        const int cycle = memory.read<std::int16_t>(progress + kCycleOffset);
        if (cycle <= 0) return first;
        if (!setting_) setting_ = ngpp_bolt_setting(mod_);
        const auto target = static_cast<std::int32_t>(std::lround(
            value * scale_for(cycle, *setting_) * streak_scale(current_streak(memory, progress))));
        std::int32_t extra = target - value;
        const auto reserve = progress + kReserveOffset;
        // Large streaks can exceed the pickup pool. Credit excess as NG++ does for full pools.
        int spawned = 1;
        for (const std::int32_t denomination : kDenominations) {
            while (extra >= denomination) {
                if (spawned == 16) {
                    mod_.bolts(extra);
                    return first;
                }
                const auto before = memory.read<std::int32_t>(reserve);
                if (!original(source, position, velocity, flags, denomination, counted)
                    && memory.read<std::int32_t>(reserve) == before) {
                    // Stock lost the coin to the full pool. A distant coin already went to reserve.
                    mod_.bolts(denomination);
                }
                extra -= denomination;
                ++spawned;
            }
        }
        return first;
    }

private:
    openrac::Mod& mod_;
    openrac::gaddr progress_;
    std::optional<BoltScaling> setting_;
};

BoltScaling ngpp_bolt_setting(openrac::Mod& mod) {
    for (const auto& entry : mod.mods()) {
        if (entry.id != "ng-plus-plus") {
            continue;
        }
        for (const auto& setting : mod.mod_settings(entry.index)) {
            if (setting.key != "bolt_scaling") continue;
            if (setting.value == "off") return BoltScaling::Off;
            if (setting.value == "generous") return BoltScaling::Generous;
            return BoltScaling::Normal;
        }
        return BoltScaling::Normal;
    }
    return BoltScaling::Off;
}

void load(openrac::Mod& mod) {
    const auto version = mod.version();
    openrac::gaddr progress = 0;
    if (mod.game() == "rac2") {
        if (version == "pal") progress = 0x001A7A80u;
        if (version == "ntsc") progress = 0x001A79F8u;
        if (version == "ntsc2") progress = 0x001A7A00u;
    }
    if (!progress) throw openrac::Error("Environment Bolts requires Going Commando PAL or NTSC-U");

    auto state = std::make_shared<EnvironmentBolts>(mod, progress);
    mod.hook<openrac::rac2::Bolt_SpawnPickups>(
        [state](auto original, auto... args) { state->spawn_burst(original, args...); }
    );
    mod.hook<openrac::rac2::Bolt_SpawnPickup>(
        [state](auto original, auto... args) { return state->spawn_pickup(original, args...); }
    );
}

}  // namespace

OPENRAC_MOD_CPP("rac2-environment-bolts", "0.3.0", load)
