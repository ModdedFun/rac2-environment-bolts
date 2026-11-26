#include "../environment-bolts.cpp"

int main() {
    if (!(scale_for(0, BoltScaling::Normal) == 1.0
        && scale_for(1, BoltScaling::Normal) == 2.0
        && scale_for(4, BoltScaling::Off) == 2.0
        && scale_for(2, BoltScaling::Normal) == 4.5
        && std::lround(5 * scale_for(2, BoltScaling::Normal)) == 23
        && scale_for(3, BoltScaling::Normal) == 7.5
        && scale_for(4, BoltScaling::Normal) == 12.0
        && scale_for(5, BoltScaling::Normal) == 18.0
        && scale_for(19, BoltScaling::Generous) == 27.0
        && streak_scale(0) == 1.0 && streak_scale(4) == 2.0 && streak_scale(100) == 10.0
        && std::lround(100 * scale_for(2, BoltScaling::Normal) * streak_scale(12)) == 1559
        && scenery_request(50, streak_scale(4)) == 100
        && scenery_request(200, streak_scale(4)) == 400
        && scenery_request(1000, streak_scale(500)) == 12'000
        && scenery_request(99'999, streak_scale(20)) == 99'999)) return 1;

    std::array<std::uint8_t, 1024> bytes{};
    const openrac::Memory memory(bytes.data());
    constexpr openrac::gaddr source = 0x100;
    constexpr openrac::gaddr klass = 0x200;
    memory.write<openrac::gaddr>(source + 0x24, klass);
    memory.write<std::uint16_t>(source + 0xAA, 0xB29);
    if (!scenery_burst(memory, source, 40, 40, 3, -1, 0)
        || scenery_burst(memory, source, 40, 40, 9, -1, 4)
        || scenery_burst(memory, source, 30, 50, 3, -1, 4)) return 2;
    memory.write<std::int16_t>(klass + 0x46, 5);
    if (scenery_burst(memory, source, 40, 40, 3, -1, 0)) return 3;
    memory.write<std::int16_t>(klass + 0x46, 0);
    memory.write<std::uint16_t>(source + 0xAA, 0x1F4);
    if (scenery_burst(memory, source, 40, 40, 3, -1, 0)) return 4;

}
