#pragma once
#include <string.h>
#include <stddef.h>
#include "test.hpp"
#include "../src/engine/world/FieldSource.hpp"
#include "../src/engine/world/LureStation.hpp"
#include "../src/save/Compaction.hpp"
#include "../src/fxdata.h"
#include "../src/save/FlashBackend.hpp"
#include "../src/save/Journal.hpp"
#include "../src/save/SaveController.hpp"
#include "../src/engine/battle/BattlePresets.hpp"
#include "../src/creature/Creature.hpp"
#include "../src/creature/LevelCurve.hpp"
#include "../src/creature/Evolution.hpp"
#include "../src/flags/flag_bit_array.hpp"
#include "../src/globals.hpp"
#include "../src/item/Inventory.hpp"
#include "../src/item/KeyItems.hpp"
#include <Arduboy2.h>

namespace save_test_detail {
inline SaveFile snapshot(uint16_t location=0) {
    SaveFile state={};state.playerLocation=location;memset(state.partySlots,255,3);return state;
}
inline SaveStep save(SaveFile &state) {
    saveBegin();SaveStep result=SaveStep::Idle;
    for(uint16_t i=0;i<256 && saveInProgress();++i) result=saveStepAdvance(state);
    return result;
}
inline StoreRecord creature(uint16_t exp=27) { return {0,exp,2,{0,0,0},0}; }
inline void fresh() { flashFakeReset();storeFresh(); }
// One save's byte-write budget, derived from the published layout so a snapshot
// or capacity change moves the cut boundaries with it: erase 4096 + snapshot +
// 128 records + 14-byte header + 2-byte commit, then the journal erase.
constexpr int32_t SAVE_ERASE_CUT = 4096;
constexpr int32_t SAVE_SNAPSHOT_END_CUT = SAVE_ERASE_CUT + SAVE_SNAPSHOT_BYTES;
constexpr int32_t SAVE_MID_RECORD_CUT = SAVE_SNAPSHOT_END_CUT + 64;
constexpr int32_t SAVE_RECORDS_END_CUT = SAVE_SNAPSHOT_END_CUT + STORE_CAPACITY * STORE_RECORD_BYTES;
constexpr int32_t SAVE_HEADER_END_CUT = SAVE_RECORDS_END_CUT + 14;
constexpr int32_t SAVE_COMMIT_CUT = SAVE_HEADER_END_CUT + 2;
constexpr int32_t SAVE_SEQUENCE_END_CUT = SAVE_COMMIT_CUT + 4096;
// Compare one recovered checkpoint against an expected snapshot and all 128
// records through the production wire encoder, so every published byte is
// covered rather than only generation/count.
inline void expectCheckpoint(Test &test,const SaveFile &expected,const StoreRecord records[STORE_CAPACITY]) {
    SaveFile loaded=snapshot();
    test.assert(storeBoot(loaded),true,"checkpoint boots after the cut");
    uint8_t want[SAVE_SNAPSHOT_BYTES],got[SAVE_SNAPSHOT_BYTES];
    saveFileEncode(expected,0,want,SAVE_SNAPSHOT_BYTES);saveFileEncode(loaded,0,got,SAVE_SNAPSHOT_BYTES);
    for(uint8_t i=0;i<SAVE_SNAPSHOT_BYTES;++i) test.assert(got[i],want[i],"snapshot byte is the published authority");
    for(uint8_t i=0;i<STORE_CAPACITY;++i) {
        StoreRecord have={};
        test.assert(storeRead(i,have),true,"record slot readable");
        test.assert(have.id,records[i].id,"record id matches authority");
        test.assert(have.exp,records[i].exp,"record exp matches authority");
        test.assert(have.attackMask,records[i].attackMask,"record mask matches authority");
        test.assert(have.hpEncoded,records[i].hpEncoded,"record hp byte matches authority");
    }
}
// Test-only backend seeding: rewrite one committed checkpoint's generation so a
// valid current-format fixture can start at 0xFFFF. The bare header carries no
// checksum, so only the generation word needs patching.
inline void seedGeneration(uint16_t base,uint16_t generation) {
    const uint8_t header[2]={static_cast<uint8_t>(generation),static_cast<uint8_t>(generation>>8)};
    flashFakeSetBytes(base+4,header,2);
}
}
inline void CheckpointCollectionTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);fresh();
    SaveFile state=snapshot(0x1234);StoreRecord record=creature();uint8_t slot=255;
    test.assert(storeAdd(record,slot),true,"first instance add");test.assert(slot,0,"first stable slot");
    test.assert(storeAssign(0,slot,17),true,"party references instance");
    record.exp=125;test.assert(storeAdd(record,slot),true,"duplicate species add");test.assert(slot,1,"duplicate owns separate slot");
    test.assert(storeRead(127,record),true,"last empty slot readable");test.assert(record.id,255,"empty is canonical tombstone");
    test.assert(storeRead(128,record),false,"out of range refused");
    test.assert(save(state),SaveStep::Done,"coherent save completes");
    SaveFile loaded=snapshot();test.assert(storeBoot(loaded),true,"power cycle selects checkpoint");
    test.assert(loaded.playerLocation,0x1234,"snapshot location shares checkpoint");
    test.assert(loaded.partySlots[0],0,"party stable reference restored");
    test.assert(loaded.partyHP[0],17,"assignment HP restored explicitly");
    test.assert(storeRead(1,record),true,"duplicate restored");test.assert(record.exp,125,"duplicate experience retained");
    Creature instance;instance.load(record);test.assert(instance.level,levelFromExp(125),"derived level restored");
    test.assert(journalCount(),0,"journal erased after coherent publication");
    // Bare contract: assignments are accepted without runtime validation; the
    // tests own the well-formedness checks, so every combination is accepted.
    test.assert(storeAssign(0,1,11),true,"new occupant carries explicit HP");
    test.assert(storePartyHP(0),11,"old occupant HP is replaced");
    test.assert(storeAssign(1,1,11),true,"duplicate reference accepted (tests own validation)");
    test.assert(storeAssign(0,255,1),true,"unassignment accepted (tests own validation)");
    test.assert(storeAssign(0,1,255),true,"above-max HP accepted (tests own validation)");
    test.assert(storeBoot(loaded),true,"reboot clears the journal and replays nothing");
    test.assert(loaded.partySlots[0],0,"unsaved assignment is lost on reboot");
    test.assert(loaded.partyHP[0],17,"snapshot HP stays authoritative after reboot");
    test.assert(storeRemove(1),true,"party slot removal accepted (tests own validation)");
    test.assert(storeRecordAddr(8192,127),8192+1208,"slot127 starts at1216 minus8");
    test.assert(flashFakeData()[8192+9],0,"cleanup byte stays zero");
    suite.addTest(test);
}
inline void BoxedInstanceHPTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);fresh();
    SaveFile state=snapshot();StoreRecord first=creature(27),duplicate=creature(30);
    uint8_t a=255,b=255;
    first.hpEncoded=1;duplicate.hpEncoded=19; // KO and 18 HP, distinct instances.
    test.assert(storeAdd(first,a),true,"add KO instance");
    test.assert(storeAdd(duplicate,b),true,"add injured duplicate");
    test.assert(a,0,"first stable instance slot");test.assert(b,1,"duplicate stable instance slot");
    test.assert(storeInstanceHP(first),0,"encoded one represents KO");
    test.assert(storeInstanceHP(duplicate),18,"encoded HP subtracts one");
    StoreRecord fullRecord=creature(27);
    Creature full;full.load(fullRecord);
    test.assert(storeInstanceHP(fullRecord),full.hp,"zero byte defaults to full HP");
    test.assert(save(state),SaveStep::Done,"boxed HP checkpoint completes");
    test.assert(flashFakeData()[8192+192+7],1,"checkpoint persists KO encoding");
    test.assert(flashFakeData()[8192+200+7],19,"checkpoint persists duplicate encoding");
    SaveFile loaded=snapshot();test.assert(storeBoot(loaded),true,"boxed HP checkpoint reboots");
    StoreRecord restored={};test.assert(storeRead(a,restored),true,"KO instance reloads");
    test.assert(storeInstanceHP(restored),0,"KO remains zero after reboot");
    test.assert(storeRead(b,restored),true,"duplicate reloads");
    test.assert(storeInstanceHP(restored),18,"duplicate retains its own HP");

    // Unsaved journal records are cleared at boot: the checkpoint snapshot is
    // the sole authority, so record/assignment updates are lost on reboot.
    test.assert(storeAssign(0,a,12),true,"assign KO instance with explicit current HP");
    test.assert(save(loaded),SaveStep::Done,"assignment snapshot publishes");
    restored=creature(27); // default full HP
    test.assert(storeWrite(a,restored),true,"full-HP record update appended");
    test.assert(storeBoot(loaded),true,"reboot clears the journal");
    test.assert(loaded.partyHP[0],12,"unsaved record update is lost on reboot");
    restored.hpEncoded=8; // actual 7 HP
    test.assert(storeWrite(a,restored),true,"new encoded HP update appended");
    test.assert(storeBoot(loaded),true,"reboot clears the journal again");
    test.assert(loaded.partyHP[0],12,"unsaved HP update is lost on reboot");
    test.assert(storeAssign(0,a,5),true,"later assignment carries newer HP");
    test.assert(storeBoot(loaded),true,"reboot clears the journal a third time");
    test.assert(loaded.partyHP[0],12,"unsaved assignment is lost on reboot");

    // Reassign the party slot between duplicate instances after mirroring the
    // outgoing member's KO HP, then checkpoint and recover both exact values.
    fresh();state=snapshot();first=creature(27);duplicate=creature(30);
    first.hpEncoded=1;duplicate.hpEncoded=19;a=b=255;
    test.assert(storeAdd(first,a),true,"seed outgoing KO duplicate");
    test.assert(storeAdd(duplicate,b),true,"seed incoming injured duplicate");
    test.assert(storeAssign(0,a,0),true,"assign outgoing KO member");
    test.assert(save(state),SaveStep::Done,"duplicate swap baseline");
    test.assert(storeWrite(a,first),true,"mirror outgoing KO HP before reassignment");
    test.assert(storeAssign(0,b,18),true,"assign incoming duplicate with its HP");
    test.assert(save(state),SaveStep::Done,"duplicate swap checkpoint");
    test.assert(storeBoot(loaded),true,"duplicate swap reboots");
    test.assert(loaded.partySlots[0],b,"incoming duplicate remains assigned");
    test.assert(loaded.partyHP[0],18,"incoming duplicate retains injured HP");
    test.assert(storeRead(a,restored),true,"outgoing duplicate survives swap");
    test.assert(storeInstanceHP(restored),0,"outgoing duplicate retains KO HP");
    test.assert(storeRead(b,restored),true,"incoming duplicate record survives swap");
    test.assert(storeInstanceHP(restored),18,"incoming duplicate retains independent HP");

    // The snapshot is authoritative for active party HP, even if a stored
    // creature still has the default full-HP encoding.
    StoreRecord member;
    for(uint8_t hpCase=0;hpCase<2;++hpCase) {
        fresh();state=snapshot();member=creature(27);member.hpEncoded=hpCase?1:13;
        a=255;test.assert(storeAdd(member,a),true,"seed checkpoint party");
        test.assert(storeAssign(0,a,hpCase?0:12),true,"seed snapshot party HP");
        test.assert(save(state),SaveStep::Done,"checkpoint baseline");
        const uint8_t zero=0;flashFakeSetBytes(8192+192+7,&zero,1);
        loaded=snapshot();test.assert(storeBoot(loaded),true,"default HP checkpoint boots");
        test.assert(loaded.partyHP[0],hpCase?0:12,"snapshot injury or KO persists");
        player=Player();test.assert(SaveController::load(),true,"party loads through controller");
        test.assert(player.creatureHPs[0],hpCase?0:12,"party HP remains authoritative");
    }
    suite.addTest(test);
}
inline void BoxedHPPublicationCutsTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);
    const int32_t cuts[]={0,SAVE_ERASE_CUT,SAVE_MID_RECORD_CUT,SAVE_HEADER_END_CUT-8,
                          SAVE_COMMIT_CUT-1,SAVE_COMMIT_CUT,SAVE_COMMIT_CUT+10,
                          SAVE_SEQUENCE_END_CUT,SAVE_SEQUENCE_END_CUT+1};
    for(int32_t cut:cuts) {
        fresh();SaveFile state=snapshot();StoreRecord member=creature();
        member.hpEncoded=13;uint8_t slot=255;
        test.assert(storeAdd(member,slot),true,"seed party instance with HP");
        test.assert(storeAssign(0,slot,12),true,"seed snapshot HP");
        test.assert(save(state),SaveStep::Done,"baseline HP checkpoint");
        member.hpEncoded=8;
        test.assert(storeWrite(slot,member),true,"publish newer instance HP to journal");
        flashFakeSetWriteLimit(cut);save(state);flashFakeSetWriteLimit(-1);
        SaveFile loaded=snapshot();test.assert(storeBoot(loaded),true,"HP cut reboots");
        const uint8_t committed=cut>=SAVE_COMMIT_CUT?7:12;
        test.assert(loaded.partyHP[0],committed,"party HP follows checkpoint authority");
        StoreRecord restored={};test.assert(storeRead(slot,restored),true,"cut record readable");
        test.assert(storeInstanceHP(restored),committed,"record HP follows checkpoint authority");
        test.assert(storeBootFailed(),false,"HP cut does not fail closed");
    }
    // A torn write is accepted (no write verification) and the pending record
    // folds into the next explicit save; the checkpoint is the authority.
    fresh();SaveFile state=snapshot();StoreRecord member=creature();member.hpEncoded=13;
    uint8_t slot=255;test.assert(storeAdd(member,slot),true,"seed dirty-tail instance");
    test.assert(storeAssign(0,slot,12),true,"seed dirty-tail party HP");
    test.assert(save(state),SaveStep::Done,"dirty-tail baseline checkpoint");
    member.hpEncoded=8;flashFakeSetWriteLimit(15);
    test.assert(storeWrite(slot,member),true,"torn HP write is accepted without verification");
    flashFakeSetWriteLimit(-1);
    test.assert(save(state),SaveStep::Done,"explicit save folds the torn pending record");
    SaveFile loaded=snapshot();test.assert(storeBoot(loaded),true,"dirty-tail save reboots");
    test.assert(loaded.partyHP[0],7,"pending record HP folds into the checkpoint");
    StoreRecord restored={};test.assert(storeRead(slot,restored),true,"dirty-tail record readable");
    test.assert(storeInstanceHP(restored),7,"folded record HP agrees with the pending write");
    suite.addTest(test);
}
inline void SaveControllerCaptureHPCutsTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);
    const int32_t cuts[]={SAVE_COMMIT_CUT-1,SAVE_COMMIT_CUT};
    for(int32_t cut:cuts) {
        fresh();SaveFile state=snapshot();StoreRecord member=creature();member.hpEncoded=13;
        uint8_t slot=255;test.assert(storeAdd(member,slot),true,"seed full-log party instance");
        test.assert(storeAssign(0,slot,12),true,"seed full-log snapshot HP");
        test.assert(save(state),SaveStep::Done,"full-log baseline checkpoint");
        member.hpEncoded=0;
        for(uint16_t i=0;i<JOURNAL_CAPACITY;++i) {
            JournalRecord log={};log.seq=static_cast<uint8_t>(i);
            log.op=static_cast<uint8_t>(LogOp::StoreAdd);log.slot=slot;
            storeRecordEncode(member,log.payload);
            uint8_t bytes[JOURNAL_RECORD_BYTES];
            test.assert(journalEncode(log,bytes),true,"encode full-journal HP update");
            flashFakeSetBytes(save_log+i*JOURNAL_RECORD_BYTES,bytes,sizeof(bytes));
        }
        test.assert(journalCount(),JOURNAL_CAPACITY,"journal reaches all 256 records");
        player=Player();player.party[0].load(member);player.creatureHPs[0]=7;
        flashFakeSetWriteLimit(cut);
        SaveController::begin(GameState_t::WORLD);
        test.assert(journalCount(),JOURNAL_CAPACITY,"HP-only capture adds no journal record at capacity");
        for(uint16_t i=0;i<256 && saveInProgress();++i) SaveController::advance();
        flashFakeSetWriteLimit(-1);
        SaveFile loaded=snapshot();test.assert(storeBoot(loaded),true,"full-log capture cut reboots");
        const uint8_t expected=cut>=SAVE_COMMIT_CUT?7:12;
        test.assert(loaded.partyHP[0],expected,"capture HP publishes with checkpoint commit");
        StoreRecord restored={};test.assert(storeRead(slot,restored),true,"full-log record readable");
        if(cut>=SAVE_COMMIT_CUT) test.assert(restored.hpEncoded,8,"committed capture mirrors record HP");
    }
    // A valid prefix plus dirty tail blocks SaveController's HP append. The
    // compacted snapshot/record pair still publishes atomically.
    const int32_t dirtyCuts[]={SAVE_COMMIT_CUT-1,SAVE_COMMIT_CUT};
    for(int32_t cut:dirtyCuts) {
        fresh();SaveFile state=snapshot();StoreRecord member=creature();member.hpEncoded=13;
        uint8_t slot=255;test.assert(storeAdd(member,slot),true,"seed dirty-tail party instance");
        test.assert(storeAssign(0,slot,12),true,"seed dirty-tail snapshot HP");
        test.assert(save(state),SaveStep::Done,"dirty-tail baseline checkpoint");
        member.hpEncoded=0;test.assert(storeWrite(slot,member),true,"publish full-HP prefix");
        member.hpEncoded=8;flashFakeSetWriteLimit(15);
        test.assert(storeWrite(slot,member),true,"torn HP write is accepted without verification");
        flashFakeSetWriteLimit(-1);
        player=Player();player.party[0].load(member);player.creatureHPs[0]=7;
        flashFakeSetWriteLimit(cut);SaveController::begin(GameState_t::WORLD);
        test.assert(journalCount(),1,"replay scan stops at the torn tail");
        for(uint16_t i=0;i<256 && saveInProgress();++i) SaveController::advance();
        flashFakeSetWriteLimit(-1);
        SaveFile loaded=snapshot();test.assert(storeBoot(loaded),true,"dirty-tail capture cut reboots");
        const uint8_t expected=cut>=SAVE_COMMIT_CUT?7:12;
        test.assert(loaded.partyHP[0],expected,"dirty-tail capture obeys checkpoint authority");
        StoreRecord restored={};test.assert(storeRead(slot,restored),true,"dirty-tail capture record readable");
        if(cut>=SAVE_COMMIT_CUT) test.assert(restored.hpEncoded,8,"dirty-tail candidate mirrors live HP");
    }
    suite.addTest(test);
}
// Named full-journal proof: a real journal at all 256 records still folds into
// one explicit checkpoint without appending anything. Party HP is folded into
// the matching spare-sector record from the captured snapshot, and a refused
// dirty tail is cleared by the next explicit save. Every recovered byte of the
// 176-byte snapshot and all 128 records is compared.
inline void FullJournalSaveTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);
    StoreRecord expectedRecords[STORE_CAPACITY];
    for(uint8_t i=0;i<STORE_CAPACITY;++i) { memset(&expectedRecords[i],0,sizeof(StoreRecord)); expectedRecords[i].id=255; }
    fresh();SaveFile state=snapshot(0x0f0f);
    uint8_t slots[16];
    for(uint8_t i=0;i<16;++i) {
        StoreRecord record=creature(static_cast<uint16_t>(20+i));
        record.id=i;record.attackMask=static_cast<uint8_t>(i&0x1f);record.hpEncoded=static_cast<uint8_t>(i+2);
        test.assert(storeAdd(record,slots[i]),true,"seed full-journal slot");
        test.assert(slots[i],i,"full-journal slot is stable");
        expectedRecords[i]=record;
    }
    test.assert(storeAssign(0,slots[0],5),true,"full-journal party assignment");
    uint8_t updates[16]={};
    while(!journalFull())
        for(uint8_t i=0;i<16 && !journalFull();++i) {
            const uint8_t next=static_cast<uint8_t>(updates[i]+1);
            StoreRecord record=creature(static_cast<uint16_t>(20+i+next));
            record.id=i;record.attackMask=static_cast<uint8_t>((i+next)&0x1f);
            record.hpEncoded=static_cast<uint8_t>(i+2+next);
            test.assert(storeWrite(slots[i],record),true,"fill the journal to capacity");
            updates[i]=next;
            expectedRecords[i]=record;
        }
    test.assert(journalCount(),JOURNAL_CAPACITY,"journal holds all 256 records");
    test.assert(storeWrite(slots[0],creature()),false,"full journal refuses another append");
    storeSetPartyHP(0,5);
    test.assert(save(state),SaveStep::Done,"explicit save completes at full capacity");
    test.assert(journalCount(),0,"full journal is erased by the checkpoint");
    expectedRecords[0].hpEncoded=6; // runtime party HP 5 folds in without an append
    expectCheckpoint(test,state,expectedRecords);
    test.assert(storeWrite(slots[3],expectedRecords[3]),true,"journal accepts appends after the fold");

    // A refused dirty tail is also cleared by the next explicit save; its valid
    // prefix folds and the torn record never publishes.
    fresh();state=snapshot(0x1010);
    for(uint8_t i=0;i<STORE_CAPACITY;++i) { memset(&expectedRecords[i],0,sizeof(StoreRecord)); expectedRecords[i].id=255; }
    StoreRecord prefix=creature(27);prefix.id=3;prefix.hpEncoded=9;
    uint8_t slot=255;test.assert(storeAdd(prefix,slot),true,"seed dirty-tail slot");
    test.assert(save(state),SaveStep::Done,"dirty-tail baseline checkpoint");
    StoreRecord torn=creature(77);torn.id=3;torn.hpEncoded=3;
    flashFakeSetWriteLimit(15);
    test.assert(storeWrite(slot,torn),true,"torn write is accepted without verification");
    flashFakeSetWriteLimit(-1);
    test.assert(save(state),SaveStep::Done,"explicit save folds the torn pending record");
    test.assert(journalCount(),0,"journal erased by the checkpoint");
    expectedRecords[slot]=torn;
    expectCheckpoint(test,state,expectedRecords);
    suite.addTest(test);
}
inline void CollectionCapacityTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);fresh();SaveFile state=snapshot();
    StoreRecord record=creature();uint8_t slot=255;
    for(uint8_t i=0;i<STORE_CAPACITY;++i) {
        test.assert(storeAdd(record,slot),true,"bounded instance add");test.assert(slot,i,"stable allocation");
        if(i%16==15) test.assert(save(state),SaveStep::Done,"explicit batch save");
    }
    test.assert(storeAdd(record,slot),false,"full128 refuses overwrite");
    test.assert(storeBoot(state),true,"full checkpoint loads");
    test.assert(storeRead(127,record),true,"last slot restores");test.assert(record.id,0,"slot127 occupied");
    test.assert(storeRemove(127),true,"unreferenced last slot tombstone");
    test.assert(storeAdd(record,slot),true,"tombstone reused");test.assert(slot,127,"no slot squeeze");
    suite.addTest(test);
}
inline void CheckpointCutTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);
    // Byte-write-budget boundaries of one save, one per observable publication
    // phase (erase 4096 + snapshot 176 + records 1024 + header 14 + commit 2 +
    // journal-erase 4096 = 9400). The bare sequence has no blank or read-back
    // verification steps, so the write budget is identical.
    const int32_t cuts[]={0,SAVE_ERASE_CUT,SAVE_ERASE_CUT+SAVE_SNAPSHOT_BYTES/2,
                          SAVE_SNAPSHOT_END_CUT,SAVE_MID_RECORD_CUT,SAVE_RECORDS_END_CUT,
                          SAVE_HEADER_END_CUT-8,SAVE_HEADER_END_CUT,SAVE_HEADER_END_CUT+1,
                          SAVE_COMMIT_CUT,SAVE_COMMIT_CUT+10,SAVE_SEQUENCE_END_CUT,
                          SAVE_SEQUENCE_END_CUT+1};
    const uint8_t emptyMask=0;
    uint8_t expectedSnapshot[SAVE_SNAPSHOT_BYTES];
    saveFileEncode(snapshot(0),0,expectedSnapshot,SAVE_SNAPSHOT_BYTES);
    for(int32_t cut:cuts) {
        fresh();SaveFile state=snapshot(11);test.assert(save(state),SaveStep::Done,"baseline checkpoint");
        StoreRecord record=creature();uint8_t slot;test.assert(storeAdd(record,slot),true,"postcheckpoint mutation");
        state.flags[16]=1; // First flag beyond the 128-bit bank.
        state.lastHealer = 0x6213;
        state.flags[29]=0x80; // Highest quest flag publishes with this checkpoint.
        state.playerLocation=22;flashFakeSetWriteLimit(cut);save(state);flashFakeSetWriteLimit(-1);
        SaveFile loaded=snapshot();test.assert(storeBoot(loaded),true,"cut reboots into valid state");
        const uint16_t expectedLocation=cut>=SAVE_COMMIT_CUT ? 22 : 11;
        test.assert(loaded.playerLocation,expectedLocation,"commit markers define snapshot authority");
        expectedSnapshot[0]=static_cast<uint8_t>(expectedLocation);
        expectedSnapshot[1]=static_cast<uint8_t>(expectedLocation>>8);
        expectedSnapshot[18]=cut>=SAVE_COMMIT_CUT ? 1 : 0;
        expectedSnapshot[31]=cut>=SAVE_COMMIT_CUT ? 0x80 : 0;
        expectedSnapshot[offsetof(SaveFile, lastHealer)] = cut >= SAVE_COMMIT_CUT ? 0x13 : 0;
        expectedSnapshot[offsetof(SaveFile, lastHealer) + 1] = cut >= SAVE_COMMIT_CUT ? 0x62 : 0;
        uint8_t loadedSnapshot[SAVE_SNAPSHOT_BYTES];saveFileEncode(loaded,0,loadedSnapshot,SAVE_SNAPSHOT_BYTES);
        test.assert(memcmp(loadedSnapshot,expectedSnapshot,SAVE_SNAPSHOT_BYTES),0,"complete 176-byte snapshot matches authority");
        for(uint8_t i=0;i<STORE_CAPACITY;++i) {
            StoreRecord got;test.assert(storeRead(i,got),true,"cut slot readable");
            const bool added=cut>=SAVE_COMMIT_CUT && i==slot;
            test.assert(got.id,added?record.id:static_cast<uint8_t>(255),"cut record id");
            test.assert(got.exp,added?record.exp:static_cast<uint16_t>(0),"cut record exp");
            test.assert(got.attackMask,added?record.attackMask:emptyMask,"cut record mask");
        }
        test.assert(storeBootFailed(),false,"cut cleanup completed");
    }
    fresh();SaveFile state=snapshot();flashFakeSetWriteLimit(SAVE_MID_RECORD_CUT);save(state);flashFakeSetWriteLimit(-1);
    test.assert(storeBoot(state),false,"interrupted first save resets safely");test.assert(storeBootFailed(),false,"no committed save existed");
    test.assert(save(state),SaveStep::Done,"first save retried after reset");
    // Boot spends three backend reads: two 16-byte page headers and one 176-byte
    // snapshot transfer. The retired second 32-byte tail transfer is gone.
    fresh();SaveFile oneShot=snapshot();
    test.assert(save(oneShot),SaveStep::Done,"read accounting baseline");
    SaveFile recovered=snapshot();
    const uint32_t calls=flashFakeReadCount(),bytes=flashFakeReadBytes();
    test.assert(storeBoot(recovered),true,"read accounting boots");
    test.assert(flashFakeReadCount()-calls,3,"boot issues two header reads and one snapshot read");
    test.assert(flashFakeReadBytes()-bytes,16+16+SAVE_SNAPSHOT_BYTES,"boot reads one 176-byte snapshot");
    // Bad magic invalidates the checkpoint.
    uint8_t bad=0x42;flashFakeSetBytes(8192+0,&bad,1);
    test.assert(storeBoot(state),false,"corrupt magic header treated as fresh");test.assert(storeBootFailed(),false,"magic corruption does not fail closed");
    suite.addTest(test);
}
inline void JournalDecodeTest(TestSuite &suite) {
    Test test(__func__);
    uint8_t bytes[JOURNAL_RECORD_BYTES];
    memset(bytes, 0xff, sizeof(bytes));
    JournalRecord decoded = {};
    test.assert(journalDecode(bytes, decoded), false, "blank record is not committed");
    bytes[3] = 0x27;
    test.assert(journalDecode(bytes, decoded), false, "dirty record without marker is not committed");
    JournalRecord authored = {};
    authored.seq = 19;
    authored.op = static_cast<uint8_t>(LogOp::StoreAdd);
    authored.slot = 0x1234;
    authored.payload[0] = 0x5a;
    uint8_t committed[JOURNAL_RECORD_BYTES];
    test.assert(journalEncode(authored, committed), true, "record encoder publishes marker");
    test.assert(journalDecode(committed, decoded), true, "committed record decodes");
    test.assert(decoded.seq, authored.seq, "decoded sequence matches");
    test.assert(decoded.op, authored.op, "decoded operation matches");
    test.assert(decoded.slot, authored.slot, "decoded slot matches");
    test.assert(decoded.payload[0], authored.payload[0], "decoded payload matches");
    committed[14] ^= 1;
    test.assert(journalDecode(committed, decoded), true, "check byte is ignored by the bare decoder");
    committed[15] ^= 1;
    test.assert(journalDecode(committed, decoded), false, "pad byte gates decode");
    suite.addTest(test);
}
inline void JournalPublicationTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);fresh();
    StoreRecord record=creature();flashFakeSetWriteLimit(15);
    test.assert(storeWrite(0,record),true,"torn write is accepted without verification");flashFakeSetWriteLimit(-1);
    test.assert(journalCount(),0,"torn marker stops replay");
    test.assert(storeWrite(0,record),true,"next append lands past the torn record");
    SaveFile state=snapshot();test.assert(save(state),SaveStep::Done,"explicit save clears torn tail");
    for(uint8_t i=0;i<16;++i) test.assert(storeWrite(i,record),true,"pending index bounded write");
    const uint16_t count=journalCount();test.assert(storeWrite(16,record),false,"17th distinct slot refused");
    test.assert(journalCount(),count,"refusal precedes publication");
    test.assert(storeWrite(0,record),true,"repeated slot replaces index entry");
    fresh();state=snapshot();test.assert(save(state),SaveStep::Done,"overflow baseline checkpoint");
    for(uint8_t i=0;i<17;++i) {
        JournalRecord log={};log.op=2;log.slot=i;storeRecordEncode(record,log.payload);
        test.assert(journalAppend(log),true,"crafted committed log prefix");
    }
    test.assert(storeBoot(state),true,"overflow log still boots");
    test.assert(storeBootFailed(),false,"boot index overflow is capped, not fatal");
    test.assert(journalLength(),static_cast<uint16_t>(0),"boot erased the crafted journal");
    StoreRecord out={};
    test.assert(storeRead(0,out),true,"first crafted slot reads the checkpoint");
    test.assert(out.id,255,"unsaved crafted records are lost on reboot");
    test.assert(storeRead(16,out),true,"17th crafted slot is readable");
    test.assert(out.id,255,"capped slot reads the empty checkpoint record");
    suite.addTest(test);
}
inline void ShippingSaveRestoreTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);fresh();player.basic();SaveController::seedParty();
    extern SaveFile saveState;
    gameState.playerLocation=0x4321;player.creatureHPs[0]=17;
    for (uint8_t i = 0; i < sizeof(saveState.lureBookReserved); ++i)
        saveState.lureBookReserved[i] = static_cast<uint8_t>(0x40 + i);
    SaveController::begin(GameState_t::WORLD);
    for(uint16_t i=0;i<256 && saveInProgress();++i) SaveController::advance();
    gameState.playerLocation=0;player.creatureHPs[0]=0;
    memset(saveState.lureBookReserved, 0, sizeof(saveState.lureBookReserved));
    test.assert(SaveController::load(),true,"shipping load works");
    test.assert(gameState.playerLocation,0x4321,"shipping location restored");
    test.assert(player.creatureHPs[0],17,"shipping HP restored");
    test.assert(player.party[0].level,LEVEL_MAX,"party level reconstructed at cap");
    for (uint8_t i = 0; i < sizeof(saveState.lureBookReserved); ++i)
        test.assert(saveState.lureBookReserved[i], static_cast<uint8_t>(0x40 + i),
                    "lure book ledger restores from snapshot");
    suite.addTest(test);
}
inline void SaveFlagExtentTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);fresh();player.basic();SaveController::seedParty();
    // Live flags are the snapshot bytes: set first and last generated
    // bytes in place and prove capture/load round-trip with no copy.
    constexpr auto lastFlag = sizeof(FLAG_BIT_ARRAY) - 1;
    memset(saveState.flags, 0, sizeof(saveState.flags));
    saveState.flags[0] = 0x5a;
    saveState.flags[lastFlag] = 0x81;
    SaveController::begin(GameState_t::WORLD);
    for(uint16_t i=0;i<256 && saveInProgress();++i) SaveController::advance();
    SaveFile stored = {};
    test.assert(saveFileLoad(stored),true,"flag snapshot commits with adjacent byte set");
    test.assert(stored.flags[0],0x5a,"generated flag byte is captured");
    test.assert(stored.flags[lastFlag],0x81,"last generated flag byte is captured");
    for(uint8_t i=sizeof(FLAG_BIT_ARRAY);i<sizeof(stored.flags);++i)
        test.assert(stored.flags[i],0,"unused save flag bytes stay canonical zero");
    saveState.flags[0] = saveState.flags[lastFlag] = 0;
    test.assert(SaveController::load(),true,"flag snapshot loads");
    test.assert(saveState.flags[0],0x5a,"generated flag byte is restored");
    test.assert(saveState.flags[lastFlag],0x81,"last generated flag byte is restored");

    saveState.flags[0] = 0x69;
    SaveController::begin(GameState_t::WORLD);
    for(uint16_t i=0;i<256 && saveInProgress();++i) SaveController::advance();
    test.assert(saveFileLoad(stored),true,"generated flag pointer snapshot commits");
    for(uint8_t i=sizeof(FLAG_BIT_ARRAY);i<sizeof(stored.flags);++i)
        test.assert(stored.flags[i],0,"generated pointer leaves reserved flag bytes zero");
    saveState.flags[0] = 0;
    test.assert(SaveController::load(),true,"generated flag pointer snapshot loads");
    test.assert(saveState.flags[0],0x69,"real generated flag byte round-trips");
    suite.addTest(test);
}
// All 30 saved bytes carry persistent story or discovery flags.
inline void QuestDiscoveryPersistenceTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);fresh();
    SaveFile state = snapshot(0x2345);
    for (uint8_t i = 23; i < STORY_FLAG_BYTES; ++i) state.flags[i] = 0xa5 + i;
    state.lastHealer = 0x6213;
    test.assert(save(state), SaveStep::Done, "first generation commits");
    test.assert(SaveController::load(), true, "first generation loads");
    saveState.flags[0] = 0x5a;
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) SaveController::advance();
    SaveFile stored = {};
    test.assert(saveFileLoad(stored), true, "second generation loads");
    test.assert(stored.flags[0], 0x5a, "story flag updated");
    for (uint8_t i = 23; i < STORY_FLAG_BYTES; ++i)
        test.assert(stored.flags[i], state.flags[i], "quest discoveries retained");
    test.assert(stored.lastHealer, state.lastHealer, "rest destination retained");
    SaveController::applyWorldStart(false);
    test.assert(saveState.lastHealer, STARTER_HOME, "fresh recovery starts at home");
    test.assert(saveState.flags[29], 0, "fresh discoveries clear");
    suite.addTest(test);
}
// Force the committed generation to 0xFFFF on a real, valid current-format
// checkpoint, then save again and prove boot selects the wrapped generation 0
// as the newer checkpoint (signed 16-bit adjacency), not just test arithmetic.
inline void GenerationWrapTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);fresh();
    SaveFile state=snapshot(7);test.assert(save(state),SaveStep::Done,"pre-wrap checkpoint");
    seedGeneration(8192,0xFFFF);
    SaveFile reload=snapshot();test.assert(storeBoot(reload),true,"0xFFFF checkpoint boots");
    test.assert(reload.playerLocation,7,"seeded 0xFFFF checkpoint selected");
    reload.playerLocation=0x1234;test.assert(save(reload),SaveStep::Done,"wrap save completes");
    SaveFile wrapped=snapshot();test.assert(storeBoot(wrapped),true,"post-wrap boot");
    test.assert(wrapped.playerLocation,0x1234,"0xFFFF -> 0 selects the wrapped newer checkpoint");
    wrapped.playerLocation=0x5678;test.assert(save(wrapped),SaveStep::Done,"post-wrap continuation save");
    SaveFile after=snapshot();test.assert(storeBoot(after),true,"post-wrap continuation boot");
    test.assert(after.playerLocation,0x5678,"generation continues past the wrap");
    suite.addTest(test);
}
// Bounded live-read proof: a checkpoint miss reads exactly one 8-byte record and
// a pending-overlay hit reads exactly one 16-byte journal record; repeated reads
// of an unchanged slot stay one bounded read each (no journal rescan).
inline void LiveReadBoundedTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);fresh();
    SaveFile state=snapshot();StoreRecord record=creature();uint8_t slot=255;
    test.assert(storeAdd(record,slot),true,"seed instance");
    test.assert(save(state),SaveStep::Done,"seed checkpoint");
    StoreRecord out={};
    uint32_t calls=flashFakeReadCount(),bytes=flashFakeReadBytes();
    test.assert(storeRead(1,out),true,"checkpoint miss read");
    test.assert(flashFakeReadCount()-calls,1,"checkpoint miss performs one backend read");
    test.assert(flashFakeReadBytes()-bytes,8,"checkpoint miss reads one 8-byte record");
    StoreRecord pending=creature(41);
    test.assert(storeWrite(1,pending),true,"pending overlay write");
    calls=flashFakeReadCount();bytes=flashFakeReadBytes();
    test.assert(storeRead(1,out),true,"pending overlay hit read");
    test.assert(flashFakeReadCount()-calls,1,"pending hit performs one backend read");
    test.assert(flashFakeReadBytes()-bytes,16,"pending hit reads one 16-byte journal record");
    test.assert(out.exp,41,"pending hit returns overlay value");
    calls=flashFakeReadCount();bytes=flashFakeReadBytes();
    test.assert(storeRead(1,out),true,"repeated read one");
    test.assert(storeRead(1,out),true,"repeated read two");
    test.assert(flashFakeReadCount()-calls,2,"repeated reads issue one call each");
    test.assert(flashFakeReadBytes()-bytes,32,"repeated reads stay 16 bytes each without rescan");
    suite.addTest(test);
}
// Player/SaveFile integration: byte-exact non-threshold XP, level-change
// threshold rewrite that leaves duplicates exact, slot/HP reassignment and
// empty-slot mapping, all through SaveController begin/advance/load.
inline void PlayerStoreIntegrationTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);
    StoreRecord stored=creature(0);
    fresh();
    StoreRecord first=creature(126);uint8_t slotA=255;
    test.assert(storeAdd(first,slotA),true,"seed non-threshold instance");
    test.assert(storeAssign(0,slotA,17),true,"party references instance");
    player=Player();player.party[0].load(first);player.creatureHPs[0]=17;
    SaveController::begin(GameState_t::WORLD);
    for(uint16_t i=0;i<256 && saveInProgress();++i) SaveController::advance();
    test.assert(gameState.state==GameState_t::WORLD,true,"non-threshold save completes");
    player=Player();test.assert(SaveController::load(),true,"non-threshold checkpoint reloads");
    test.assert(storeRead(slotA,stored),true,"stored instance readable");
    test.assert(stored.exp,126,"non-threshold XP preserved when level unchanged");
    test.assert(stored.id,first.id,"party instance id preserved");
    test.assert(stored.attackMask,first.attackMask,"party instance mask preserved");
    fresh();
    StoreRecord member=creature(126);uint8_t slot0=255;
    test.assert(storeAdd(member,slot0),true,"seed party instance");
    StoreRecord dup=creature(130);uint8_t slot1=255;
    test.assert(storeAdd(dup,slot1),true,"seed duplicate instance");
    test.assert(storeAssign(0,slot0,17),true,"party references party instance");
    player=Player();player.party[0].load(member);player.creatureHPs[0]=17;
    SaveController::begin(GameState_t::WORLD);
    for(uint16_t i=0;i<256 && saveInProgress();++i) SaveController::advance();
    test.assert(gameState.state==GameState_t::WORLD,true,"baseline checkpoint save completes");
    player=Player();test.assert(SaveController::load(),true,"baseline checkpoint reloads");
    test.assert(storeRead(slot0,stored),true,"leveled instance readable");
    test.assert(stored.exp,126,"baseline fractional XP survives reload");
    // As in awardWildXp, publish the live member only after the store accepts it.
    stored.exp=levelExpThreshold(6)+7;
    stored.attackMask=5;
    test.assert(storeWrite(slot0,stored),true,"journal level and kit before saving");
    player.party[0].load(stored);
    SaveController::begin(GameState_t::WORLD);
    for(uint16_t i=0;i<256 && saveInProgress();++i) SaveController::advance();
    test.assert(gameState.state==GameState_t::WORLD,true,"level-change save completes");
    player=Player();test.assert(SaveController::load(),true,"level-change checkpoint reloads");
    test.assert(storeRead(slot0,stored),true,"leveled instance readable after reload");
    test.assert(stored.exp,levelExpThreshold(6)+7,"level change preserves fractional XP");
    test.assert(player.party[0].level,6,"live level restored from XP");
    test.assert(player.party[0].attackMask,5,"learned moves restored");
    test.assert(storeRead(slot1,stored),true,"duplicate readable");
    test.assert(stored.exp,130,"duplicate keeps its exact fractional XP");
    fresh();
    StoreRecord a=creature(126);uint8_t s0=255;
    test.assert(storeAdd(a,s0),true,"seed first duplicate");
    StoreRecord b=creature(200);uint8_t s1=255;
    test.assert(storeAdd(b,s1),true,"seed second duplicate");
    test.assert(storeAssign(0,s0,17),true,"party references first");
    test.assert(storeAssign(0,s1,9),true,"explicit HP reassignment to second");
    player=Player();player.party[0].load(b);player.creatureHPs[0]=9;
    player.creatureHPs[2]=33; // deliberately nonzero live HP on an unassigned slot
    SaveController::begin(GameState_t::WORLD);
    for(uint16_t i=0;i<256 && saveInProgress();++i) SaveController::advance();
    SaveFile loaded={};test.assert(storeBoot(loaded),true,"reassignment checkpoint boots");
    test.assert(loaded.partySlots[0],s1,"reassigned party slot restored");
    test.assert(loaded.partyHP[0],9,"explicit reassignment HP restored");
    test.assert(loaded.partySlots[2],255,"empty party slot stays 255");
    test.assert(loaded.partyHP[2],0,"empty party slot stores canonical zero HP");
    player=Player();test.assert(SaveController::load(),true,"shipping load works");
    test.assert(storePartySlot(0),s1,"reassigned party slot restores after load");
    test.assert(player.party[0].id,b.id,"reassigned party identity restored");
    test.assert(player.creatureHPs[0],9,"reassigned party HP restores after load");
    test.assert(player.party[2].id,255,"empty entry restores id 255");
    test.assert(player.creatureHPs[2],0,"empty entry restores HP zero");
    suite.addTest(test);
}

inline void OldLevelRecordClampsOnLoadTest(TestSuite &suite) {
    using namespace save_test_detail;
    Test test(__func__);
    extern SaveFile saveState;
    fresh();
    StoreRecord record = creature(levelExpThreshold(LEVEL_MAX));
    record.hpEncoded = 0;
    uint8_t slot = 255;
    test.assert(storeAdd(record, slot), true, "seed max-level instance");
    test.assert(storeAssign(0, slot, 250), true, "seed oversized party HP");
    SaveFile state = snapshot();
    test.assert(save(state), SaveStep::Done, "write old checkpoint fixture");

    // Simulate a valid older v6 store whose level/HP exceed the new cap.
    record.exp = 65535;
    record.hpEncoded = 251;
    uint8_t wire[STORE_RECORD_BYTES];
    storeRecordEncode(record, wire);
    flashFakeSetBytes(storeRecordAddr(8192, slot), wire, sizeof(wire));
    const uint8_t oldSnapshotHP = 250;
    flashFakeSetBytes(8192 + 16 + offsetof(SaveFile, partyHP), &oldSnapshotHP, 1);

    player = Player();
    test.assert(SaveController::load(), true, "load older over-cap checkpoint");
    StoreRecord loaded = {};
    test.assert(storeRead(slot, loaded), true, "clamped record remains readable");
    test.assert(loaded.exp, levelExpThreshold(LEVEL_MAX), "old XP clamps to level 24");
    test.assert(player.party[0].level, LEVEL_MAX, "old party level clamps to 24");
    test.assert(player.creatureHPs[0], player.party[0].hp,
                "old snapshot HP clamps to the new maximum");
    test.assert(storePartyHP(0), player.party[0].hp,
                "party HP cache agrees with clamped live HP");
    test.assert(storeInstanceHP(loaded), player.party[0].hp,
                "old encoded HP reads clamped to the new maximum");
    suite.addTest(test);
}
// Empty-party initializer and restore (P01): seedEmptyParty publishes three
// canonical vacancies (id 255, level/moves/HP zero) that survive a checkpoint
// and reload as vacancies — no phantom member resurrects a stale identity.
inline void EmptyPartyPersistenceTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);
    fresh();player=Player();player.basic();SaveController::seedParty();
    player.creatureHPs[0]=7;
    SaveController::seedEmptyParty();
    for(uint8_t i=0;i<3;++i){
        test.assert(player.party[i].id,255,"empty initializer clears live id");
        test.assert(player.party[i].level,0,"empty initializer clears live level");
        test.assert(player.party[i].attackMask,0,"empty initializer clears live moves");
        test.assert(player.party[i].hp,0,"empty initializer clears live max HP");
        test.assert(player.creatureHPs[i],0,"empty initializer clears live HP");
        test.assert(storePartySlot(i),255,"empty initializer clears store slot");
        test.assert(storePartyHP(i),0,"empty initializer clears stored HP");
    }
    test.assert(player.canFight(),false,"empty party cannot fight");
    gameState.state=GameState_t::WORLD;
    SaveController::begin(GameState_t::WORLD);
    for(uint16_t i=0;i<256 && saveInProgress();++i) SaveController::advance();
    SaveFile loaded={};test.assert(storeBoot(loaded),true,"empty checkpoint boots");
    for(uint8_t i=0;i<3;++i){
        test.assert(loaded.partySlots[i],255,"empty checkpoint slot stays 255");
        test.assert(loaded.partyHP[i],0,"empty checkpoint HP stays zero");
    }
    // Stale live occupant identity must not survive reloading a vacancy.
    player=Player();player.basic();player.party[1].level=31;player.creatureHPs[1]=44;
    test.assert(SaveController::load(),true,"empty checkpoint reloads");
    for(uint8_t i=0;i<3;++i){
        test.assert(player.party[i].id,255,"reloaded vacancy id 255");
        test.assert(player.party[i].level,0,"reloaded vacancy level zero");
        test.assert(player.party[i].attackMask,0,"reloaded vacancy moves zero");
        test.assert(player.creatureHPs[i],0,"reloaded vacancy HP zero");
    }
    suite.addTest(test);
}
// Repair regression (reviewer finding): a live vacancy with a stale store
// mapping must publish slot 255 into the compaction party arrays, so the
// checkpoint cannot resurrect the stale record as a phantom member at HP 0
// (and CopyStore must not zero the boxed record's HP through the stale slot).
inline void VacancyCapturePublishTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);
    fresh();player=Player();player.basic();SaveController::seedParty();
    // Distinctive boxed HP on the record that is about to go stale.
    StoreRecord boxed={};test.assert(storeRead(1,boxed),true,"stale record readable");
    test.assert(boxed.id,player.party[1].id,"stale record is the live member species");
    boxed.hpEncoded=7;test.assert(storeWrite(1,boxed),true,"boxed HP pinned");
    test.assert(storeAssign(1,1,6),true,"stale mapping kept");
    const uint8_t leadId=player.party[0].id;
    player.clearSlot(1); // live vacancy; storePartySlot(1) still stale 1
    test.assert(storePartySlot(1),1,"mapping stale before capture");
    gameState.state=GameState_t::WORLD;
    SaveController::begin(GameState_t::WORLD);
    for(uint16_t i=0;i<256 && saveInProgress();++i) SaveController::advance();
    test.assert(storePartySlot(1),255,"capture publishes vacancy into compaction arrays");
    SaveFile loaded={};test.assert(storeBoot(loaded),true,"vacancy checkpoint boots");
    test.assert(loaded.partySlots[1],255,"checkpoint party slot stays 255");
    test.assert(loaded.partyHP[1],0,"checkpoint party HP stays zero");
    test.assert(loaded.partySlots[0],0,"occupied slot 0 mapping kept");
    test.assert(loaded.partySlots[2],2,"occupied slot 2 mapping kept");
    StoreRecord after={};test.assert(storeRead(1,after),true,"stale record still readable");
    test.assert(after.id,boxed.id,"boxed record identity preserved");
    test.assert(after.hpEncoded,static_cast<uint8_t>(7),"boxed record HP not zeroed by CopyStore");
    player=Player();player.basic();
    test.assert(SaveController::load(),true,"vacancy checkpoint reloads");
    test.assert(player.party[1].id,255,"reloaded slot is a vacancy, no phantom");
    test.assert(player.party[1].level,0,"reloaded vacancy level zero");
    test.assert(player.creatureHPs[1],0,"reloaded vacancy HP zero");
    test.assert(player.party[0].id,leadId,"neighbour slot identity untouched");
    test.assert(player.party[0].occupied(),true,"neighbour slot still occupied");
    suite.addTest(test);
}
// Check empty and populated bags, including the unused key bytes.
inline void PlayerBagPersistenceTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);
    test.assert(static_cast<uint8_t>(SAVE_VERSION), static_cast<uint8_t>(15), "current save version");
    test.assert(static_cast<uint8_t>(SAVE_SNAPSHOT_BYTES), static_cast<uint8_t>(176), "snapshot size is 176");
    test.assert(sizeof(SaveFile), static_cast<size_t>(176), "SaveFile is 176 bytes");
    test.assert(offsetof(SaveFile,progress), static_cast<size_t>(86), "progress wire offset");
    test.assert(offsetof(SaveFile,playerLocation), static_cast<size_t>(0), "location wire offset");
    test.assert(offsetof(SaveFile,flags), static_cast<size_t>(2), "flags wire offset");
    test.assert(offsetof(SaveFile,partySlots), static_cast<size_t>(32), "party slot wire offset");
    test.assert(offsetof(SaveFile,partyHP), static_cast<size_t>(35), "party HP wire offset");
    test.assert(offsetof(SaveFile,lureBookReserved), static_cast<size_t>(38), "reserved block wire offset");
    test.assert(offsetof(SaveFile,lures), static_cast<size_t>(49), "lures wire offset");
    test.assert(offsetof(SaveFile,consumables), static_cast<size_t>(73), "consumables wire offset");
    test.assert(offsetof(SaveFile,keyItems), static_cast<size_t>(81), "keyItems wire offset");
    test.assert(offsetof(SaveFile,coins), static_cast<size_t>(85), "coins wire offset");

    fresh();
    player=Player();
    item::inventoryClear(player.inventory);
    item::keyItemsClear(player.keyItems);
    item::inventoryAdd(player.inventory,item::ItemKind::Lure,item::lureId(2,1),7);
    item::inventoryAdd(player.inventory,item::ItemKind::Lure,item::lureId(0,2),3);
    item::inventoryAdd(player.inventory,item::ItemKind::Consumable,4,9);
    item::keyItemUnlock(player.keyItems,5);
    SaveController::begin(GameState_t::WORLD);
    for(uint16_t i=0;i<256 && saveInProgress();++i) SaveController::advance();
    test.assert(gameState.state==GameState_t::WORLD,true,"bag save completes");
    SaveFile stored={};
    test.assert(saveFileLoad(stored),true,"bag snapshot loads");
    test.assert(stored.lures[item::lureId(2,1)],static_cast<uint8_t>(7),"lure count captured");
    test.assert(stored.lures[item::lureId(0,2)],static_cast<uint8_t>(3),"second lure captured");
    test.assert(stored.consumables[4],static_cast<uint8_t>(9),"consumable count captured");
    test.assert(stored.keyItems[0],static_cast<uint8_t>(1u<<5),"runtime key byte captured");
    for(uint8_t i=1;i<4;++i) test.assert(stored.keyItems[i],static_cast<uint8_t>(0),"key extension byte stays zero");
    test.assert(stored.coins,static_cast<uint8_t>(0),"empty wallet byte reads zero");
    test.assert(saveFileValid(stored),true,"nonzero bag snapshot validates");

    player=Player();
    test.assert(SaveController::load(),true,"bag checkpoint reloads");
    test.assert(item::inventoryCount(player.inventory,item::ItemKind::Lure,item::lureId(2,1)),static_cast<uint8_t>(7),"live lure restored");
    test.assert(item::inventoryCount(player.inventory,item::ItemKind::Consumable,4),static_cast<uint8_t>(9),"live consumable restored");
    test.assert(item::keyItemUnlocked(player.keyItems,5),true,"live key unlocked restored");
    test.assert(item::battleInventory()==&player.inventory,true,"battle pointer names the one bag");

    fresh();
    player=Player();
    item::inventoryClear(player.inventory);
    item::keyItemsClear(player.keyItems);
    SaveController::begin(GameState_t::WORLD);
    for(uint16_t i=0;i<256 && saveInProgress();++i) SaveController::advance();
    SaveFile empty={};test.assert(saveFileLoad(empty),true,"empty-reserve snapshot loads");
    for(uint8_t i=0;i<24;++i) test.assert(empty.lures[i],static_cast<uint8_t>(0),"empty lure reserve stays zero");
    for(uint8_t i=0;i<8;++i) test.assert(empty.consumables[i],static_cast<uint8_t>(0),"empty consumable reserve stays zero");
    test.assert(empty.keyItems[0],static_cast<uint8_t>(0),"empty key byte stays zero");
    test.assert(saveFileValid(empty),true,"empty-reserve validates");
    item::inventoryAdd(player.inventory,item::ItemKind::Lure,item::lureId(1,0),4);
    test.assert(SaveController::load(),true,"empty-reserve loads through controller");
    test.assert(item::inventoryCount(player.inventory,item::ItemKind::Lure,item::lureId(1,0)),static_cast<uint8_t>(0),"empty reserve restores zero");

    SaveFile edge=snapshot();edge.lures[0]=item::COUNT_MAX;
    test.assert(saveFileValid(edge),true,"max count at a lure offset validates");
    edge.lures[0]=static_cast<uint8_t>(item::COUNT_MAX+1);
    test.assert(saveFileValid(edge),false,"count above max is refused");
    edge=snapshot();edge.keyItems[0]=0xff;
    test.assert(saveFileValid(edge),true,"runtime key byte 0 accepts any value");
    edge.keyItems[1]=0x01;
    test.assert(saveFileValid(edge),false,"key extension byte must stay zero");
    suite.addTest(test);
}
// Check the one-byte wallet through encoding and checkpoint publication.
inline void LureBookLedgerTest(TestSuite &suite) {
    using namespace save_test_detail;
    Test test(__func__);
    extern SaveFile saveState;
    fresh();
    player = Player();
    gameState.state = GameState_t::WORLD;
    SaveController::applyWorldStart(false);
    SaveController::seedEmptyParty();
    test.assert(item::lureFound(0), false, "new profile clears common discovery");
    test.assert(item::lureRouteUsed(0), false, "new profile clears route ledger");
    test.assert(worldProgress().defeated[0], static_cast<uint8_t>(0),
                "new profile clears live world progress");

    item::inventoryAdd(player.inventory, item::ItemKind::Lure, 0, 1);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, 12, 1);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, 22, 1);
    item::markLureRoute(0);
    item::markLureRoute(37);
    item::markLureRoute(38);
    worldProgress().defeated[0] = 0xA5;
    test.assert(item::lureFound(0), true, "positive common lure acquisition marks design");
    test.assert(item::lureFound(4), true, "positive special lure acquisition marks design");
    test.assert(item::lureFound(14), false, "unknown design is out of range");
    test.assert(item::lureRouteUsed(0), true, "first route is marked used");
    test.assert(item::lureRouteUsed(37), true, "last route is marked used");
    test.assert(item::lureRouteUsed(38), false, "route past range stays unused");

    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) SaveController::advance();
    memset(saveState.lureBookReserved, 0, sizeof(saveState.lureBookReserved));
    worldProgress() = {};
    LureStation::reset();
    test.assert(SaveController::load(), true, "lure book checkpoint reloads");
    test.assert(item::lureFound(0), true, "common discovery survives save");
    test.assert(item::lureFound(4), true, "special discovery survives save");
    test.assert(item::lureRouteUsed(0), true, "first route survives save");
    test.assert(item::lureRouteUsed(37), true, "last route survives save");
    test.assert(worldProgress().defeated[0], static_cast<uint8_t>(0xA5),
                "world progress restores from save");
    test.assert(item::heldLure(), LureStation::LURE_NONE,
                "no held lure after reloading");

    worldProgress().defeated[0] = 0xFF;
    SaveController::applyWorldStart(false);
    test.assert(item::lureFound(0), false, "fresh start clears saved discoveries");
    test.assert(item::lureFound(4), false, "fresh start clears special discoveries");
    test.assert(item::lureRouteUsed(37), false, "fresh start clears used routes");
    test.assert(worldProgress().defeated[0], static_cast<uint8_t>(0),
                "fresh start clears world progress");
    test.assert(item::heldLure(), LureStation::LURE_NONE,
                "fresh start clears station reservation");
    suite.addTest(test);
}

inline void CoinWalletContractTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);
    test.assert(static_cast<uint8_t>(SAVE_VERSION), static_cast<uint8_t>(15), "current save version");
    test.assert(static_cast<uint8_t>(SAVE_SNAPSHOT_BYTES), static_cast<uint8_t>(176), "snapshot size is 176");
    test.assert(offsetof(SaveFile,coins), static_cast<size_t>(85), "coins wire offset 85");
    test.assert(static_cast<uint8_t>(COIN_MAX), static_cast<uint8_t>(255), "coin cap is 255");

    // New save with a nonzero wallet: byte 85 encodes/decodes and drives the
    // checkpoint snapshot byte-for-byte.
    SaveFile paid=snapshot(0x2345);
    paid.coins=37;
    uint8_t wire[SAVE_SNAPSHOT_BYTES];
    saveFileEncode(paid,0,wire,SAVE_SNAPSHOT_BYTES);
    test.assert(wire[85],static_cast<uint8_t>(37),"coins encodes at wire byte 85");
    test.assert(wire[2],static_cast<uint8_t>(0),"no earlier byte shifts");
    SaveFile decoded={};
    saveFileDecode(wire,decoded);
    test.assert(decoded.coins,static_cast<uint8_t>(37),"coins decodes from wire byte 85");
    test.assert(decoded.playerLocation,0x2345,"location round-trips beside coins");
    test.assert(saveFileValid(decoded),true,"nonzero wallet validates");

    // Full explicit save/reload keeps the wallet byte with the snapshot.
    fresh();
    SaveFile state=snapshot(0x2345);state.coins=COIN_MAX;
    test.assert(save(state),SaveStep::Done,"max-wallet checkpoint completes");
    SaveFile loaded=snapshot();
    test.assert(storeBoot(loaded),true,"max-wallet checkpoint boots");
    test.assert(loaded.coins,COIN_MAX,"max wallet restored from snapshot");
    test.assert(loaded.playerLocation,0x2345,"location restored with wallet");
    test.assert(saveFileValid(loaded),true,"restored max wallet validates");
    suite.addTest(test);
}
// Ordinary new-game start. The shipping sketch's !restored branch installs the
// one Player bag, applies the authored "beta" preset and then seeds the
// collection. This mirrors that boot order and proves a valid restore keeps its
// own party instead of being overwritten by a fresh beta start.
inline void FreshBetaStartTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);
    const uint8_t betaSpecies[3]={0,3,6};
    const uint8_t betaMasks[3]={2,4,2};
    const uint16_t betaLocation=static_cast<uint16_t>((4u<<8)|12u); // (12,4)

    fresh();
    player=Player();
    battle::applyPlayerPreset(player,BattlePresets::beta);
    item::setBattleInventory(&player.inventory);
    SaveController::seedParty();
    gameState.playerLocation=betaLocation;
    for(uint8_t i=0;i<3;++i) {
        const uint8_t maxHP=player.party[i].hp;
        test.assert(player.party[i].id,betaSpecies[i],"fresh beta species");
        test.assert(player.party[i].level,3,"fresh beta level");
        test.assert(player.party[i].attackMask,betaMasks[i],"fresh beta authored moves");
        test.assert(player.creatureHPs[i],maxHP,"fresh beta starts at full HP");
        StoreRecord record={};
        test.assert(storeRead(i,record),true,"fresh beta stable instance");
        test.assert(record.id,betaSpecies[i],"fresh beta instance id");
        test.assert(record.exp,levelExpThreshold(3),"fresh beta instance level3 experience");
        test.assert(record.hpEncoded,static_cast<uint8_t>(maxHP+1),"fresh beta encoded full HP");
        test.assert(record.attackMask,betaMasks[i],"fresh beta instance moves");
        test.assert(storePartySlot(i),i,"fresh beta party names its stable instance");
        test.assert(storePartyHP(i),maxHP,"fresh beta party HP assignment");
    }
    test.assert(item::battleInventory()==&player.inventory,true,"fresh beta bag is the battle inventory");
    test.assert(item::inventoryNonZeroCount(player.inventory),0,"fresh beta bag starts empty");

    SaveController::begin(GameState_t::WORLD);
    for(uint16_t i=0;i<256 && saveInProgress();++i) SaveController::advance();
    player=Player();
    test.assert(SaveController::load(),true,"fresh beta checkpoint restores");
    test.assert(gameState.playerLocation,betaLocation,"fresh beta location round-trips");
    for(uint8_t i=0;i<3;++i) {
        test.assert(player.party[i].id,betaSpecies[i],"restored beta species");
        test.assert(player.party[i].level,3,"restored beta level");
    }

    fresh();player=Player();player.basic();SaveController::seedParty();
    gameState.playerLocation=0x4321;
    SaveController::begin(GameState_t::WORLD);
    for(uint16_t i=0;i<256 && saveInProgress();++i) SaveController::advance();
    player=Player();
    const bool restored=SaveController::load();
    test.assert(restored,true,"alternate party save restores");
    test.assert(gameState.playerLocation,0x4321,"alternate location retained");
    for(uint8_t i=0;i<3;++i)
        test.assert(player.party[i].id,i,"restored party is not overwritten by the beta start");
    test.assert(player.party[0].level,LEVEL_MAX,"restored level is not rewritten by the beta start");
    suite.addTest(test);
}
// A boxed (non-party) stable instance whose accepted stored experience has
// already reached its authored edge evolves in place on the collection
// transition. exp and slot are preserved; the species id becomes the explicit
// target and both the attack mask and HP are re-derived for the target at the
// same derived level, keeping a living instance's missing HP and leaving a KO
// instance KO. A refused write leaves the old species.
inline void BoxedEvolutionTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);
    const uint32_t targetOffset = static_cast<uint32_t>(Evolution::evolutionTarget - Evolution::evolutionSource);
    const uint32_t levelOffset = static_cast<uint32_t>(Evolution::evolutionLevel - Evolution::evolutionSource);
    fxDataFake::dataBase = Evolution::evolutionSource;
    memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    fxDataFake::dataBytes[0]=0;fxDataFake::dataBytes[1]=1;fxDataFake::dataBytes[2]=3;
    fxDataFake::dataBytes[3]=4;fxDataFake::dataBytes[4]=6;fxDataFake::dataBytes[5]=7;
    fxDataFake::dataBytes[targetOffset+0]=1;fxDataFake::dataBytes[targetOffset+1]=2;fxDataFake::dataBytes[targetOffset+2]=4;
    fxDataFake::dataBytes[targetOffset+3]=5;fxDataFake::dataBytes[targetOffset+4]=7;fxDataFake::dataBytes[targetOffset+5]=8;
    fxDataFake::dataBytes[levelOffset+0]=8;fxDataFake::dataBytes[levelOffset+1]=16;fxDataFake::dataBytes[levelOffset+2]=8;
    fxDataFake::dataBytes[levelOffset+3]=16;fxDataFake::dataBytes[levelOffset+4]=8;fxDataFake::dataBytes[levelOffset+5]=16;

    fresh();
    StoreRecord edge=creature(levelExpThreshold(8));edge.id=0;edge.attackMask=2;edge.hpEncoded=0;
    StoreRecord plain=creature(levelExpThreshold(8));plain.id=2;plain.attackMask=2;plain.hpEncoded=0;
    uint8_t edgeSlot=255,plainSlot=255;
    test.assert(storeAdd(edge,edgeSlot),true,"add the edge instance");
    test.assert(storeAdd(plain,plainSlot),true,"add the non-edge instance");
    test.assert(storeEvolve(edgeSlot),true,"the qualifying boxed instance evolves");
    StoreRecord evolved={};test.assert(storeRead(edgeSlot,evolved),true,"the evolved instance is readable");
    test.assert(evolved.id,1,"species 0 becomes its explicit target 1");
    recordSeen(0);
    recordSeen(3);
    test.assert(speciesStatus(0), uint8_t('O'), "original stays owned even when seen again");
    test.assert(speciesStatus(1), uint8_t('O'), "evolved form is owned");
    test.assert(speciesStatus(3), uint8_t('S'), "encounter alone counts as seen");
    uint8_t owned = 0;
    for (uint8_t i = 0; i < Creature::SPECIES_COUNT; ++i)
        owned += speciesStatus(i) == 'O';
    test.assert(owned, uint8_t(3), "owned total excludes seen-only");
    test.assert(evolved.exp,levelExpThreshold(8),"exp is preserved");
    test.assert(evolved.attackMask,18,"the target species adopts water and plant");
    test.assert(evolved.hpEncoded,0,"a full instance stays full after evolution");
    test.assert(storeEvolve(edgeSlot),false,"an evolved instance never re-evolves");
    test.assert(storeEvolve(plainSlot),false,"a species without an authored edge never evolves");
    StoreRecord held={};test.assert(storeRead(plainSlot,held),true,"the non-edge instance is readable");
    test.assert(held.id,2,"the non-edge species is unchanged");
    test.assert(storeEvolve(200),false,"an out-of-range slot is refused");

    StoreRecord dupA=creature(levelExpThreshold(8));dupA.id=3;dupA.attackMask=2;dupA.hpEncoded=0;
    StoreRecord dupB=dupA;
    uint8_t dupSlotA=255,dupSlotB=255;
    test.assert(storeAdd(dupA,dupSlotA),true,"add the first duplicate edge instance");
    test.assert(storeAdd(dupB,dupSlotB),true,"add the second duplicate edge instance");
    test.assert(dupSlotA!=dupSlotB,true,"duplicates occupy distinct slots");
    test.assert(storeEvolve(dupSlotA),true,"the first duplicate evolves");
    test.assert(storeEvolve(dupSlotB),true,"the second duplicate evolves");
    StoreRecord dupRead={};test.assert(storeRead(dupSlotA,dupRead),true,"the first duplicate is readable");
    test.assert(dupRead.id,4,"the first duplicate became its target");
    test.assert(storeRead(dupSlotB,dupRead),true,"the second duplicate is readable");
    test.assert(dupRead.id,4,"the second duplicate became its target");
    test.assert(dupRead.attackMask,12,"the evolved crab adopts the earth/fire kit (mask 4 -> 12)");

    fresh();
    StoreRecord low=creature(static_cast<uint16_t>(levelExpThreshold(8)-1));low.id=0;low.attackMask=2;low.hpEncoded=0;
    uint8_t lowSlot=255;
    test.assert(storeAdd(low,lowSlot),true,"add a below-edge instance");
    test.assert(storeEvolve(lowSlot),false,"a below-edge instance does not evolve");
    held={};test.assert(storeRead(lowSlot,held),true,"the below-edge instance is readable");
    test.assert(held.id,0,"the below-edge species is unchanged");

    fresh();
    StoreRecord snail=creature(levelExpThreshold(16));snail.id=1;snail.attackMask=2;snail.hpEncoded=0;
    StoreRecord squid=creature(levelExpThreshold(16));squid.id=7;squid.attackMask=2;squid.hpEncoded=0;
    uint8_t snailSlot=255,squidSlot=255;
    test.assert(storeAdd(snail,snailSlot),true,"add the snail chain link");
    test.assert(storeAdd(squid,squidSlot),true,"add the squid chain link");
    test.assert(storeEvolve(snailSlot),true,"the snail chain link evolves");
    test.assert(storeEvolve(squidSlot),true,"the squid chain link evolves");
    StoreRecord evSnail={},evSquid={};
    test.assert(storeRead(snailSlot,evSnail),true,"the evolved snail is readable");
    test.assert(evSnail.id,2,"species 1 becomes 2");
    test.assert(evSnail.attackMask,18,"the snail adopts the water/plant kit (mask 2 -> 18)");
    test.assert(storeRead(squidSlot,evSquid),true,"the evolved squid is readable");
    test.assert(evSquid.id,8,"species 7 becomes 8");
    test.assert(evSquid.attackMask,19,"the squid adopts spirit, water and plant");

    fresh();
    StoreRecord injured=creature(levelExpThreshold(8));injured.id=6;injured.attackMask=2;
    Creature c6;c6.load(injured);const uint8_t max6=c6.hp;
    injured.hpEncoded=static_cast<uint8_t>(max6-5+1); // five HP missing
    uint8_t injuredSlot=255;
    test.assert(storeAdd(injured,injuredSlot),true,"add an injured edge instance");
    test.assert(storeEvolve(injuredSlot),true,"the injured instance evolves");
    StoreRecord evInj={};test.assert(storeRead(injuredSlot,evInj),true,"the injured evolved instance is readable");
    test.assert(evInj.id,7,"species 6 becomes 7");
    Creature c7;c7.load(evInj);const uint8_t max7=c7.hp;
    test.assert(storeInstanceHP(evInj),static_cast<uint8_t>(max7-5),"missing HP is preserved across evolution");

    StoreRecord ko=creature(levelExpThreshold(8));ko.id=0;ko.attackMask=2;ko.hpEncoded=1; // KO
    uint8_t koSlot=255;
    test.assert(storeAdd(ko,koSlot),true,"add a KO edge instance");
    test.assert(storeEvolve(koSlot),true,"a KO edge instance still evolves");
    StoreRecord evKo={};test.assert(storeRead(koSlot,evKo),true,"the KO evolved instance is readable");
    test.assert(evKo.id,1,"the KO instance changes species");
    test.assert(storeInstanceHP(evKo),0,"a KO instance stays KO after evolution");

    // Refusal/retry: a saturated pending index refuses a fresh evolution write;
    // the old species is retained and the pending evolution retries once the
    // journal drains into a checkpoint.
    fresh();
    StoreRecord retry=creature(levelExpThreshold(8));retry.id=0;retry.attackMask=2;retry.hpEncoded=0;
    uint8_t retrySlot=255;
    test.assert(storeAdd(retry,retrySlot),true,"seed the retry instance");
    SaveFile base=snapshot();test.assert(save(base),SaveStep::Done,"commit the retry instance");
    StoreRecord filler=creature(27);
    for(uint8_t n=0;n<16;++n){uint8_t s=255;test.assert(storeAdd(filler,s),true,"fill the pending index");}
    test.assert(storeEvolve(retrySlot),false,"a saturated journal refuses the evolution");
    test.assert(speciesStatus(1), 0, "refused evolution does not unlock target");
    held={};test.assert(storeRead(retrySlot,held),true,"the refused instance is readable");
    test.assert(held.id,0,"a refused evolution keeps the old species");
    SaveFile drain=snapshot();test.assert(save(drain),SaveStep::Done,"the journal drains into a checkpoint");
    test.assert(storeEvolve(retrySlot),true,"the pending evolution retries after the drain");
    StoreRecord applied={};test.assert(storeRead(retrySlot,applied),true,"the retried instance is readable");
    test.assert(applied.id,1,"the retried evolution applies the target");
    suite.addTest(test);
}

// The bare save sequence never reports a failure: with verification removed,
// every cut either commits (commit marker written) or leaves the previous
// checkpoint authoritative. Input cannot restart or cancel an in-flight save.
inline void SaveAlwaysCompletesTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);
    auto drain=[&](){for(uint16_t i=0;i<256 && saveInProgress();++i) SaveController::advance();};
    auto cutSave=[&](int32_t cut){
        flashFakeSetWriteLimit(cut);SaveController::begin(GameState_t::WORLD);drain();
        flashFakeSetWriteLimit(-1);
    };

    // Cut before publication: the spare erase consumes the budget, no commit is
    // written, the previous checkpoint stays authoritative, and the sequence
    // still completes back into the world.
    fresh();
    SaveFile basePub=snapshot(0x1111);test.assert(save(basePub),SaveStep::Done,"pre-publication baseline checkpoint");
    gameState.state=GameState_t::WORLD;
    gameState.playerLocation=0x2222;
    cutSave(4096);
    test.assert(saveInProgress(),false,"pre-publication cut reaches a terminal step");
    test.assert(gameState.state,GameState_t::WORLD,"cut save returns to the world");
    test.assert(SaveController::load(),true,"cancel reloads the last checkpoint");
    test.assert(gameState.playerLocation,static_cast<uint16_t>(0x1111),"cut save does not claim persistence");
    // A clean retry publishes the live snapshot.
    gameState.playerLocation=0x2222;
    SaveController::begin(GameState_t::WORLD);drain();
    test.assert(SaveController::load(),true,"clean retry checkpoint loads");
    test.assert(gameState.playerLocation,static_cast<uint16_t>(0x2222),"clean retry publishes the live state");

    // Cut after the commit marker: the new checkpoint is authoritative even
    // though the journal cleanup was interrupted; boot finishes the cleanup.
    fresh();
    SaveFile baseCut=snapshot(0x4444);test.assert(save(baseCut),SaveStep::Done,"post-publication baseline checkpoint");
    gameState.state=GameState_t::WORLD;
    gameState.playerLocation=0x5555;
    cutSave(SAVE_COMMIT_CUT+10);
    test.assert(gameState.state,GameState_t::WORLD,"post-publication cut returns");
    test.assert(SaveController::load(),true,"post-publication checkpoint loads");
    test.assert(gameState.playerLocation,static_cast<uint16_t>(0x5555),
                "checkpoint published before the cut stays authoritative");

    // Busy frames cannot restart or cancel the in-flight sequence.
    fresh();
    gameState.state=GameState_t::WORLD;
    gameState.playerLocation=0x6666;
    SaveController::begin(GameState_t::WORLD);
    uint16_t busyFrames=0;
    while(saveInProgress() && busyFrames<256) {
        test.assert(gameState.state,GameState_t::SAVING,"busy save owns the state");
        if((busyFrames&1)==0){arduboy.currentButtonState=A_BUTTON;arduboy.previousButtonState=0;}
        else{arduboy.currentButtonState=B_BUTTON;arduboy.previousButtonState=0;}
        SaveController::advance();
        ++busyFrames;
    }
    arduboy.currentButtonState=0;arduboy.previousButtonState=0;
    test.assert(saveInProgress(),false,"busy input cannot restart or cancel the save");
    test.assert(gameState.state,GameState_t::WORLD,"busy save completes into the world");
    test.assert(SaveController::load(),true,"busy-save checkpoint loads");
    test.assert(gameState.playerLocation,static_cast<uint16_t>(0x6666),"busy save published the live state");
    suite.addTest(test);
}

// HP cut-matrix: a growth/evolution StoreRecord update is published through the
// journal and must survive a cut on either side of the checkpoint commit
// without inventing a heal. KO stays KO and exact experience is kept.
inline void EvolutionPublicationCutTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);
    const uint32_t targetOffset = static_cast<uint32_t>(Evolution::evolutionTarget - Evolution::evolutionSource);
    const uint32_t levelOffset = static_cast<uint32_t>(Evolution::evolutionLevel - Evolution::evolutionSource);
    const int32_t cuts[]={SAVE_COMMIT_CUT-1,SAVE_COMMIT_CUT};
    for(int32_t cut:cuts) {
        fxDataFake::dataBase = Evolution::evolutionSource;
        memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
        fxDataFake::dataBytes[0]=0;fxDataFake::dataBytes[1]=1;fxDataFake::dataBytes[2]=3;
        fxDataFake::dataBytes[targetOffset+0]=1;
        fxDataFake::dataBytes[levelOffset+0]=8;
        fresh();SaveFile state=snapshot(0x2020);
        StoreRecord edge=creature(levelExpThreshold(8));edge.id=0;edge.attackMask=2;edge.hpEncoded=1; // KO
        uint8_t slot=255;
        test.assert(storeAdd(edge,slot),true,"seed evolution candidate");
        test.assert(save(state),SaveStep::Done,"evolution baseline checkpoint");
        test.assert(storeEvolve(slot),true,"evolution journal update accepted");
        flashFakeSetWriteLimit(cut);save(state);flashFakeSetWriteLimit(-1);
        SaveFile loaded=snapshot();test.assert(storeBoot(loaded),true,"evolution cut reboots");
        StoreRecord got={};test.assert(storeRead(slot,got),true,"evolved record readable");
        test.assert(got.id,cut>=SAVE_COMMIT_CUT?1:0,"evolution follows checkpoint authority");
        test.assert(storeInstanceHP(got),0,"growth/evolution does not heal a KO instance");
        test.assert(got.exp,levelExpThreshold(8),"growth keeps the exact stored experience");
        test.assert(storeBootFailed(),false,"evolution cut stays recoverable");
    }
    suite.addTest(test);
}
// The one bag and the party share the 176-byte snapshot, so a cut before the
// commit must recover the previous bag AND party HP together, while a committed
// cut recovers both new values together. No mixed pair.
inline void InventoryPartyCheckpointTest(TestSuite &suite) {
    using namespace save_test_detail;Test test(__func__);
    const int32_t cuts[]={SAVE_COMMIT_CUT-1,SAVE_COMMIT_CUT};
    for(int32_t cut:cuts) {
        fresh();
        player=Player();player.basic();SaveController::seedParty();
        item::inventoryClear(player.inventory);item::keyItemsClear(player.keyItems);
        item::inventoryAdd(player.inventory,item::ItemKind::Lure,item::lureId(0,1),2);
        item::inventoryAdd(player.inventory,item::ItemKind::Consumable,3,4);
        item::keyItemUnlock(player.keyItems,2);
        const uint8_t fullHP=player.party[0].hp;
        player.creatureHPs[0]=static_cast<uint8_t>(fullHP-3);
        player.creatureHPs[1]=0;
        gameState.state=GameState_t::WORLD;
        SaveController::begin(GameState_t::WORLD);
        for(uint16_t i=0;i<256&&saveInProgress();++i) SaveController::advance();
        test.assert(gameState.state,GameState_t::WORLD,"baseline pair checkpoint completes");
        test.assert(SaveController::load(),true,"baseline pair reloads");
        item::inventoryClear(player.inventory);item::keyItemsClear(player.keyItems);
        item::inventoryAdd(player.inventory,item::ItemKind::Lure,item::lureId(1,2),7);
        item::inventoryAdd(player.inventory,item::ItemKind::Consumable,5,6);
        item::keyItemUnlock(player.keyItems,6);
        recordSeen(63);
        recordSeen(128);
        uint8_t added;
        StoreRecord recruit = creature(27);
        recruit.id = 62;
        test.assert(storeAdd(recruit, added), true, "new kind before cut");
        if (Creature::SPECIES_COUNT > 64) {
            recordSeen(127);
            recruit.id = 64;
            test.assert(storeAdd(recruit, added), true, "first expanded species recruits into store");
            recruit.id = 127;
            test.assert(storeAdd(recruit, added), true, "expanded last species recruits into store");
        }
        worldProgress().opened[7]=128;
        worldProgress().defeated[15]=64;
        player.creatureHPs[0]=fullHP;
        player.creatureHPs[1]=3;
        flashFakeSetWriteLimit(cut);
        SaveController::begin(GameState_t::WORLD);
        for(uint16_t i=0;i<256&&saveInProgress();++i) SaveController::advance();
        flashFakeSetWriteLimit(-1);
        player=Player();
        test.assert(SaveController::load(),true,"pair checkpoint reloads after the cut");
        const bool committed=cut>=SAVE_COMMIT_CUT;
        test.assert(item::inventoryCount(player.inventory,item::ItemKind::Lure,item::lureId(committed?1:0,committed?2:1)),
                    static_cast<uint8_t>(committed?7:2),"bag follows the same publication authority");
        test.assert(item::inventoryCount(player.inventory,item::ItemKind::Consumable,committed?5:3),
                    static_cast<uint8_t>(committed?6:4),"consumables agree with the bag");
        test.assert(item::keyItemUnlocked(player.keyItems,committed?6:2),true,"key bit agrees with the bag");
        test.assert(player.creatureHPs[0],static_cast<uint8_t>(committed?fullHP:fullHP-3),
                    "party HP agrees with the same authority");
        test.assert(player.creatureHPs[1],static_cast<uint8_t>(committed?3:0),
                    "second member HP agrees");
        test.assert(speciesStatus(63), committed ? 'S' : 0, "seen follows checkpoint");
        test.assert(speciesStatus(62), committed ? 'O' : 0, "owned follows checkpoint");
        if (Creature::SPECIES_COUNT > 64) {
            test.assert(speciesStatus(64), committed ? 'O' : 0,
                        "expanded owned status follows checkpoint");
            test.assert(speciesStatus(127), committed ? 'O' : 0,
                        "expanded recruited status follows checkpoint");
        }
        test.assert(speciesStatus(0), 'O', "expanded flags preserve original species status");
        test.assert(speciesStatus(128), 0, "species 128 remains invalid");
        test.assert(speciesStatus(255), 0, "vacancy id remains invalid");
        test.assert(worldProgress().opened[7],committed?128:0,"chest follows inventory publication");
        test.assert(worldProgress().defeated[15],committed?64:0,"victory follows inventory publication");
        test.assert(storeBootFailed(),false,"pair cut stays recoverable");
    }
    suite.addTest(test);
}

inline void IslandTreasureTest(TestSuite &suite) {
    using namespace save_test_detail;
    Test test(__func__);
    fresh();
    player = Player();
    gameState.state = GameState_t::WORLD;
    struct Reward { uint8_t x, y, id; };
    // Six island lures, both tunnel lockers, the side chests and the archive.
    constexpr Reward rewards[] = {
        {99, 60, 8}, {65, 64, 5}, {69, 44, 2}, {103, 45, 5},
        {50, 46, 8}, {122, 59, 11}, {115, 186, 5}, {162, 194, 11},
        {55, 58, 130}, {116, 50, 21}, {150, 124, 18},
    };
    for (bool reload : {false, true}) {
        if (reload) {
            SaveController::begin(GameState_t::WORLD);
            while (saveInProgress()) SaveController::advance();
            worldProgress() = {};
            item::inventoryClear(player.inventory);
            test.assert(SaveController::load(), true, "island checkpoint reloads");
        }
        for (const Reward &reward : rewards) {
            const uint16_t tile = (reward.y << 8) | reward.x;
            const auto kind = reward.id & 128 ? item::ItemKind::Consumable : item::ItemKind::Lure;
            test.assert(FieldSource::chestOpened(tile), reload, "island chest claim state");
            test.assert(FieldSource::tryChest(tile), true, "island chest interaction");
            test.assert(FieldSource::dialogOpen(), !reload, "only first visit awards loot");
            uint8_t expectedCount = 0;
            for (const Reward &chest : rewards) {
                if (chest.id == reward.id) ++expectedCount;
                if (!reload && &chest == &reward) break;
            }
            test.assert(item::inventoryCount(player.inventory, kind, reward.id & 127),
                        expectedCount, "each island chest contributes once to its stack");
            FieldSource::dismiss();
        }
    }
    suite.addTest(test);
}

inline void WorldProgressTest(TestSuite &suite) {
    using namespace save_test_detail;
    Test test(__func__);
    fresh();
    player = Player();
    gameState.state = GameState_t::WORLD;
    {
        const uint8_t chestX[] = {43, 51, 91};
        const uint8_t reward[] = {13, 14, 21};
        for (uint8_t i = 0; i < 3; ++i) {
            const uint16_t tile = (149u << 8) | chestX[i];
            auto &stack = player.inventory.lures[reward[i]];
            const uint8_t before = stack;
            stack = item::COUNT_MAX;
            test.assert(FieldSource::tryChest(tile), true, "harvest chest present");
            test.assert(FieldSource::chestOpened(tile), false, "full bag preserves harvest");
            FieldSource::dismiss();
            stack = 0;
            FieldSource::tryChest(tile);
            test.assert(FieldSource::chestOpened(tile), true, "harvest claimed");
            FieldSource::dismiss();
            FieldSource::tryChest(tile);
            test.assert(stack, 1, "one lure after retry and repeat");
            stack = before;
        }
    }
    {
        player.inventory.consumables[0] = 0;
        const uint8_t chestX[] = {92, 93, 108, 124};
        const uint8_t reward[] = {0, 0, 1, 2};
        for (uint8_t i = 0; i < 4; ++i) {
            const uint16_t tile = (134u << 8) | chestX[i];
            auto &stack = player.inventory.consumables[reward[i]];
            const uint8_t before = stack;
            stack = item::COUNT_MAX;
            test.assert(FieldSource::tryChest(tile), true, "roadside chest present");
            test.assert(FieldSource::chestOpened(tile), false, "no loss on full stack");
            FieldSource::dismiss();
            stack = before;
            FieldSource::tryChest(tile);
            test.assert(FieldSource::chestOpened(tile), true, "roadside chest claimed");
            FieldSource::dismiss();
            FieldSource::tryChest(tile);
            test.assert(stack, before + 1, "one medicine even after repeat");
        }
        test.assert(player.inventory.consumables[0], 2, "both Clinic tonics");
        player.inventory.consumables[0] = 0;
    }
    constexpr uint16_t locker = (123u << 8) | 23;
    constexpr uint16_t pipe = (111u << 8) | 41;
    player.inventory.consumables[0] = item::COUNT_MAX;
    test.assert(FieldSource::tryChest(locker), true, "full stack handles interaction");
    test.assert(FieldSource::outcome(), static_cast<uint8_t>(FieldSource::BagFull), "full feedback");
    test.assert(FieldSource::chestOpened(locker), false, "full stack keeps chest");
    FieldSource::dismiss();
    player.inventory.consumables[0] = 0;
    FieldSource::tryChest(locker);
    FieldSource::dismiss();
    FieldSource::tryChest(locker);
    test.assert(player.inventory.consumables[0], 1, "retry grants once");
    test.assert(FieldSource::dialogOpen(), false, "no second award");
    FieldSource::tryChest(pipe);
    FieldSource::dismiss();
    test.assert(player.inventory.lures[5], 1, "lure goes into the bag");
    worldProgress().defeated[15] = 128;
    SaveController::begin(GameState_t::WORLD);
    while (saveInProgress()) SaveController::advance();
    worldProgress() = {};
    test.assert(SaveController::load(), true, "progress checkpoint reloads");
    test.assert(worldProgress().defeated[15], 128, "trainer row 127 survives");
    test.assert(FieldSource::chestOpened(locker), true, "chest survives");
    FieldSource::tryChest(pipe);
    test.assert(player.inventory.lures[5], 1, "reload cannot dupe lure");

    // A newer, incompatible page must not hide a usable current checkpoint.
    worldProgress().defeated[15] = 1;
    SaveController::begin(GameState_t::WORLD);
    while (saveInProgress()) SaveController::advance();
    const uint8_t old = SAVE_VERSION - 1, future = SAVE_VERSION + 1;
    flashFakeSetBytes(12288 + 2, &future, 1);
    test.assert(SaveController::load(), true, "current page wins over newer foreign format");
    test.assert(worldProgress().defeated[15], 128, "current checkpoint restored");
    const uint8_t shortSize = 64;
    flashFakeSetBytes(8192 + 7, &shortSize, 1);
    test.assert(SaveController::load(), false, "wrong snapshot size starts fresh");
    flashFakeSetBytes(8192 + 7, &SAVE_SNAPSHOT_BYTES, 1);
    flashFakeSetBytes(8192 + 2, &old, 1);
    test.assert(SaveController::load(), false, "old and future versions start fresh");
    test.assert(worldProgress().defeated[15], 0, "fresh store clears victories");
    test.assert(FieldSource::chestOpened(locker), false, "fresh store resets treasure");
    SaveController::begin(GameState_t::WORLD);
    while (saveInProgress()) SaveController::advance();
    test.assert(SaveController::load(), true, "first new checkpoint loads");
    suite.addTest(test);
}

inline void SaveLeadIdentityTest(TestSuite &suite) {
    using namespace save_test_detail;
    Test test(__func__);
    fresh();
    player = Player();
    player.basic();
    player.party[2] = player.party[0];
    player.party[2].attackMask = 17;
    player.creatureHPs[2] = 7;
    player.creatureHPs[1] = 0;
    SaveController::seedParty();
    const uint16_t entries = journalLength();
    player.creatureHPs[0] = 2;
    storeMakeLead(player, 1);
    test.assert(storePartySlot(0), 0, "a fainted reserve cannot become lead");
    storeMakeLead(player, 2);
    test.assert(journalLength(), entries, "party order uses no journal entries");
    test.assert(storePartyHP(2), 2, "outgoing slot keeps live HP");
    test.assert(storePartyHP(0), 7, "incoming slot keeps live HP");
    test.assert(player.party[0].attackMask, 17, "lead uses the chosen instance's moves");
    SaveController::begin(GameState_t::WORLD);
    while (saveInProgress()) SaveController::advance();
    player = Player();
    test.assert(SaveController::load(), true, "reordered checkpoint loads");
    test.assert(storePartySlot(0), 2, "lead stable slot survives reload");
    test.assert(storePartySlot(2), 0, "previous lead stable slot survives reload");
    test.assert(player.creatureHPs[0], 7, "duplicate lead HP survives reload");
    test.assert(player.creatureHPs[2], 2, "duplicate outgoing HP survives reload");
    test.assert(player.party[0].attackMask, 17, "duplicate lead moves survive reload");
    player.clearSlot(0);
    storeAssign(0, 255, 0);
    storeMakeLead(player, 2);
    test.assert(storePartySlot(0), 0, "a living reserve fills a vacant lead");
    test.assert(storePartySlot(2), 255, "vacancy moves to the reserve slot");
    test.assert(player.party[2].occupied(), false, "vacancy stays empty");
    suite.addTest(test);
}

inline void SaveSuite(TestRunner &runner) {
    TestSuite suite("Save Suite");CheckpointCollectionTest(suite);CollectionCapacityTest(suite);
    BoxedInstanceHPTest(suite);BoxedHPPublicationCutsTest(suite);SaveControllerCaptureHPCutsTest(suite);
    CheckpointCutTest(suite);JournalDecodeTest(suite);JournalPublicationTest(suite);ShippingSaveRestoreTest(suite);
    SaveFlagExtentTest(suite);QuestDiscoveryPersistenceTest(suite);GenerationWrapTest(suite);LiveReadBoundedTest(suite);
    PlayerStoreIntegrationTest(suite);EmptyPartyPersistenceTest(suite);VacancyCapturePublishTest(suite);PlayerBagPersistenceTest(suite);LureBookLedgerTest(suite);CoinWalletContractTest(suite);FreshBetaStartTest(suite);
    OldLevelRecordClampsOnLoadTest(suite);
    BoxedEvolutionTest(suite);SaveAlwaysCompletesTest(suite);
    FullJournalSaveTest(suite);EvolutionPublicationCutTest(suite);
    InventoryPartyCheckpointTest(suite);
    SaveLeadIdentityTest(suite);
    WorldProgressTest(suite);
    IslandTreasureTest(suite);
    runner.addTestSuite(suite);
}
