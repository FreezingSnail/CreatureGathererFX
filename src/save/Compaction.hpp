#pragma once
#include "SaveFile.hpp"
#include "StoreRecord.hpp"
class Player;
enum class SaveStep : uint8_t {
    Idle, PrepareSpare, CopySnapshot, CopyStore, StoreHeader,
    Commit, EraseJournal, EraseJournalWait, Done
};
bool storeBoot(SaveFile &state);
bool storeBootFailed();
void storeFresh();
bool storeRead(uint8_t slot, StoreRecord &out);
uint8_t storeInstanceHP(const StoreRecord &record);
bool storeWrite(uint8_t slot, const StoreRecord &in);
// Evolve one stable instance in place on the collection open/assignment
// transition when its accepted stored experience already qualifies for its
// authored edge. exp, slot and attack mask (moves) are preserved; the species
// id is rewritten to the explicit target and the HP byte re-encoded for the
// target at the same derived level, keeping a living instance's missing HP and
// leaving a KO instance KO. Returns true only when the species changed and the
// write was accepted; a refusal leaves the record untouched, so the pending
// evolution stays derivable from exp and retryable.
bool storeEvolve(uint8_t slot);
// Refusal reporting for one storeAdd: JournalBlocked means the 16-entry
// pending index, an in-flight save, or the 256-record journal refused the
// append (a completed SAVE clears all three, so the same add may retry);
// CollectionFull means no empty slot exists and SAVE cannot help. On any
// refusal the store is untouched and slotOut is 255.
enum class StoreAddResult : uint8_t {
    Stored = 0,
    InvalidRecord,
    CollectionFull,
    JournalBlocked,
};
StoreAddResult storeAddDetailed(const StoreRecord &in, uint8_t &slotOut);
bool storeAdd(const StoreRecord &in, uint8_t &slot);
bool storeRemove(uint8_t slot);
// Sets the live three-entry party arrays. Party state is copied into the
// checkpoint snapshot at save, so an assignment consumes no journal capacity.
bool storeAssign(uint8_t partyIndex, uint8_t slot, uint8_t hp);
// Called from a living reserve's party page. Reorder the two instances
// without moving either collection record or consuming journal space.
void storeMakeLead(Player &player, uint8_t partyIndex);
uint8_t storePartyHP(uint8_t partyIndex);
void storeSetPartyHP(uint8_t partyIndex, uint8_t hp);
uint8_t storePartySlot(uint8_t partyIndex);
void saveBegin();
bool saveInProgress();
SaveStep saveStepAdvance(SaveFile &state);
