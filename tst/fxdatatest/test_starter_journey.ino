#include "harness/fx_globals.hpp"
#include "shellstone_journey_test.hpp"

ScriptVm vm;
extern uint16_t flag_zzzzzzz_favor_packet;
extern uint16_t flag_quest_start_24;

void setup() {
    using namespace shellstone_journey_detail;
    fxTestSetup();
    FxTest test;
    for (uint8_t choice = 0; choice < 3; ++choice) {
        Serial.print(F("starter choice "));
        Serial.println(choice);
        dialogMenu.clear();
        player = Player();
        freshStarter(test, choice);

        // Tobin is two tiles east of the escort route. The parcel is a
        // persistent quest flag. Accepting or revisiting gives no extra record.
        JOURNEY_CHECK(walk(Direction::DOWN, 3) && walk(Direction::RIGHT, 2));
        face(Direction::UP);
        for (uint8_t visit = 0; visit < 2; ++visit) {
            JOURNEY_CHECK(pressA() && dialogMenu.dialogCount == 1);
            worldFrame(A_BUTTON, 0);
            JOURNEY_CHECK(dialogMenu.peek() && getFlagById(gameState, flag_zzzzzzz_favor_packet));
            JOURNEY_CHECK(dismissJourneyPages<pressA>(1));
            JOURNEY_CHECK(getFlagById(gameState, flag_quest_start_24) && occupiedRecords() == 1);
        }
        JOURNEY_CHECK(menuSave() && rebootLoad());
        JOURNEY_CHECK(gameState.playerLocation == at(85,76) &&
                      player.party[0].occupied() && player.party[0].id == choice * 3 &&
                      getFlagById(gameState, flag_zzzzzzz_favor_packet) &&
                      getFlagById(gameState, flag_quest_start_24) && occupiedRecords() == 1);
    }
    test.report(F("test_starter_journey"));
}
void loop() { exit(0); }
