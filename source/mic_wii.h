// Gets sound from a standard USB microphone.
#ifndef MIC_WII_H
#define MIC_WII_H
#include <ogc/usb.h>
#include "lab.h"

// Looks for a microphone among these devices and starts it.
void mic_start(lab_mic_t *mic, const usb_device_entry *list, int count);
void mic_update(lab_mic_t *mic); // call every frame while listening
void mic_stop(lab_mic_t *mic);
#endif
