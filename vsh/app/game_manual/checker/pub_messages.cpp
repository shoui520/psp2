/* The texts of the publishing tools' messages by their codes, one table for each of its parts. */
#include "pub_log.h"

/* the checks' */
static const PubMessage s_checkMessages[] = {
	{ 0x80001001, "Check module initialization failed. (%s)", "", "" },
	{ 0x80001002, "The function is not implemented. (%s)", "", "" },
	{ 0x80001003, "Logical error (probably bug). (%s)", "", "" },
	{ 0x80001010, "The directory depth is deeper than maximum. (%s)", "", "" },
	{ 0x80001011, "The path length from root is longer than maximum. (%s)", "", "" },
	{ 0x80001012, "The name length of the file or directory is too long. (%s)", "", "" },
	{ 0x80001013, "Capacity overflow. (%s)", "", "" },
	{ 0x80001014, "The directory name is not valid. (%s)", "", "" },
	{ 0x80001015, "The file name is not valid. (%s)", "", "" },
	{ 0x80001016, "The file is larger than maximum. (%s)", "", "" },
	{ 0x80001020, "The following file is mandatory, but not found. (%s)", "", "" },
	{ 0x80001021, "The following directory is mandatory, but not found. (%s)", "", "" },
	{ 0x80001022, "The file/directory must not exist. (%s)", "", "" },
	{ 0x80001023, "The following directory name is reserved for file name. (%s)", "", "" },
	{ 0x80001024, "The following file name is reserved for directory name. (%s)", "", "" },
	{ 0x80001040, "No (NP Comm ID) directories found in trophy directory.", "", "" },
	{ 0x80001041, "The directory name must be NP Comm ID of the trophy. (%s)", "", "" },
	{ 0x40001001, "Checking of this file is not implemented yet. (%s)", "", "" },
	{ 0x40001002, "Checking of this directory is not implemented yet. (%s)", "", "" },
	{ 0x40001003, "Two or more (NP Comm ID) directories found in trophy directory. (%s)", "", "" },
	{ 0x40001010,
	  "There are too many files/directories that may cause performance issue. (%s)",
	  "", "" },
	{ 0x40001011, "Capacity overflow, exceptionally allowed. (%s)", "", "" },
	{ 0x00001001, "%s", "", "" },
	{ 0x00001002, "Check started.", "", "" },
	{ 0x00001003, "Check ended.", "", "" },
	{ 0x00001004, "[System Information]", "", "" },
	{ 0x00001005, "", "", "" },
	{ 0x00001006, "[Target Information]", "", "" },
	{ 0x00001007, "", "", "" },
	{ 0x00001008, "[Check Logs]", "", "" },
	{ 0x00001009, "", "", "" },
	{ 0x0000100a, "[Check Result]", "", "" },
	{ 0x0000100b, "", "", "" },
	{ 0x0000100c, "[Capacity Information]", "", "" },
	{ 0x0000100d, "", "", "" },
	{ 0x0000100e, "[Log #%03d (%s)]", "", "" },
	{ 0x0000100f, "", "", "" },
	{ 0x00001010, "%s: %s.", "", "" },
	{ 0x80001100, "%s", "", "" },
	{ 0x40001100, "%s", "", "" },
	{ 0x20001100, "%s", "", "" },
	{ 0x00001100, "%s", "", "" },
	{ 0x80001101, "%s", "", "" },
	{ 0x40001101, "%s", "", "" },
	{ 0x20001101, "%s", "", "" },
	{ 0x00001101, "%s", "", "" },
	{ 0, NULL, NULL, NULL }
};

/* the command line's */
static const PubMessage s_commandMessages[] = {
	{ 0x80004001, "The command is not implemented. (%s)", "", "" },
	{ 0x80004002, "Logical error (probably bug). (%s)", "", "" },
	{ 0x80004003, "Invalid command name. (\"%s\")", "", "" },
	{ 0x80004004, "The command %s does not support the option %s.", "", "" },
	{ 0x80004005, "Number of arguments is too few for the command %s.", "", "" },
	{ 0x80004006, "Number of arguments is too many for the command %s.", "", "" },
	{ 0x80004007, "The command %s requires the option %s.", "", "" },
	{ 0x80004008, "The option %s has invalid value. (\"%s\")", "", "" },
	{ 0x80004009, "The argument is invalid. (%s)", "", "" },
	{ 0x80004011, "Specified path already exists. (%s)", "", "" },
	{ 0x80004012, "Specified path does not exist. (%s)", "", "" },
	{ 0x80004013, "Project file cannot be opened or read. (%s)", "", "" },
	{ 0x80004014, "Project file cannot be opened or written. (%s)", "", "" },
	{ 0x80004015, "Package file cannot be opened or read. (%s)", "", "" },
	{ 0x80004016, "Package file cannot be opened or written. (%s)", "", "" },
	{ 0x80004017, "Package file name must be \"(content_id)*.pkg\". (%s)", "", "" },
	{ 0, NULL, NULL, NULL }
};

/* the tools' */
static const PubMessage s_toolMessages[] = {
	{ 0x80000801, "The function or command (%s) is not implemented.", "", "" },
	{ 0x80000802, "Unexpected logical error. (%s)", "", "" },
	{ 0x80000810, "Could not open or read %s file. (%s)", "", "" },
	{ 0x80000811, "Could not open or write %s file. (%s)", "", "" },
	{ 0x80000812, "Format of the %s file is not valid. (%s)", "", "" },
	{ 0x80000813, "Format of the %s file is not valid. (%s, %s)", "", "" },
	{ 0x80000830, "Could not move %s file. (%s)", "", "" },
	{ 0x80000831, "Could not copy %s file. (%s)", "", "" },
	{ 0x80000832, "Could not delete %s file. (%s)", "", "" },
	{ 0x80000833, "Could not create %s file. (%s)", "", "" },
	{ 0x80000840, "Could not move %s directory. (%s)", "", "" },
	{ 0x80000841, "Could not copy %s directory. (%s)", "", "" },
	{ 0x80000842, "Could not delete %s directory. (%s)", "", "" },
	{ 0x80000843, "Could not create %s directory. (%s)", "", "" },
	{ 0x40000810, "Could not open or read %s file. (Warning) (%s)", "", "" },
	{ 0x40000811, "Could not open or write %s file. (Warning) (%s)", "", "" },
	{ 0x40000812, "Format of the %s file is not valid. (Warning) (%s)", "", "" },
	{ 0x40000830, "One or more parameters are truncated because they are too long.", "", "" },
	{ 0x00000801, "%s - %s", "", "" },
	{ 0x00000802, "%s", "", "" },
	{ 0x00000803, "%s", "", "" },
	{ 0, NULL, NULL, NULL }
};

/* the package maker's */
static const PubMessage s_packageMessages[] = {
	{ 0x80002001, "The function is not implemented. (%s)", "", "" },
	{ 0x80002002, "Logical error (probably bug). (%s)", "", "" },
	{ 0x80002003, "Could not access working directory/file. (%s)", "", "" },
	{ 0x80002004, "Internal application not found. (%s)", "", "" },
	{ 0x80002005, "Creating pfs failed. ret=%x errno=%x", "", "" },
	{ 0x80002006, "Creating pkg failed. ret=%x errno=%x", "", "" },
	{ 0x80002007, "Project setting is not valid.", "", "" },
	{ 0x80002008, "Converting pfs file failed. ret=%x errno=%x", "", "" },
	{ 0x80002009, "Renaming pkg file failed. ret=%x errno=%x", "", "" },
	{ 0x8000200f, "The file is not found. (%s, %s)", "", "" },
	{ 0x80002010, "The param file is not valid. (%s)", "", "" },
	{ 0x80002011, "The param file could not be updated. (%s)", "", "" },
	{ 0x80002012,
	  "The total size of files/directories exceeds the capacity of the medium.",
	  "", "" },
	{ 0x80002013, "Keystone could not be created. (%d)", "", "" },
	{ 0x80002014, "The directory is not found. (%s)", "", "" },
	{ 0x80002015, "The file is not found. (%s)", "", "" },
	{ 0x80002016, "Passcode is not valid.", "", "" },
	{ 0x80002017, "The pkg file is not valid. (%s)", "", "" },
	{ 0x80002018, "The pkg file is not supported. (%s)", "", "" },
	{ 0x8000201c, "The category of the param file is not valid. (%s)", "", "" },
	{ 0x8000201d, "The Title ID is reserved by system. (%s)", "", "" },
	{ 0x8000201e, "Could not find valid executables.", "", "" },
	{ 0x8000201f, "Mismatch between app and patch. (%s)", "", "" },
	{ 0x80002020, "Project setting is not valid. (%s)", "", "" },
	{ 0x80002021, "The directory is not empty. (%s)", "", "" },
	{ 0x80002022, "Attribute of the file is not valid. (%s, %s=\"%s\")", "", "" },
	{ 0x80002023, "Mismatch between the latest published patch and the new patch. (%s)", "", "" },
	{ 0x80002024,
	  "The latest published Patch Package does not support the Hybrid Patch.",
	  "", "" },
	{ 0x80002025,
	  "The latest published Patch Package is too old to support the Hybrid Patch with higher SDK.",
	  "", NULL },
	{ 0x80002027, "VC-VC configuration is no longer supported.", "", "" },
	{ 0x80002026, "Mismatch between SDK version and param file. (%s)", "", "" },
	{ 0x80002030, "Command execution failed. ret=%x errno=%x", "", "" },
	{ 0x80002031, "Converting self file failed. ret=%x errno=%x", "", "" },
	{ 0x80002032,
	  "Extracting pkg file failed. Invalid pkg or invalid passcode. ret=%x errno=%x",
	  "", "" },
	{ 0x80002033, "Creating clearsign file failed. ret=%x errno=%x", "", "" },
	{ 0x80002034, "The path of the %s directory is too long. (%s)", "", "" },
	{ 0x80002035, "The combination of the package is unsupported.", "", "" },
	{ 0x40002001, "Content of the param file was updated. (%s)", "", "" },
	{ 0x40002002, "Required system file was added to the project. (%s)", "", "" },
	{ 0x40002003, "Could not find valid executables, exceptionally regarded as warning.", "", "" },
	{ 0x40002004, "The value of parameter %s was ignored. (%s)", "", "" },
	{ 0x40002005,
	  "The self file (%s) seems already stripped. It is recommended that the input self files are not stripped.",
	  "", "" },
	{ 0x40002006, "Mismatch between SDK version and param file. (%s)", "", "" },
	{ 0x40002007,
	  "The total size of files/directories exceeds the capacity. (%dKiB > %dKiB)",
	  "", "" },
	{ 0x40002008,
	  "The param file is automatically created. The following file was not used. (%s)",
	  "", "" },
	{ 0x00002001, "%s", "", "" },
	{ 0x00002002, "Content of the param file was updated. (%s)", "", "" },
	{ 0, NULL, NULL, NULL }
};

/* the image maker's */
static const PubMessage s_imageMessages[] = {
	{ 0x80003001, "The function is not implemented. (%s)", "", "" },
	{ 0x80003002, "Logical error (probably bug). (%s)", "", "" },
	{ 0x80003020, "The image size is too small. (%ld sectors required)", "", "" },
	{ 0x80003040, "Interface server error (%d).", "", "" },
	{ 0x00003001, "%s", "", "" },
	{ 0, NULL, NULL, NULL }
};

/* the tasks' */
static const PubMessage s_taskMessages[] = {
	{ 0x80008001, "The function is not implemented. (%s)", "", "" },
	{ 0x80008002, "Logical error (probably bug). (%s)", "", "" },
	{ 0x80008003, "Too many tasks (probably bug).", "", "" },
	{ 0x80008004, "Could not create thread for executing task.", "", "" },
	{ 0x80008005, "%s Process finished with error(s).", "", "" },
	{ 0x40008001, "%s Process finished with warning(s).", "", "" },
	{ 0x40008002, "%s Process aborted by user.", "", "" },
	{ 0x00008001, "%s", "", "" },
	{ 0x00008002, "%s Process started.", "", "" },
	{ 0x00008003, "%s Process successfully finished.", "", "" },
	{ 0, NULL, NULL, NULL }
};

static const PubMessage *s_tables[] = {
	s_toolMessages,
	s_checkMessages,
	s_packageMessages,
	s_imageMessages,
	s_commandMessages,
	s_taskMessages,
	NULL
};

const PubMessage *PubFindMessage(uint32_t code)
{
	if (code == 0)
		return NULL;
	for (int i = 0; s_tables[i] != NULL; i++) {
		for (int j = 0; s_tables[i][j].code != 0; j++) {
			if (s_tables[i][j].code == code)
				return &s_tables[i][j];
		}
	}
	return NULL;
}
