#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { FA_DISCORD_BRIDGE_ABI_2=2 };
enum { FA_DISCORD_GENERIC=0, FA_DISCORD_MENUS=1, FA_DISCORD_LOBBY=2, FA_DISCORD_SOLO=3, FA_DISCORD_ONLINE=4 };
typedef struct fa_discord_activity_v2 {uint32_t phase,lap,total;} fa_discord_activity_v2;
typedef struct fa_discord_bridge_v2 {
 uint32_t abi_version,table_size;
 int32_t (*submit)(fa_discord_activity_v2);
 void (*pump)(void);
 void (*clear)(void);
 void (*shutdown)(void);
} fa_discord_bridge_v2;
typedef int32_t (*fa_discord_get_api_v2_fn)(uint32_t,uint32_t,fa_discord_bridge_v2*);
#ifdef __cplusplus
}
#endif
