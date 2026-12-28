#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
// ABI design only. SDK types, heap ownership, text, IDs, and callbacks never
// cross the module boundary. The implementation is Full Auto-specific.
enum { FA_DISCORD_BRIDGE_ABI_1 = 1 };
enum { FA_DISCORD_PENDING = 0, FA_DISCORD_ACTIVE = 1, FA_DISCORD_FAILED = 2 };
typedef struct fa_discord_bridge_v1 {
  uint32_t abi_version;
  uint32_t table_size;
  int32_t (*begin_static)(void);
  int32_t (*pump)(void);
  void (*clear)(void);
  void (*shutdown)(void);
} fa_discord_bridge_v1;
typedef int32_t (*fa_discord_get_api_fn)(uint32_t version, uint32_t out_size, fa_discord_bridge_v1* out);
#ifdef __cplusplus
}
#endif
