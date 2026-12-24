#pragma once

// Use each journey's real world input path. The face edge must leave the
// player in WORLD with exactly one greeting. Only a fresh A starts the fight.
template<bool (*pressA)()>
bool greetTrainer() {
    return pressA() && dialogMenu.dialogCount == 1 &&
           !pressA() && gameState.state == GameState_t::BATTLE &&
           !dialogMenu.peek();
}
