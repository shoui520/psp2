#include <sys/param.h>
#include <lib/libkern/libkern.h>
#include <lib/libsa/loadfile.h>

#include "stand.h"
#include "nbl_mach.h"
#include "trf.h"

/*
 * Load the TRF file `name' at its load address: its marks in `marks'. 0, or -1 after the
 * message.
 */
#line 30
int
loadfile_trf(name, marks)
	const char *name;
	u_long *marks;
{
	struct trf *trf;
	u_long value, size;
	int error;

	if (trf_open(&trf, name) < 0) {
#line 44
		NBL_ERR("cannot open file: %s\n", name);
		return (-1);
	}

	if (trf_get_entry(trf, &value) >= 0)
		marks[MARK_ENTRY] = value;
	if (trf_get_load_addr(trf, &value) >= 0)
		marks[MARK_START] = value;

	if ((error = trf_get_size(trf, &size)) < 0)
#line 63
		NBL_ERR("cannot get load size: %s\n", name);
	else if ((error = is_valid_range(marks[MARK_START], size)) != 0)
#line 70
		NBL_ERR("invalid load address range: 0x%08x-0x%08x\n", marks[MARK_START],
		    marks[MARK_START] + size - 1);
	else if ((error = trf_load(trf, marks[MARK_START], 1)) < 0)
#line 88
		NBL_ERR("cannot load TRF image: %s\n", name);
	else
		marks[MARK_END] = marks[MARK_START] + error;

	if (trf_close(trf) < 0) {
#line 96
		NBL_ERR("cannot close file: %s\n", name);
		return (-1);
	}
	return (error < 0 ? -1 : 0);
}
