# R2 collision evidence

Map and tile sources at FX `1f8ea21`. The r2 cart SHA-256 is `0683aa4e03c21feeca77ecfa972ad06644c253296a0b11bb18a646e90b5252e8`. Its 131,072 bytes at offset `0x3998f` match the local generated raw map. Comparing all 65,536 little-endian words with GameMap GIDs and the six TSX property bits yielded **0 differences**. Missing properties default to zero. This checks the encoding. It does not establish visual intent or movement behavior.

Counts include fixtures. The sample is the first occurrence in row order. Matching art means identical 16×16 grayscale pixels on the shipping terrain sheet before prop and NPC overlays. GID 0 covers 65276 void cells. The bank at 530 is a sealed fixture without an explicit TSX entry.

| GID | Source role | Cells | Sample x,y | True TSX properties | Same base art |
|---:|---|---:|---|---|---|
| 1 | west room solid wall | 1 | 0,9 | — | — |
| 7 | west room tuft / wall ends | 13 | 0,0 | — | 621 |
| 8 | west room floor | 7 | 2,2 | — | 611 |
| 15 | west room bottom lip | 6 | 1,7 | — | — |
| 23 | west room seed detail | 8 | 1,3 | — | 551, 624 |
| 24 | west room fern detail | 5 | 2,3 | — | — |
| 30 | west room east wall | 6 | 7,1 | — | 32, 627, 628, 629 |
| 32 | west room west wall | 6 | 0,1 | — | 30, 627, 628, 629 |
| 38 | west room geode | 1 | 4,4 | — | 261 |
| 47 | west room ledge | 6 | 1,0 | — | — |
| 63 | west room short ledge | 6 | 1,1 | — | — |
| 261 | gate east jamb geode | 1 | 13,7 | — | 38 |
| 262 | crystal outcrop top-right | 8 | 9,7 | — | — |
| 275 | plaza pavers (walkable floor pin) | 10 | 10,2 | encounter, walkable | 545, 616, 617, 618 |
| 527 | fixture water | 1 | 253,255 | water | — |
| 528 | fixture walkable water | 1 | 254,255 | walkable, water | — |
| 529 | fixture walkable encounter | 1 | 255,255 | encounter, walkable | — |
| 530 | fixture bank | 1 | 252,255 | — | — |
| 545 | lure box cell; pocket box sprite draws over it | 1 | 9,2 | spare | 275, 616, 617, 618 |
| 551 | plant cell; pocket plot sprite draws over it | 1 | 14,2 | plantable | 23, 624 |
| 600 | canopy hedge border | 21 | 8,0 | — | — |
| 601 | husk-house roof left | 1 | 9,0 | — | — |
| 602 | husk-house gable | 1 | 10,0 | — | — |
| 603 | husk-house roof right | 1 | 11,0 | — | — |
| 604 | sprout-shop upper left | 1 | 18,0 | — | — |
| 605 | sprout-shop awning | 1 | 19,0 | — | — |
| 606 | sprout-shop upper right | 1 | 20,0 | — | — |
| 607 | lamp top | 2 | 8,1 | — | — |
| 608 | husk-house wall left | 1 | 9,1 | — | — |
| 609 | husk-house door | 1 | 10,1 | — | — |
| 610 | husk-house wall right | 1 | 11,1 | — | — |
| 611 | quiet grove ground | 39 | 12,1 | encounter, walkable | 8 |
| 612 | sprout-shop lower left | 1 | 18,1 | — | — |
| 613 | sprout-shop door | 1 | 19,1 | — | — |
| 614 | sprout-shop lower right | 1 | 20,1 | — | — |
| 615 | lamp base | 2 | 8,2 | — | — |
| 616 | sprout-shop pavement base | 1 | 18,2 | — | 275, 545, 617, 618 |
| 617 | sprout-shop pavement base | 1 | 19,2 | — | 275, 545, 616, 618 |
| 618 | sprout-shop pavement base | 1 | 20,2 | — | 275, 545, 616, 617 |
| 619 | border pod tree crown | 4 | 8,3 | — | — |
| 620 | village trail | 10 | 9,3 | encounter, walkable | — |
| 621 | trail tuft | 3 | 10,3 | encounter, walkable | 7 |
| 622 | grove cap | 6 | 15,3 | encounter, walkable | — |
| 623 | border pod tree trunk | 4 | 8,4 | — | — |
| 624 | crop patch sprouts | 4 | 15,4 | encounter, walkable | 23, 551 |
| 625 | sand route and rest clearing | 19 | 10,4 | encounter, walkable | — |
| 626 | crystal outcrop spire | 8 | 8,7 | — | — |
| 627 | cave grit floor | 14 | 21,7 | — | 30, 32, 628, 629 |
| 628 | crystal outcrop base-left | 8 | 8,8 | — | 30, 32, 627, 629 |
| 629 | crystal outcrop base-right | 8 | 9,8 | — | 30, 32, 627, 628 |
| 630 | route tracks | 2 | 14,9 | encounter, walkable | — |
| 631 | collection spiral landmark | 1 | 21,9 | — | — |
