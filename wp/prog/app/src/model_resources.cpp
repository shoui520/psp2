#include "render_queue.h"
#include "model_resources.h"
#include "clear_obj.h"
#include <libdeflt.h>
#include <stddef.h>
#include <arm_neon.h>
#include <vectormath.h>
#include <string.h>

static bool sSrgbEnabled;

void wpCharaSetSrgbEnabled(bool enabled)
{
	sSrgbEnabled = enabled;
}

__attribute__((noinline)) bool wpCharaIsSrgbEnabled()
{
	return sSrgbEnabled;
}

__attribute__((noinline)) unsigned int wpCharaTextureLoadFlags()
{
	return sSrgbEnabled ? 5 : 1;
}

__attribute__((noinline)) void wpCharaReleasePartProgram(WpPartProgram *program)
{
	if (program->m_vertex) {
		wpGxmReleaseVertexProgram(program->m_vertex);
		program->m_vertex = NULL;
	}
	if (program->m_fragment) {
		wpGxmReleaseFragmentProgram(program->m_fragment);
		program->m_fragment = NULL;
	}
}

__attribute__((noinline)) unsigned int *wpCharaTextureBlockGetRecord(WpTextureBlock *block)
{
	return block->m_record;
}

__attribute__((noinline)) WpTextureCursor *wpCharaTextureCursorInit(WpTextureCursor *cursor)
{
	cursor->m_base = NULL;
	cursor->m_next = NULL;
	cursor->m_size = 0;
	return cursor;
}

__attribute__((noinline)) unsigned int wpCharaTextureRecordGetCountA(unsigned int *record)
{
	return record[2];
}

__attribute__((noinline)) unsigned int wpCharaTextureRecordGetCountB(unsigned int *record)
{
	return record[4];
}

__attribute__((noinline)) unsigned int wpCharaTextureRecordGetCountC(unsigned int *record)
{
	return record[6];
}

__attribute__((noinline)) unsigned int wpCharaTextureRecordGetCountD(unsigned int *record)
{
	return record[9];
}

__attribute__((noinline)) unsigned int *wpCharaTextureCursorAlloc(WpTextureCursor *cursor,
								  unsigned int size)
{
	unsigned int *oldNext = cursor->m_next;
	unsigned int alignedNext =
		((unsigned int)(uintptr_t)oldNext + size + 15) & 0xFFFFFFF0u;
	cursor->m_next = (unsigned int *)(uintptr_t)alignedNext;
	return oldNext;
}

__attribute__((noinline)) void *wpCharaTextureCursorSetBase(WpTextureCursor *cursor,
							    unsigned char *base,
							    unsigned int size)
{
	cursor->m_base = (unsigned int *)base;
	cursor->m_next = (unsigned int *)base;
	cursor->m_size = size;
	return memset(base, 0, size);
}

__attribute__((noinline)) unsigned char *wpCharaTextureDataGetEntry(unsigned int *record,
								    int index)
{
	uintptr_t slot = 4 * (unsigned int)index;
	unsigned int offsetWord = record[3];
	if (offsetWord != 0)
		slot += (uintptr_t)record + offsetWord + 12;
	unsigned int *entrySlot = (unsigned int *)slot;
	unsigned int entryOffset = *entrySlot;
	if (entryOffset == 0)
		return NULL;
	return (unsigned char *)(slot + entryOffset);
}

WpModelResources::WpModelResources(unsigned int *record,
	unsigned int *context, unsigned int *manager, unsigned int *params, unsigned int count)
{
	WpTextureCursor cursor;
	wpCharaTextureCursorInit(&cursor);
	unsigned int groupBytes = sizeof(WpModelGroupBinding) * wpCharaTextureRecordGetCountB(record);
	unsigned int programBytes = sizeof(WpPartProgram) * wpCharaTextureRecordGetCountC(record);
	unsigned int materialBytes = sizeof(WpTextureBlock) * wpCharaTextureRecordGetCountA(record);
	unsigned int bytes = ((materialBytes + 15) & ~15u) + ((groupBytes + 15) & ~15u)
		+ count * ((programBytes + 15) & ~15u);
	unsigned char *storage = bytes ? (unsigned char *)wpCharaAllocTextureMem(bytes, 16, 0) : NULL;
	wpCharaTextureCursorSetBase(&cursor, storage, bytes);
	m_storage = storage;
	m_directory = (WpModelDirectory *)record;
	m_manager = (WpModelTextureManager *)manager;
	m_variantCount = count;

	unsigned int textureCount = wpCharaTextureRecordGetCountD(record);
	for (unsigned int i = 0; i < textureCount; ++i) {
		WpTextureBinding *bindings = m_directory->m_texturesOffset ?
			(WpTextureBinding *)((uintptr_t)&m_directory->m_texturesOffset + m_directory->m_texturesOffset) : NULL;
		int *names = m_directory->m_namesOffset ?
			(int *)((uintptr_t)&m_directory->m_namesOffset + m_directory->m_namesOffset) : NULL;
		int *offset = &names[bindings[i].m_nameIndex];
		const char *name = *offset ? (const char *)((uintptr_t)offset + *offset) : NULL;
		WpModelTexture *texture = &bindings[i].m_texture;
		if (texture) {
			*texture = *m_manager->load(name);
			wpCharaTextureSetUAddrModeSafe(texture, 0);
			wpCharaTextureSetVAddrModeSafe(texture, 0);
			wpCharaTextureSetMinFilterSafe(texture, 1);
			wpCharaTextureSetMagFilterSafe(texture, 1);
			wpCharaTextureSetMipFilterSafe(texture, 0x200);
		}
	}

	unsigned int materialCount = wpCharaTextureRecordGetCountA(record);
	m_materials = (WpTextureBlock *)wpCharaTextureCursorAlloc(&cursor, sizeof(WpTextureBlock) * materialCount);
	for (unsigned int i = 0; i < materialCount; ++i) {
		unsigned char *entry = wpCharaTextureDataGetEntry(record, i);
		wpCharaTextureBlockInit(&m_materials[i], (unsigned int *)entry, (unsigned int *)this);
	}
	m_groups = (WpModelGroupBinding *)wpCharaTextureCursorAlloc(&cursor,
		sizeof(WpModelGroupBinding) * m_directory->m_groupCount);
	int total = m_directory->m_partCount * count;
	WpPartProgram *programs = (WpPartProgram *)wpCharaTextureCursorAlloc(&cursor,
		sizeof(WpPartProgram) * total);
	if (programs) {
		for (int i = 0; i < total; ++i) {
			WpPartProgram &program = programs[i];
			program.m_vertex = NULL;
			program.m_fragment = NULL;
			program.m_material = NULL;
			program.m_flags = 0;
			program.m_options = 0;
			program.m_mode = 2;
			program.m_settings[0] = 0;
			program.m_settings[1] = 0;
		}
	}
	m_programs = programs;

	if (m_directory->m_partCount) {
		unsigned int index = 0;
		for (unsigned int i = 0; i < m_directory->m_groupCount; ++i) {
			WpModelGroup *groups = m_directory->m_groupsOffset ?
				(WpModelGroup *)((uintptr_t)&m_directory->m_groupsOffset + m_directory->m_groupsOffset) : NULL;
			WpModelGroup *group = &groups[i];
			m_groups[i].m_owner = this;
			m_groups[i].m_group = group;
			m_groups[i].m_programs = &m_programs[index];
			for (unsigned int j = 0; j < group->m_partCount; ++j, ++index) {
				WpModelPart *parts = group->m_partsOffset ?
					(WpModelPart *)((uintptr_t)&group->m_partsOffset + group->m_partsOffset) : NULL;
				WpModelPart *part = &parts[j];
				WpTextureBlock *material = &m_materials[part->m_materialIndex];
				for (unsigned int variant = 0; variant < count; ++variant) {
					wpCharaBuildPartProgram(&m_programs[index + variant * m_directory->m_partCount],
						part, material, context, &params[variant * 10]);
				}
			}
		}
	}
	if (wpCharaIsSrgbEnabled()) {
		unsigned int size = wpCharaTextureRecordGetCountA((unsigned int *)m_directory);
		for (unsigned int i = 0; i < size; ++i) {
			WpMaterial *material = (WpMaterial *)wpCharaTextureDataGetEntry((unsigned int *)m_directory, i);
			if (material->m_type == 1)
				wpCharaLinearizeMaterial(material);
		}
	}
}

WpModelResources::~WpModelResources()
{
	for (unsigned int i = 0; i < m_directory->m_textureCount; ++i) {
		WpTextureBinding *bindings = m_directory->m_texturesOffset ?
			(WpTextureBinding *)((uintptr_t)&m_directory->m_texturesOffset + m_directory->m_texturesOffset) : NULL;
		int *names = m_directory->m_namesOffset ?
			(int *)((uintptr_t)&m_directory->m_namesOffset + m_directory->m_namesOffset) : NULL;
		int *offset = &names[bindings[i].m_nameIndex];
		const char *name = *offset ? (const char *)((uintptr_t)offset + *offset) : NULL;
		m_manager->releaseByName(name);
	}
	if (m_programs) {
		for (unsigned int i = 0; i < m_directory->m_partCount * m_variantCount; ++i)
			wpCharaReleasePartProgram(&m_programs[i]);
	}
	if (m_storage) {
		wpCharaFreeTextureObject(m_storage, 0);
		m_storage = NULL;
	}
}

static void wpDispatchPosePartThunk(WpPosePart *part, WpPosePartDrawContext *ctx)
{
	static void (WpPosePart::* const kDispatch)(WpPosePartDrawContext *) = &WpPosePart::dispatchPose;
	(part->*kDispatch)(ctx);
}

__attribute__((noinline)) WpPartProgram *WpModelGroupBinding::program(unsigned part, unsigned variant)
{
	WpPartProgram *programs = m_programs;
	unsigned count = wpCharaTextureRecordGetCountC((unsigned *)m_owner->m_directory);
	return &programs[part + variant * count];
}

__attribute__((noinline)) int wpPartCategory(WpPartProgram *program)
{
	int flags = (signed char)program->m_flags;
	if (flags & 1)
		return 2;
	if (flags & 8)
		return 1;
	if (flags & 16)
		return 1;
	return 0;
}

__attribute__((noinline)) int WpPosePart::initialize(WpModelPart *part, WpPartProgram *program,
	WpPoseGroup *group, WpModelPose *pose)
{
	m_part = part;
	m_group = group;
	m_program = program;
	m_pose = pose;
	m_state[1] = m_state[0] = 0;
	m_flags = 0;
	m_index = -1;
	m_dispatch = wpDispatchPosePartThunk;
	return m_category = wpPartCategory(program);
}

__attribute__((noinline)) int WpModelPose::addGroup(WpModelGroupBinding *binding, WpPoseJoint *joint)
{
	if (!binding)
		return -4;
	if (!joint)
		joint = m_joints;
	if (m_groupCount + 1 > m_groupCapacity)
		return -9;
	WpModelGroup *group = binding->m_group;
	if (m_partCount + group->m_partCount > m_partCapacity)
		return -10;
	WpPoseGroup *entry = &m_groups[m_groupCount++];
	entry->m_group = group;
	entry->m_joint = joint;
	entry->m_firstPart = m_partCount;
	for (unsigned i = 0; i < group->m_partCount; ++i) {
		WpModelPart *parts = group->m_partsOffset ?
			(WpModelPart *)((uintptr_t)&group->m_partsOffset + group->m_partsOffset) : NULL;
		for (unsigned variant = 0; variant < m_variantCount; ++variant) {
			WpPartProgram *program = binding->program(i, variant);
			unsigned index = m_partCount + variant * m_partCapacity;
			WpPosePart *part = m_free;
			m_free = part->m_next;
			m_parts[index] = part;
			part->initialize(&parts[i], program, entry, this);
		}
		++m_partCount;
	}
	return 0;
}

__attribute__((noinline)) unsigned WpModelPose::workspaceSize(WpModelInstance *model,
	unsigned groups, unsigned parts)
{
	if (!groups)
		groups = model->m_directory->m_groupCount;
	if (!parts)
		parts = wpCharaTextureRecordGetCountC((unsigned *)model->m_directory);
	unsigned variants = model->m_variantCount;
	return ((sizeof(WpPosePart *) * parts * variants + 15) & ~15u)
		+ ((sizeof(WpPosePart) * parts + 15) & ~15u) * variants
		+ ((sizeof(WpPoseGroup) * groups + 15) & ~15u)
		+ ((sizeof(WpPoseJoint) * model->m_metadata->m_jointCount + 15) & ~15u);
}

__attribute__((noinline)) WpModelPose *WpModelPose::initialize(WpModelInstance *model,
	unsigned groups, unsigned parts, void *storage)
{
	static const float identity[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
	m_state = 0;
	m_renderData = NULL;
	m_definition = NULL;
	m_index = -1;
	m_skeleton = model ? &model->m_metadata : NULL;
	for (unsigned i = 0; i < 16; i += 4)
		vst1q_f32(&m_transform[i], vld1q_f32(&identity[i]));
	m_groupCapacity = groups ? groups : model->m_directory->m_groupCount;
	m_partCapacity = parts ? parts : wpCharaTextureRecordGetCountC((unsigned *)model->m_directory);
	m_groupCount = m_partCount = 0;
	m_variantCount = model->m_variantCount;
	unsigned bytes = workspaceSize(model, m_groupCapacity, m_partCapacity);
	if (!storage)
		storage = (void *)wpCharaAllocTextureMem(bytes, 16, 0);
	m_storage = storage;
	memset(storage, 0, bytes);
	unsigned count = m_partCapacity * m_variantCount;
	m_groups = (WpPoseGroup *)storage;
	m_pool = (WpPosePart *)(((uintptr_t)&m_groups[m_groupCapacity] + 15) & ~15u);
	m_free = NULL;
	for (unsigned i = 0; i < count; ++i) {
		if (!i)
			m_free = &m_pool[i];
		else
			m_pool[i - 1].m_next = &m_pool[i];
	}
	if (count)
		m_pool[count - 1].m_next = NULL;
	m_parts = (WpPosePart **)(((uintptr_t)&m_pool[count] + 15) & ~15u);
	m_joints = (WpPoseJoint *)(((uintptr_t)&m_parts[count] + 15) & ~15u);

	unsigned jointCount = (*m_skeleton)->m_jointCount;
	for (unsigned i = 0; i < jointCount; ++i) {
		int *offset = &(*m_skeleton)->m_jointsOffset;
		WpSkeletonJoint *table = *offset ? (WpSkeletonJoint *)((uintptr_t)offset + *offset) : NULL;
		WpSkeletonJoint *source = &table[i];
		WpSkeletonJoint *parent = source->m_parentOffset ?
			(WpSkeletonJoint *)((uintptr_t)&source->m_parentOffset + source->m_parentOffset) : NULL;
		float *world = source->m_matrixOffset ?
			(float *)((uintptr_t)&source->m_matrixOffset + source->m_matrixOffset) : NULL;
		WpPoseJoint &joint = m_joints[i];
		for (unsigned j = 0; j < 16; j += 4)
			vst1q_f32(&joint.m_world[j], vld1q_f32(&world[j]));
		joint.m_flags = 0;
		if (parent) {
			joint.m_parent = &m_joints[parent - table];
			float *matrix = parent->m_matrixOffset ?
				(float *)((uintptr_t)&parent->m_matrixOffset + parent->m_matrixOffset) : NULL;
			sce::Vectormath::Simd::Aos::Matrix4 basis(
				sce::Vectormath::Simd::Aos::Vector4(vld1q_f32(&matrix[0])),
				sce::Vectormath::Simd::Aos::Vector4(vld1q_f32(&matrix[4])),
				sce::Vectormath::Simd::Aos::Vector4(vld1q_f32(&matrix[8])),
				sce::Vectormath::Simd::Aos::Vector4(vld1q_f32(&matrix[12])));
			sce::Vectormath::Simd::Aos::Matrix4 inverse =
				sce::Vectormath::Simd::Aos::inverse(basis);
			for (unsigned column = 0; column < 4; ++column) {
				const float *axis = &joint.m_world[column * 4];
				float32x4_t even = vmulq_n_f32(inverse.getCol0().get128(), axis[0]);
				float32x4_t odd = vmulq_n_f32(inverse.getCol1().get128(), axis[1]);
				even = vmlaq_n_f32(even, inverse.getCol2().get128(), axis[2]);
				odd = vmlaq_n_f32(odd, inverse.getCol3().get128(), axis[3]);
				vst1q_f32(&joint.m_local[column * 4], vaddq_f32(even, odd));
			}
		} else {
			joint.m_parent = NULL;
			for (unsigned j = 0; j < 16; j += 4)
				vst1q_f32(&joint.m_local[j], vld1q_f32(&identity[j]));
		}
		joint.m_source = source;
	}
	unsigned groupCount = model->m_directory->m_groupCount;
	for (unsigned i = 0; i < groupCount; ++i) {
		WpModelGroupBinding *binding = &model->m_groups[i];
		addGroup(binding, &m_joints[binding->m_group->m_jointIndex]);
	}
	return this;
}

__attribute__((noinline)) int WpModelPose::create(WpModelInstance *model, WpModelPose **out,
	unsigned groups, unsigned parts)
{
	WpModelPose *pose = (WpModelPose *)wpCharaAllocTextureMem(sizeof(WpModelPose), 16, 0);
	if (pose)
		pose = pose->initialize(model, groups, parts, NULL);
	*out = pose;
	return 0;
}

__attribute__((noinline)) int WpModelPose::release(WpModelPose *pose)
{
	if (pose) {
		if (pose->m_storage) {
			wpCharaFreeTextureObject(pose->m_storage, 0);
			pose->m_storage = NULL;
		}
		wpCharaFreeTextureObject(pose, 0);
	}
	return 0;
}

__attribute__((noinline)) const WpShaderVariant *wpFindShaderVariant(
	const WpShaderVariant *variants, unsigned count, unsigned key)
{
	unsigned middle = count >> 1;
	if (variants[middle].m_key == key)
		return &variants[middle];
	if (!count)
		return NULL;
	if (variants[middle].m_key > key)
		return wpFindShaderVariant(variants, middle, key);
	return wpFindShaderVariant(&variants[middle + 1], (count & 1) ? middle : middle - 1, key);
}

__attribute__((noinline)) unsigned wpShaderSize(const WpShaderArchive *archive, unsigned key)
{
	if (!archive || archive->m_magic != 0x445356 || archive->m_version != 0x9300)
		return 0;
	const WpShaderVariant *variants = (const WpShaderVariant *)((uintptr_t)archive + archive->m_variantsOffset);
	const WpShaderVariant *entry = wpFindShaderVariant(variants, archive->m_variantCount, key);
	return entry ? entry->m_size : 0;
}

__attribute__((noinline)) unsigned wpShaderHash(const WpShaderArchive *archive, unsigned key)
{
	if (!archive || archive->m_magic != 0x445356 || archive->m_version != 0x9300)
		return 0;
	const WpShaderVariant *variants = (const WpShaderVariant *)((uintptr_t)archive + archive->m_variantsOffset);
	const WpShaderVariant *entry = wpFindShaderVariant(variants, archive->m_variantCount, key);
	if (!entry)
		return 0;
	const WpShaderData *data = (const WpShaderData *)((uintptr_t)archive + entry->m_offset);
	return data->m_hash;
}

__attribute__((noinline)) int wpLoadShader(void *dest, const WpShaderArchive *archive, unsigned key)
{
	if (!archive)
		return 2;
	if (archive->m_magic != 0x445356)
		return 1;
	if (archive->m_version != 0x9300)
		return 3;
	if (!dest)
		return 2;
	const WpShaderVariant *variants = (const WpShaderVariant *)((uintptr_t)archive + archive->m_variantsOffset);
	const WpShaderVariant *entry = wpFindShaderVariant(variants, archive->m_variantCount, key);
	if (!entry)
		return 1;
	const WpShaderData *data = (const WpShaderData *)((uintptr_t)archive + entry->m_offset);
	unsigned checksum;
	if (entry->m_storedSize == entry->m_size)
		memcpy(dest, data->m_bytes, entry->m_size);
	else if (sceZlibDecompress(dest, entry->m_size, data->m_bytes, &checksum) <= 0)
		return 1;
	return 0;
}

__attribute__((noinline)) int wpCheckShaderOption(const WpShaderArchive *archive, const char *name)
{
	if (!name)
		return 2;
	if (!archive)
		return 2;
	if (archive->m_magic != 0x445356)
		return 1;
	if (archive->m_version != 0x9300)
		return 3;
	int length = 0;
	const char *cursor = name;
	while (*cursor != 0) {
		++cursor;
		++length;
	}
	unsigned int hash = wpCharaCrc32((const unsigned char *)name, length);
	const WpShaderOption *options = (const WpShaderOption *)
		((uintptr_t)archive + archive->m_optionsOffset);
	const WpShaderOption *found = NULL;
	for (unsigned int i = 0; i < archive->m_optionCount; ++i) {
		if (options[i].m_hash == hash) {
			found = &options[i];
			break;
		}
	}
	return found == NULL;
}

__attribute__((noinline)) unsigned wpPackShaderOption(const WpShaderArchive *archive,
	const char *name, unsigned value)
{
	if (!name)
		return 2;
	if (!archive)
		return 2;
	if (archive->m_magic != 0x445356)
		return 1;
	if (archive->m_version != 0x9300)
		return 3;
	int length = 0;
	const char *cursor = name;
	while (*cursor != 0) {
		++cursor;
		++length;
	}
	unsigned int hash = wpCharaCrc32((const unsigned char *)name, length);
	const WpShaderOption *options = (const WpShaderOption *)
		((uintptr_t)archive + archive->m_optionsOffset);
	const WpShaderOption *option = NULL;
	for (unsigned int i = 0; i < archive->m_optionCount; ++i) {
		if (options[i].m_hash == hash) {
			option = &options[i];
			break;
		}
	}
	if (option && value < option->m_limit)
		return (value << option->m_shift) & option->m_mask;
	return 0;
}

__attribute__((noinline)) int wpShaderHasOption(WpShaderContext *, const WpShaderArchive *archive, const char *name)
{
	return wpCheckShaderOption(archive, name) == 0;
}

__attribute__((noinline)) unsigned wpShaderOptionBits(WpShaderContext *, const WpShaderArchive *archive,
	const char *name, unsigned value)
{
	return wpPackShaderOption(archive, name, value);
}

__attribute__((noinline)) WpMaterialParameter *wpFindMaterialProperty(WpMaterialProperties *properties,
	const char *name)
{
	unsigned count = properties->m_count;
	for (unsigned i = 0; i < count; ++i) {
		WpMaterialParameter *entries = properties->m_entriesOffset ?
			(WpMaterialParameter *)((uintptr_t)&properties->m_entriesOffset + properties->m_entriesOffset) : NULL;
		WpMaterialParameter *entry = &entries[i];
		const WpMaterialName *key = entry->m_nameOffset ?
			(const WpMaterialName *)((uintptr_t)entry + entry->m_nameOffset) : NULL;
		if (strcmp(key->m_text, name) == 0) {
			entries = properties->m_entriesOffset ?
				(WpMaterialParameter *)((uintptr_t)&properties->m_entriesOffset + properties->m_entriesOffset) : NULL;
			return &entries[i];
		}
	}
	return NULL;
}

__attribute__((noinline)) int wpMaterialCullFace(WpMaterial *material)
{
	if (!material)
		return 2;
	WpMaterialParameter *entry = wpFindMaterialProperty(&material->m_properties, "IRH_CULL_FACE");
	if (!entry)
		return 2;
	const WpMaterialName *key = entry->m_nameOffset ?
		(const WpMaterialName *)((uintptr_t)entry + entry->m_nameOffset) : NULL;
	if (key->m_type || !entry->m_valueOffset)
		return 2;
	const char *value = (const char *)((uintptr_t)&entry->m_valueOffset + entry->m_valueOffset);
	if (!value)
		return 2;
	if (!strcmp(value, "BACK"))
		return 1;
	if (!strcmp(value, "TWOSIDE"))
		return 0;
	return 2;
}

__attribute__((noinline)) const unsigned *wpMaterialBlend(WpMaterial *material)
{
	static const unsigned modulate = 0x5454110f;
	static const unsigned add = 0x0414110f;
	static const unsigned subtract = 0x0414130f;
	if (!material)
		return NULL;
	WpMaterialParameter *entry = wpFindMaterialProperty(&material->m_properties, "IRH_BLEND_FUNC");
	if (!entry)
		return NULL;
	const WpMaterialName *key = entry->m_nameOffset ?
		(const WpMaterialName *)((uintptr_t)entry + entry->m_nameOffset) : NULL;
	if (key->m_type || !entry->m_valueOffset)
		return NULL;
	const char *value = (const char *)((uintptr_t)&entry->m_valueOffset + entry->m_valueOffset);
	if (!value)
		return NULL;
	if (!strcmp(value, "MODULATE"))
		return &modulate;
	if (!strcmp(value, "ADD"))
		return &add;
	if (!strcmp(value, "SUB"))
		return &subtract;
	return NULL;
}

struct WpVertexInputs {
	unsigned m_attributeCount, m_streamCount;
	SceGxmVertexAttribute m_attributes[16];
	SceGxmVertexStream m_streams[4];
};

__attribute__((noinline)) int wpDecodeAttribute(SceGxmVertexAttribute *out,
	const WpShaderEntry *shader, const WpPackedAttribute *packed)
{
	static const unsigned semanticTable[16] = {11, 14, 9, 6, 13, 3, 4, 5, 13};
	unsigned semantics[16];
	memcpy(semantics, semanticTable, sizeof(semantics));
	out->streamIndex = packed->m_streamOffset & 3;
	out->offset = packed->m_streamOffset & 0xfffc;
	out->format = packed->m_formatCount & 15;
	out->componentCount = packed->m_formatCount >> 4;
	const SceGxmProgramParameter *parameter = wpGxmFindSemantic(shader->m_id,
		semantics[packed->m_semantic & 15], packed->m_semantic >> 4);
	if (!parameter)
		return -1;
	if (wpGxmIsRegFormat(shader->m_id, parameter)) {
		out->format = 10;
		unsigned bytes = 0;
		unsigned count = packed->m_formatCount >> 4;
		switch (packed->m_formatCount & 15) {
		case 0: case 1: case 4: case 5:
			bytes = count;
			break;
		case 2: case 3: case 6: case 7: case 8:
			bytes = count * 2;
			break;
		case 9:
			bytes = count * 4;
			break;
		}
		out->componentCount = (bytes + 3) >> 2;
	}
	out->regIndex = (uint8_t)wpGxmResourceIndex(parameter);
	return 0;
}

int wpBuildVertexInputs(WpVertexInputs *out, const WpShaderEntry *shader, const WpVertexLayout *layout)
{
	out->m_attributeCount = 0;
	out->m_streamCount = layout->m_streamCount;
	const SceGxmVertexStream *streams = layout->m_streamsOffset ?
		(const SceGxmVertexStream *)((uintptr_t)&layout->m_streamsOffset + layout->m_streamsOffset) : NULL;
	memcpy(out->m_streams, streams, sizeof(*streams) * out->m_streamCount);
	for (unsigned i = 0; i < layout->m_attributeCount; ++i) {
		const WpPackedAttribute *attributes = layout->m_attributesOffset ?
			(const WpPackedAttribute *)((uintptr_t)&layout->m_attributesOffset + layout->m_attributesOffset) : NULL;
		if (wpDecodeAttribute(&out->m_attributes[out->m_attributeCount], shader, &attributes[i]) == 0)
			++out->m_attributeCount;
	}
	return 0;
}

struct WpPartVertexData {
	unsigned m_header[3];
	int m_layoutOffset;
};

static const WpVertexLayout *wpPartVertexLayout(const WpModelPart *part)
{
	const WpPartVertexData *data = part->m_attributesOffset ?
		(const WpPartVertexData *)((uintptr_t)part + part->m_attributesOffset + 12) : NULL;
	return data->m_layoutOffset ?
		(const WpVertexLayout *)((uintptr_t)data + data->m_layoutOffset + 12) : NULL;
}

__attribute__((noinline)) const WpPackedAttribute *wpFindPackedAttribute(const WpVertexLayout *layout,
	unsigned semantic, unsigned char index)
{
	unsigned count = layout->m_attributeCount;
	int offset = layout->m_attributesOffset;
	const WpPackedAttribute *attributes =
		(const WpPackedAttribute *)((uintptr_t)&layout->m_attributesOffset + offset);
	const WpPackedAttribute *attribute = attributes;
	unsigned byteIndex = 0;
	for (unsigned i = 0; i < count; ++i, ++attribute, byteIndex += 4) {
		const WpPackedAttribute *entry = offset ? attribute :
			(const WpPackedAttribute *)(uintptr_t)byteIndex;
		if ((entry->m_semantic & 15) == semantic) {
			const WpPackedAttribute *again = offset ? attribute :
				(const WpPackedAttribute *)(uintptr_t)byteIndex;
			if (((again->m_semantic >> 4) & 15) == index)
				return offset ? attribute :
					(const WpPackedAttribute *)(uintptr_t)byteIndex;
		}
	}
	return NULL;
}

__attribute__((noinline)) const WpMaterialTextureEntry *wpFindMaterialTextureEntry(const WpMaterial *material,
	unsigned type)
{
	unsigned count = material->m_textureEntryCount;
	if (!count)
		return NULL;
	int offset = material->m_textureEntriesOffset;
	const WpMaterialTextureEntry *entries =
		(const WpMaterialTextureEntry *)((uintptr_t)&material->m_textureEntriesOffset + offset);
	const WpMaterialTextureEntry *entry = entries;
	unsigned byteIndex = 0;
	for (unsigned i = 0; i < count; ++i, ++entry, byteIndex += 6) {
		const WpMaterialTextureEntry *current = offset ? entry :
			(const WpMaterialTextureEntry *)(uintptr_t)byteIndex;
		if (current->m_type == type)
			return offset ? (const WpMaterialTextureEntry *)((uintptr_t)entries + byteIndex) :
				(const WpMaterialTextureEntry *)(uintptr_t)byteIndex;
	}
	return NULL;
}

__attribute__((noinline)) const unsigned *wpFindMaterialColorValue(const WpMaterial *material,
	const char *name, int type)
{
	WpMaterialParameter *entries = material->m_entriesOffset ?
		(WpMaterialParameter *)((uintptr_t)&material->m_entriesOffset + material->m_entriesOffset) : NULL;
	WpMaterialParameter *entry = entries;
	for (;;) {
		WpMaterialParameter *base = material->m_entriesOffset ?
			(WpMaterialParameter *)((uintptr_t)&material->m_entriesOffset + material->m_entriesOffset) : NULL;
		if ((uintptr_t)entry == (uintptr_t)base + material->m_count * sizeof(WpMaterialParameter))
			return NULL;
		const WpMaterialName *key = entry->m_nameOffset ?
			(const WpMaterialName *)((uintptr_t)entry + entry->m_nameOffset) : NULL;
		const char *text = (const char *)((uintptr_t)key + 1);
		if (!strcmp(text, name) && key->m_type == type)
			return entry->m_valueOffset ?
				(const unsigned *)((uintptr_t)entry + entry->m_valueOffset + 4) : NULL;
		++entry;
	}
}

static int wpMaterialBoolProperty(WpMaterial *material, const char *name)
{
	WpMaterialParameter *entry = wpFindMaterialProperty(&material->m_properties, name);
	if (!entry)
		return 0;
	const WpMaterialName *key = entry->m_nameOffset ?
		(const WpMaterialName *)((uintptr_t)entry + entry->m_nameOffset) : NULL;
	if (key->m_type != 3)
		return 0;
	const unsigned char *value = entry->m_valueOffset ?
		(const unsigned char *)((uintptr_t)entry + entry->m_valueOffset + 4) : NULL;
	return *value != 0;
}

__attribute__((noinline)) unsigned wpVertexShaderOptionBits(WpModelPart *part, WpMaterial *material,
	WpShaderContext *context)
{
	unsigned bits = 0;
	const WpVertexLayout *layout = wpPartVertexLayout(part);
	if (material->m_kind != 2)
		bits = wpShaderOptionBits(context, context->m_vertexArchive, "FLAG_LIGHTING", 1);
	if (wpFindPackedAttribute(layout, 1, 0))
		bits |= wpShaderOptionBits(context, context->m_vertexArchive, "FLAG_TEXCOORD0", 1);
	if (wpFindPackedAttribute(layout, 1, 1))
		bits |= wpShaderOptionBits(context, context->m_vertexArchive, "FLAG_TEXCOORD1", 1);
	if (wpFindPackedAttribute(layout, 3, 0))
		bits |= wpShaderOptionBits(context, context->m_vertexArchive, "FLAG_VERTEX_COLOR", 1);
	if (wpFindPackedAttribute(layout, 8, 0))
		bits |= wpShaderOptionBits(context, context->m_vertexArchive, "FLAG_TANGENT_FLIP", 1);
	if (wpFindPackedAttribute(layout, 6, 0) && wpFindPackedAttribute(layout, 7, 0))
		bits |= wpShaderOptionBits(context, context->m_vertexArchive, "FLAG_SKINNING", 1);
	if (wpMaterialBoolProperty(material, "IRH_TEXTURE_SCROLL_ENABLE"))
		bits |= wpShaderOptionBits(context, context->m_vertexArchive, "FLAG_TEXTURE_SCROLL", 1);
	return bits;
}

static unsigned wpTextureEntryOptionValue(const WpModelPart *part, unsigned index)
{
	return *(const unsigned char *)((uintptr_t)&part->m_vertexData[0] + index);
}

__attribute__((noinline)) unsigned wpFragmentShaderOptionBits(WpModelPart *part, WpMaterial *material,
	WpShaderContext *context)
{
	unsigned bits = 0;
	if (material->m_kind != 2)
		bits = wpShaderOptionBits(context, context->m_fragmentArchive, "FLAG_LIGHTING", 1);
	if (wpFindPackedAttribute(wpPartVertexLayout(part), 3, 0))
		bits |= wpShaderOptionBits(context, context->m_fragmentArchive, "FLAG_VERTEX_COLOR", 1);
	const WpMaterialTextureEntry *entry = wpFindMaterialTextureEntry(material, 0);
	if (entry)
		bits |= wpShaderOptionBits(context, context->m_fragmentArchive, "FLAG_DIFFUSEMAP",
			wpTextureEntryOptionValue(part, entry->m_index) + 1);
	entry = wpFindMaterialTextureEntry(material, 1);
	if (entry)
		bits |= wpShaderOptionBits(context, context->m_fragmentArchive, "FLAG_BUMPMAP",
			wpTextureEntryOptionValue(part, entry->m_index) + 1);
	if (material->m_kind == 1) {
		entry = wpFindMaterialTextureEntry(material, 4);
		if (entry)
			bits |= wpShaderOptionBits(context, context->m_fragmentArchive, "FLAG_SPECULAR",
				wpTextureEntryOptionValue(part, entry->m_index) + 2);
		else
			bits |= wpShaderOptionBits(context, context->m_fragmentArchive, "FLAG_SPECULAR", 1);
	}
	entry = wpFindMaterialTextureEntry(material, 8);
	if (entry)
		bits |= wpShaderOptionBits(context, context->m_fragmentArchive, "FLAG_EMISSIVE",
			wpTextureEntryOptionValue(part, entry->m_index) + 1);
	entry = wpFindMaterialTextureEntry(material, 11);
	if (entry)
		bits |= wpShaderOptionBits(context, context->m_fragmentArchive, "FLAG_LIGHTMAP",
			wpTextureEntryOptionValue(part, entry->m_index) + 1);
	entry = wpFindMaterialTextureEntry(material, 2);
	const unsigned *reflective = wpFindMaterialColorValue(material, "reflective", 1);
	int reflectiveSet = 0;
	if (reflective && (reflective[0] != 0 || reflective[1] != 0 || reflective[2] != 0))
		reflectiveSet = 1;
	if (entry || reflectiveSet)
		bits |= wpShaderOptionBits(context, context->m_fragmentArchive, "FLAG_ENVMAP", 1);
	if (wpMaterialBoolProperty(material, "IRH_ALPHA_TEST_ENABLE"))
		bits |= wpShaderOptionBits(context, context->m_fragmentArchive, "FLAG_ALPHA_TEST", 1);
	return bits;
}

__attribute__((noinline)) WpShaderCacheEntry *wpShaderCacheEntryFor(WpShaderCache *cache, unsigned *key)
{
	return &(*cache)[*key];
}

__attribute__((noinline)) const SceGxmProgram *wpGetCachedShaderProgram(WpShaderContext *context,
	WpShaderCache *cache, const WpShaderArchive *archive, unsigned bits)
{
	unsigned hash = wpShaderHash(archive, bits);
	WpShaderCache::iterator found = cache->lower_bound(hash);
	if (found != cache->end() && !(hash < found->first))
		return found->second.m_program;
	unsigned size = wpShaderSize(archive, bits);
	unsigned char *bytes = (unsigned char *)wpCharaAllocTextureMem(size, 16, 1);
	wpLoadShader(bytes, archive, bits);
	unsigned id;
	wpGxmRegisterProgram((const SceGxmProgram *)bytes, &id);
	WpShaderCacheEntry *entry = wpShaderCacheEntryFor(cache, &hash);
	entry->m_id = id;
	entry->m_program = (const SceGxmProgram *)bytes;
	return wpShaderCacheEntryFor(cache, &hash)->m_program;
}

__attribute__((noinline)) WpShaderCacheEntry *wpGetCachedShaderEntry(WpShaderContext *context,
	WpShaderCache *cache, const WpShaderArchive *archive, unsigned bits)
{
	unsigned hash = wpShaderHash(archive, bits);
	WpShaderCache::iterator found = cache->lower_bound(hash);
	if (found != cache->end() && !(hash < found->first))
		return &found->second;
	unsigned size = wpShaderSize(archive, bits);
	unsigned char *bytes = (unsigned char *)wpCharaAllocTextureMem(size, 16, 1);
	wpLoadShader(bytes, archive, bits);
	unsigned id;
	wpGxmRegisterProgram((const SceGxmProgram *)bytes, &id);
	WpShaderCacheEntry *entry = wpShaderCacheEntryFor(cache, &hash);
	entry->m_id = id;
	entry->m_program = (const SceGxmProgram *)bytes;
	return wpShaderCacheEntryFor(cache, &hash);
}

__attribute__((noinline)) int wpSetupPartProgramFallback(WpPartProgram **outProgram,
	WpShaderContext *context, WpModelPart *part, WpMaterial *material, WpShaderProgramParams *params)
{
	context->m_loading = 1;
	const char *shaderName = material->m_shaderNameOffset ?
		(const char *)((uintptr_t)&material->m_shaderNameOffset + material->m_shaderNameOffset) : NULL;
	std::string vertexKey = std::string("VP_") + std::string(shaderName);
	std::string fragmentKey = std::string("FP_") + std::string(shaderName);
	unsigned vertexBits = wpCharaLookupRecordFlag(context, context->m_vertexArchive,
		vertexKey.c_str());
	unsigned fragmentBits = wpCharaLookupRecordFlag(context, context->m_fragmentArchive,
		fragmentKey.c_str());
	context->m_loading = 0;
	const SceGxmProgram *vertexProgram = wpGetCachedShaderProgram(context, context->m_vertexCache,
		context->m_vertexArchive, vertexBits);
	const SceGxmProgram *fragmentProgram = wpGetCachedShaderProgram(context, context->m_fragmentCache,
		context->m_fragmentArchive, fragmentBits);
	WpShaderCacheEntry *vertexEntry = wpGetCachedShaderEntry(context, context->m_vertexCache,
		context->m_vertexArchive, vertexBits);
	WpShaderCacheEntry *fragmentEntry = wpGetCachedShaderEntry(context, context->m_fragmentCache,
		context->m_fragmentArchive, fragmentBits);
	WpVertexInputs inputs;
	wpBuildVertexInputs(&inputs, (const WpShaderEntry *)vertexEntry, wpPartVertexLayout(part));
	SceGxmVertexProgram *vertexCreated = NULL;
	wpGxmCreateVertexProgram(vertexEntry->m_id, inputs.m_attributes, inputs.m_attributeCount,
		inputs.m_streams, inputs.m_streamCount, &vertexCreated);
	(*outProgram)->m_vertex = vertexCreated;
	const unsigned *blend = params->m_blend ? params->m_blend : wpMaterialBlend(material);
	SceGxmFragmentProgram *fragmentCreated = NULL;
	wpGxmCreateFragmentProgram(fragmentEntry->m_id, (int)wpCharaTextureLoadFlags(), (int)params->m_unused0,
		blend, vertexProgram, &fragmentCreated);
	(*outProgram)->m_fragment = fragmentCreated;
	const unsigned *blendFlagValue = params->m_blend ? params->m_blend : wpMaterialBlend(material);
	unsigned char flags = (*outProgram)->m_flags;
	int blendFlag = 1;
	if (blendFlagValue)
		blendFlag = *blendFlagValue != 0;
	(*outProgram)->m_flags = flags & 0x7f | (blendFlag << 7);
	const unsigned *tangentBlend = params->m_blend ? params->m_blend : wpMaterialBlend(material);
	int tangent = tangentBlend && ((tangentBlend[1] & 0xf) != 0 || (tangentBlend[1] & 0xf0) != 0) && *tangentBlend;
	flags = (*outProgram)->m_flags;
	(*outProgram)->m_flags = flags & 0xfe | tangent;
	(*outProgram)->m_flags = (*outProgram)->m_flags & 0xf7 | 8 * wpGxmUsesDiscard(fragmentProgram);
	(*outProgram)->m_flags = (*outProgram)->m_flags & 0xef | 16 * wpGxmUsesDepthReplace(fragmentProgram);
	(*outProgram)->m_mode = params->m_modeFlag ? params->m_mode : wpMaterialCullFace(material);
	(*outProgram)->m_settings[0] = params->m_setting0;
	(*outProgram)->m_flags |= 0x40;
	(*outProgram)->m_settings[1] = params->m_setting1;
	(*outProgram)->m_flags |= 0x20;
}

int wpCharaBuildPartProgram(WpPartProgram *program, WpModelPart *part, WpTextureBlock *block,
	unsigned int *contextWords, unsigned int *paramWords)
{
	WpShaderContext *context = (WpShaderContext *)contextWords;
	WpShaderProgramParams *params = (WpShaderProgramParams *)paramWords;
	program->m_material = block;
	int type = ((WpMaterial *)wpCharaTextureBlockGetRecord(block))->m_type;
	if (type != 1) {
		type = ((WpMaterial *)wpCharaTextureBlockGetRecord(block))->m_type;
		if (type == 2) {
			WpMaterial *material = (WpMaterial *)wpCharaTextureBlockGetRecord(block);
			return wpSetupPartProgramFallback(&program, context, part, material, params);
		}
		return type;
	}
	WpMaterial *material = (WpMaterial *)wpCharaTextureBlockGetRecord(block);
	unsigned options = 0;
	const WpVertexLayout *layout = wpPartVertexLayout(part);
	if (wpFindPackedAttribute(layout, 1, 0))
		options = 1;
	if (wpFindPackedAttribute(layout, 1, 1))
		++options;
	program->m_options = options;
	context->m_loading = 1;
	unsigned vertexBits = wpVertexShaderOptionBits(part, material, context) & params->m_vertexAnd
		| params->m_vertexOr;
	unsigned fragmentBits = wpFragmentShaderOptionBits(part, material, context) & params->m_fragmentAnd
		| params->m_fragmentOr;
	if (context->isActive()) {
		vertexBits = context->adjustVertexBits(material, vertexBits);
		fragmentBits = context->adjustFragmentBits(material, fragmentBits);
	}
	if (wpShaderHasOption(context, context->m_vertexArchive, "FLAG_SKINNING")) {
		unsigned char flags = program->m_flags;
		program->m_flags = flags & 0xfd | ((vertexBits & wpShaderOptionBits(context,
			context->m_vertexArchive, "FLAG_SKINNING", 1)) != 0) * 2;
	}
	if (wpShaderHasOption(context, context->m_vertexArchive, "FLAG_TEXTURE_SCROLL")) {
		unsigned char flags = program->m_flags;
		program->m_flags = flags & 0xfb | ((vertexBits & wpShaderOptionBits(context,
			context->m_vertexArchive, "FLAG_TEXTURE_SCROLL", 1)) != 0) * 4;
	}
	context->m_loading = 0;
	const SceGxmProgram *vertexProgram = wpGetCachedShaderProgram(context, context->m_vertexCache,
		context->m_vertexArchive, vertexBits);
	const SceGxmProgram *fragmentProgram = wpGetCachedShaderProgram(context, context->m_fragmentCache,
		context->m_fragmentArchive, fragmentBits);
	WpShaderCacheEntry *vertexEntry = wpGetCachedShaderEntry(context, context->m_vertexCache,
		context->m_vertexArchive, vertexBits);
	WpShaderCacheEntry *fragmentEntry = wpGetCachedShaderEntry(context, context->m_fragmentCache,
		context->m_fragmentArchive, fragmentBits);
	WpVertexInputs inputs;
	wpBuildVertexInputs(&inputs, (const WpShaderEntry *)vertexEntry, layout);
	SceGxmVertexProgram *vertexCreated;
	wpGxmCreateVertexProgram(vertexEntry->m_id, inputs.m_attributes, inputs.m_attributeCount,
		inputs.m_streams, inputs.m_streamCount, &vertexCreated);
	program->m_vertex = vertexCreated;
	const unsigned *blend = params->m_blend ? params->m_blend : wpMaterialBlend(material);
	SceGxmFragmentProgram *fragmentCreated;
	wpGxmCreateFragmentProgram(fragmentEntry->m_id, (int)wpCharaTextureLoadFlags(), (int)params->m_unused0,
		blend, vertexProgram, &fragmentCreated);
	program->m_fragment = fragmentCreated;
	const unsigned *blendFlagValue = params->m_blend ? params->m_blend : wpMaterialBlend(material);
	unsigned char flags = program->m_flags;
	int blendFlag = 1;
	if (blendFlagValue)
		blendFlag = *blendFlagValue != 0;
	program->m_flags = flags & 0x7f | (blendFlag << 7);
	const unsigned *tangentBlend = params->m_blend ? params->m_blend : wpMaterialBlend(material);
	int tangent = tangentBlend && ((tangentBlend[1] & 0xf) != 0 || (tangentBlend[1] & 0xf0) != 0) && *tangentBlend;
	flags = program->m_flags;
	program->m_flags = flags & 0xfe | tangent;
	program->m_flags = program->m_flags & 0xf7 | (wpGxmUsesDiscard(fragmentProgram) == 1) * 8;
	program->m_flags = program->m_flags & 0xef | (wpGxmUsesDepthReplace(fragmentProgram) == 1) * 16;
	program->m_mode = params->m_modeFlag ? params->m_mode : wpMaterialCullFace(material);
	program->m_settings[0] = params->m_setting0;
	program->m_settings[1] = params->m_setting1;
	unsigned vertexLighting = wpShaderOptionBits(context, context->m_vertexArchive, "FLAG_LIGHTING", 1);
	unsigned fragmentLighting = wpShaderOptionBits(context, context->m_fragmentArchive, "FLAG_LIGHTING", 1);
	int lighting = material->m_kind != 2 && (vertexBits & vertexLighting) != 0
		&& (fragmentBits & fragmentLighting) != 0;
	flags = program->m_flags;
	program->m_flags = flags & 0xbf | (lighting << 6);
	int shadow = (fragmentBits & wpShaderOptionBits(context, context->m_fragmentArchive,
		"FLAG_SHADOW", 1)) != 0;
	flags = program->m_flags;
	program->m_flags = flags & 0xdf | (shadow << 5);
	return (int)(uintptr_t)program;
}

__attribute__((noinline)) void wpCharaInitShaderContext(WpShaderContext *context,
	const WpShaderArchive *vertexArchive, const WpShaderArchive *fragmentArchive)
{
	context->m_vertexArchive = vertexArchive;
	context->m_fragmentArchive = fragmentArchive;
	context->m_vertexCache = new (wpCharaAllocTextureMem(
		sizeof(WpShaderCache), 16, 1)) WpShaderCache();
	context->m_fragmentCache = new (wpCharaAllocTextureMem(
		sizeof(WpShaderCache), 16, 1)) WpShaderCache();
}

__attribute__((noinline)) static void wpClearShaderCache(WpShaderContext *context,
							 WpShaderCache *cache)
{
	(void)context;
	for (WpShaderCache::iterator it = cache->begin(); it != cache->end(); ++it) {
		wpGxmUnregisterProgram(it->second.m_id);
		wpCharaFreeTextureObject((void *)it->second.m_program, 1);
	}
	cache->clear();
}

__attribute__((noinline)) void wpCharaDestroyShaderContext(WpShaderContext *context)
{
	context->m_vertexArchive = NULL;
	context->m_fragmentArchive = NULL;
	if (context->m_vertexCache != NULL) {
		wpClearShaderCache(context, context->m_vertexCache);
		if (context->m_vertexCache != NULL) {
			context->m_vertexCache->~WpShaderCache();
			wpCharaFreeTextureObject(context->m_vertexCache, 1);
		}
		context->m_vertexCache = NULL;
	}
	if (context->m_fragmentCache != NULL) {
		wpClearShaderCache(context, context->m_fragmentCache);
		if (context->m_fragmentCache != NULL) {
			context->m_fragmentCache->~WpShaderCache();
			wpCharaFreeTextureObject(context->m_fragmentCache, 1);
		}
		context->m_fragmentCache = NULL;
	}
}

namespace sce { namespace Vectormath { namespace Simd { namespace Aos {
__attribute__((always_inline)) inline const Matrix4 inverse(Matrix4_arg mat);
} } } }

static inline void wpStoreMat4(float *dst, const sce::Vectormath::Simd::Aos::Matrix4 &mat)
{
	vst1q_f32(&dst[0], mat.getCol0().get128());
	vst1q_f32(&dst[4], mat.getCol1().get128());
	vst1q_f32(&dst[8], mat.getCol2().get128());
	vst1q_f32(&dst[12], mat.getCol3().get128());
}

void wpJointHierarchyUpdate(WpPoseJoint *joints, unsigned int count)
{
	for (unsigned int i = 0; i < count; ++i) {
		WpPoseJoint *joint = &joints[i];
		WpPoseJoint *parent = joint->m_parent;
		if ((joint->m_flags & 1) != 0) {
			if (parent != NULL) {
				sce::Vectormath::Simd::Aos::Matrix4 invParent =
					sce::Vectormath::Simd::Aos::inverse(
						wpLoadMat4(parent->m_world));
				wpStoreMat4(joint->m_local,
					    invParent * wpLoadMat4(joint->m_world));
			}
			joint->m_flags = 2;
		} else if (parent != NULL && (parent->m_flags & 2) != 0) {
			wpStoreMat4(joint->m_world,
				    wpLoadMat4(parent->m_world) * wpLoadMat4(joint->m_local));
			joint->m_flags |= 2;
		} else {
			joint->m_flags &= ~2u;
		}
	}
}

__attribute__((noinline))
void wpModelPoseUpdateJoints(WpModelPose *pose)
{
	const unsigned int *skel = reinterpret_cast<const unsigned int *>(*pose->m_skeleton);
	wpJointHierarchyUpdate(pose->m_joints, skel[2]);
}

int wpCharaStreamElementTeardown(unsigned int *element)
{
	if (element != NULL) {
		reinterpret_cast<WpModelResources *>(element)->~WpModelResources();
		wpCharaFreeTextureObject(element, 0);
	}
	return 0;
}

struct WpTextureRefEntry {
	uint16_t m_texIndex;
	uint8_t m_slot;
	uint8_t m_pad[3];
};

struct WpMaterialTexRecord {
	uint32_t m_kind;
	uint32_t m_words[4];
	uint32_t m_texCount;
	uint32_t m_texOff;
	uint32_t m_extTexCount;
	uint32_t m_extTexOff;
};

extern unsigned int wpCharaTextureGetTypeSafe(const void *texture);
extern int wpCharaTextureSetGammaModeSafe(void *texture, int gammaMode);
extern WpTextureBlock *wpCharaTextureBlockAddEntry(WpTextureBlock *block, unsigned int type,
						   unsigned int *texture);

/* 0x81080a84 */
void wpCharaTextureBlockInitKind1(WpTextureBlock *block, unsigned int *owner)
{
	unsigned int *diffuseTex = NULL;
	unsigned int *bumpTex = NULL;
	unsigned int *specularTex = NULL;
	unsigned int *emissiveTex = NULL;
	unsigned int *lightmapTex = NULL;
	unsigned int *envCubeTex = NULL;

	WpMaterialTexRecord *record =
		reinterpret_cast<WpMaterialTexRecord *>(wpCharaTextureBlockGetRecord(block));
	WpModelDirectory *dir = reinterpret_cast<WpModelDirectory *>(static_cast<uintptr_t>(owner[1]));
	const uint8_t *tableBase = (record->m_texOff != 0)
		? (reinterpret_cast<const uint8_t *>(&record->m_texOff) + record->m_texOff) : NULL;

	for (unsigned int i = 0; i < record->m_texCount; ++i) {
		const WpTextureRefEntry *entry =
			reinterpret_cast<const WpTextureRefEntry *>(tableBase + i * 6u);
		if (diffuseTex == NULL && entry->m_slot == 0) {
			diffuseTex = reinterpret_cast<unsigned int *>(
				reinterpret_cast<uint8_t *>(dir->textureBinding(entry->m_texIndex)) + 8);
		} else if (bumpTex == NULL && entry->m_slot == 1) {
			bumpTex = reinterpret_cast<unsigned int *>(
				reinterpret_cast<uint8_t *>(dir->textureBinding(entry->m_texIndex)) + 8);
		} else if (specularTex == NULL && entry->m_slot == 4) {
			specularTex = reinterpret_cast<unsigned int *>(
				reinterpret_cast<uint8_t *>(dir->textureBinding(entry->m_texIndex)) + 8);
		} else if (emissiveTex == NULL && entry->m_slot == 8) {
			emissiveTex = reinterpret_cast<unsigned int *>(
				reinterpret_cast<uint8_t *>(dir->textureBinding(entry->m_texIndex)) + 8);
		} else if (lightmapTex == NULL && entry->m_slot == 11) {
			lightmapTex = reinterpret_cast<unsigned int *>(
				reinterpret_cast<uint8_t *>(dir->textureBinding(entry->m_texIndex)) + 8);
		} else if (envCubeTex == NULL && entry->m_slot == 2) {
			unsigned int *candidate = reinterpret_cast<unsigned int *>(
				reinterpret_cast<uint8_t *>(dir->textureBinding(entry->m_texIndex)) + 8);
			if (wpCharaTextureGetTypeSafe(candidate) == 0x40000000u)
				envCubeTex = candidate;
		}
	}

	if (wpCharaIsSrgbEnabled()) {
		if (diffuseTex != NULL)
			wpCharaTextureSetGammaModeSafe(diffuseTex, 0x08000000);
		if (emissiveTex != NULL)
			wpCharaTextureSetGammaModeSafe(emissiveTex, 0x08000000);
		if (lightmapTex != NULL)
			wpCharaTextureSetGammaModeSafe(lightmapTex, 0x08000000);
		if (envCubeTex != NULL)
			wpCharaTextureSetGammaModeSafe(envCubeTex, 0x08000000);
	}

	wpCharaTextureBlockAddEntry(block, 0u, diffuseTex);
	wpCharaTextureBlockAddEntry(block, 1u, bumpTex);
	wpCharaTextureBlockAddEntry(block, 2u, specularTex);
	wpCharaTextureBlockAddEntry(block, 3u, emissiveTex);
	wpCharaTextureBlockAddEntry(block, 4u, lightmapTex);
	wpCharaTextureBlockAddEntry(block, 6u, envCubeTex);
}

/* 0x81080e46 */
void wpCharaTextureBlockInitKind2(WpTextureBlock *block, unsigned int *owner)
{
	WpMaterialTexRecord *record = reinterpret_cast<WpMaterialTexRecord *>(block->m_record);
	WpModelDirectory *dir = reinterpret_cast<WpModelDirectory *>(static_cast<uintptr_t>(owner[1]));
	const uint8_t *tableBase = (record->m_extTexOff != 0)
		? (reinterpret_cast<const uint8_t *>(&record->m_extTexOff) + record->m_extTexOff) : NULL;

	for (unsigned int i = 0; i < record->m_extTexCount; ++i) {
		const WpTextureRefEntry *entry =
			reinterpret_cast<const WpTextureRefEntry *>(tableBase + i * 6u);
		if (entry->m_slot >= 12u && entry->m_slot <= 27u) {
			unsigned int *tex = reinterpret_cast<unsigned int *>(
				reinterpret_cast<uint8_t *>(dir->textureBinding(entry->m_texIndex)) + 8);
			if (tex != NULL) {
				unsigned int slot = block->m_count;
				block->m_entries[slot].m_type = static_cast<unsigned int>(entry->m_slot - 12u);
				block->m_entries[slot].m_texture = tex;
				block->m_count = slot + 1u;
			}
		}
	}
}

struct WpUniformBufferDesc {
	uint8_t m_mode;
	uint8_t m_index;
	uint8_t m_patchStart;
	uint8_t m_patchCount;
	uint32_t m_size;
	uint32_t m_offset;
};

struct WpUniformBufferTable {
	uint32_t m_count;
	uint32_t m_entriesOff;
};

struct WpUniformPatchTable {
	uint32_t m_count;
	uint32_t m_entriesOff;
};

struct WpPosePartRenderVtbl {
	void *m_dtorD1;
	void *m_dtorD0;
	void (*m_patchUniform)(struct WpPosePartDrawContext *ctx, void *dst, WpPosePart *part,
			       const void *desc);
};

struct WpPosePartDrawState {
	const WpPosePartRenderVtbl *m_vtbl;
	uint32_t m_headerWord;
	float m_viewProj[16];
	float m_view[16];
	GxmCmdBuffer *m_cmdBuffer;
	unsigned int m_drawCount;
	unsigned int m_indexCount;
};

struct WpDrawSkinInfo {
	uint32_t **m_countPtr;
};

struct WpDrawObjectState {
	float m_world[16];
	WpDrawSkinInfo *m_skinInfo;
	uint32_t m_skinState[6];
	const void *m_skinMatrices;
};

struct WpDrawCameraHolder {
	uint32_t m_header[2];
	const float *m_matrices;
};

struct WpDrawPartNode {
	uint32_t m_header[3];
	WpDrawCameraHolder *m_camera;
	WpPartProgram *m_prog;
	WpDrawObjectState *m_object;
	const void *m_vertexExtras;
	const void *m_fragmentExtras;
};

static inline void wpCmdEmitUniformBuffer(GxmCmdBuffer *cmd, GxmCmdBufferPart *part,
					  uint32_t opcode, uint32_t index,
					  const void *data, uint32_t size)
{
	part->alignCur4();
	if (!part->fits(12u)) {
		if (part->m_grow(part, 12u) != 0)
			return;
		part->alignCur4();
	}
	uint32_t *record = reinterpret_cast<uint32_t *>(part->m_cur);
	record[0] = index;
	record[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(data));
	record[2] = size;
	part->m_cur = reinterpret_cast<uint8_t *>(record + 3);
	cmd->emit(opcode, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(record)));
}

static inline void wpMat4MulColumnMajor(float out[16], const float a[16], const float b[16])
{
	for (int col = 0; col < 4; ++col) {
		float rhsX = b[col * 4 + 0];
		float rhsY = b[col * 4 + 1];
		float rhsZ = b[col * 4 + 2];
		float rhsW = b[col * 4 + 3];
		out[col * 4 + 0] = a[0] * rhsX + a[4] * rhsY + a[8] * rhsZ + a[12] * rhsW;
		out[col * 4 + 1] = a[1] * rhsX + a[5] * rhsY + a[9] * rhsZ + a[13] * rhsW;
		out[col * 4 + 2] = a[2] * rhsX + a[6] * rhsY + a[10] * rhsZ + a[14] * rhsW;
		out[col * 4 + 3] = a[3] * rhsX + a[7] * rhsY + a[11] * rhsZ + a[15] * rhsW;
	}
}

__attribute__((always_inline))
static inline void wpEmitUniformList(WpPosePartDrawState *ctx, GxmCmdBufferPart *cmdPart,
				     uint32_t opcode, WpPosePart *part,
				     const WpUniformBufferTable *bufTable,
				     const WpUniformPatchTable *patchTable,
				     const uint8_t *secondary)
{
	GxmCmdBuffer *cmd = ctx->m_cmdBuffer;
	const uint8_t *base = (bufTable->m_entriesOff != 0)
		? (reinterpret_cast<const uint8_t *>(&bufTable->m_entriesOff) +
		   bufTable->m_entriesOff)
		: NULL;

	for (uint32_t i = 0; i < bufTable->m_count; ++i) {
		const WpUniformBufferDesc *desc =
			reinterpret_cast<const WpUniformBufferDesc *>(base + i * 12u);
		if (desc->m_mode == 1u) {
			wpCmdEmitUniformBuffer(cmd, cmdPart, opcode, desc->m_index,
					       secondary + desc->m_offset, desc->m_size);
		} else {
			void *dst = cmdPart->allocAligned(desc->m_size, 16u);
			if (dst == NULL)
				continue;
			if (desc->m_mode == 2u)
				memcpy(dst, secondary + desc->m_offset, desc->m_size);
			const uint8_t *patchBase = (patchTable->m_entriesOff != 0)
				? (reinterpret_cast<const uint8_t *>(&patchTable->m_entriesOff) +
				   patchTable->m_entriesOff)
				: NULL;
			for (uint32_t j = 0; j < desc->m_patchCount; ++j) {
				const void *patchDesc =
					patchBase + (static_cast<uint32_t>(desc->m_patchStart) + j) * 8u;
				ctx->m_vtbl->m_patchUniform(
					reinterpret_cast<WpPosePartDrawContext *>(ctx),
					dst, part, patchDesc);
			}
			wpCmdEmitUniformBuffer(cmd, cmdPart, opcode, desc->m_index,
					       dst, desc->m_size);
		}
	}
}

/* 0x8115be14 */
void wpEmitVertexUniformBuffers(WpPosePartDrawState *ctx, WpPosePart *part,
				const WpUniformBufferTable *bufTable,
				const WpUniformPatchTable *patchTable,
				const void *unused, const uint8_t *secondary)
{
	(void)unused;
	wpEmitUniformList(ctx, &ctx->m_cmdBuffer->m_second, 76u, part,
			  bufTable, patchTable, secondary);
}

/* 0x8115bbdc */
void wpEmitFragmentUniformBuffers(WpPosePartDrawState *ctx, WpPosePart *part,
				  const WpUniformBufferTable *bufTable,
				  const WpUniformPatchTable *patchTable,
				  const void *unused, const uint8_t *secondary)
{
	(void)unused;
	wpEmitUniformList(ctx, &ctx->m_cmdBuffer->m_third, 78u, part,
			  bufTable, patchTable, secondary);
}

/* 0x81081018 */
void wpCharaTextureBlockRenderKind1(void *ctxPtr, void *partPtr)
{
	WpPosePartDrawState *ctx = reinterpret_cast<WpPosePartDrawState *>(ctxPtr);
	WpDrawPartNode *part = reinterpret_cast<WpDrawPartNode *>(partPtr);
	GxmCmdBuffer *cmd = ctx->m_cmdBuffer;
	WpPartProgram *prog = part->m_prog;
	WpDrawObjectState *obj = part->m_object;

	float *matrices = static_cast<float *>(cmd->m_second.allocAligned(192u, 16u));
	if (matrices != NULL) {
		if ((prog->m_flags & 2u) != 0) {
			wpMat4MulColumnMajor(matrices + 0, ctx->m_view, obj->m_world);
			wpMat4MulColumnMajor(matrices + 16, ctx->m_viewProj, obj->m_world);
			memcpy(matrices + 32, obj->m_world, 64u);
		} else {
			wpMat4MulColumnMajor(matrices + 32, obj->m_world,
					     part->m_camera->m_matrices + 16);
			wpMat4MulColumnMajor(matrices + 16, ctx->m_viewProj, matrices + 32);
			wpMat4MulColumnMajor(matrices + 0, ctx->m_view, matrices + 32);
		}
		wpCmdEmitUniformBuffer(cmd, &cmd->m_second, 76u, 0u, matrices, 192u);
	}

	if ((prog->m_flags & 2u) != 0) {
		uint32_t skinCount = **obj->m_skinInfo->m_countPtr;
		wpCmdEmitUniformBuffer(cmd, &cmd->m_second, 76u, 1u,
				       obj->m_skinMatrices, skinCount << 6);
	}

	if (prog->m_options != 0 && (prog->m_flags & 4u) != 0) {
		uint32_t scrollSize = static_cast<uint32_t>(prog->m_options) * 32u;
		if (part->m_vertexExtras != NULL) {
			wpCmdEmitUniformBuffer(cmd, &cmd->m_second, 76u, 3u,
					       part->m_vertexExtras, scrollSize);
		} else {
			float *scroll = static_cast<float *>(
				cmd->m_second.allocAligned(scrollSize, 16u));
			if (scroll != NULL) {
				scroll[0] = 1.0f; scroll[1] = 0.0f;
				scroll[2] = 0.0f; scroll[3] = 0.0f;
				scroll[4] = 0.0f; scroll[5] = 1.0f;
				scroll[6] = 0.0f; scroll[7] = 0.0f;
				if (prog->m_options > 1u) {
					scroll[8] = 1.0f; scroll[9] = 0.0f;
					scroll[10] = 0.0f; scroll[11] = 0.0f;
					scroll[12] = 0.0f; scroll[13] = 1.0f;
					scroll[14] = 0.0f; scroll[15] = 0.0f;
				}
				wpCmdEmitUniformBuffer(cmd, &cmd->m_second, 76u, 3u,
						       scroll, scrollSize);
			}
		}
	}

	if ((prog->m_flags & 0x80u) != 0) {
		const void *fragData = part->m_fragmentExtras;
		if (fragData == NULL)
			fragData = prog->m_material->m_secondary;
		if (fragData != NULL)
			wpCmdEmitUniformBuffer(cmd, &cmd->m_third, 78u, 0u, fragData, 80u);
	}
}

struct WpMaterialShaderBlock {
	uint8_t m_header[0x24];
	WpUniformBufferTable m_vertexBuffers;   /* +0x24 */
	WpUniformBufferTable m_fragmentBuffers; /* +0x2C */
	WpUniformPatchTable m_vertexPatches;    /* +0x34 */
	WpUniformPatchTable m_fragmentPatches;  /* +0x3C */
	uint32_t m_vertexExtra[2];              /* +0x44 */
	uint32_t m_fragmentExtra[2];            /* +0x4C */
};

/* 0x8108185c */
void wpCharaTextureBlockRenderKind2(void *ctxPtr, void *partPtr)
{
	WpPosePartDrawState *ctx = reinterpret_cast<WpPosePartDrawState *>(ctxPtr);
	WpDrawPartNode *part = reinterpret_cast<WpDrawPartNode *>(partPtr);
	WpPartProgram *prog = part->m_prog;
	const WpMaterialShaderBlock *shader =
		reinterpret_cast<const WpMaterialShaderBlock *>(prog->m_material->m_secondary);
	const uint8_t *secondary = reinterpret_cast<const uint8_t *>(prog->materialSecondary());

	if ((prog->m_flags & 2u) != 0) {
		uint32_t skinCount = **part->m_object->m_skinInfo->m_countPtr;
		wpCmdEmitUniformBuffer(ctx->m_cmdBuffer, &ctx->m_cmdBuffer->m_second, 76u, 1u,
				       part->m_object->m_skinMatrices, skinCount << 6);
	}

	wpEmitVertexUniformBuffers(ctx, reinterpret_cast<WpPosePart *>(part),
				   &shader->m_vertexBuffers, &shader->m_vertexPatches,
				   shader->m_vertexExtra, secondary);
	if ((prog->m_flags & 0x80u) != 0) {
		wpEmitFragmentUniformBuffers(ctx, reinterpret_cast<WpPosePart *>(part),
					     &shader->m_fragmentBuffers,
					     &shader->m_fragmentPatches,
					     shader->m_fragmentExtra, secondary);
	}
}

unsigned int wpCharaTextureBlockInit(WpTextureBlock *block, unsigned int *record,
				     unsigned int *owner)
{
	block->m_record = record;
	block->m_count = 0;
	for (int i = 0; i < 16; ++i)
		block->m_entries[i].m_texture = NULL;
	unsigned int kind = record[0];
	if (kind == 1) {
		wpCharaTextureBlockInitKind1(block, owner);
		block->updateSecondary();
		block->m_callback = (unsigned int)(uintptr_t)wpCharaTextureBlockRenderKind1;
		return block->m_callback;
	}
	if (kind == 2) {
		wpCharaTextureBlockInitKind2(block, owner);
		unsigned int secondaryOff = record[21];
		block->m_secondary = secondaryOff ?
			(unsigned int *)((uintptr_t)&record[21] + secondaryOff) : NULL;
		block->m_callback = (unsigned int)(uintptr_t)wpCharaTextureBlockRenderKind2;
		return block->m_callback;
	}
	return (unsigned int)(uintptr_t)owner;
}

struct WpPosePartDrawContext {
	uint8_t m_renderState[0x88];
	GxmCmdBuffer *m_cmdBuffer;
	unsigned int m_drawCount;
	unsigned int m_indexCount;
};

struct WpPartStreamDesc {
	uint8_t m_streamCount;
	uint8_t m_formatCount;
};

struct WpPartGeometry {
	uint8_t m_primitiveType;
	uint8_t m_indexType;
	uint8_t m_reserved[2];
	unsigned int m_indexCount;
	unsigned int m_vertexCount;
	int m_formatOffset;
	int m_indicesOffset;
	int m_streamsOffset;
};

typedef void (*WpTextureBlockCallback)(WpPosePartDrawContext *ctx, WpPosePart *part);

void wpEmitTextureBlock(WpPosePartDrawContext *ctx, WpTextureBlock *block)
{
	GxmCmdBuffer *cmd = ctx->m_cmdBuffer;

	for (unsigned int i = 0; i < block->m_count; ++i) {
		const WpTextureBlockEntry *entry = &block->m_entries[i];
		if (entry->m_texture != NULL)
			cmd->setTexture(entry->m_type, entry->m_texture);
	}
}

void wpEmitPartProgram(WpPartProgram *prog, WpPosePartDrawContext *ctx, WpPosePart *part)
{
	GxmCmdBuffer *cmd = ctx->m_cmdBuffer;

	cmd->emit(64, reinterpret_cast<uint32_t>(prog->m_vertex));
	cmd->emit(66, reinterpret_cast<uint32_t>(prog->m_fragment));
	cmd->emit(18, (prog->m_flags & 0x80u) != 0 ? 0u : 0x200000u);

	wpEmitTextureBlock(ctx, prog->m_material);
	WpTextureBlockCallback cb = reinterpret_cast<WpTextureBlockCallback>(prog->m_material->m_callback);
	if (cb != NULL)
		cb(ctx, part);

	cmd->emit(39, prog->m_mode);
	uint32_t *settings = static_cast<uint32_t *>(cmd->m_second.allocAligned(8u, 4u));
	if (settings != NULL) {
		settings[0] = prog->m_settings[0];
		settings[1] = prog->m_settings[1];
		cmd->emit(30, reinterpret_cast<uint32_t>(settings));
	}
}

void wpEmitPosePartGeometry(WpPosePart *part, WpPosePartDrawContext *ctx)
{
	GxmCmdBuffer *cmd = ctx->m_cmdBuffer;
	WpModelPart *modelPart = part->m_part;
	WpPartGeometry *geom = modelPart->m_attributesOffset
		? reinterpret_cast<WpPartGeometry *>(reinterpret_cast<uint8_t *>(&modelPart->m_attributesOffset) +
						     modelPart->m_attributesOffset)
		: NULL;
	WpPartStreamDesc *desc = geom->m_formatOffset
		? reinterpret_cast<WpPartStreamDesc *>(reinterpret_cast<uint8_t *>(&geom->m_formatOffset) +
						       geom->m_formatOffset)
		: NULL;

	for (unsigned int i = 0; i < desc->m_formatCount; ++i) {
		int *streamOffsets = geom->m_streamsOffset
			? reinterpret_cast<int *>(reinterpret_cast<uint8_t *>(&geom->m_streamsOffset) +
						  geom->m_streamsOffset)
			: NULL;
		void *streamPtr = streamOffsets[i]
			? reinterpret_cast<uint8_t *>(&streamOffsets[i]) + streamOffsets[i]
			: NULL;
		uint32_t *rec = static_cast<uint32_t *>(cmd->m_second.allocAligned(8u, 4u));
		if (rec != NULL) {
			rec[0] = reinterpret_cast<uint32_t>(streamPtr);
			rec[1] = i;
			cmd->emit(81, reinterpret_cast<uint32_t>(rec));
		}
	}

	void *indices = geom->m_indicesOffset
		? reinterpret_cast<uint8_t *>(&geom->m_indicesOffset) + geom->m_indicesOffset
		: NULL;
	uint32_t *drawRec = static_cast<uint32_t *>(cmd->m_second.allocAligned(16u, 4u));
	if (drawRec != NULL) {
		drawRec[0] = reinterpret_cast<uint32_t>(indices);
		drawRec[1] = static_cast<uint32_t>(geom->m_primitiveType) << 24;
		drawRec[2] = static_cast<uint32_t>(geom->m_indexType) << 24;
		drawRec[3] = geom->m_indexCount;
		cmd->emit(82, reinterpret_cast<uint32_t>(drawRec));
	}

	++ctx->m_drawCount;
	ctx->m_indexCount += geom->m_indexCount;
}

static const wchar_t kMissingLightMsg[] =
	L"\u30e9\u30f3\u30bf\u30a4\u30e0\u30a8\u30e9\u30fc : "
	L"\u30e9\u30a4\u30c6\u30a3\u30f3\u30b0\u304c\u5fc5\u8981\u306a\u30de\u30c6\u30ea\u30a2\u30eb"
	L"\u306b\u5bfe\u3057\u3066\u30e9\u30a4\u30c8\u304c\u8a2d\u5b9a\u3055\u308c\u3066\u3044\u306a\u3044.\n";

void WpPosePart::dispatchPose(WpPosePartDrawContext *ctx)
{
	WpPosePart *part = this;
	WpLightDesc *light = part->m_pose->m_renderData;
	if (light != NULL) {
		light->emit(ctx->m_cmdBuffer);
	} else if (part->m_program->usesDefaultLight()) {
		WpLightSource defaultSrc;
		WpLightDesc defaultDesc(defaultSrc, ctx->m_cmdBuffer);
		defaultDesc.emit(ctx->m_cmdBuffer);
		wpCharaWidePrintf(kMissingLightMsg);
	}
	wpEmitPartProgram(part->m_program, ctx, part);
	wpEmitPosePartGeometry(part, ctx);
}

/* 0x8107fe08 */
void wpDispatchPosePartNoGeom(WpPosePart *part, WpPosePartDrawContext *ctx)
{
	WpLightDesc *light = part->m_pose->m_renderData;
	if (light != NULL) {
		light->emit(ctx->m_cmdBuffer);
	} else if (part->m_program->usesDefaultLight()) {
		WpLightSource defaultSrc;
		WpLightDesc defaultDesc(defaultSrc, ctx->m_cmdBuffer);
		defaultDesc.emit(ctx->m_cmdBuffer);
		wpCharaWidePrintf(kMissingLightMsg);
	}
	wpEmitPartProgram(part->m_program, ctx, part);
}
