#if 0
#include "defs.h"	/*->magic.h (u8,u15x)*/
#endif

typedef enum {
    MAGIC_S3M,
    MAGIC_MOD ,MAGIC_MODX, MAGIC_MOD15,
    MAGIC_MTM
} MagicType;

//#include "magic.h_"
i15x magic(const u8 *p, i31x size, MagicType *mtp, i15x *numChp);
