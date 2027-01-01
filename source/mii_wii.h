// Reads the Miis saved on this Wii. Read-only: nothing here may ever write.
#ifndef MII_WII_H
#define MII_WII_H
#include "mii.h"

// Returns how many Miis were loaded, or a negative error code.
int mii_load(mii_t *out, int max);
#endif
