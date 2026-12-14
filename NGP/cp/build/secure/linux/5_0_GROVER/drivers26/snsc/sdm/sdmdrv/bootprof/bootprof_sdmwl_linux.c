/*
 * bootprof_sdmwl_linux.c - the boot profiles, from and to the caller's memory
 *
 * /dev/bootprof's requests (bootprof_linux.c) carry the packed profiles in the caller's
 * memory; bootprof_sdmwl.c reads and writes them in a buffer of the kernel's, a whole
 * chunk long. These copy between the two. NBL's bootprof_sdmwl_nbl.c is the same for its
 * own memory, with no copy.
 */
#include <linux/kernel.h>
#include <linux/errno.h>
#include <asm/uaccess.h>

#include "../sdmdrv.h"
#include "bootprof.h"

/*
 * bootprof_sdmwl_linux_read_data - read the packed profiles into the caller's memory
 * @data: the caller's buffer
 * @data_len: its length, at most BOOTPROF_SDMWL_DATA_MAX: the first data_len bytes of the
 *	latest chunk are copied to it
 *
 * Returns 0 or a negative errno: bootprof_sdmwl_read_data()'s errors, -EINVAL for a NULL
 * buffer, -ENOMEM, or -EFAULT when the buffer cannot be written.
 *
 * The bytes past the profiles' own length (the program finds it in the data) are the
 * chunk's 0xff padding.
 *
 * The chunk is read whole into a buffer of the kernel's, then the part asked for is
 * copied out; the buffer is freed again before the request returns, whether or not the
 * read worked.
 */
int bootprof_sdmwl_linux_read_data(void *data, unsigned int data_len)
{
	void *buf;
	int ret, err;

	/*
	 * the buffer is the caller's; only its address is checked here, copy_to_user()
	 * checks the rest
	 */
	if (data == NULL) {
		SDMDRV_ERR("data is NULL\n");
		ret = -EINVAL;
	} else {
		/*
		 * the kernel's buffer, a whole chunk (bootprof_sdmwl_alloc_data() checks data_len)
		 */
		buf = bootprof_sdmwl_alloc_data(data_len);
		if (buf == NULL) {
			SDMDRV_ERR("failed to bootprof_sdmwl_alloc_data()\n");
			ret = -ENOMEM;
		} else {
			/*
			 * the latest chunk; its errors are bootprof_sdmwl_read_data()'s
			 * and printed there
			 */
			err = bootprof_sdmwl_read_data(buf, data_len);
			if (err < 0) {
				ret = err;
			} else if (copy_to_user((void __user *)data, buf, data_len) != 0) {
				/*
				 * the part the caller asked for; the trailer stays in
				 * the kernel
				 */
				SDMDRV_ERR("failed to copy_to_user()\n");
				ret = -EFAULT;
			} else {
				ret = 0;
			}
			bootprof_sdmwl_free_data(buf, data_len);
		}
	}
	return ret;
}

/*
 * bootprof_sdmwl_linux_write_data - write the packed profiles from the caller's memory
 * @data, @data_len: the caller's buffer holding them, and their length
 *
 * Returns 0, bootprof_sdmwl_write_data()'s error, -EINVAL, -ENOMEM or -EFAULT.
 */
int bootprof_sdmwl_linux_write_data(void *data, unsigned int data_len)
{
	void *buf;
	int ret;

	/* the buffer is the caller's; copy_from_user() checks the rest of it */
	if (data == NULL) {
		SDMDRV_ERR("data is NULL\n");
		ret = -EINVAL;
	} else {
		/*
		 * the kernel's buffer, a whole chunk; the write makes the rest its trailer
		 */
		buf = bootprof_sdmwl_alloc_data(data_len);
		if (buf == NULL) {
			SDMDRV_ERR("failed to bootprof_sdmwl_alloc_data()\n");
			ret = -ENOMEM;
		} else {
			/*
			 * the whole block is copied before the image is touched
			 */
			if (copy_from_user(buf, (void __user *)data, data_len) != 0) {
				SDMDRV_ERR("failed to copy_from_user()\n");
				ret = -EFAULT;
			} else {
				/*
				 * the log's next chunk
				 */
				ret = bootprof_sdmwl_write_data(buf, data_len);
				if (ret < 0)
					SDMDRV_ERR("failed to bootprof_sdmwl_write_data()\n");
				else
					ret = 0;
			}
			bootprof_sdmwl_free_data(buf, data_len);
		}
	}
	return ret;
}
