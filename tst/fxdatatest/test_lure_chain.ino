// Exercise shipping station reads against the real cart without TEST fixtures.
#include "harness/fx_globals.hpp"
#include "fxtest.hpp"
#include "src/engine/world/LureStation.hpp"
#include "src/engine/world/LureZone.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"
#include "src/save/SaveController.hpp"
#include "src/save/SaveFile.hpp"

using namespace LureStation;
constexpr uint8_t accept = LureZone::PICKER_BTN_A;
constexpr uint8_t back = LureZone::PICKER_BTN_B;
constexpr uint8_t previewDraw = LureZone::PICKER_BTN_RIGHT;
static bool matchesFooter(uint8_t frame) {
    for (uint8_t offset=0;offset<128;offset+=16) {
        uint8_t buf[16];
        FX::readDataBytes(lureDrawLabels+frame*128u+offset,buf,16);
        if (memcmp(buf,Arduboy2Base::sBuffer+896+offset,16)) return false;
    }
    return true;
}
static void visit(FxTest &test, uint8_t site, uint8_t bait, uint8_t species) {
    open(site);
    test.expectEq(LureZone::pickerCount(),1,F("one local bait"));
    LureZone::pickerInput(accept);
    test.expectEq(activeLure(),bait,F("placed lure"));
    test.expectEq(page()==Page::Reveal,true,F("immediate reveal"));
    input(accept);
    test.expectEq(page()==Page::Choice,true,F("visitor choice"));
    uint8_t id;
    uint24_t name;
    LureZone::boxOfferName(0,id,name);
    test.expectEq(id,species,F("first visitor"));
}
static void releaseFor(FxTest &test, uint8_t route, uint8_t bait, uint8_t reward) {
    test.expectEq(drawReward(),reward,F("advertised reward"));
    input(previewDraw);
    test.expectEq(page()==Page::DrawConfirm,true,F("DRAW confirmation"));
    input(back);
    test.expectEq(item::lureRouteUsed(route),false,F("cancel marks nothing"));
    test.expectEq(player.inventory.lures[bait],1,F("cancel preserves bait"));
    input(previewDraw);
    input(accept);
    test.expectEq(player.inventory.lures[bait],0,F("one bait spent"));
    test.expectEq(player.inventory.lures[reward],1,F("one reward"));
    test.expectEq(item::lureFound(reward-8),true,F("book unlock"));
    test.expectEq(item::lureRouteUsed(route),true,F("DRAW route marked"));
    test.expectEq(active(),false,F("station released"));
    test.expectEq(LureZone::takeJoinedSpecies(),255,F("DRAW has no profile"));
}
void setup() {
    fxTestSetup();
    FxTest test;
    for (uint8_t i=32;i<=48;i+=16) {
        flash.eraseSector(i);
        while (flash.busy()) {}
    }
    SaveController::seedEmptyParty();
    item::inventoryClear(player.inventory);
    item::inventoryAdd(player.inventory,item::ItemKind::Lure,2,1);
    visit(test,1,2,86);
    releaseFor(test,4,2,13);
    open(1);
    test.expectEq(LureZone::pickerCount(),0,F("Pearl only works at Crystal"));
    LureZone::drawOverlay();
    test.expectEq(matchesFooter(22),true,F("Shellstone Pearl source without bait"));
    LureZone::closePicker();
    visit(test,5,13,52);
    releaseFor(test,29,13,17);
    visit(test,3,17,61);
    releaseFor(test,33,17,19);
    visit(test,3,19,29);
    test.expectEq(drawAvailable(),false,F("secret visitor KEEP only"));
    input(accept);
    input(accept);
    test.expectEq(item::lureRouteUsed(35),true,F("KEEP marks route"));
    test.expectEq(player.inventory.lures[19],0,F("seed spent"));
    StoreRecord record;
    test.expectEq(storeRead(0,record)&&record.id==29,true,F("only Dragon stored"));
    test.expectEq(LureZone::takeJoinedSpecies(),29,F("KEEP preserves joined species"));
    test.expectEq(LureZone::takeJoinedSpecies(),255,F("profile consumed once"));
    SaveController::begin(GameState_t::WORLD);
    for(uint16_t i=0;i<256 && saveInProgress();++i){
        SaveController::advance();
        FX::waitWhileBusy();
    }
    extern SaveFile saveState;
    memset(saveState.lureBookReserved,0,sizeof(saveState.lureBookReserved));
    test.expectEq(SaveController::load(),true,F("reload chain"));
    test.expectEq(item::lureFound(11)&&item::lureRouteUsed(4)&&item::lureRouteUsed(29)&&
                  item::lureRouteUsed(33)&&item::lureRouteUsed(35),true,F("discoveries persisted"));
    // Every authored DRAW must be selectable only on its assigned visitor.
    // Compare both footer frames to the raw cart, including the last label.
    for (uint8_t route=0;route<38;++route) {
        uint8_t data[5];
        routeData(route,data);
        if (data[3]==255) continue;
        uint8_t site = route/4;
        if (route>=28) FX::readDataBytes(lureSites+route-28,&site,1);
        const uint8_t id=route<28 ? (route%4)*3 : route-16;
        const uint8_t reward=data[4];
        item::inventoryClear(player.inventory);
        item::inventoryAdd(player.inventory,item::ItemKind::Lure,id,1);
        visit(test,site,id,data[0]);
        for (uint8_t cursor=0;cursor<3;++cursor) {
            LureZone::setBoxOfferCursor(cursor);
            test.expectEq(drawAvailable(),cursor==data[3],F("only eligible visitor"));
            input(previewDraw);
            test.expectEq(page()==Page::DrawConfirm,cursor==data[3],F("Right eligibility"));
            if (cursor==data[3]) input(back);
            test.expectEq(page()==Page::Choice,true,F("return to visitors"));
        }
        LureZone::setBoxOfferCursor(data[3]);
        for (uint8_t phase=0;phase<2;++phase) {
            if (phase) input(previewDraw);
            drawOverlay();
            const uint8_t frame=reward-12+10*phase;
            test.expectEq(matchesFooter(frame),true,F("reward preview and confirm text"));
        }
        player.inventory.lures[reward]=99;
        input(accept);
        test.expectEq(!active() && player.inventory.lures[id]==1 &&
                      item::heldLure()==LURE_NONE && player.inventory.lures[reward]==99,
                      true,F("full reward releases bait and spends nothing"));
        player.inventory.lures[reward]=0;
        visit(test,site,id,data[0]);
        LureZone::setBoxOfferCursor(data[3]);
        input(previewDraw);
        input(accept);
        test.expectEq(!active() && player.inventory.lures[id]==0 &&
                      player.inventory.lures[reward]==1 && item::lureRouteUsed(route),
                      true,F("retry exchanges one held lure"));
    }
    test.report(F("test_lure_chain"));
}
void loop() { exit(0); }
