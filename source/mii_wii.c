#include "mii_wii.h"
#include <gccore.h>

#define MII_FILE "/shared2/menu/FaceLib/RFL_DB.dat"

int mii_load(mii_t *out, int max)
{
	// The Wii reads in 32-byte blocks, so round the buffer up to one.
	static u8 db[(MII_DB_SIZE + 31) & ~31] ATTRIBUTE_ALIGN(32);

	s32 ret = ISFS_Initialize();
	if (ret < 0)
		return ret;
	s32 fd = ISFS_Open(MII_FILE, ISFS_OPEN_READ);
	if (fd < 0)
		return fd;
	ret = ISFS_Read(fd, db, sizeof db);
	ISFS_Close(fd);
	if (ret < 0)
		return ret;
	return mii_parse(db, ret, out, max);
}
