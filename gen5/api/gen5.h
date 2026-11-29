#ifndef GEN5_API_H
#define GEN5_API_H

// The Gen 5 battle code's interface to the port (teton-dev fork; docs/thor/dev/gen5-battles.md). Its functions are
// named Gen5_..., which the build's renaming of BW2's symbols (bw2_...) leaves alone, so that Platinum's code can call
// them. Built with -Dpokebw2=..., which defines GEN5_BATTLES for the game's code.

#ifdef __cplusplus
extern "C" {
#endif

// BW2's archives are read from the Black 2 or White 2 files in gen5Dir (the data folder's gen5/, an absolute path),
// whatever folder the current game runs in. FALSE if the folder can't be reached from there.
int Gen5_FilesInit(const char *gen5Dir);
// Before Gen5_FilesInit: archive arcId is read from path (from the game's folder) instead of gen5's
void Gen5_FilesOverride(u32 arcId, const char *path);
// The type chart: 18 by 18 (attacking type by defending type) in halves (0, 2, 4, 8), Fairy being type 17, or NULL for
// BW2's own
void Gen5_PortTypeChart(const u8 *chart);
void Gen5_PortNoHandlers(const u16 *moves, u32 count); // moves with no handlers of their own (a hack's moves in their slots)

// Reads a file through BW2's own archive code and checks it: Bulbasaur's base stats in the Pokémon data. message
// says what was read, or what went wrong. Gen5_FilesInit first.
int Gen5_SelfCheck(char *message, int size);

// A Pokémon as both games see it (milestone 4). Species, forms, moves, items, abilities, natures and balls have the
// same numbers in Gen 4 and Gen 5. Stats are left out: BW2 computes them from these.
#define GEN5_NAME_LENGTH 11 // Characters of a Pokémon's name, with the terminator; a trainer's has 8
#define GEN5_PARTY_MAX 6
#define GEN5_PORT_TEXT_LENGTH 64 // The port's own short battle messages (Gen5Battle.catchRefusedText)

// Major status conditions, as BW2 numbers them
enum Gen5Status {
    GEN5_STATUS_NONE,
    GEN5_STATUS_PARALYSIS,
    GEN5_STATUS_SLEEP,
    GEN5_STATUS_FREEZE,
    GEN5_STATUS_BURN,
    GEN5_STATUS_POISON,
};

typedef struct Gen5Pokemon {
    unsigned species;
    unsigned form;
    unsigned level;
    unsigned exp;
    unsigned personality;
    unsigned otId;
    unsigned heldItem;
    unsigned ability;
    unsigned friendship;
    unsigned gender; // 0 male, 1 female, 2 none
    unsigned moves[4];
    unsigned pp[4];
    unsigned ppUps[4];
    unsigned hp;
    unsigned status; // enum Gen5Status
    unsigned ivs[6]; // HP, Attack, Defense, Speed, Sp. Atk, Sp. Def
    unsigned evs[6];
    unsigned ball;
    unsigned pokerus;
    unsigned metLevel;
    unsigned otGender;
    unsigned isEgg;
    unsigned hasNickname;
    unsigned short nickname[GEN5_NAME_LENGTH]; // Unicode, 0xFFFF after the last character
    unsigned short otName[8];
    // Where and when it was met, and hatched from an egg (eggLocation 0: not), in Platinum's numbers, with the places'
    // names in Platinum's text (the Summary's trainer memo; BW2's place lists are Unova's)
    unsigned metLocation;
    unsigned metYear, metMonth, metDay;
    unsigned eggLocation;
    unsigned eggYear, eggMonth, eggDay;
    unsigned fateful;
#define GEN5_PLACE_LENGTH 24
    unsigned short metPlace[GEN5_PLACE_LENGTH];
    unsigned short eggPlace[GEN5_PLACE_LENGTH];
    unsigned dead; // Nuzlocke mode: a dead Pokémon (the party list draws it in gray)
} Gen5Pokemon;

// The player, for BW2's messages, its traded-Pokémon check (the OT's ID and name) and the money a loss costs
typedef struct Gen5Player {
    unsigned short name[8]; // Unicode, 0xFFFF after the last character
    unsigned id;
    unsigned gender; // 0 male, 1 female
    unsigned money;
    unsigned badges;
} Gen5Player;

// An item of the player's bag and how many there are (item numbers are the same in both games)
#define GEN5_ITEMS_MAX 512
typedef struct Gen5Item {
    unsigned short item;
    unsigned short count;
} Gen5Item;

// A trainer the player battles (milestone 5): Platinum's trainer, whose party is made as Platinum makes it. Its class
// name is Platinum's; BW2 shows the sprite of its nearest class (gen5/src/trainers.c).
#define GEN5_TEXT_LENGTH 400
#define GEN5_ART_MAX_POSES 12
#define GEN5_ART_MAX_QUADS 64
#define GEN5_ART_MAX_SEQ 24

typedef struct Gen5Trainer {
    unsigned id; // Platinum's trainer ID
    unsigned platinumClass; // the game's own trainer class (Platinum's, or HGSS's: Gen5_SetGame)
    unsigned aiFlags; // Platinum's AI flags (gen5/src/trainers.c makes them BW2's)
    unsigned items[4];
    unsigned prizeBase; // The class's prize: the money for winning is its last Pokémon's level times 4 times this
    unsigned short name[16]; // Unicode, 0xFFFF after the last character
    unsigned short className[32];
    // What the trainer says when beaten, in BW2's text: 0xFFFE between lines, a page break as BW2's command
    unsigned short defeatText[GEN5_TEXT_LENGTH];
    // What the trainer says during the battle, as BW2's trainers do (btl_client.c's hints), each empty (0 or 0xFFFF
    // first) if it has none: [0] when its Pokémon is first hit, [1] at half HP, [2] with its last Pokémon, [3] with its
    // last Pokémon at half HP (HGSS's TRMSG_HIT_POKE_FIRST_TIME to TRMSG_LAST_POKE_HALF)
    unsigned short hintText[4][GEN5_TEXT_LENGTH];
    Gen5Pokemon party[GEN5_PARTY_MAX];
    int partyCount;
    // Art to draw for the trainer in place of BW2's sprite of its class (a Sinnoh trainer BW2 has no sprite for, from
    // Platinum's own): a 256x128 4-bit texture (low nibble first), its 16 colors (the first transparent), and the size
    // of the picture in the texture's top left corner. hasArt is 0 for BW2's own
    int hasArt;
    unsigned char artTexture[256 * 128 / 2];
    unsigned short artPalette[16];
    int artWidth;
    int artHeight;
    // The art is a list of poses (Platinum's cells), each some quads of the texture, and the animation Platinum plays
    // once (its sequence 1: pose and duration in ticks of 1/60 s for each step), after which the last pose stays.
    // A quad is its top left from the picture's origin (under the feet, y up), its size and its place in the texture
    int artPoseCount;
    unsigned char artPoseFirst[GEN5_ART_MAX_POSES];
    unsigned char artPoseQuads[GEN5_ART_MAX_POSES];
    int artQuadCount;
    short artQuad[GEN5_ART_MAX_QUADS][6];
    int artSeqCount;
    unsigned char artSeqPose[GEN5_ART_MAX_SEQ];
    unsigned short artSeqTicks[GEN5_ART_MAX_SEQ];
    int artLastPose;
} Gen5Trainer;

// A battle: the player's party and bag against one wild Pokémon, or a trainer (isTrainer). Gen5_BattleEnd writes back the party as
// the battle left it (HP, status, PP, experience, levels, moves, held items), what is left of each item, the money
// won or lost, and a caught Pokémon as the battle left it (with the ball it was caught in).
// A double battle (doubles): one trainer's two Pokémon at once, or two trainers' one each (hasTrainer2, trainer2), and
// the player alone or beside a partner (hasPartner, partner: a trainer of the player's side, which BW2's AI plays).
typedef struct Gen5Battle {
    Gen5Player player;
    int arenaBg; // BW2's battle background (the field environment's bgType) and terrain: where the battle is
    int arenaTerrain;
    int arenaAlt; // The tournament arena's alternate variant (BtlSetup.unkDD_6, which the World Tournament's final uses)
    int weather; // The weather the battle starts in (BW2's BTL_WEATHER_*: 0 none, 1 sun, 2 rain, 3 hail, 4 sandstorm), lasting
    int hour; // The time of day (the clock's: Platinum's morning, day, evening and night follow it), which lights the arena
    int minute;
    int zone; // The BW2 zone whose lights the arena takes (its daylight over the day)
    int textSpeed; // Platinum's Text Speed option: 0 slow, 1 normal, 2 fast (BW2's own numbers for them)
    int setStyle; // Platinum's Battle Style option: 1 is Set (no free switch after the opponent's Pokémon faints)
    Gen5Pokemon party[GEN5_PARTY_MAX];
    int partyCount;
    Gen5Item items[GEN5_ITEMS_MAX];
    int itemCount;
    Gen5Pokemon wild;
    int hasWild2; // A second wild Pokémon (a wild battle beside a partner)
    Gen5Pokemon wild2;
    int isTrainer;
    Gen5Trainer trainer;
    int doubles;
    int hasTrainer2;
    Gen5Trainer trainer2;
    int hasPartner;
    Gen5Trainer partner;
    int moneyChange;
    int caught; // A wild Pokémon was caught: caughtMon has it, caughtWild2 says which
    int caughtWild2;
    Gen5Pokemon caughtMon;
    // Nuzlocke mode (port/nuzlocke_mode.h): the level EXP takes no Pokémon past (0: none), no critical hits but from
    // moves that always land one, and the wild Pokémon a ball can't catch (it is knocked back as a trainer does it,
    // with catchRefusedText: Unicode, 0xFFFE between lines, 0xFFFF after the last character)
    int levelCap;
    // The training rules (port-common's port/training_rules.h): battle EXP times expMultiplier (Less Grinding: 2;
    // 0 counts as 1) before the cap, and with noEVs the player's Pokémon gain no EVs
    int expMultiplier;
    int noEVs;
    // The whole party's Exp. Share (Settings > Gameplay, Gen 6 style): the Pokémon that battled each get all the EXP,
    // the rest that can battle half, and a held Exp. Share adds nothing
    int expShareAll;
    int critGuard;
    int wildCatchRefused;
    int wild2CatchRefused;
    unsigned short catchRefusedText[GEN5_PORT_TEXT_LENGTH];
    // The Safari Zone (a wild battle, wild only): none of the player's Pokémon is on the field; the player throws Safari
    // Balls, bait and mud or runs, by Platinum's rules (src/safari.c: the catch and flee rates are Platinum's data for
    // the wild Pokémon's species, the two stages start at 6 and move with bait and mud). safariBalls is the balls left,
    // and what is left afterwards; safariFled says the Pokémon ran away
    int safari;
    int safariBalls;
    int safariCatchRate;
    int safariFleeRate;
    int safariFled;
    // HeartGold and SoulSilver: the wild Pokémon was hooked with a rod (BW2's fishing flag: the Lure Ball, the Dive
    // Ball), and the Apricorn Balls catch by HGSS's rules (battle_command.c: the Fast, Level, Lure, Heavy, Love, Moon
    // and Sport Balls; BW2 gives them none)
    int fishing;
    int apricornBalls;
    // HeartGold and SoulSilver's Bug-Catching Contest (a wild battle): the bag holds the contest's Sport Balls alone, and
    // the battle ends when the last one misses, as HGSS's does (the field then goes to the judging)
    int bugContest;
    // A legendary Pokémon's encounter (BW2's message without "wild"), a roaming Pokémon's (BW2's roaming AI: it flees),
    // and the party and every box full (no ball can be thrown, as Platinum's battle refuses one then). After a wild
    // battle, wild and wild2 hold the Pokémon as the battle left them (a roamer's HP and status go back to it)
    int legendary;
    int roamer;
    int boxesFull;
    // After a catch, ask "Give a nickname to the caught ...?" in the battle (BW2 asks in its field): nicknameWanted
    // says the answer was Yes (the game then opens its naming screen)
    int askNickname;
    int nicknameWanted;
    // HeartGold and SoulSilver: Mom keeps some of the prize money (the game moves it; the battle only says so, "Sent
    // some to Mom!" under the prize line, as HGSS's does)
    int momSavings;
    // The level up to which another trainer's Pokémon obeys, by the game's own rule for the player's badges (100: every
    // Pokémon obeys); 0 keeps BW2's ((badges + 1) * 10, all with 8)
    int obeyLevel;
    // The species the player has caught, a bit each from species 1 (bit 0 of byte 0), for BW2's Pokédex: its "data was
    // added to the Pokédex" for a new species only, and its critical captures' chance by the number caught
    unsigned char dexCaught[0x54];
    // For a catch the player gives no nickname with a full party: the game's own line about the PC it goes to, for
    // wild and wild2 (BW2's text, empty: none), shown after the answer
    unsigned short pcText[2][GEN5_TEXT_LENGTH];
    // Platinum's catching tutorial (a wild battle): BW2's capture demo plays it, with the party's and the wild Pokémon's
    // first moves and the game's two lines (BW2's text): [0] before the throw, [1] the throw
    int captureDemo;
    unsigned short demoText[2][GEN5_TEXT_LENGTH];
    // A battle facility's (the Battle Frontier's): BW2's BTL_TYPE_FACILITY, its Battle Subway's battle (no EXP, the
    // player may forfeit, the trainer's line at the end), with no bag
    int facility;
} Gen5Battle;

// How a battle ended, for Platinum
enum Gen5BattleResult {
    GEN5_BATTLE_WON,
    GEN5_BATTLE_LOST,
    GEN5_BATTLE_RAN,
    GEN5_BATTLE_CAUGHT,
    GEN5_BATTLE_FAILED, // The Gen 5 code couldn't start or run it
};

// Starts BW2's systems the first time (they stay up), then the battle. Its files are in gen5Dir (Gen5_FilesInit).
// FALSE if it can't start.
int Gen5_BattleBegin(const Gen5Battle *battle, const char *gen5Dir);

// Once a frame, before the VBlank: TRUE while the battle runs
// The keys held (PAD_Read's bits) and the touch screen this frame, as the game read them: BW2's code reads them
// from here. Before each Gen5_BattleFrame
void Gen5_SetInput(unsigned keys, int touch, int x, int y);

// What happened in the battle since the last call, as bits (the game's test scripts wait for them)
enum Gen5BattleEvent {
    GEN5_EVENT_COMMAND = 1 << 0, // The battle asks the player what to do
    GEN5_EVENT_VICTORY_MUSIC = 1 << 1, // The battle is won: Platinum's victory music is to play
};

unsigned Gen5_TakeEvents(void);

int Gen5_BattleFrame(void);

// Widescreen (milestone 6): BW2's 3D drawn ratio times as wide as the DS's, unstretched (its camera and the Pokémon
// sprites' own projection widened), for libntr's wide scene; 1 for the DS's. Before each Gen5_BattleFrame
void Gen5_SetWidescreen(float ratio);
// Whether a move's full-screen background is up, for its sides to be mirrored in a wide scene
int Gen5_MoveBgShown(void);

// The game playing, by its Gen 4 version number (HeartGold 7, SoulSilver 8, Platinum 12, the default; BW2 numbers
// them the same): the origin game of its Pokémon in BW2, and whose trainer classes Gen5Trainer.platinumClass holds
// (gen5/src/trainers.c). Before Gen5_BattleBegin
void Gen5_SetGame(int version);
int Gen5_GameVersion(void);

// The HP boxes' look: White 2's light ones (1) or Black 2's dark ones (0, the default). Both are in either version's
// files. Before Gen5_BattleBegin
void Gen5_SetWhiteGauges(int white);
// The thrown Apricorn Balls' palettes (HGSS: lib/port/gen5_rocket.c adds them to its copy of archive 94, from this
// member, in ball order, the Fast Ball's first); 0: none, they fly as a Poké Ball
void Gen5_SetApricornBallSprites(int firstPalette);

// In the VBlank: BW2's VBlank work (VRAM transfers, its VBlank tasks and callback)
void Gen5_BattleVBlank(void);

// After the last frame: frees the battle and gives its result. The party and money change go into battle, the one
// Gen5_BattleBegin had (unchanged if the battle failed).
enum Gen5BattleResult Gen5_BattleEnd(Gen5Battle *battle);

// The Pokémon summary screen, in BW2's own (the summary of "Gen 5 screens"): the player's party (or one Pokémon) and
// which to show. partyCount Pokémon can be paged through; mode 1 asks which move to forget for `move` (Gen5Summary.slot
// and result say what was chosen). Gen5_SummaryBegin, then the same Gen5_SetInput / Gen5_SetWidescreen /
// Gen5_BattleFrame / Gen5_BattleVBlank as a battle, until Gen5_BattleFrame returns 0, then Gen5_SummaryEnd.
enum Gen5SummaryMode {
    GEN5_SUMMARY_NORMAL,
    GEN5_SUMMARY_FORGET_MOVE, // Pick a move to forget for `move`
};

enum Gen5SummaryResult {
    GEN5_SUMMARY_BACK, // Left with B or the back button
    GEN5_SUMMARY_CLOSE, // Left with X, to the field
    GEN5_SUMMARY_FORGET, // A move was chosen to forget: slot
    GEN5_SUMMARY_FAILED,
};

typedef struct Gen5Summary {
    Gen5Player player;
    Gen5Pokemon party[GEN5_PARTY_MAX];
    int partyCount;
    int index; // The Pokémon shown first; the one shown last when it ends
    int mode; // enum Gen5SummaryMode
    unsigned move; // The move to be learnt, in GEN5_SUMMARY_FORGET_MOVE
    int slot; // The move slot chosen to forget
    int result; // enum Gen5SummaryResult
} Gen5Summary;

int Gen5_SummaryBegin(const Gen5Summary *summary, const char *gen5Dir);
enum Gen5SummaryResult Gen5_SummaryEnd(Gen5Summary *summary);
// Whether BW2 counts a move as an HM (the Summary won't let one be forgotten): Cut, Fly, Surf, Strength, Waterfall,
// Dive. Any time, the library need not run
int Gen5_MoveIsHM(unsigned move);

// The party list (BW2's overlay 165, the party screen of "Gen 5 screens"): the player's party, to look at, reorder,
// open a Pokémon's summary (run from inside it, as BW2's field does), take its held item or use a field move; or to
// pick a Pokémon from. The Gen 4 game's bag stays the authority for items: the list's own bag is empty but for the
// one item being given, so GIVE ends the list (GEN5_PARTY_GIVE_ITEM_REQUEST) for the game's bag to choose it, and
// what the list did shows in heldAfter (the game moves items between its bag and its Pokémon from the difference).
// Mail stays the game's: a party holding mail isn't handed to the list (gen5/game/gen5_party.c).
// Gen5_PartyBegin, then the frame calls as for the Summary, then Gen5_PartyEnd. Game side: gen5/game/gen5_party.h.
enum Gen5PartyMode {
    GEN5_PARTY_FIELD, // From the start menu: look at the party, open a Pokémon's summary, switch two, items, field moves
    GEN5_PARTY_SELECT, // Pick one Pokémon
    GEN5_PARTY_GIVE_ITEM, // Pick the Pokémon to give `item` to (the bag's GIVE), then gives it
    GEN5_PARTY_GIVE_FROM_BAG, // Give `item` to the Pokémon at cursor (the list's GIVE, back from the bag), then FIELD
};

enum Gen5PartyResult {
    GEN5_PARTY_CANCEL,
    GEN5_PARTY_PICKED,
    GEN5_PARTY_FIELD_MOVE, // A field move was chosen for the Pokémon at picked
    GEN5_PARTY_GIVE_ITEM_REQUEST, // The ITEM menu's GIVE: the player picks the item from the bag, for the Pokémon at picked
    GEN5_PARTY_FAILED,
};

// The field moves as BW2's party list numbers them (its result minus POKELIST_RESULT_CUT; 13 and on are the port's,
// gen5/patches/src/ov165/plist_sys.c.patch)
enum Gen5FieldMove {
    GEN5_FIELD_MOVE_CUT,
    GEN5_FIELD_MOVE_SURF,
    GEN5_FIELD_MOVE_WATERFALL,
    GEN5_FIELD_MOVE_STRENGTH,
    GEN5_FIELD_MOVE_FLY,
    GEN5_FIELD_MOVE_FLASH,
    GEN5_FIELD_MOVE_TELEPORT,
    GEN5_FIELD_MOVE_DIG,
    GEN5_FIELD_MOVE_SWEET_SCENT,
    GEN5_FIELD_MOVE_CHATTER,
    GEN5_FIELD_MOVE_DIVE, // BW2 only
    GEN5_FIELD_MOVE_MILK_DRINK, // Done inside the list
    GEN5_FIELD_MOVE_SOFTBOILED, // Done inside the list
    GEN5_FIELD_MOVE_ROCK_SMASH,
    GEN5_FIELD_MOVE_DEFOG,
    GEN5_FIELD_MOVE_ROCK_CLIMB,
    GEN5_FIELD_MOVE_WHIRLPOOL, // HGSS
    GEN5_FIELD_MOVE_HEADBUTT, // HGSS
    GEN5_FIELD_MOVE_COUNT,
};

// Whether the field move `kind` (enum Gen5FieldMove) can be used now: 0 yes, 1 not here, 2 a badge is missing, 3 not
// with a partner, 4 already surfing (BW2's POKELIST_HM_CHECK_*)
typedef int (*Gen5HMCheck)(int kind);

typedef struct Gen5Party {
    Gen5Player player;
    Gen5Pokemon party[GEN5_PARTY_MAX];
    int partyCount;
    int mode; // enum Gen5PartyMode
    int cursor; // The Pokémon the cursor starts on
    Gen5HMCheck hmCheck; // For GEN5_PARTY_FIELD: the field moves' availability (NULL: none can be used)
    unsigned short hmFree[GEN5_PARTY_MAX][4]; // Field moves lent to each Pokémon (HM-free: moves nobody knows), 0 none
    unsigned item; // The item to give (GEN5_PARTY_GIVE_ITEM, GEN5_PARTY_GIVE_FROM_BAG), from the game's bag
    // Out, each by the Pokémon's index in `party` as given: its held item and HP (Milk Drink, Softboiled) afterwards
    unsigned heldAfter[GEN5_PARTY_MAX];
    unsigned hpAfter[GEN5_PARTY_MAX];
    int fieldMove; // Out: the field move chosen (enum Gen5FieldMove), or -1
    int picked; // Out: the slot picked, in the new order
    int order[GEN5_PARTY_MAX]; // Out: the new order, each slot's index in `party` as given (always a permutation)
} Gen5Party;

int Gen5_PartyBegin(const Gen5Party *party, const char *gen5Dir);
// Ends the list. On GEN5_PARTY_FAILED the out fields leave the party as it was (identity order, items and HP unchanged)
enum Gen5PartyResult Gen5_PartyEnd(Gen5Party *party);

#ifdef __cplusplus
}
#endif

#endif // GEN5_API_H
