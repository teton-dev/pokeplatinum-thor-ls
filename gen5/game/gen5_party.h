#ifndef GEN5_GAME_GEN5_PARTY_H
#define GEN5_GAME_GEN5_PARTY_H

// Black 2 and White 2's party list in place of the Gen 4 game's party menu (Settings > Battles > Gen 5 screens), the
// part both games share: it converts the party, runs the list and applies what it changed (order, held items, HP) to
// the game's party and bag. Each game's party menu hook (Platinum src/port/gen5_party.c, HGSS lib/port/gen5_party.c)
// turns its own arguments into a request and the outcome into its own exit codes.
//
// Items: the game's bag is the authority. The list's GIVE ends it (GEN5_PARTY_GIVE_ITEM_REQUEST) for the game's own
// bag to choose the item; the game reopens the party with GEN5_PARTY_GIVE_FROM_BAG and that item. A taken item goes
// into the game's bag. Mail stays the game's: a party with a Pokémon holding mail, or mail to give, gets the game's
// own party menu.

#include "gen5_game.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Gen5PartyRequest {
    struct Party *party;
    struct Bag *bag;
    int mode; // enum Gen5PartyMode
    int cursor;
    unsigned item; // GEN5_PARTY_GIVE_ITEM, GEN5_PARTY_GIVE_FROM_BAG
    Gen5HMCheck hmCheck; // GEN5_PARTY_FIELD: the game's own field move check (NULL: none can be used)
    unsigned short hmFree[GEN5_PARTY_MAX][4]; // Field moves without HMs lent to each Pokémon (Gen5Party.hmFree)
} Gen5PartyRequest;

typedef struct Gen5PartyOutcome {
    enum Gen5PartyResult result;
    int picked; // The slot picked (in the party's new order), -1 none
    int fieldMove; // enum Gen5FieldMove for GEN5_PARTY_FIELD_MOVE, else -1
} Gen5PartyOutcome;

// TRUE: the Gen 5 list runs (the frames go to Gen5PartyScreen_Main until it returns TRUE, then Gen5PartyScreen_End).
// FALSE: the game's own party menu should run (the screens are off, no ROM, mail, or the list couldn't start)
BOOL Gen5PartyScreen_Begin(const Gen5PartyRequest *request);
BOOL Gen5PartyScreen_IsActive(void);
BOOL Gen5PartyScreen_Main(void); // TRUE when the list is done
// Applies the list's changes to the request's party and bag, and says how it ended
void Gen5PartyScreen_End(Gen5PartyOutcome *outcome);

#ifdef __cplusplus
}
#endif

#endif // GEN5_GAME_GEN5_PARTY_H
