#include "usb_wii.h"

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
