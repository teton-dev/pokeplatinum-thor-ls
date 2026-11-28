#include "port/infinite_tm.h"

#include "constants/items.h"
#include "port/sim_config_prj.h"
#ifdef GEN5_BATTLES
#include "gen5_screens.h"
#endif

BOOL InfiniteTM_Applies(u16 item)
{
    if (item < ITEM_TM01 || item >= ITEM_HM01) {
        return FALSE;
    }
#ifdef GEN5_BATTLES
    // Also implied by the Gen 5 screens (BW2 never uses up a TM): the rule both games share
    return Gen5Screens_InfiniteTMs();
#else
    const SIM_Config_prj_type *config = SIM_Config_prj_GetConfig();
    return config != NULL && config->infiniteTMs;
#endif
}
