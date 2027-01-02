// The controller test: shows what every connected controller is doing.
// No Wii headers here. lab_wii.c fills in lab_input_t.
#ifndef LAB_H
#define LAB_H
#include <stdbool.h>
#include <stdint.h>
#include "dot.h"
#include "motion.h"
#include "sound.h"
#include "usbcam.h"

#define LAB_REMOTES 4
#define LAB_PADS    4
#define LAB_USB_MAX 8
#define LAB_USB_DAMAGED (-1000) // the device's description made no sense

typedef enum {
	PAGE_REMOTE, PAGE_EXTENSION, PAGE_GAMECUBE, PAGE_LIGHTS, PAGE_MOTIONPLUS,
	PAGE_EVERYONE, PAGE_USB, PAGE_SOUND, PAGE_COUNT
} page_t;

typedef struct { uint32_t mask; const char *name; } button_t; // lists end with a NULL name
typedef struct { float x, y; } stick_t; // -1 to 1, right and up are positive

typedef enum { EXT_NONE, EXT_NUNCHUK, EXT_CLASSIC, EXT_MOTIONPLUS, EXT_OTHER } ext_type_t;

typedef struct {
	bool on;
	uint32_t held;
	const button_t *buttons, *ext_buttons;
	int battery; // percent
	vec3_t g;
	bool pointing;
	float x, y, meters; // pointer on screen, and distance from the sensor bar
	struct { bool on; int x, y, size; } light[4]; // camera view, 1024 x 768
	ext_type_t ext;
	stick_t left, right; // the Nunchuk uses left
	float trigger_l, trigger_r; // 0 to 1
	vec3_t ext_g; // Nunchuk
	gyro_raw_t gyro;
} lab_remote_t;

typedef struct {
	bool on;
	uint32_t held;
	const button_t *buttons;
	stick_t stick, c;
	float trigger_l, trigger_r;
} lab_pad_t;

typedef enum { MIC_NONE, MIC_ON, MIC_ERROR } mic_state_t;
#define LAB_MIC_BUSY (-1001) // still finishing from last time

typedef struct {
	mic_state_t state;
	int error, rate;
	uint16_t vendor, product;
	int packets, lost; // pieces of sound that arrived, and that went missing
	sound_t sound;
} lab_mic_t;

typedef struct {
	lab_remote_t remote[LAB_REMOTES];
	lab_pad_t pad[LAB_PADS];
	struct { bool on; float kg[4]; } board; // front left, front right, back left, back right
	int usb_count; // or a negative error code
	struct { uint16_t vendor, product; } usb[LAB_USB_MAX];
	int usb_open;  // which device is being looked at, from 1. 0 shows the list
	int usb_error; // 0 if it could be read
	bool usb_slow; // the Wii only offers it the old, slow USB speed
	cam_info_t cam;
	lab_mic_t mic;
} lab_input_t;

typedef struct { motion_t motion; gesture_t last; int count; float peak; } lab_gestures_t;

typedef struct {
	page_t page;
	int shown, shown_pad; // the remote and GameCube controller on display
	lab_gestures_t remote[LAB_REMOTES], ext[LAB_REMOTES];
	gyro_t gyro[LAB_REMOTES];
	float turn[LAB_REMOTES][3];
	bool turn_ready[LAB_REMOTES];
} lab_t; // start from all zeros

void lab_page(lab_t *l, int step); // 1 is the next page, -1 the previous one
void lab_update(lab_t *l, const lab_input_t *in); // once per frame
void lab_draw(const lab_t *l, const lab_input_t *in, canvas_t c, area_t a);
#endif
