# How do you save 128 creatures with 2.5 KB of RAM?

*CreatureGathererFX devlog · December 16, 2026*

Say you save the game with one water lure in your bag. You spend it to
recruit a creature, open your collection, and there it is. Then you switch
off the Arduboy without saving again.

When you switch it back on, the lure is in your bag and the creature is
gone. That's what you'd expect from a game with a manual save.

**The game had already written the creature to flash before you opened the
menu.** On startup, it deliberately throws that write away.

## The problem

The Arduboy FX has 2,560 bytes of working memory. Its little black-and-white
screen is 128 × 64 pixels. At one bit per pixel, keeping a single frame in
memory takes 1,024 bytes.

The entire collection takes exactly as much space as that one frame.

Each creature gets eight bytes for its species, experience, attacks, HP and
a few spare bytes. We need a record for each individual. If you catch two of
the same species and one gets knocked out, putting it in the box and taking
it back out shouldn't heal it or knock out its twin.

With all 128 records and the screen in RAM, we'd have **512 bytes left**
for the party, the map, the bag, battles, the call stack and everything else.

## The idea

We gave the cartridge's flash chip two jobs. It holds the last saved game,
and it gives us somewhere to put things that won't fit in RAM while you play.

That distinction matters for the water lure. The bag lives in RAM, so the
change from one lure to zero vanishes when the power goes off. The creature
goes straight to flash. If we kept every creature we found there on startup,
you'd get to keep the recruit **and** spend the same lure again.

We use three 4 KB sectors in the cartridge's save area. Two take turns
holding complete saves, which we call checkpoints. The third holds a
running list of changes to the collection. We call that list the journal.
On startup, the game picks the newest complete checkpoint and clears the
journal.

## How it works

### While you play

There's a wrinkle to keeping the collection on flash. Writing can flip a
bit from 1 to 0. Flipping it back requires erasing a whole 4 KB sector.
Even changing one creature's HP could mean erasing the last good save.

Suppose the new creature takes slot 17. We leave the last save alone and
append a 16-byte entry to the journal. A little index in RAM pairs the
slot number with the journal entry number. Each fits in one byte.

Open the box and the game looks up slot 17. If there's an entry for it,
the game reads that entry. Otherwise it reads slot 17 from the last save.
If the creature evolves, we append another entry and point slot 17 at that
one. Looking up a creature still takes one flash read.

There's a limit to that trick. The journal holds 256 changes, but our
32-byte index can track just 16 different slots at once. A party swap has
to record the outgoing creature's HP. If that would take a 17th slot, the
menu says **SAVE NEEDED** even with plenty of space in the box. Saving frees
up the index.

### When you choose SAVE

Suppose checkpoint A holds the game with the water lure. We build the next
save in B.

1. Pause the music, capture the live game state and erase B. The 64-byte
   snapshot includes your position, story flags, lure station, party slots
   and HP, plants, bag and coins. This is where the lure count becomes zero
   in the new save.
2. Write the snapshot, then copy the collection eight creatures per frame.
   We use the same lookup as the box, so slot 17 gets the new recruit.
   A 64-byte buffer is enough for all 16 passes.
3. Write the header with the next save number. Write the two bytes
   `A5 5A` last. Together they form the **commit marker** that tells the
   game B is complete.
4. Erase the journal and wait for the chip to finish before resuming play.

That last wait came from a bug. We used to hand control back to the world
as soon as we *asked* the chip to erase the journal. On the very next frame
the world tried to read from the same chip. It was still busy erasing.
The save had succeeded, but the first frame back couldn't get its data.

## The result

We doubled the collection from 64 to 128 creatures. That added 512 bytes
to each checkpoint and eight more frames of copying. The buffer stayed
64 bytes. A complete checkpoint now writes **1,104 bytes** including the
snapshot, all 128 records and the header.

The most useful test was to stop writing with **one byte left** in the
commit marker. By then the new snapshot and every creature were already on
the chip. Which save would the game pick?

| When power cuts out | Save loaded | Water lures | New recruit |
|---|---|---:|---|
| Any time before both bytes are written | A | 1 | Absent |
| After `A5 5A`, even during journal cleanup | B | 0 | Present |

The [host test](../tst/save_test.hpp) gives a simulated flash chip 13
different write limits and checks the snapshot and all 128 slots after
each reboot. With only `A5` written, the old save won. Allowing one more
byte switched everything to the new save. Separate tests check that the
bag and party HP move together. If the very first save is interrupted
before the marker, there's no earlier checkpoint, so the game starts fresh.

We made a tradeoff here. The game checks the header signature and the
marker. It trusts the data in between. A damaged record in a completed save
can slip through. Removing checksums, runtime validation and the save status
screen in [an earlier build](save-barebones-2026-11-17.md) freed 2,624 bytes
of program space.

The creature might reach the chip ten minutes before the bag does. Those
last two bytes are what make them part of the same saved game.

*For the byte layout and the code behind each step, see the
[save system reference](save-system.md).*
