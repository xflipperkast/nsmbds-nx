#ifdef __cplusplus
extern "C" unsigned nx_cheats[2],nx_cheat_frame;
#endif
enum {
#define CHEAT(id,group,name,note) C_##id,
#include "cheats.def"
#undef CHEAT
    C_COUNT
};
#define ACTIVE_CHEAT(id) ((nx_cheats[C_##id/32]>>(C_##id%32))&1u)
