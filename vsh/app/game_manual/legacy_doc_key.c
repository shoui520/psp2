/*
 * The user side of SceVshBridge's document key call, as the stub library links it into a
 * module: the key's buffer goes in a block behind the last argument (the file's name ours).
 */
#include <scetypes.h>

typedef struct VshLegacyDocKeyArgs {
	void *key;
	SceSize infoSize;
	SceUInt32 padding[2];
} VshLegacyDocKeyArgs;

int _vshNpDrmGetLegacyDocKey(const void *license, const void *docInfo, SceSize infoSize,
			     const VshLegacyDocKeyArgs *args);

int vshNpDrmGetLegacyDocKey(const void *license, const void *docInfo, SceSize infoSize, void *key)
{
	VshLegacyDocKeyArgs args;

	args.key = key;
	args.infoSize = infoSize;
	return _vshNpDrmGetLegacyDocKey(license, docInfo, infoSize, &args);
}
