#include "usb_wii.h"
#include <string.h>

// Newer Wii software delivers sound only if it is told itself which setting a part uses.
// libogc has no function for that and keeps its connection to the USB system private, so
// the linker sends libogc's opens through here (see LDFLAGS) to note that connection. Each
// open is passed on unchanged. These are the only direct system calls in the game, and
// "make test" allows only these exact lines: nothing here can reach the Wii's storage.
static s32 usb_system = -1;

s32 __real_IOS_Open(const char *path, u32 mode);
s32 __wrap_IOS_Open(const char *path, u32 mode)
{
	s32 fd = __real_IOS_Open(path, mode);
	if (path && strcmp(path, "/dev/usb/ven") == 0)
		usb_system = fd;
	return fd;
}

#define USB_SET_SETTING 7

s32 usb_switch(s32 fd, u8 interface, u8 setting)
{
	static u32 ask[8] ATTRIBUTE_ALIGN(32);
	// Here newer software's device numbers are negative or large, older ones' small.
	if ((fd < 0 || fd >= 0x20) && usb_system >= 0) {
		memset(ask, 0, sizeof ask);
		ask[0] = fd;
		((u8 *)ask)[8] = setting;
		s32 ret = IOS_Ioctl(usb_system, USB_SET_SETTING, ask, sizeof ask, NULL, 0);
		if (ret >= 0)
			return ret;
	}
	return USB_SetAlternativeInterface(fd, interface, setting);
}

// Newer Wii software wants this asked before anything else is sent to a device.
// Returns the part's interface number, or a negative error code.
static s32 wake(s32 fd)
{
	usb_devdesc d;
	s32 ret = USB_GetDescriptors(fd, &d);
	if (ret < 0)
		return ret;
	ret = 0;
	if (d.bNumConfigurations && d.configurations && d.configurations->bNumInterfaces && d.configurations->interfaces)
		ret = d.configurations->interfaces->bInterfaceNumber;
	USB_FreeDescriptors(&d);
	return ret;
}

s32 usb_describe(const usb_device_entry *dev, u8 *data, u32 size)
{
	const u8 read = USB_CTRLTYPE_DIR_DEVICE2HOST | USB_CTRLTYPE_TYPE_STANDARD | USB_CTRLTYPE_REC_DEVICE;
	s32 fd;
	u32 len = 0;
	s32 ret = USB_OpenDevice(dev->device_id, dev->vid, dev->pid, &fd);
	if (ret < 0)
		return ret;
	if (dev->device_id != 0)
		wake(fd);
	// The first 9 bytes say how long the whole description is.
	ret = USB_ReadCtrlMsg(fd, read, USB_REQ_GETDESCRIPTOR, USB_DT_CONFIG << 8, 0, USB_DT_CONFIG_SIZE, data);
	if (ret >= 0) {
		len = data[2] | data[3] << 8;
		if (len > size)
			len = size;
		if (len > USB_DT_CONFIG_SIZE)
			ret = USB_ReadCtrlMsg(fd, read, USB_REQ_GETDESCRIPTOR, USB_DT_CONFIG << 8, 0, len, data);
	}
	USB_CloseDevice(&fd);
	return ret < 0 ? ret : (s32)len;
}

s32 usb_open_part(const usb_device_entry *list, int count, const usb_device_entry *dev, u8 interface, s32 *fd)
{
	if (dev->device_id == 0) // the older software lists the whole device once
		return USB_OpenDevice(0, dev->vid, dev->pid, fd);
	for (int i = 0; i < count; i++) {
		if (list[i].vid != dev->vid || list[i].pid != dev->pid)
			continue;
		s32 ret = USB_OpenDevice(list[i].device_id, list[i].vid, list[i].pid, fd);
		if (ret < 0)
			continue;
		if (wake(*fd) == interface)
			return 0;
		USB_CloseDevice(fd);
	}
	return -4; // no such part
}
