#ifndef PORT_TRAINING_RULES_GAME_H
#define PORT_TRAINING_RULES_GAME_H

// Platinum's side of the training rules (port-common's port/training_rules.h; docs/thor/dev/training-rules.md):
// Less Grinding and the level cap (settings), No EVs and Fixed IVs (the save's, port/nuzlocke_mode.h). In
// src/port/training_rules_platinum.c. Game thread.

#include <nitro/types.h>

struct Pokemon;
struct BoxPokemon;
struct Party;

// The level no Pokemon may pass by battle EXP: the setting's and Nuzlocke mode's, the lower (0: none)
int TrainingRules_LevelCap(void);
// The EXP a Pokemon gets from a battle: twice with Less Grinding (never past level 100), then no further than the cap
u32 TrainingRules_ScaleExp(struct Pokemon *mon, u32 exp);
u32 TrainingRules_CapExp(struct Pokemon *mon, u32 exp);

// A new Pokemon's IVs under Fixed IVs (pokemon.c, where every Pokemon is made), as the player's (wild Pokemon become
// theirs); the Pokemon of a trainer's party being built are left to TrainingRules_ApplyToTrainerParty
void TrainingRules_OnMonCreated(struct BoxPokemon *boxMon);
// Around a trainer's party being built (trainer_data.c): its IVs and EVs under the rules, for that trainer class
void TrainingRules_BeginTrainerParty(void);
void TrainingRules_ApplyToTrainerParty(struct Party *party, int trainerClass);
// The player's party in a battle about to start (the battle's copy, which goes back to the save after) fits the
// rules: Pokemon that came from trades, eggs or the save editor, or a change made while the battle was set up
void TrainingRules_ApplyToPlayerParty(struct Party *party);
// An EV-raising item (vitamins) with No EVs on
BOOL TrainingRules_RefusesItem(u16 item, int heapID);

#endif // PORT_TRAINING_RULES_GAME_H
