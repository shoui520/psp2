/*
 * bootprof_sdmwl_nbl.c - the boot profiles, loaded from and saved to their SDM image
 *
 * The bootprof command's load and save: the profiles in memory (bootprof.c) packed into a
 * chunk of the log and written, or the latest chunk read and unpacked (bootprof_sdmwl.c,
 * which NBL builds from sdmdrv). The kernel's counterpart is bootprof_sdmwl_linux.c, which
 * copies the chunk from and to the bootprof program's memory instead.
 */
#include <sys/types.h>
#include <sys/errno.h>

#include "stand.h"
#include "bootprof.h"

/*
 * load the profiles of the latest chunk, in place of those in memory; 0, -ENOMEM, or
 * bootprof_sdmwl_read_data()'s and bootprof_unpack_data()'s errors
 */
int
bootprof_sdmwl_load(void)
{
	unsigned int size;
	void *data;
	int ret, err;

	ret = -ENOMEM;
	size = bootprof_data_size();
	data = bootprof_sdmwl_alloc_data(size);
	if (data == NULL) {
#line 48
		NBL_ERR("failed to bootprof_sdmwl_alloc_data()\n");
	} else {
		/* a missing image or chunk is printed by bootprof_sdmwl.c */
		err = bootprof_sdmwl_read_data(data, size);
		ret = err;
		if (err >= 0) {
			err = bootprof_unpack_data(data, size);
			ret = 0;
			if (err < 0) {
#line 64
				NBL_ERR("failed to bootprof_unpack_data()\n");
				ret = err;
			}
		}
		bootprof_sdmwl_free_data(data, size);
	}
	return (ret);
}

/*
 * save the profiles in memory as the log's next chunk; 0, -ENOMEM, or
 * bootprof_pack_data()'s and bootprof_sdmwl_write_data()'s errors
 */
int
bootprof_sdmwl_save(void)
{
	unsigned int size;
	void *data;
	int ret, err;

	ret = -ENOMEM;
	size = bootprof_data_size();
	data = bootprof_sdmwl_alloc_data(size);
	if (data == NULL) {
#line 93
		NBL_ERR("failed to bootprof_sdmwl_alloc_data()\n");
	} else {
		err = bootprof_pack_data(data, size);
		ret = err;
		if (err < 0) {
#line 101
			NBL_ERR("failed to bootprof_pack_data()\n");
		} else {
			err = bootprof_sdmwl_write_data(data, size);
			ret = 0;
			if (err < 0) {
#line 109
				NBL_ERR("failed to bootprof_sdmwl_write_data()\n");
				ret = err;
			}
		}
		bootprof_sdmwl_free_data(data, size);
	}
	return (ret);
}
