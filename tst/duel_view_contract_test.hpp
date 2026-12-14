#pragma once
// Permanent host proof for the compact duel view helpers (CreatureGathererFX-d73i.6,
// reworked to the 5-bit attack mask by CreatureGathererFX-4w89.3).
// Compiled only in duel host runs: `make test CPPFLAGS='-I. -DCGFX_DUEL_BATTLE'`.
// Include this header under the same `#ifdef CGFX_DUEL_BATTLE` guard as the other
// duel suites, since DuelView.hpp is empty without the flag.
//
// It asserts the current pure DuelView surface: option enumeration from the
// active attack mask (ascending folded-type order), folded active types +
// advantage-first markers, living-bench SWAP availability, the WAIT model and
// the caption classification.

#include "test.hpp"
#include "fxdatatest/duel_test_pair.hpp"
#include "../src/engine/battle/BattleScene.hpp"
#include "../src/engine/battle/DuelView.hpp"

namespace duel_view_contract_detail {

using duel::Cells;
using duel::Feedback;

// A single folded mask bit, as built by BattleSetup's duelAttackMask fold.
inline uint8_t bitFor(Type authored)
{
    return static_cast<uint8_t>(1u << duel::foldType(static_cast<uint8_t>(authored)));
}

constexpr uint8_t spiritBit = 1u << 0;
constexpr uint8_t waterBit = 1u << 1;
constexpr uint8_t earthBit = 1u << 2;
constexpr uint8_t fireBit = 1u << 3;
constexpr uint8_t plantBit = 1u << 4;

} // namespace duel_view_contract_detail

// Adds the DuelView contract test to `suite`. The caller owns registration into
// the TestRunner (same aggregation as the other `*Suite(TestSuite &)` helpers).
inline void DuelViewContractSuite(TestSuite &suite)
{
    using namespace duel_view_contract_detail;
    using battle::BattleState;

    Test test(__func__);

    // --- fold map sanity: authored 8-type -> 5 duel bit ----------------------
    test.assert(bitFor(Type::SPIRIT), spiritBit, "spirit folds to bit 0");
    test.assert(bitFor(Type::WIND), waterBit, "wind folds to water bit");
    test.assert(bitFor(Type::LIGHTNING), fireBit, "lightning folds to fire bit");
    test.assert(bitFor(Type::ELDER), spiritBit, "elder folds to spirit bit");

    // --- four attacks: count, ascending folded types, option slots -----------
    BattleState s = {};
    s.active[0].attackMask = static_cast<uint8_t>(spiritBit | waterBit | earthBit | fireBit);
    test.assert(duel::usableOptionCount(s, 0), 4, "four mask bits counted");
    test.assert(duel::optionType(s, 0, 0), 0, "option 0 is spirit");
    test.assert(duel::optionType(s, 0, 1), 1, "option 1 is water");
    test.assert(duel::optionType(s, 0, 2), 2, "option 2 is earth");
    test.assert(duel::optionType(s, 0, 3), 3, "option 3 is fire");
    test.assert(duel::optionType(s, 0, 4), duel::NO_TYPE, "option 4 is out of range");

    // --- sparse mask enumerates set bits in ascending type order -------------
    s.active[0].attackMask = static_cast<uint8_t>(plantBit | waterBit);
    test.assert(duel::usableOptionCount(s, 0), 2, "two set bits counted");
    test.assert(duel::optionType(s, 0, 0), 1, "lowest bit (water) is option 0");
    test.assert(duel::optionType(s, 0, 1), 4, "highest bit (plant) is option 1");
    test.assert(duel::optionType(s, 0, 2), duel::NO_TYPE, "past the last bit is NO_TYPE");

    // --- a duplicate authored type folds to one bit (mask dedupes) -----------
    s.active[0].attackMask = static_cast<uint8_t>(fireBit);
    test.assert(duel::usableOptionCount(s, 0), 1, "fire+fire folds to one bit");
    test.assert(duel::optionType(s, 0, 0), 3, "the single bit is fire");

    // --- full five-type mask ------------------------------------------------
    s.active[0].attackMask = 0x1F;
    test.assert(duel::usableOptionCount(s, 0), 5, "all five duel types are options");
    test.assert(duel::optionType(s, 0, 4), 4, "the fifth option is plant");

    // --- zero mask ----------------------------------------------------------
    s.active[0].attackMask = 0;
    test.assert(duel::usableOptionCount(s, 0), 0, "no usable attacks");
    test.assert(duel::optionType(s, 0, 0), duel::NO_TYPE, "no option has a type");

    // --- species 0 is a real member, not an empty sentinel -------------------
    s.active[0].id = 0;
    s.active[0].attackMask = waterBit;
    test.assert(s.active[0].id, 0, "species 0 active id valid");
    test.assert(duel::usableOptionCount(s, 0), 1, "species 0 mask is a real attack");
    test.assert(duel::optionType(s, 0, 0), 1, "species 0 water bit");

    // --- folded active types: dedup and distinct duals -----------------------
    uint8_t out[2] = {255, 255};
    s.active[1].duelTypes = duelPairFromAuthored(Type::SPIRIT);
    test.assert(duel::activeTypes(s.active[1].duelTypes, out), 1, "single spirit type");
    test.assert(out[0], 0, "spirit stays spirit");
    s.active[1].duelTypes = duelPairFromAuthored(Type::WIND, Type::WATER);
    test.assert(duel::activeTypes(s.active[1].duelTypes, out), 1, "wind+water dedup to one");
    test.assert(out[0], 1, "wind+water folds to water");
    s.active[1].duelTypes = duelPairFromAuthored(Type::ELDER, Type::SPIRIT);
    test.assert(duel::activeTypes(s.active[1].duelTypes, out), 1, "elder+spirit dedup to one");
    test.assert(out[0], 0, "elder+spirit folds to spirit");
    s.active[1].duelTypes = duelPairFromAuthored(Type::FIRE, Type::LIGHTNING);
    test.assert(duel::activeTypes(s.active[1].duelTypes, out), 1, "fire+lightning dedup to one");
    test.assert(out[0], 3, "fire+lightning folds to fire");
    s.active[1].duelTypes = duelPairFromAuthored(Type::SPIRIT, Type::WATER);
    test.assert(duel::activeTypes(s.active[1].duelTypes, out), 2, "spirit+water stays distinct");
    test.assert(out[0], 0, "distinct dual first type spirit");
    test.assert(out[1], 1, "distinct dual second type water");
    s.active[1].duelTypes = duelPairFromAuthored(Type::EARTH, Type::WIND);
    test.assert(duel::activeTypes(s.active[1].duelTypes, out), 2, "earth+wind stays distinct");
    test.assert(out[0], 2, "earth folds to earth");
    test.assert(out[1], 1, "wind folds to water");

    // --- advantage-first arrow markers ---------------------------------------
    const uint8_t fireWater[2] = {3, 1};
    test.assert(duel::markerFor(4, fireWater, 2), 1,
                "advantage-first: plant beats water, ignores the fire loss");
    const uint8_t fireOnly[1] = {3};
    test.assert(duel::markerFor(4, fireOnly, 1), 2, "plant-only loses to fire");
    test.assert(duel::markerFor(1, fireOnly, 1), 1, "water beats fire");
    const uint8_t waterOnly[1] = {1};
    test.assert(duel::markerFor(1, waterOnly, 1), 0, "mirror is a neutral marker");

    // --- living bench -> SWAP availability -----------------------------------
    BattleState b = {};
    b.partyCount[0] = 1;
    b.activeSlot[0] = 0;
    test.assert(duel::livingBench(b, 0), false, "one member offers no swap");

    b.partyCount[0] = 3;
    b.activeSlot[0] = 0;
    b.bench[0][0] = {};
    b.bench[0][0].id = 0; // species 0 is alive, not empty
    b.bench[0][0].hp = 7;
    b.bench[0][1] = {};
    b.bench[0][1].hp = 0;
    test.assert(duel::livingBench(b, 0), true, "species 0 living bench offers swap");

    b.bench[0][0].hp = 0;
    test.assert(duel::livingBench(b, 0), false, "all-KO bench suppresses swap");

    b.partyCount[0] = 2;
    b.activeSlot[0] = 0;
    b.bench[0][0] = {};
    b.bench[0][0].hp = 9;
    test.assert(duel::livingBench(b, 0), true, "two members with living bench swap");
    b.bench[0][0].hp = 0;
    test.assert(duel::livingBench(b, 0), false, "two members empty bench suppresses swap");

    // --- buildCells: two set bits (water+fire), no bench ---------------------
    BattleState cells = {};
    cells.active[0].attackMask = static_cast<uint8_t>(fireBit | waterBit);
    cells.partyCount[0] = 1;
    cells.activeSlot[0] = 0;
    cells.active[0].duelTypes = duelPairFromAuthored(Type::FIRE);
    cells.round = 3;
    cells.active[1].duelTypes = duelPairFromAuthored(Type::WATER);
    Cells view = {};
    duel::buildCells(cells, 0, view);
    test.assert(view.options, 2, "buildCells counts the two set bits");
    test.assert(view.swap, 0, "no living bench suppresses SWAP");
    test.assert(view.wait, 0, "usable mask has no WAIT cell");
    test.assert(view.count, 2, "two attack cells only");
    test.assert(view.round, 3, "round number passes through");
    test.assert(view.types[0], 1, "cell 0 water (lowest bit)");
    test.assert(view.types[1], 3, "cell 1 fire");
    test.assert(view.slots[0], 0, "cell 0 option index 0");
    test.assert(view.slots[1], 1, "cell 1 option index 1");
    test.assert(view.markers[0], 0, "water Vs water is neutral");
    test.assert(view.markers[1], 2, "fire Vs water is a weak marker");
    test.assert(view.types[2], duel::NO_TYPE, "unused cell has no type");
    test.assert(view.markers[2], 0, "unused cell has no marker");
    test.assert(view.slots[2], 255, "unused cell has no slot");

    // Same kit with one living bench: SWAP cell appended after the attacks.
    cells.partyCount[0] = 2;
    cells.bench[0][0] = {};
    cells.bench[0][0].hp = 4;
    duel::buildCells(cells, 0, view);
    test.assert(view.swap, 1, "living bench appends SWAP");
    test.assert(view.count, 3, "two attacks plus SWAP");

    // --- buildCells: empty mask -> WAIT (SWAP only when a bench lives) ------
    BattleState waitState = {};
    waitState.active[0].attackMask = 0;
    waitState.partyCount[0] = 1;
    waitState.activeSlot[0] = 0;
    duel::buildCells(waitState, 0, view);
    test.assert(view.options, 0, "empty mask has no attack cells");
    test.assert(view.wait, 1, "empty mask shows WAIT");
    test.assert(view.swap, 0, "empty mask without bench has no SWAP");
    test.assert(view.count, 1, "WAIT is the only cell");

    waitState.partyCount[0] = 2;
    waitState.bench[0][0] = {};
    waitState.bench[0][0].hp = 4;
    duel::buildCells(waitState, 0, view);
    test.assert(view.wait, 1, "empty mask with bench still shows WAIT");
    test.assert(view.swap, 1, "empty mask with living bench shows SWAP");
    test.assert(view.count, 2, "WAIT plus SWAP cells");

    // --- persistent GATHER cue: a gatherable wild only ----------------------
    BattleState cue = {};
    test.assert(duel::gatherCue(cue), false, "an ordinary wild shows no cue");
    cue.gatherable = 1;
    test.assert(duel::gatherCue(cue), true, "a gatherable wild shows the cue");
    cue.trainer = 1;
    test.assert(duel::gatherCue(cue), false, "a gatherable trainer shows no cue");
    cue.gatherable = 0;
    test.assert(duel::gatherCue(cue), false, "a plain trainer shows no cue");

    // The cue replaces the centre content but never adds a pick cell: the
    // six-cell worst case (five attacks + SWAP) is unchanged when gatherable.
    BattleState cueRow = {};
    cueRow.gatherable = 1;
    cueRow.partyCount[0] = 2;
    cueRow.activeSlot[0] = 0;
    cueRow.bench[0][0].hp = 4;
    cueRow.active[0].attackMask = 0x1F;
    duel::buildCells(cueRow, 0, view);
    test.assert(view.options, 5, "five attacks stay options with the cue");
    test.assert(view.swap, 1, "the cue keeps the SWAP cell");
    test.assert(view.wait, 0, "the cue adds no WAIT cell");
    test.assert(view.count, 6, "the cue leaves the six-cell worst case unchanged");

    // --- capture track: round(32*progress/need), guided lesson only (P12
    // retires the gauge ordinary-side: a stale ordinary progress byte draws
    // nothing) -------------------------------------------------------------
    BattleState track = {};
    test.assert(duel::gatherTrackWidth(track), 0,
                "an ordinary wild draws no capture track");
    track.gatherable = 1;
    track.gather.need = 8;
    track.gather.progress = 4;
    test.assert(duel::gatherTrackWidth(track), 0,
                "an ordinary gatherable wild draws no stale track (P12)");
    track.guided = 1;
    track.gather.progress = 0;
    test.assert(duel::gatherTrackWidth(track), 0, "a fresh capture has no fill");
    track.gather.progress = 1;
    test.assert(duel::gatherTrackWidth(track), 4, "one of eight fills 4px");
    track.gather.progress = 5;
    test.assert(duel::gatherTrackWidth(track), 20, "five of eight fills 20px");
    track.gather.progress = 8;
    test.assert(duel::gatherTrackWidth(track), 32, "a full capture fills the track");
    track.gather.need = 10;
    track.gather.progress = 3;
    test.assert(duel::gatherTrackWidth(track), 10, "track rounds 9.6px up to 10px");
    track.gather.need = 16;
    track.gather.progress = 5;
    test.assert(duel::gatherTrackWidth(track), 10, "five of sixteen fills 10px");
    track.gather.need = 24;
    track.gather.progress = 12;
    test.assert(duel::gatherTrackWidth(track), 16, "half of twenty-four fills 16px");
    track.trainer = 1;
    test.assert(duel::gatherTrackWidth(track), 0,
                "a gatherable trainer draws no capture track");
    track.trainer = 0;
    track.gatherable = 0;
    test.assert(duel::gatherTrackWidth(track), 0,
                "a non-gatherable wild draws no capture track");

    // --- packet P12 drawn-lure cache:empty sentinel, glyph-count widths ---
    duel::clearDrawLure();
    test.assert(duel::drawLureCache().itemId, 255,
                "the lure cache starts empty");
    test.assert(duel::lurePartWidth(2, 0), 25, "tier-2 part is 4 glyphs wide");
    test.assert(duel::lurePartWidth(2, 1), 35, "type-0 part is 6 glyphs wide");
    test.assert(duel::lurePartWidth(255, 0), 0, "an invalid lure id has no width");

    // --- packet .14 guided choice cue: lesson battle only, incomplete ---
    BattleState lesson = {};
    test.assert(battle::BattleScene::guidedGatherCue(lesson), false,
                "a plain state shows no guided cue");
    lesson.guided = 1;
    test.assert(battle::BattleScene::guidedGatherCue(lesson), false,
                "guided without a gatherable wild shows no cue");
    lesson.gatherable = 1;
    lesson.gather.need = 9;
    test.assert(battle::BattleScene::guidedGatherCue(lesson), true,
                "guided gatherable wild at zero progress shows the cue");
    lesson.gather.progress = 8;
    test.assert(battle::BattleScene::guidedGatherCue(lesson), true,
                "the cue repeats while the track is incomplete");
    lesson.gather.progress = 9;
    test.assert(battle::BattleScene::guidedGatherCue(lesson), false,
                "completion (progress == need) hides the cue");
    lesson.gather.progress = 1;
    lesson.trainer = 1;
    test.assert(battle::BattleScene::guidedGatherCue(lesson), false,
                "a guided trainer shows no cue");
    lesson.trainer = 0;
    lesson.guided = 0;
    test.assert(battle::BattleScene::guidedGatherCue(lesson), false,
                "an ordinary gatherable wild shows no tutorial cue");
    lesson.guided = 1;
    lesson.gatherable = 0;
    test.assert(battle::BattleScene::guidedGatherCue(lesson), false,
                "a guided non-gatherable wild shows no cue");
    lesson.gatherable = 1;
    lesson.gather.need = 0;
    lesson.gather.progress = 0;
    test.assert(battle::BattleScene::guidedGatherCue(lesson), false,
                "a zero-need state shows no cue");

    // --- caption classification ----------------------------------------------
    test.assert(duel::attackFeedback(duel::REL_WIN, duel::MOD_BONUS, duel::MOD_SAME),
                Feedback::BonusWin, "bonus win");
    test.assert(duel::attackFeedback(duel::REL_WIN, duel::MOD_HALF, duel::MOD_SAME),
                Feedback::WeakWin, "weak win");
    test.assert(duel::attackFeedback(duel::REL_WIN, duel::MOD_SAME, duel::MOD_BONUS),
                Feedback::RpsWin, "rps win");
    test.assert(duel::attackFeedback(duel::REL_LOSE, duel::MOD_SAME, duel::MOD_BONUS),
                Feedback::BonusLose, "bonus lose");
    test.assert(duel::attackFeedback(duel::REL_LOSE, duel::MOD_SAME, duel::MOD_HALF),
                Feedback::WeakLose, "weak lose");
    test.assert(duel::attackFeedback(duel::REL_LOSE, duel::MOD_BONUS, duel::MOD_SAME),
                Feedback::RpsLose, "rps lose");
    test.assert(duel::attackFeedback(duel::REL_TRADE, duel::MOD_HALF, duel::MOD_BONUS),
                Feedback::Trade, "trade");

    // --- A06 build-time fold: every authored pair, display vs resolution ----
    // Tools now emits the folded pair in the creature record, so the firmware
    // only unpacks it. Pin all 72 authored pairs (8 first types x 8 second
    // types + absent secondary) against the retired session reference fold and
    // the explicit 5-type chart, then the display path that consumes it.
    {
        // Bit b of entry t is set when duel type t beats type b (10 edges).
        const uint8_t expectedWinMask[duel::TYPE_COUNT] = {0x08, 0x0D, 0x19, 0x10,
                                                          0x03};
        // Authored order: spirit, water, wind, earth, fire, lightning, plant,
        // elder. Type::NONE as type2 packs to 15.
        uint8_t pairs = 0, foldMismatch = 0, modMismatch = 0, markerMismatch = 0;
        uint8_t pairMismatch = 0;
        for (uint8_t first = 0; first < 8; ++first) {
            for (uint8_t slot = 0; slot < 9; ++slot) {
                const Type second = slot == 8 ? Type::NONE
                                              : static_cast<Type>(slot);
                // The pair Tools would emit for this authored combination.
                const uint8_t emitted =
                    duelPairFromAuthored(static_cast<Type>(first), second);
                BattleState pair = {};
                pair.active[1].duelTypes = emitted;
                uint8_t got[2] = {duel::NO_TYPE, duel::NO_TYPE};
                const uint8_t count =
                    duel::activeTypes(pair.active[1].duelTypes, got);

                // Retired session fold, kept verbatim as the reference.
                uint8_t ref[2] = {duel::NO_TYPE, duel::NO_TYPE};
                const uint8_t refFirst = duel::foldType(first);
                const uint8_t foldedSecond =
                    second == Type::NONE
                        ? duel::NO_TYPE
                        : duel::foldType(static_cast<uint8_t>(second));
                ref[0] = refFirst;
                uint8_t refCount = 1;
                if (foldedSecond != duel::NO_TYPE && foldedSecond != ref[0]) {
                    ref[1] = foldedSecond;
                    refCount = 2;
                }
                ++pairs;
                if (count != refCount || got[0] != ref[0] ||
                    (count == 2 && got[1] != ref[1]))
                    ++foldMismatch;
                // Encoding cross-check: the packed pair replays the reference.
                if ((emitted & 0x0F) != ref[0] ||
                    (emitted >> 4) != (refCount == 2 ? ref[1] : 0x0F))
                    ++pairMismatch;

                // Expected modifier from the explicit chart: a win on any
                // defender type is a bonus, else a loss on one is half.
                for (uint8_t move = 0; move < duel::TYPE_COUNT; ++move) {
                    bool bonus = false, lose = false;
                    for (uint8_t i = 0; i < refCount; ++i) {
                        if ((expectedWinMask[move] >> ref[i]) & 1u) bonus = true;
                        else if ((expectedWinMask[ref[i]] >> move) & 1u)
                            lose = true;
                    }
                    const uint8_t expected =
                        bonus ? duel::MOD_BONUS
                              : lose ? duel::MOD_HALF : duel::MOD_SAME;
                    const uint8_t expectedMarker =
                        bonus ? 1 : lose ? 2 : 0;
                    if (duel::creatureModifier(move, got, count) != expected)
                        ++modMismatch;
                    if (duel::markerFor(move, got, count) != expectedMarker)
                        ++markerMismatch;
                }
            }
        }
        test.assert(pairs, 72, "all authored type pairs exercised");
        test.assert(foldMismatch, 0, "unpacked pair matches the retired session fold");
        test.assert(pairMismatch, 0, "packed pair encodes the reference fold");
        test.assert(modMismatch, 0, "resolved modifier matches the 5-type chart");
        test.assert(markerMismatch, 0, "displayed marker matches the resolved side");

        // Named authored pairs: fold collapse, primary order and absent second.
        BattleState named = {};
        uint8_t folded[2] = {duel::NO_TYPE, duel::NO_TYPE};
        named.active[1].duelTypes = duelPairFromAuthored(Type::WIND, Type::WATER);
        test.assert(duel::activeTypes(named.active[1].duelTypes, folded), 1,
                    "wind+water collapse after folding");
        test.assert(folded[0], 1, "wind+water keeps the folded type1 (water)");
        named.active[1].duelTypes = duelPairFromAuthored(Type::ELDER, Type::SPIRIT);
        test.assert(duel::activeTypes(named.active[1].duelTypes, folded), 1,
                    "elder+spirit collapse after folding");
        test.assert(folded[0], 0, "elder+spirit keeps the folded type1 (spirit)");
        named.active[1].duelTypes = duelPairFromAuthored(Type::WATER, Type::NONE);
        test.assert(duel::activeTypes(named.active[1].duelTypes, folded), 1,
                    "an absent secondary type leaves one active type");
        test.assert(folded[0], 1, "the primary type survives an absent second");
        named.active[1].duelTypes = duelPairFromAuthored(Type::WATER, Type::FIRE);
        test.assert(duel::activeTypes(named.active[1].duelTypes, folded), 2,
                    "distinct folded types both stay");
        test.assert(folded[0], 1, "primary order keeps water first");
        test.assert(folded[1], 3, "fire follows as the secondary type");
        named.active[1].duelTypes = duelPairFromAuthored(Type::FIRE, Type::WATER);
        duel::activeTypes(named.active[1].duelTypes, folded);
        test.assert(folded[0], 3, "reversed pair keeps its own primary first");

        // Display-level spot check through buildCells: marker for the same
        // collapsed defenders matches the resolved matchup.
        BattleState cellsPair = {};
        cellsPair.partyCount[0] = 1;
        cellsPair.active[0].attackMask = static_cast<uint8_t>(spiritBit);
        cellsPair.active[1].duelTypes = duelPairFromAuthored(Type::WIND, Type::WATER);
        duel::buildCells(cellsPair, 0, view);
        test.assert(view.count, 1, "one attack cell for the fold check");
        test.assert(view.markers[0], 2,
                    "spirit is weak into the collapsed wind+water defender");
        cellsPair.active[0].attackMask = waterBit;
        cellsPair.active[1].duelTypes = duelPairFromAuthored(Type::ELDER, Type::SPIRIT);
        duel::buildCells(cellsPair, 0, view);
        test.assert(view.markers[0], 1,
                    "water is a bonus into the collapsed elder+spirit defender");
    }

    suite.addTest(test);
}
