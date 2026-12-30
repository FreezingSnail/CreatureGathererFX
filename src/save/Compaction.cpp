#include "Compaction.hpp"
#include <string.h>
#include "FlashBackend.hpp"
#include "Journal.hpp"
#include "../lib/ReadData.hpp"
#include "../creature/LevelCurve.hpp"
#include "../creature/Evolution.hpp"
#include "../player/Player.hpp"

extern SaveFile saveState;

namespace {
constexpr uint16_t STORE_A = 8192, STORE_B = 12288;
struct Pending { uint8_t slot, journal; };
Pending pending[16];
uint8_t pendingCount = 0;
// Keep the live party mapping in the snapshot alongside world progress.
// Boot and compaction only need a copy when given a separate snapshot.
auto &partySlots = saveState.partySlots;
auto &partyHP = saveState.partyHP;
uint8_t scratch[64];
uint16_t active = 0, destination = STORE_A, generation = 0;
static_assert(STORE_CAPACITY <= 255, "store cursor must include the end sentinel");
uint8_t offset = 0;
SaveStep step = SaveStep::Idle;

uint16_t word(const uint8_t *p) { return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8); }
void putWord(uint8_t *p, uint16_t value) { p[0] = value; p[1] = value >> 8; }
void empty(StoreRecord &out) { memset(&out,0,sizeof(out)); out.id=255; }

bool pendingEntry(uint8_t slot, uint8_t &entry) {
    for(entry=0;entry<pendingCount;++entry) if(pending[entry].slot==slot) return true;
    return false;
}
uint8_t maxHP(const StoreRecord &record) {
    const uint8_t level=levelFromExp(record.exp);
    const CreatureData_t seed=getCreatureFromStore(record.id);
    return levelHP(seed.hpSeed, level);
}
bool append(uint8_t slot, const StoreRecord *record) {
    if (slot >= STORE_CAPACITY || saveInProgress()) return false;
    uint8_t entry;
    // A miss leaves entry at pendingCount, the next free index.
    if (!pendingEntry(slot, entry) && pendingCount == 16) return false;

    JournalRecord log = {};
    log.op = static_cast<uint8_t>(record ? LogOp::StoreAdd : LogOp::StoreRemove);
    log.slot = slot;
    if (record) storeRecordEncode(*record, log.payload);
    log.pad = 0xa5;
    const uint16_t index = journalLength();
    if (!journalAppendEncoded(reinterpret_cast<const uint8_t *>(&log))) return false;

    // Publish the new index and party HP only once the append succeeds.
    if (entry == pendingCount) ++pendingCount;
    pending[entry] = {slot, static_cast<uint8_t>(index)};
    if (record && record->hpEncoded)
        for (uint8_t i = 0; i < 3; ++i)
            if (partySlots[i] == slot) partyHP[i] = record->hpEncoded - 1;
    return true;
}
}

void storeFresh() {
    worldProgress() = {};
    active=0;generation=0;pendingCount=0;step=SaveStep::Idle;
    partySlots[0]=partySlots[1]=partySlots[2]=255;
    partyHP[0]=partyHP[1]=partyHP[2]=0;
    journalErase();while(flash.busy()) {}
}
bool storeBootFailed() { return false; }
bool storeBoot(SaveFile &state) {
    step=SaveStep::Idle;pendingCount=0;
    active = 0;
    // Reuse the compaction buffer for both headers. Compare generations only
    // between committed checkpoints of the current format.
    for (uint16_t base = STORE_A; base <= STORE_B; base += STORE_B - STORE_A) {
        flash.readBytes(base, scratch, 16);
        if (word(scratch) != 0x4743 || word(scratch + 14) != 0x5aa5 ||
            scratch[2] != SAVE_VERSION || scratch[7] != SAVE_SNAPSHOT_BYTES) continue;
        const uint16_t next = word(scratch + 4);
        if (active && static_cast<int16_t>(next - generation) <= 0) continue;
        active = base;
        generation = next;
    }
    if(!active) {
        storeFresh();
        return false;
    }
    // The checkpoint is the sole authority: clear every unsaved journal record
    // before serving reads, so a boot can never mix pre-save mutations with
    // the committed state.
    journalErase();while(flash.busy()) {}
    // AVR and host harness are little endian. The snapshot's wire offsets
    // are asserted in SaveFile.hpp.
    flash.readBytes(active+16,reinterpret_cast<uint8_t *>(&state),SAVE_SNAPSHOT_BYTES);
    if (&state != &saveState) {
        memcpy(partySlots, state.partySlots, sizeof(partySlots));
        memcpy(partyHP, state.partyHP, sizeof(partyHP));
    }
    return true;
}
bool storeRead(uint8_t slot, StoreRecord &out) {
    if (slot >= STORE_CAPACITY) return false;
    uint8_t entry;
    JournalRecord log;
    // Both sources store the same eight bytes. Read checkpoint records
    // straight into the payload so both paths use one decoder.
    if (pendingEntry(slot, entry)) {
        const uint16_t address = 4096 + static_cast<uint16_t>(pending[entry].journal) * JOURNAL_RECORD_BYTES;
        flash.readBytes(address, reinterpret_cast<uint8_t *>(&log), sizeof(log));
        if (log.op == static_cast<uint8_t>(LogOp::StoreRemove)) {
            empty(out);
            return true;
        }
    } else if (active) {
        flash.readBytes(storeRecordAddr(active, slot), log.payload, STORE_RECORD_BYTES);
    } else {
        empty(out);
        return true;
    }
    storeRecordDecode(log.payload, out);
    out.exp = clampLevelExp(out.exp);
    return true;
}
uint8_t storeInstanceHP(const StoreRecord &record) {
    const uint8_t max = maxHP(record);
    if (!record.hpEncoded) return max;
    const uint8_t stored = static_cast<uint8_t>(record.hpEncoded - 1u);
    return stored > max ? max : stored;
}
bool storeWrite(uint8_t slot,const StoreRecord &in) {
    if (in.id == STORE_RECORD_TOMBSTONE_ID || !append(slot, &in)) return false;
    recordOwned(in.id);
    return true;
}
bool storeEvolve(uint8_t slot) {
    StoreRecord record;
    if(!storeRead(slot,record) || record.id==255) return false;
    const uint8_t level=levelFromExp(record.exp);
    const uint8_t target = CreatureEvolution::targetFor(record.id,level);
    if(target==CreatureEvolution::NO_TARGET || target==record.id) return false;
    const uint8_t oldMax=maxHP(record), oldHP=storeInstanceHP(record);
    const uint8_t missing=static_cast<uint8_t>(oldMax-oldHP);
    record.id=target;
    // Adopt the target species authored kit: its mask replaces the source
    // instance mask, so the record and the live member agree again. Then apply
    // the target's authored learn rows at this derived level in the same write.
    record.attackMask=CreatureEvolution::learnMaskFor(
        target,level,readCreatureMask(target));
    const uint8_t newMax=maxHP(record);
    const uint8_t newHP=oldHP==0 ? 0
        : (missing>=newMax ? 0 : static_cast<uint8_t>(newMax-missing));
    record.hpEncoded=newHP>=newMax ? 0 : static_cast<uint8_t>(newHP+1);
    return storeWrite(slot,record);
}
StoreAddResult storeAddDetailed(const StoreRecord &in,uint8_t &slot) {
    slot=255;
    if(in.id==255) return StoreAddResult::InvalidRecord;
    StoreRecord current;
    for(uint8_t i=0;i<STORE_CAPACITY;++i) {
        storeRead(i,current);
        if(current.id!=255) continue;
        // First empty slot: storeWrite can only refuse here on journal
        // pressure (pending index full, save in flight, or journal full);
        // the slot and record bounds were just checked. No slot is written
        // on that refusal, so the store stays byte-exact.
        if(!storeWrite(i,in)) return StoreAddResult::JournalBlocked;
        slot=i;return StoreAddResult::Stored;
    }
    return StoreAddResult::CollectionFull;
}
bool storeAdd(const StoreRecord &in,uint8_t &slot) {
    return storeAddDetailed(in,slot)==StoreAddResult::Stored;
}
bool storeRemove(uint8_t slot) {
    return append(slot, nullptr);
}
bool storeAssign(uint8_t index,uint8_t slot,uint8_t hp) {
    // The three-entry party is live RAM state, not journal storage: the
    // checkpoint snapshot copies these arrays at save, and boot discards
    // unsaved state anyway. Setting them cannot refuse.
    if(index<3) { partySlots[index]=slot; partyHP[index]=hp; }
    return true;
}
void storeMakeLead(Player &player, uint8_t index) {
    if (index >= 3 || !player.creatureHPs[index]) return;
    const Creature previous = player.party[0];
    player.party[0] = player.party[index];
    player.party[index] = previous;
    const uint8_t slot = partySlots[0], hp = player.creatureHPs[0];
    partySlots[0] = partySlots[index];
    partySlots[index] = slot;
    partyHP[0] = player.creatureHPs[0] = player.creatureHPs[index];
    partyHP[index] = player.creatureHPs[index] = hp;
}
uint8_t storePartyHP(uint8_t index) { return index<3 ? partyHP[index] : 0; }
void storeSetPartyHP(uint8_t index,uint8_t hp) { if(index<3) partyHP[index]=hp; }
uint8_t storePartySlot(uint8_t index) { return index<3 ? partySlots[index] : 0; }
void saveBegin() {
    destination=active==STORE_A ? STORE_B : STORE_A;
    offset=0;
    step=SaveStep::PrepareSpare;
}
bool saveInProgress() { return step!=SaveStep::Idle && step!=SaveStep::Done; }
// Keep this switch out of main. With multiple inlined jump tables the
// relaxed AVR link pointed into instructions before the dispatch table.
__attribute__((noinline)) SaveStep saveStepAdvance(SaveFile &state) {
    if(flash.busy()) return step;
    switch(step) {
    case SaveStep::PrepareSpare:
        if (&state != &saveState) {
            memcpy(state.partySlots, partySlots, sizeof(partySlots));
            memcpy(state.partyHP, partyHP, sizeof(partyHP));
        }
        flash.eraseSector(destination>>8);offset=0;step=SaveStep::CopySnapshot;break;
    case SaveStep::CopySnapshot: {
        flash.writeBytes(destination+16,reinterpret_cast<const uint8_t *>(&state),SAVE_SNAPSHOT_BYTES);offset=0;
        step=SaveStep::CopyStore;break;
    }
    case SaveStep::CopyStore: {
        StoreRecord record;
        for(uint8_t i=0;i<8;++i) {
            const uint8_t slot=offset+i;
            storeRead(slot,record);
            if(record.id!=255)
                for(uint8_t party=0;party<3;++party)
                    if(partySlots[party]==slot) record.hpEncoded=partyHP[party]+1;
            storeRecordEncode(record,scratch+i*8);
        }
        flash.writeBytes(storeRecordAddr(destination,offset),scratch,64);
        offset+=8;if(offset==STORE_CAPACITY) step=SaveStep::StoreHeader;break;
    }
    case SaveStep::StoreHeader: {
        scratch[0]=0x43;scratch[1]=0x47;scratch[2]=SAVE_VERSION;scratch[3]=16;
        putWord(scratch+4,generation+1);scratch[6]=STORE_CAPACITY;scratch[7]=SAVE_SNAPSHOT_BYTES;scratch[8]=0;scratch[9]=0;
        scratch[10]=0;scratch[11]=0;scratch[12]=0;scratch[13]=0;
        flash.writeBytes(destination,scratch,14);step=SaveStep::Commit;break;
    }
    case SaveStep::Commit:
        scratch[0]=0xa5;scratch[1]=0x5a;flash.writeBytes(destination+14,scratch,2);
        active=destination;generation+=1;pendingCount=0;
        step=SaveStep::EraseJournal;break;
    case SaveStep::EraseJournal:
        // A sector erase keeps the chip busy for ~100 ms. Report Done only
        // once it has cleared: the resumed world issues FX reads on its very
        // next frame, and a command into a busy chip is refused (Ardens
        // AB_FX_BUSY). The busy guard at the top of this function holds SAVING
        // through EraseJournalWait without blocking a frame.
        journalErase();step=SaveStep::EraseJournalWait;break;
    case SaveStep::EraseJournalWait:
        step=SaveStep::Done;break;
    default:break;
    }
    return step;
}
