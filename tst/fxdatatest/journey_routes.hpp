// Included within each journey namespace after its real walk/pressA helpers.
// Directions are run lengths. PORTAL accepts an automatic landing or presses A at an explicit crossing, then
// checks the expected destination before walking the next floor.
#define U(n) (n)
#define R(n) (0x10 | (n))
#define D(n) (0x20 | (n))
#define L(n) (0x30 | (n))
#define PORTAL(x, y) 0, (x), (y)

const uint8_t SHELLSTONE_BOX_PATH[] PROGMEM = {
    R(1), U(2), R(3), U(8), L(1), U(2), L(1), U(1), 0xff};
const uint8_t BAY_FLATS[] PROGMEM = {
    R(2), D(6), L(1), D(3), L(1), D(1), L(1), D(3), L(1), D(3), L(1), D(1), 0xff};
const uint8_t HUSKFIELD_CLUB[] PROGMEM = {
    D(1), R(7), U(2), R(3), 0xff};
const uint8_t HUSKFIELD_CLUB_BACK[] PROGMEM = {
    L(7), D(2), L(3), U(1), 0xff};
const uint8_t HUSKFIELD_BOX_PATH[] PROGMEM = {
    R(2), D(1), R(7), D(2), R(4), D(1), R(11), U(4), R(1), U(1), R(4), D(4), L(1), 0xff};
const uint8_t HUSKFIELD_BOX_BACK[] PROGMEM = {
    R(1), U(3), L(1), U(1), L(7), D(5), L(11), U(1), L(1), U(1), L(1), U(1), L(6), U(1), L(2), 0xff};
const uint8_t DEWCAP_CLUB[] PROGMEM = {
    D(3), L(2), 0xff};
const uint8_t DEWCAP_CLUB_BACK[] PROGMEM = {
    R(2), U(3), 0xff};
const uint8_t DEWCAP_BOX_PATH[] PROGMEM = {
    D(5), R(1), D(2), R(4), U(1), R(2), U(1), R(1), U(1), R(1), U(1), R(11), D(2), R(2), U(1), 0xff};
const uint8_t DEWCAP_BOX_BACK[] PROGMEM = {
    D(1), L(4), U(1), L(2), U(1), L(9), D(2), L(1), D(1), L(3), D(1), L(3), U(7), 0xff};
const uint8_t MARKET_CLUB[] PROGMEM = {
    R(3), U(1), R(2), U(2), R(1), U(1), R(2), 0xff};
const uint8_t MARKET_CLUB_BACK[] PROGMEM = {
    L(3), D(2), L(2), D(2), L(3), 0xff};
const uint8_t MARKET_BOX_PATH[] PROGMEM = {
    R(1), D(1), R(8), PORTAL(132, 29), R(3), D(1), R(7), 0xff};
const uint8_t MARKET_BOX_BACK[] PROGMEM = {
    L(7), U(1), L(3), U(1), PORTAL(221, 114), L(7), U(1), 0xff};
const uint8_t FOSSIL_CLUB[] PROGMEM = {
    L(2), D(2), L(1), D(3), L(9), U(1), L(3), U(6), 0xff};
const uint8_t FOSSIL_CLUB_BACK[] PROGMEM = {
    R(4), D(1), R(1), D(6), R(10), U(5), 0xff};
const uint8_t FOSSIL_BOX_PATH[] PROGMEM = {
    D(2), L(1), D(3), L(2), 0xff};
const uint8_t FOSSIL_BOX_BACK[] PROGMEM = {
    R(3), U(5), 0xff};

// Start at the Shellstone club (36, 81).
const uint8_t BELL_WALK[] PROGMEM = {
    L(2), U(2), L(3), U(5), L(8), U(1), L(2), U(1), PORTAL(67, 98),
    R(2), U(1), PORTAL(13, 124),
    R(3), U(7), R(3), U(1), R(2), U(1), PORTAL(12, 160),
    R(1), D(1), R(2), D(1), R(3), D(2), R(6), U(1), R(15), R(8), U(4), PORTAL(28, 116),
    R(2), U(1), R(1), U(1), R(7), D(4), L(4), D(4), L(3), D(2), PORTAL(31, 220),
    R(3), U(7), L(1), U(4), L(1), U(2), L(15), L(1), D(2), L(3), D(9),
    R(10), U(2), PORTAL(68, 98),
    L(1), D(1), PORTAL(21, 73),
    D(1), R(10), D(5), R(3), D(2), R(2),
    0xff};

// Start at (69, 30).
const uint8_t HEARTSEED_WALK[] PROGMEM = {
    R(2), D(1), R(2), U(3), R(3), U(1), R(2), U(3), PORTAL(71, 124),
    R(8), U(5), L(2), U(4), R(1), U(2), R(4), U(2), PORTAL(75, 142),
    L(2), D(7), L(1), D(4), L(1), D(3), R(1), D(1), R(1), D(2), R(1),
    D(13), L(1), D(1), L(1), D(2), L(3), D(4), L(1), D(5), PORTAL(61, 218),
    L(1), U(5), R(4), U(7), R(4), U(1), R(2), D(1), R(2), U(1), R(7),
    D(1), R(1), D(1), R(3), D(10), L(2), D(1), L(2), D(1), L(3), D(1),
    // Choose the west watercourse. The sluice carries us into the heart.
    L(7), U(3), PORTAL(70, 216), R(1), U(1), PORTAL(79, 25),
    L(3), D(1), L(3), D(5), L(4), U(1),
    0xff};

// Start at (117, 73).
const uint8_t ORRERY_WALK[] PROGMEM = {
    R(4), U(1), R(5), U(2), PORTAL(111, 124),
    L(1), U(1), L(9), U(4), R(2), U(1), R(1), U(2), R(15), R(9), D(5),
    L(2), D(1), L(4), D(2), PORTAL(162, 123),
    L(1), U(1), L(4), U(5), L(2), D(2), L(11), U(1), L(3), D(4), L(1),
    D(2), PORTAL(100, 171),
    R(1), U(8), R(2), U(2), R(1), U(2), R(2), U(1), R(3), U(1), R(9),
    D(1), R(4), D(8), L(3), D(5), L(3), D(1), L(1), D(1), L(4), U(5),
    // Three western lights, three eastern lights, then the centre.
    L(2), U(1), PORTAL(109, 167), D(1), R(4), U(1), PORTAL(113, 167),
    D(1), L(2), U(1), PORTAL(111, 167), U(2), PORTAL(127, 71),
    // Return along the street south of the Cast House.
    D(1), L(6), D(1), L(4),
    0xff};

// Start at (44, 74).
const uint8_t MARKET_LOCK[] PROGMEM = {
    R(4), D(2), R(7), U(1), R(11), D(1), R(8), D(1), R(6), U(1), R(3),
    D(4),
    0xff};

// Start at (83, 80).
const uint8_t BACK_TO_BAY[] PROGMEM = {
    L(1), U(4), L(6), D(1), L(4), U(1), L(8), U(1), L(12), D(1), L(4),
    U(1), L(5), U(1), L(2), PORTAL(38, 74),
    0xff};

// Start at (78, 76).
const uint8_t GROVE_REVISIT[] PROGMEM = {
    L(2), D(6), PORTAL(21, 74),
    R(13), U(8), L(1), U(2), L(4), U(7), L(1), U(15), U(5), PORTAL(28, 34),
    R(8), U(3), R(8), U(4), R(1), U(1), R(6), D(4), R(5), U(4), R(5),
    D(3), R(1), D(1), PORTAL(65, 30),
    L(1),
    0xff};

// Start at (81, 76).
const uint8_t CRYSTAL_REVISIT[] PROGMEM = {
    L(5), D(6), PORTAL(21, 74),
    L(3), D(2), PORTAL(227, 157),
    D(1), PORTAL(18, 75),
    0xff};

// Cliff Walk, the three cavern floors and the lift back to the Grotto trail.
// Each numbered plate displays a message dismissed by A at the same tile.
const uint8_t R_C_ENTRY_REST[] PROGMEM = {
    D(4), L(8), U(1), L(1), PORTAL(187, 157), U(3), L(3), U(5), L(3), 0xff};
const uint8_t R_C_BOX_WILD[] PROGMEM = {
    R(5), D(5), R(1), D(2), 0xff};
const uint8_t R_C_WILD_BOSS[] PROGMEM = {
    U(2), L(1), U(4), R(12), U(1), PORTAL(220, 148), D(1), L(1), D(6), L(13), U(1),
    L(2), U(6), L(1), PORTAL(203, 148), R(1), D(6), R(2), D(1), R(13), U(1), R(1),
    PORTAL(220, 154), L(1), D(1), L(7), D(2), PORTAL(228, 148), D(4), R(1),
    D(2), PORTAL(211, 173), D(1), PORTAL(229, 153), U(1), R(6),
    U(1), 0xff};
const uint8_t R_A6_ENTRY_T29[] PROGMEM = {
    D(4), L(8), U(1), L(1), PORTAL(187, 157), U(3), L(3), U(4), R(12), U(1),
    PORTAL(220, 148), D(1), L(1), D(6), L(13), U(1), L(2), U(6), L(1),
    PORTAL(203, 148), R(1), D(6), R(2), D(1), R(13), U(1), R(1), PORTAL(220, 154),
    L(1), D(1), L(7), D(2), PORTAL(228, 148), D(4), R(7), U(1), 0xff};
const uint8_t R_C_BOSS_TUNNEL[] PROGMEM = {
    R(3), D(1), R(5), D(5), PORTAL(152, 52), D(1), L(6), D(3), 0xff};
// Both directions use the Grotto Trail stair at (143,71).
const uint8_t R_C_TUNNEL_CROSS[] PROGMEM = {
    D(1), R(1), D(1), R(5), D(6), L(2), D(5), L(7), D(3), R(3), D(8), L(9), 0xff};
const uint8_t R_C_CROSS_BOSS[] PROGMEM = {
    R(9), U(8), L(3), U(3), R(7), U(5), R(2), U(6), L(5), U(1), L(1), U(4), R(6),
    U(2), PORTAL(243, 156), U(4), L(5), U(1), L(3), 0xff};
const uint8_t R_C_GATE_OUT[] PROGMEM = {
    R(8), U(8), L(3), U(3), R(7), U(5), R(2), U(6), L(5), U(1), L(1), U(5), L(1),
    U(2), R(3), U(4), R(2), U(6), 0xff};

// From High Woods through the west gate and out the east gate to Moss Hollow.
const uint8_t R_A5_MOSS[] PROGMEM = {
    R(6), PORTAL(186, 114),
    R(15), R(15), R(5), U(1), PORTAL(132, 29),
    R(3), D(2), R(2), D(1), R(2), D(4), R(5), D(1), R(1), D(1), R(5),
    0xff};

// Return from the locked Moss Hollow gate to the Market Club.
const uint8_t R_MOSS_BOSS[] PROGMEM = {
    U(2), L(4), U(2), L(5), U(3), L(6), U(2), L(3), U(1), PORTAL(221, 114),
    L(4), U(5), R(3),
    0xff};

const uint8_t R_BOSS_MOSS[] PROGMEM = {
    L(3), D(5), R(4), U(1), PORTAL(132, 29),
    R(3), D(2), R(2), D(1), R(2), D(4), R(5), D(1), R(1), D(1), R(5),
    0xff};

// Market journey detour via rest bench, shop, tower and Courier Gale.
const uint8_t R_AFTER_WILD[] PROGMEM = {
    R(3), PORTAL(186, 114), R(15), R(11), U(1), 0xff};
const uint8_t R_TO_SHOP[] PROGMEM = {
    D(1), L(15), L(7), U(4), R(3), U(1), 0xff};
const uint8_t R_TO_TOWER[] PROGMEM = {
    D(1), L(3), D(4), R(15), R(8), U(3), L(1), U(1), 0xff};
const uint8_t R_TO_COURIER[] PROGMEM = {
    D(1), R(1), D(2), 0xff};
const uint8_t R_TO_MOSS[] PROGMEM = {
    D(1), R(6), U(1), PORTAL(132, 29),
    R(3), D(2), R(2), D(1), R(2), D(4), R(5), D(1), R(1), D(1), R(5),
    0xff};

// Start at (81, 76).
const uint8_t GROTTO_REVISIT[] PROGMEM = {
    R(2), D(4), PORTAL(124, 37),
    // Check the harbour in both directions, then visit the museum.
    U(5), PORTAL(203, 125), D(1), PORTAL(124, 33), U(1), PORTAL(203, 125),
    U(11), R(2), U(4), L(2), U(1), PORTAL(235, 117),
    D(2), PORTAL(203, 110),
    // East gate, then Cliff Walk ferry to the islands.
    R(2), D(4), R(15), R(1), U(1), PORTAL(132, 29),
    R(3), D(2), R(2), D(1), R(2), D(4), R(5), D(1), R(1), D(1), R(5), PORTAL(150, 41),
    D(5), L(2), D(4), L(3), D(2), R(1), D(7), L(6), D(1), L(1), D(2), PORTAL(74, 64),
    U(1), L(8), D(1),
    // Turn north beside Diver Una at (67,64).
    U(1), R(6), U(9), R(1), U(8), L(2), U(1), L(2),
    R(3), D(1), R(1), D(4), L(2), D(2), L(2), D(2), L(2), U(1), L(6), D(1), L(5), D(1), L(6), U(8), R(1),
    L(1), D(6), R(2), D(1), R(1), D(1), R(8), U(1), R(1), U(1), R(5), D(1), R(5), D(4), R(2), D(7),
    PORTAL(139, 61), U(1), R(1), U(1), R(6), U(7), L(1), U(2), R(3), U(4), R(2), U(6),
    PORTAL(150, 37),
    // Cross Market in reverse and leave through the west gate.
    U(1), L(4), U(2), L(5), U(3), L(6), U(2), L(3), U(1), PORTAL(221, 114),
    L(15), L(15), L(5), U(1), PORTAL(119, 29),
    L(1), U(1), L(6), PORTAL(109, 28),
    L(1), D(2), L(5), U(3), L(6), D(4), L(6), U(1), L(2), U(1), L(9),
    D(2), L(1), D(1), L(3), D(1), L(11), U(3), L(1), PORTAL(61, 30),
    L(2), U(4), L(4), D(4), L(3), D(5), PORTAL(113, 80),
    0xff};

// Start at (62, 30).
const uint8_t FORKS_LOCK[] PROGMEM = {
    L(3), U(4), L(4), D(4), L(3), D(5),
    0xff};

// Start at (52, 35).
const uint8_t FORKS_RETURN[] PROGMEM = {
    U(3), R(2), U(1), R(2), U(5), R(5), D(3), R(1), D(1),
    0xff};

// Start at (38, 74).
const uint8_t CRYSTAL_LOCK[] PROGMEM = {
    L(15), L(5), D(2),
    0xff};

// Start at (18, 76).
const uint8_t CRYSTAL_RETURN[] PROGMEM = {
    U(2), R(15), R(5),
    0xff};

// River Forks (52, 34) to Orchard Hills, Crown Reef, Starfall and Gull.
const uint8_t REEF_RETURN[] PROGMEM = {
    U(2), L(2), U(1), L(1), U(4), L(1), U(1), L(7), D(5), L(10), D(3), L(3), D(1),
    PORTAL(28, 38), R(1), D(4), R(6), D(8), R(2), D(3), PORTAL(99, 50),
    R(4), U(4),
    // Come down beside Carver Pia at (102,46).
    D(1), L(5), D(11), R(15), R(1), D(1), R(7),
    L(7), U(1), L(15), D(1),
    L(1), U(8), R(1), PORTAL(37, 52),
    0xff};

#undef PORTAL
#undef L
#undef D
#undef R
#undef U

__attribute__((noinline)) bool followJourney(const uint8_t *route) {
    for (;;) {
        const uint8_t code = pgm_read_byte(route++);
        if (code == 0xff) return true;
        if (code == 0) {
            const uint8_t x = pgm_read_byte(route++);
            const uint8_t y = pgm_read_byte(route++);
            if (gameState.playerLocation != at(x, y) &&
                (!pressA() || gameState.playerLocation != at(x, y))) return false;
            const uint8_t pages = dialogMenu.dialogCount;
            if (pages > 3 || !dismissJourneyPages<pressA>(pages)) return false;
        } else {
            // Reset on each step so these long routes test the actual
            // terrain and warps independently of random encounter rolls.
            for (uint8_t i = code & 15; i; --i) {
                rngSeed(MISS_SEED);
                if (!walk(static_cast<Direction>(code >> 4), 1)) return false;
            }
        }
    }
}

// Clubs share two columns of trial rooms, spaced 16 rows apart. The
// smaller rooms start at lobby X 20 and the larger rooms at lobby X 84.
uint16_t captainApproach(uint8_t lobbyX) {
    return lobbyX < 84 ? at(191, lobbyX - 1) : at(219, lobbyX - 65);
}

uint16_t trialLanding(uint8_t lobbyX) {
    return captainApproach(lobbyX) + at(0, lobbyX < 84 ? 5 : 9);
}

bool enterLobby(uint8_t lobbyX) {
    face(Direction::UP);
    if (gameState.playerLocation == at(lobbyX, 10)) return true;
    if (!walk(Direction::UP, 1) || gameState.playerLocation != at(lobbyX, 10)) return false;
    face(Direction::UP);
    return true;
}

// These journey sketches exercise real doors, hints, trainer encounters and
// return paths. Only traversal between the trial landing and the captain is
// replaced by fixture placement. No puzzle flags or defeat bits are granted.
bool enterClub(uint8_t lobbyX) {
    face(Direction::UP);
    if (gameState.playerLocation == captainApproach(lobbyX)) return true;
    if (!enterLobby(lobbyX) || !pressA() ||
        gameState.playerLocation != trialLanding(lobbyX) ||
        !dismissJourneyPages<pressA>(2)) return false;
    gameState.playerLocation = captainApproach(lobbyX);
    drawMapFast(worldState());
    face(Direction::UP);
    return true;
}

bool revisitCaptain(uint8_t lobbyX) {
    if (!enterLobby(lobbyX) || !pressA() ||
        gameState.playerLocation != captainApproach(lobbyX) || dialogMenu.peek()) return false;
    face(Direction::UP);
    return true;
}

bool exitLobby() {
    if (!walk(Direction::LEFT, 1)) return false;
    return walk(Direction::DOWN, 1);
}

bool restAtClub(uint8_t lobbyX) {
    if (!enterLobby(lobbyX) || !walk(Direction::LEFT, 2)) return false;
    player.creatureHPs[0] = 1;
    face(Direction::UP);
    if (!pressA() || !dialogMenu.peek() || player.creatureHPs[0] != player.party[0].hp ||
        !pressA() || dialogMenu.peek() || !walk(Direction::RIGHT, 1)) return false;
    return walk(Direction::DOWN, 1);
}

bool leaveClub(uint8_t lobbyX, uint8_t doorX, uint8_t returnY) {
    if (gameState.playerLocation != captainApproach(lobbyX)) return false;
    gameState.playerLocation = trialLanding(lobbyX);
    return walk(Direction::DOWN, 1) &&
           gameState.playerLocation == at(lobbyX, 10) &&
           exitLobby() && gameState.playerLocation == at(doorX, returnY);
}

bool completeObjective(uint8_t lobbyX, uint16_t flag, const uint8_t *route) {
    if (!enterLobby(lobbyX)) return false;
    // The first page gives the stakes, the second names the landmark.
    if (getFlagById(gameState, flag) || !pressA() ||
        gameState.playerLocation != at(lobbyX, 10) ||
        !dismissJourneyPages<pressA>(2)) return false;
    if (!exitLobby()) return false;
    const uint16_t outside = gameState.playerLocation;
    return followJourney(route) && gameState.playerLocation == outside &&
           getFlagById(gameState, flag) && enterClub(lobbyX);
}
