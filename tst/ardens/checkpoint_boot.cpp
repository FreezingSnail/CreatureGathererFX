// Boot each save on a separate virtual device. Read the v15 GameState
// layout at the symbol location supplied by the paired shipping ELF.
#include <absim.hpp>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>

int main() {
    unsigned state, x, y;
    std::string name;
    if (!(std::cin >> state) || state < 256 || state > 2812) return 2;
    unsigned checked = 0, failures = 0;
    while (std::cin >> name >> x >> y) {
        auto device = std::make_unique<absim::arduboy_t>();
        for (const char *path : {"game.elf", "data.bin", name.c_str()}) {
            std::ifstream file(path, std::ios::binary);
            if (!file) return 2;
            auto error = device->load_file(path, file, name == path);
            if (!error.empty()) {
                std::cerr << path << " " << error << "\n";
                return 2;
            }
        }
        auto &cpu = device->core_state.cpu;
        auto &ram = cpu.data;
        cpu.enabled_autobreaks.reset();
        device->debugger_state.paused = false;
        using namespace absim::reg::addr;
        ram[PINB] = 16;
        ram[PINE] = 64;
        ram[PINF] = 240;
        const auto deadline = cpu.cycle_count + 32000000ULL;
        while (cpu.cycle_count < deadline) {
            const auto before = cpu.cycle_count;
            device->cycle();
            if (cpu.cycle_count <= before) return 2;
        }
        const bool ok = ram[state] == 0 && ram[state + 1] == x && ram[state + 2] == y;
        std::printf("%s %s expected (%u,%u) observed (%u,%u) mode %u\n",
                    ok ? "PASS" : "FAIL", name.c_str(), x, y,
                    ram[state + 1], ram[state + 2], ram[state]);
        ++checked;
        if (!ok) ++failures;
    }
    return checked && !failures ? 0 : 1;
}
