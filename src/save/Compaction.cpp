#include "Compaction.hpp"
#include <string.h>
#include "FlashBackend.hpp"
#include "Journal.hpp"
#include "../lib/ReadData.hpp"
#include "../creature/LevelCurve.hpp"
#include "../creature/Evolution.hpp"

namespace {
constexpr uint16_t STORE_A = 8192, STORE_B = 12288;
struct Pending { uint8_t slot, journal; };
Pending pending[16];
uint8_t pendingCount = 0;
uint8_t partySlots[3] = {255,255,255};
uint8_t partyHP[3] = {};
uint8_t scratch[64];
uint16_t active = 0, destination = STORE_A, generation = 0, offset = 0;
SaveStep step = SaveStep::Idle;

uint16_t word(const uint8_t *p) { return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8); }
void putWord(uint8_t *p, uint16_t value) { p[0] = value; p[1] = value >> 8; }
void empty(StoreRecord &out) { memset(&out,0,sizeof(out)); out.id=255; }

bool pendingEntry(uint8_t slot, uint8_t &entry) {
    for(entry=0;entry<pendingCount;++entry) if(pending[entry].slot==slot) return true;
    return false;
}
uint16_t replayIndex=0;
uint8_t maxHP(const StoreRecord &record) {
    const uint8_t level=levelFromExp(record.exp);
    const CreatureData_t seed=getCreatureFromStore(record.id);
    const uint8_t stat=2*level+seed.hpSeed*(level/3);
    return stat+30;
}
void replay(const JournalRecord &record) {
    if (record.slot<STORE_CAPACITY && (record.op==2 || record.op==3)) {
        uint8_t entry;
        if (!pendingEntry(record.slot,entry)) {
            if (pendingCount==16) return;
            entry=pendingCount;
            ++pendingCount;
        }
        pending[entry]={static_cast<uint8_t>(record.slot),static_cast<uint8_t>(replayIndex)};
        if(record.op==2 && record.payload[7])
            for(uint8_t i=0;i<3;++i)
                if(partySlots[i]==record.slot) partyHP[i]=record.payload[7]-1;
    }
    ++replayIndex;
}
bool append(LogOp op,uint16_t slot,const StoreRecord *record) {
    if(saveInProgress()) return false;
    JournalRecord log;
    log.seq = 0;
    log.op = static_cast<uint8_t>(op);
    log.slot = slot;
    if (record) {
        storeRecordEncode(*record, log.payload);
    } else {
        for (uint8_t i = 0; i < sizeof(log.payload); ++i)
            log.payload[i] = 0;
    }
    log.payload[8] = 0;
    log.payload[9] = 0;
    log.check = 0;
    log.pad = 0xa5; // wire record layout matches JournalRecord byte for byte
    const uint16_t index=journalLength();
    if(!journalAppendEncoded(reinterpret_cast<const uint8_t *>(&log))) return false;
    replayIndex=index; replay(log);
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
    bool legacy = false;
    active = 0;
    // Reuse the compaction buffer for both headers. Keep the version and
    // generation only for the latest committed page, including wraparound.
    for (uint16_t base = STORE_A; base <= STORE_B; base += STORE_B - STORE_A) {
        flash.readBytes(base, scratch, 16);
        if (word(scratch) != 0x4743 || word(scratch + 14) != 0x5aa5) continue;
        const uint16_t next = word(scratch + 4);
        if (active && static_cast<int16_t>(next - generation) <= 0) continue;
        active = base;
        generation = next;
        legacy = scratch[2] != SAVE_VERSION;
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
    // are asserted in SaveFile.hpp. Never read erased v3 padding as progress.
    flash.readBytes(active+16,reinterpret_cast<uint8_t *>(&state),SAVE_SNAPSHOT_BYTES);
    if (legacy) {
        state.progress = {};
        // The old ferry deck (160..167, 96..99) is now empty space.
        if ((state.playerLocation & 0xfcf8u) == 0x60a0u)
            state.playerLocation = 83u | (79u << 8);
    }
    memcpy(partySlots,state.partySlots,3);memcpy(partyHP,state.partyHP,3);
    return true;
}
bool storeRead(uint8_t slot, StoreRecord &out) {
    if(slot>=STORE_CAPACITY) return false;
    uint8_t entry,bytes[16];
    if(pendingEntry(slot,entry)) {
        flash.readBytes(4096+static_cast<uint16_t>(pending[entry].journal)*16,bytes,16);
        if(bytes[1]==3) empty(out);else storeRecordDecode(bytes+4,out);
    } else if(active) {
        flash.readBytes(storeRecordAddr(active,slot),bytes,8);storeRecordDecode(bytes,out);
    } else empty(out);
    return true;
}
uint8_t storeInstanceHP(const StoreRecord &record) {
    return record.hpEncoded ? record.hpEncoded - 1 : maxHP(record);
}
bool storeWrite(uint8_t slot,const StoreRecord &in) {
    uint8_t entry;
    if(slot>=STORE_CAPACITY || in.id==255 || (!pendingEntry(slot,entry) && pendingCount==16)) return false;
    return append(LogOp::StoreAdd,slot,&in);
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
    uint8_t entry;
    if(slot>=STORE_CAPACITY || (!pendingEntry(slot,entry) && pendingCount==16)) return false;
    return append(LogOp::StoreRemove,slot,nullptr);
}
bool storeAssign(uint8_t index,uint8_t slot,uint8_t hp) {
    // The three-entry party is live RAM state, not journal storage: the
    // checkpoint snapshot copies these arrays at save, and boot discards
    // unsaved state anyway. Setting them cannot refuse.
    if(index<3) { partySlots[index]=slot; partyHP[index]=hp; }
    return true;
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
SaveStep saveStepAdvance(SaveFile &state) {
    if(flash.busy()) return step;
    switch(step) {
    case SaveStep::PrepareSpare:
        memcpy(state.partySlots,partySlots,3);memcpy(state.partyHP,partyHP,3);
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
