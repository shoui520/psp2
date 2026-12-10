/*
 * The user side of SceMgVideo's calls, as the stub library links it into a module (the file's
 * and the calls' names ours): calls past four arguments pass the rest in an argument block.
 */
#include <mgvideo/mgvideo.h>

int sceMgVideoWaitRecord(int handle, int index, int flags)
{
	return SceMgVideo_4C014C4D(handle, index, flags);
}

int sceMgVideoSignalRecord(int handle, int index)
{
	return SceMgVideo_8CDC8D33(handle, index);
}

int sceMgVideoInitializeKeyring(int handle)
{
	return SceMgVideo_11FF1A1B(handle);
}

int sceMgVideoLoadRecord(int handle, unsigned int index, const MgVideoUserBuffer *recordInput,
			 const MgVideoUserBuffer *input)
{
	return SceMgVideo_BCC6E991(handle, index, recordInput, input);
}

int sceMgVideoOpenRecordStream(int handle, unsigned int index, int blockNumber,
			       const MgVideoUserBuffer *keyring,
			       const MgVideoUserBuffer *recordInput, const MgVideoUserBuffer *input)
{
	MgVideoStreamOpenArguments arguments;

	arguments.keyring = keyring;
	arguments.recordInput = recordInput;
	arguments.input = input;
	return SceMgVideo_E9367823(handle, index, blockNumber, &arguments);
}

int sceMgVideoCloseRecordStream(int handle)
{
	return SceMgVideo_8A803FB4(handle);
}

int sceMgVideoOpenCipher(int handle, const struct MgVideoBoxHeader *input, int size)
{
	MgVideoCipherOpenArguments arguments;

	arguments.copySize = size;
	return SceMgVideo_3F3E3A8E(handle, input, size, &arguments);
}

int sceMgVideoCloseCipher(int handle)
{
	return SceMgVideo_553C65CB(handle);
}

int sceMgVideoIsCipherKeySelected(int handle, unsigned int selection)
{
	return SceMgVideo_CD12E1AC(handle, selection);
}

int sceMgVideoDecryptBuffer(unsigned int handle, void *output, const void *input,
			    unsigned int size)
{
	return SceMgVideo_5A62101E(handle, output, input, size);
}

int sceMgVideoDecryptStream(unsigned int handle, void *output, const void *input,
			    unsigned int size, unsigned int totalSize, unsigned int *processed)
{
	MgVideoCipherStreamArguments arguments;

	arguments.size = size;
	arguments.totalSize = totalSize;
	arguments.processed = processed;
	return SceMgVideo_1F9409D1(handle, output, input, &arguments);
}

int sceMgVideoRemoveBlocks(int handle, unsigned int index, const MgVideoUserBuffer *recordInput,
			   const int16_t *blockNumbers, int blockCount,
			   const MgVideoUserBuffer *input)
{
	MgVideoBlockRemoveArguments arguments;

	arguments.blockNumbers = blockNumbers;
	arguments.blockCount = blockCount;
	arguments.input = input;
	arguments.copySize = blockCount < 0 ? 0 : blockCount * sizeof(*blockNumbers);
	return SceMgVideo_0F3F58E3(handle, index, recordInput, &arguments);
}

int sceMgVideoSaveKeyring(int handle)
{
	return SceMgVideo_F46B72E6(handle);
}

int sceMgVideoResetKeyring(int handle)
{
	return SceMgVideo_A271BBED(handle);
}

int sceMgVideoQueryPlayback(int handle, void *output, unsigned int outputSize,
			    const MgVideoUserBuffer *input, int mode)
{
	MgVideoPlaybackQueryArguments arguments;

	arguments.input = input;
	arguments.mode = mode;
	arguments.copySize = outputSize;
	return SceMgVideo_0F6359B1(handle, output, outputSize, &arguments);
}

int sceMgVideoExportEkb2Record(int handle, const MgVideoUserBuffer *output)
{
	return SceMgVideo_FBF16BC5(handle, output);
}

int sceMgVideoUpdatePlayback(int handle, unsigned int index, int blockNumber,
			     const MgVideoUserBuffer *keyring, const MgVideoUserBuffer *input,
			     const MgVideoUserBuffer *recordInput,
			     const MgVideoUserBuffer *replacementInput,
			     const MgVideoUserBuffer *optionInput, const void *extensionInput)
{
	MgVideoPlaybackUpdateArguments arguments;

	arguments.keyring = keyring;
	arguments.input = input;
	arguments.recordInput = recordInput;
	arguments.replacementInput = replacementInput;
	arguments.optionInput = optionInput;
	arguments.extensionInput = extensionInput;
	return SceMgVideo_03F7BC67(handle, index, blockNumber, &arguments);
}
