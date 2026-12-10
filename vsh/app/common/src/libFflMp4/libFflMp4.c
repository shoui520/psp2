/*
 * SceLibFflMp4: the FFL MP4 reader API.
 *
 * A file is opened into a FflMp4File: the box tree is parsed up front, the sample tables of a
 * track are located when the track is first used, and the samples are then read through the
 * per-track readers.  The exports keep their NIDs as names.
 */

#include <skeleton.h>
#include "fflmp4_internal.h"

typedef struct FflMp4OpenParam {
	uint64_t memory_size;		/* +0x00 */
	uint32_t cache_percent;		/* +0x08 */
	int scan_all;			/* +0x0C */
} FflMp4OpenParam;

/* number of each PROF child */
typedef struct FflMp4ProfCount {
	uint32_t fprf;			/* +0x00 */
	uint32_t vprf;			/* +0x04 */
	uint32_t aprf;			/* +0x08 */
	uint32_t bprf;			/* +0x0C */
	uint32_t pprf;			/* +0x10 */
} FflMp4ProfCount;

#define FFLMP4_BOX_FPRF	0x46505246u
#define FFLMP4_BOX_VPRF	0x56505246u
#define FFLMP4_BOX_APRF	0x41505246u
#define FFLMP4_BOX_BPRF	0x42505246u
#define FFLMP4_BOX_PPRF	0x50505246u

int module_start(size_t arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	return 0;
}

int module_stop(size_t arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	return 0;
}

void *memcpy(void *dst, const void *src, size_t n)
{
	return sceClibMemcpy_safe(dst, src, n);
}

/* close */
int SceLibFflMp4_BFEEF435(FflMp4File *file)
{
	if (file != NULL) {
		fflmp4_free_file_info(file->ctx, &file->info);
		fflmp4_free_track_boxes(file->ctx, 0, &file->info);
		fflmp4_free_readers(1, file);
		vump4_pool_free(file->ctx, file);
	}
	return VUMP4_OK;
}

/* open: parse the file's box tree */
int SceLibFflMp4_B087B0FA(VuMp4Context *ctx, void *io, const FflMp4OpenParam *param,
			  FflMp4File **out_file, uint32_t *out_boxes)
{
	FflMp4File *file;
	uint32_t boxes = 0;
	uint64_t file_size = 0;
	int ret;

	if (ctx == NULL || io == NULL || param == NULL || out_file == NULL || out_boxes == NULL)
		return VUMP4_ERR_INVALID_ARG;

	ret = vump4_pool_set_limits(ctx, 1, param->memory_size, param->cache_percent,
				    sizeof(FflMp4File));
	if (ret != VUMP4_OK)
		return ret;

	file = vump4_pool_alloc(ctx, 1, sizeof(FflMp4File));
	if (file == NULL) {
		ret = VUMP4_ERR_NO_MEMORY;
	} else {
		file->ctx = ctx;
		file->io = io;
		file->opts.scan_all = param->scan_all;
		ret = ff4_io_getsize(ctx, io, &file_size);
		if (ret == VUMP4_OK) {
			ret = fflmp4_parse_file(file->ctx, file->io, &file->opts, 0, file_size,
						&file->info);
			if (ret == VUMP4_OK) {
				ret = fflmp4_get_box_flags(&file->info, &boxes);
				if (ret == VUMP4_OK &&
				    (file->info.moov.trex_head == NULL || file->frag != NULL ||
				     (ret = fflmp4_alloc_frag_state(file->ctx, file->info.moov.trak_head,
								    &file->frag)) == VUMP4_OK)) {
					*out_file = file;
					*out_boxes = boxes;
					return ret;
				}
			}
		}
	}
	if (file != NULL) {
		fflmp4_free_file_info(file->ctx, &file->info);
		fflmp4_free_track_boxes(file->ctx, 0, &file->info);
		fflmp4_free_readers(1, file);
		vump4_pool_free(file->ctx, file);
	}
	return ret;
}

/* ftyp major brand and minor version */
int SceLibFflMp4_374CFD09(FflMp4File *file, Ff4FtypParam *out)
{
	VuMp4FtypRaw raw;
	int ret;

	if (file == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (file->info.ftyp.offset == 0)
		return VUMP4_ERR_NOT_FOUND;
	ret = vump4_parse_ftyp(file->ctx, file->io, file->info.ftyp.offset, file->info.ftyp.size,
			       &raw);
	if (ret == VUMP4_OK) {
		vump4_memset(file->ctx, out, 0, sizeof(*out));
		out->majorBrand = raw.major_brand;
		out->minorVersion = raw.minor_version;
	}
	return ret;
}

/* whether the ftyp lists `brand` */
int SceLibFflMp4_FF1253C6(FflMp4File *file, uint32_t brand, int *out_found)
{
	uint64_t offset;
	uint64_t size;
	int found;
	int ret;

	if (file == NULL || out_found == NULL)
		return VUMP4_ERR_INVALID_ARG;
	offset = file->info.ftyp.offset;
	size = file->info.ftyp.size;
	if (offset == 0)
		return VUMP4_ERR_NOT_FOUND;
	if (size < 8)
		return VUMP4_ERR_FORMAT;
	found = 0;
	ret = fflmp4_ftyp_has_brand(file->ctx, file->io, offset + 8, size - 8, brand, &found);
	if (ret == VUMP4_OK)
		*out_found = found;
	return ret;
}

/* number of compatible brands */
int SceLibFflMp4_6A1D6EBC(FflMp4File *file, uint32_t *out_count)
{
	uint64_t size;
	uint32_t count;
	int ret;

	if (file == NULL || out_count == NULL)
		return VUMP4_ERR_INVALID_ARG;
	size = file->info.ftyp.size;
	if (file->info.ftyp.offset == 0)
		return VUMP4_ERR_NOT_FOUND;
	if (size < 8)
		return VUMP4_ERR_FORMAT;
	count = 0;
	ret = vump4_clamp_count(size - 8, 4, 0xFFFFFFFFu, &count);
	if (ret == VUMP4_OK)
		*out_count = count;
	return ret;
}

/* compatible brand `index` (1-based) */
int SceLibFflMp4_0391701B(FflMp4File *file, uint32_t index, uint32_t *out_brand)
{
	uint64_t offset;
	uint64_t size;
	uint32_t brand;
	int ret;

	if (file == NULL || index == 0 || out_brand == NULL)
		return VUMP4_ERR_INVALID_ARG;
	offset = file->info.ftyp.offset;
	size = file->info.ftyp.size;
	if (offset == 0)
		return VUMP4_ERR_NOT_FOUND;
	if (size < 8)
		return VUMP4_ERR_FORMAT;
	brand = 0;
	ret = fflmp4_get_ftyp_brand(file->ctx, file->io, offset + 8, size - 8, index, &brand);
	if (ret == VUMP4_OK)
		*out_brand = brand;
	return ret;
}

/* number of each PROF child */
int SceLibFflMp4_266CA4A7(FflMp4File *file, FflMp4ProfCount *out)
{
	uint32_t fprf = 0;
	uint32_t vprf = 0;
	uint32_t aprf = 0;
	uint32_t bprf = 0;
	uint32_t pprf = 0;
	int ret;

	if (file == NULL || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	if (file->info.prof.payload.offset == 0)
		return VUMP4_ERR_NOT_FOUND;

	ret = fflmp4_count_uuid_children(file->info.prof.head, FFLMP4_BOX_FPRF, &fprf);
	if (ret == VUMP4_OK)
		ret = fflmp4_count_uuid_children(file->info.prof.head, FFLMP4_BOX_VPRF, &vprf);
	if (ret == VUMP4_OK)
		ret = fflmp4_count_uuid_children(file->info.prof.head, FFLMP4_BOX_APRF, &aprf);
	if (ret == VUMP4_OK)
		ret = fflmp4_count_uuid_children(file->info.prof.head, FFLMP4_BOX_BPRF, &bprf);
	if (ret == VUMP4_OK)
		ret = fflmp4_count_uuid_children(file->info.prof.head, FFLMP4_BOX_PPRF, &pprf);
	if (ret == VUMP4_OK) {
		vump4_memset(file->ctx, out, 0, sizeof(*out));
		out->fprf = fprf;
		out->vprf = vprf;
		out->aprf = aprf;
		out->bprf = bprf;
		out->pprf = pprf;
	}
	return ret;
}

/* FPRF `index`: the file profile */
int SceLibFflMp4_E21A2982(FflMp4File *file, uint32_t index, uint32_t *out_profile)
{
	FflMp4UuidChild *child;
	FflMp4FprfRaw raw;
	int ret;

	if (file == NULL || index == 0 || out_profile == NULL)
		return VUMP4_ERR_INVALID_ARG;
	child = NULL;
	ret = fflmp4_get_uuid_child(file->info.prof.head, FFLMP4_BOX_FPRF, index, &child);
	if (ret == VUMP4_OK) {
		if (child == NULL)
			return VUMP4_ERR_INTERNAL;
		ret = fflmp4_parse_fprf(file->ctx, file->io, child->payload.offset,
					child->payload.size, &raw);
		if (ret == VUMP4_OK) {
			vump4_memset(file->ctx, out_profile, 0, sizeof(*out_profile));
			*out_profile = raw.file_profile;
		}
	}
	return ret;
}

/* VPRF `index`: a video stream profile */
int SceLibFflMp4_07401E96(FflMp4File *file, uint32_t index, Ff4ProfVideoParam *out)
{
	FflMp4UuidChild *child;
	FflMp4VprfRaw raw;
	int ret;

	if (file == NULL || index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	child = NULL;
	ret = fflmp4_get_uuid_child(file->info.prof.head, FFLMP4_BOX_VPRF, index, &child);
	if (ret == VUMP4_OK) {
		if (child == NULL)
			return VUMP4_ERR_INTERNAL;
		ret = fflmp4_parse_vprf(file->ctx, file->io, child->payload.offset,
					child->payload.size, &raw);
		if (ret == VUMP4_OK) {
			vump4_memset(file->ctx, out, 0, sizeof(*out));
			out->trackIndex = raw.params[0];
			out->codecFourcc = raw.params[1];
			out->profileLevel = raw.params[2];
			out->reserved = raw.params[3];
			out->avgBitrateKbps = raw.params[4];
			out->maxBitrateKbps = raw.params[5];
			out->fpsInt = (uint16_t)(raw.params[6] >> 16);
			out->fpsFrac = (uint16_t)raw.params[6];
			out->fpsInt2 = (uint16_t)(raw.params[7] >> 16);
			out->fpsFrac2 = (uint16_t)raw.params[7];
			out->width = (uint16_t)(raw.params[8] >> 16);
			out->height = (uint16_t)raw.params[8];
			out->aspectWidth = (uint16_t)(raw.params[9] >> 16);
			out->aspectHeight = (uint16_t)raw.params[9];
		}
	}
	return ret;
}

/* APRF `index`: an audio stream profile */
int SceLibFflMp4_945C6E81(FflMp4File *file, uint32_t index, Ff4ProfAudioParam *out)
{
	FflMp4UuidChild *child;
	FflMp4AprfRaw raw;
	int ret;

	if (file == NULL || index == 0 || out == NULL)
		return VUMP4_ERR_INVALID_ARG;
	child = NULL;
	ret = fflmp4_get_uuid_child(file->info.prof.head, FFLMP4_BOX_APRF, index, &child);
	if (ret == VUMP4_OK) {
		if (child == NULL)
			return VUMP4_ERR_INTERNAL;
		ret = fflmp4_parse_aprf(file->ctx, file->io, child->payload.offset,
					child->payload.size, &raw);
		if (ret == VUMP4_OK) {
			vump4_memset(file->ctx, out, 0, sizeof(*out));
			out->trackIndex = raw.params[0];
			out->codecFourcc = raw.params[1];
			out->profileLevel = raw.params[2];
			out->reserved = raw.params[3];
			out->avgBitrateKbps = raw.params[4];
			out->maxBitrateKbps = raw.params[5];
			out->sampleRate = raw.params[6];
			out->channels = raw.params[7];
		}
	}
	return ret;
}


STUB(SceLibFflMp4_0109864F)
STUB(SceLibFflMp4_03AC241E)
STUB(SceLibFflMp4_06BF5971)
STUB(SceLibFflMp4_0881EF5C)
STUB(SceLibFflMp4_098F049C)
STUB(SceLibFflMp4_099C8D77)
STUB(SceLibFflMp4_0C1133F9)
STUB(SceLibFflMp4_0C4D612A)
STUB(SceLibFflMp4_0CC481D9)
STUB(SceLibFflMp4_0D16E24E)
STUB(SceLibFflMp4_0DB59A35)
STUB(SceLibFflMp4_0F87C13E)
STUB(SceLibFflMp4_14900E0E)
STUB(SceLibFflMp4_1892B1CA)
STUB(SceLibFflMp4_18B5EFEC)
STUB(SceLibFflMp4_1981C193)
STUB(SceLibFflMp4_1A3C7F0D)
STUB(SceLibFflMp4_1C8A64C5)
STUB(SceLibFflMp4_22A7E98B)
STUB(SceLibFflMp4_25A5C555)
STUB(SceLibFflMp4_2730E30A)
STUB(SceLibFflMp4_29441994)
STUB(SceLibFflMp4_2A4165C0)
STUB(SceLibFflMp4_2C58D50B)
STUB(SceLibFflMp4_2CDC6F39)
STUB(SceLibFflMp4_2DB26DE3)
STUB(SceLibFflMp4_328755FF)
STUB(SceLibFflMp4_3312CD88)
STUB(SceLibFflMp4_335353AC)
STUB(SceLibFflMp4_36B0CDAA)
STUB(SceLibFflMp4_3D8699A0)
STUB(SceLibFflMp4_3F6DA4A5)
STUB(SceLibFflMp4_40B4C22D)
STUB(SceLibFflMp4_42C873A9)
STUB(SceLibFflMp4_42D28AD0)
STUB(SceLibFflMp4_46FBC6C6)
STUB(SceLibFflMp4_472CA39C)
STUB(SceLibFflMp4_48FF3DD2)
STUB(SceLibFflMp4_4BFF4D4E)
STUB(SceLibFflMp4_549D2A50)
STUB(SceLibFflMp4_54EE5D5E)
STUB(SceLibFflMp4_572D6583)
STUB(SceLibFflMp4_58086C89)
STUB(SceLibFflMp4_5A496A19)
STUB(SceLibFflMp4_5CB3D6CE)
STUB(SceLibFflMp4_5D840AE1)
STUB(SceLibFflMp4_5FB67BFF)
STUB(SceLibFflMp4_676500FC)
STUB(SceLibFflMp4_6D981B93)
STUB(SceLibFflMp4_6DAD9DD1)
STUB(SceLibFflMp4_6E3172D8)
STUB(SceLibFflMp4_70A704DE)
STUB(SceLibFflMp4_72A98D71)
STUB(SceLibFflMp4_72F2680A)
STUB(SceLibFflMp4_774BD938)
STUB(SceLibFflMp4_77576B2A)
STUB(SceLibFflMp4_775F315D)
STUB(SceLibFflMp4_79520F77)
STUB(SceLibFflMp4_7BEFDFBF)
STUB(SceLibFflMp4_7C8751D6)
STUB(SceLibFflMp4_7C960AAF)
STUB(SceLibFflMp4_7DED4377)
STUB(SceLibFflMp4_7E7F4DB3)
STUB(SceLibFflMp4_81059EC0)
STUB(SceLibFflMp4_83560726)
STUB(SceLibFflMp4_84406D01)
STUB(SceLibFflMp4_871C4DC4)
STUB(SceLibFflMp4_884A6E85)
STUB(SceLibFflMp4_8A14B6AC)
STUB(SceLibFflMp4_8E78A238)
STUB(SceLibFflMp4_8F19F58C)
STUB(SceLibFflMp4_9034A933)
STUB(SceLibFflMp4_9212C9BF)
STUB(SceLibFflMp4_9288DD60)
STUB(SceLibFflMp4_93606451)
STUB(SceLibFflMp4_9839C02A)
STUB(SceLibFflMp4_98512D91)
STUB(SceLibFflMp4_99C7BEB8)
STUB(SceLibFflMp4_9BB8AC98)
STUB(SceLibFflMp4_9D5FC5DA)
STUB(SceLibFflMp4_9E2BD5AD)
STUB(SceLibFflMp4_9EAF433C)
STUB(SceLibFflMp4_9EC15646)
STUB(SceLibFflMp4_9F4E9564)
STUB(SceLibFflMp4_A00798C9)
STUB(SceLibFflMp4_A07F0052)
STUB(SceLibFflMp4_A1733005)
STUB(SceLibFflMp4_A2217072)
STUB(SceLibFflMp4_A80BA97D)
STUB(SceLibFflMp4_A8C64E59)
STUB(SceLibFflMp4_AF7AD954)
STUB(SceLibFflMp4_B01C79BD)
STUB(SceLibFflMp4_B04E1C63)
STUB(SceLibFflMp4_B5D78F05)
STUB(SceLibFflMp4_B7C8338D)
STUB(SceLibFflMp4_B8304A91)
STUB(SceLibFflMp4_B835995F)
STUB(SceLibFflMp4_B9807A53)
STUB(SceLibFflMp4_C3B2C306)
STUB(SceLibFflMp4_C511A702)
STUB(SceLibFflMp4_C9EE214F)
STUB(SceLibFflMp4_CAE72A8B)
STUB(SceLibFflMp4_CB87C83D)
STUB(SceLibFflMp4_CC11CF8F)
STUB(SceLibFflMp4_CE386C64)
STUB(SceLibFflMp4_D23AFBF8)
STUB(SceLibFflMp4_D3C6FF96)
STUB(SceLibFflMp4_D8280218)
STUB(SceLibFflMp4_DD258273)
STUB(SceLibFflMp4_E09A441F)
STUB(SceLibFflMp4_E555CACB)
STUB(SceLibFflMp4_EB3B02C1)
STUB(SceLibFflMp4_EE02284D)
STUB(SceLibFflMp4_EE5A519C)
STUB(SceLibFflMp4_EF8CAEEE)
STUB(SceLibFflMp4_F0D67EDC)
STUB(SceLibFflMp4_F0EB0865)
STUB(SceLibFflMp4_F21FB3F6)
STUB(SceLibFflMp4_F2EBD648)
STUB(SceLibFflMp4_F71B1B43)
STUB(SceLibFflMp4_F88C3AEB)
STUB(SceLibFflMp4_F95B7303)
STUB(SceLibFflMp4_FB5E01A5)
STUB(SceLibFflMp4_FEF63A80)
