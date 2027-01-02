// Finding and reading USB devices on the Wii.
#ifndef USB_WII_H
#define USB_WII_H
#include <gccore.h>
#include <ogc/usb.h>

// Reads a device's full configuration descriptor. This changes no setting on it.
// Returns its length, or a negative error code. data must be 32-byte aligned.
s32 usb_describe(const usb_device_entry *dev, u8 *data, u32 size);
// Newer Wii software lists each part of a device separately. Opens the part with this
// interface number, out of the count devices in list that match dev.
s32 usb_open_part(const usb_device_entry *list, int count, const usb_device_entry *dev, u8 interface, s32 *fd);
// Picks one of a part's settings, such as on or off for a microphone.
s32 usb_switch(s32 fd, u8 interface, u8 setting);
#endif
