// Reads a USB device's description of itself, to learn how a webcam sends video.
// No Wii headers here.
#ifndef USBCAM_H
#define USBCAM_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CAM_FORMATS 4
#define CAM_SIZES   10
#define CAM_PIPES   16

typedef enum { CAM_PLAIN, CAM_JPEG, CAM_OTHER_FORMAT } cam_kind_t;

typedef struct {
	char name[5]; // such as YUY2 or MJPG
	cam_kind_t kind;
	uint8_t index; // the number the camera gives this format
	int count;
	struct { uint16_t w, h; uint8_t index, fps; } size[CAM_SIZES];
} cam_format_t;

// One way of receiving video. Cameras usually offer several, at different speeds.
typedef struct {
	uint8_t interface, alt, address;
	bool bulk;      // sent like a file. Otherwise isochronous, which is strictly timed
	uint16_t bytes; // most it sends at a time
} cam_pipe_t;

typedef struct {
	bool standard;    // follows the USB webcam standard (UVC)
	uint16_t version; // of that standard, 0x0100 is 1.0
	uint8_t class;    // of the first interface. 0xFF means it has its own protocol
	int interfaces;
	int formats, pipes;
	cam_format_t format[CAM_FORMATS];
	cam_pipe_t pipe[CAM_PIPES];
} cam_info_t;

// data is the device's full configuration descriptor. Returns false if it is damaged.
bool cam_parse(const uint8_t *data, size_t len, cam_info_t *out);
const char *cam_verdict(const cam_info_t *c); // one line on how hard a driver would be
#endif
