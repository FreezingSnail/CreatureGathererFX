// Study only. Compare fixed teams with the host duel kernel, without inventory.
#include "src/engine/battle/DuelKernel.hpp"
#include "src/creature/LevelCurve.hpp"
#include <iostream>
#include <algorithm>
using namespace duel;
static uint32_t seed;
static uint8_t roll(uint8_t n) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return (uint64_t(seed) * n) >> 32;
}
int main() {
    battle::Rng rng;
    rng.next = roll;
    int policy, persona, rate;
    while (std::cin >> policy >> persona >> rate) {
        State start{};
        for (auto &side : start.sides) {
            int count;
            if (!(std::cin >> count) || count<1 || count>3) return 1;
            side.count = count;
            for (int slot=0; slot<count; ++slot) {
                auto &m = side.members[slot];
                int id, type, second, hp, level, mask;
                if (!(std::cin >> id >> type >> second >> hp >> level >> mask)) return 1;
                m.id = id;
                m.typeCount = second == type ? 1 : 2;
                m.types[0] = type;
                m.types[1] = second;
                m.hp = m.maxHp = levelHP(hp,level);
                m.attackMask = mask;
            }
        }
        int results[4]{};
        for (int i=0; i<200; ++i) {
            seed = 982100+i;
            State s = start;
            State mirror{};
            for (int round=0; round<200 && s.outcome==Outcome::None; ++round) {
                mirror.sides[0] = s.sides[1];
                mirror.sides[1] = s.sides[0];
                Action actions[] = {
                    chooseAction(mirror,policy ? Persona::Frequency : Persona::Random,50,rng),
                    chooseAction(s,static_cast<Persona>(persona),rate,rng)
                };
                for (int j=0;j<2;++j) {
                    if (actions[j].kind != ActionKind::Attack) continue;
                    auto &side=s.sides[j];
                    recordPlayerHistory(j ? mirror : s,maskOptionType(side.members[side.active].attackMask,actions[j].index));
                }
                RoundResult out{};
                resolveRound(s,actions,rng,out);
            }
            ++results[int(s.outcome)];
        }
        for (int count:results) std::cout << count << ' ';
        std::cout << '\n';
    }
}
