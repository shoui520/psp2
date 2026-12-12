/*
 * vshbridge_coredump.c: SceCrashReport's statically linked SceVshBridge user-side wrappers for
 * the coredump archive (CAF) crypto syscalls, which take their sizes through an argument block.
 */
#include <stddef.h>
#include <scetypes.h>

typedef struct VshCoredumpCafSegmentInitArgs {
	int cipherMode;
	const void *iv;
	SceSize ivSize;
	SceSize ivSize2;
} VshCoredumpCafSegmentInitArgs;

typedef struct VshCoredumpCafSegmentTransformArgs {
	SceSize size;
	SceSize size2;
	SceSize size3;
} VshCoredumpCafSegmentTransformArgs;

/* Raw kernel syscall imports from SceVshBridge */
int _vshCoredumpCafHeaderTransform(int ctx, const void *data, SceSize size, SceSize *outSize);
int _vshCoredumpCafHeaderFinal(int ctx, void *digest, SceSize size, SceSize *outSize);
int _vshCoredumpCafSegmentInit(int ctx, int keySelect, int mode,
			       const VshCoredumpCafSegmentInitArgs *args);
int _vshCoredumpCafSegmentTransform(int ctx, const void *src, void *dst,
				    const VshCoredumpCafSegmentTransformArgs *args);
int _vshCoredumpCafSegmentFinal(int ctx, void *digest, SceSize size, SceSize *outSize);

int vshCoredumpCafHeaderTransform(int ctx, const void *data, SceSize size)
{
	return _vshCoredumpCafHeaderTransform(ctx, data, size, &size);
}

int vshCoredumpCafHeaderFinal(int ctx, void *digest, SceSize size)
{
	return _vshCoredumpCafHeaderFinal(ctx, digest, size, &size);
}

int vshCoredumpCafSegmentInit(int ctx, int keySelect, int mode, int cipherMode, const void *iv,
			      SceSize ivSize)
{
	VshCoredumpCafSegmentInitArgs args;

	args.cipherMode = cipherMode;
	args.iv = iv;
	args.ivSize = ivSize;
	args.ivSize2 = ivSize;
	return _vshCoredumpCafSegmentInit(ctx, keySelect, mode, &args);
}

int vshCoredumpCafSegmentTransform(int ctx, const void *src, void *dst, SceSize size)
{
	VshCoredumpCafSegmentTransformArgs args;

	args.size = size;
	args.size2 = size;
	args.size3 = size;
	return _vshCoredumpCafSegmentTransform(ctx, src, dst, &args);
}

int vshCoredumpCafSegmentFinal(int ctx, void *digest, SceSize size)
{
	return _vshCoredumpCafSegmentFinal(ctx, digest, size, &size);
}
