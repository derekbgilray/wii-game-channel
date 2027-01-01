// Runs the controller test on the Wii.
#ifndef LAB_WII_H
#define LAB_WII_H
#include <gccore.h>
#include "dot.h"

// Returns when HOME is pressed. back is the hidden framebuffer, kept up to date.
void lab_run(GXRModeObj *rmode, void *xfb[2], int *back, area_t area);
#endif
