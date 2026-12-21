#pragma once

#include <stdint.h>
#include <map>
#include <string>
#include <vector>

struct SceGxmProgram;
struct SceGxmVertexProgram;
struct SceGxmFragmentProgram;

struct WpMaterialProperties {
	unsigned m_count;
	int m_entriesOffset;
};

struct WpMaterialTextureEntry {
	unsigned short m_header;
	unsigned char m_type;
	unsigned char m_padding;
	unsigned short m_index;
};

struct WpMaterial {
	unsigned int m_type;
	unsigned m_header;
	WpMaterialProperties m_properties;
	union {
		struct {
			unsigned short m_kind;
			unsigned short m_kindPadding;
		};
		int m_shaderNameOffset;
	};
	unsigned int m_textureEntryCount;
	int m_textureEntriesOffset;
	unsigned int m_count;
	int m_entriesOffset;
};

struct WpMaterialParameter {
	int m_nameOffset;
	int m_valueOffset;
};

struct WpMaterialName {
	signed char m_type;
	char m_text[1];
};

struct WpMaterialColor {
	unsigned int m_header;
	float m_rgba[4];
};

struct WpTextureCursor {
	unsigned int *m_base;
	unsigned int *m_next;
	unsigned int m_size;
};

struct WpTextureBlockEntry {
	unsigned int m_type;
	unsigned int *m_texture;
};

struct WpTextureBlock {
	unsigned int m_count;
	WpTextureBlockEntry m_entries[16];
	unsigned int *m_record;
	unsigned int *m_secondary;
	unsigned int m_callback;

	unsigned int *secondary() const __attribute__((noinline));
	unsigned char *recordEntry() const __attribute__((noinline));
	unsigned int *updateSecondary();
};

struct WpModelTexture {
	unsigned int m_control[4];
};

struct WpManagedModelTexture : public WpModelTexture {
	unsigned int m_refCount;
};

struct WpTextureBinding {
	unsigned int m_nameIndex;
	unsigned int m_attributes;
	WpModelTexture m_texture;
};

struct WpModelDirectory {
	unsigned int m_header[2];
	unsigned int m_materialCount;
	int m_materialsOffset;
	unsigned int m_groupCount;
	int m_groupsOffset;
	unsigned int m_partCount;
	unsigned int m_nameCount;
	int m_namesOffset;
	unsigned int m_textureCount;
	int m_texturesOffset;

	WpTextureBinding *textureBinding(unsigned int index);
};

struct WpModelPart {
	unsigned int m_materialIndex;
	unsigned int m_vertexData[2];
	int m_attributesOffset;
};

struct WpModelGroup {
	unsigned int m_header[2];
	unsigned int m_partCount;
	int m_partsOffset;
	unsigned int m_jointIndex;
};

struct WpPartProgram {
	SceGxmVertexProgram *m_vertex;
	SceGxmFragmentProgram *m_fragment;
	WpTextureBlock *m_material;
	unsigned char m_flags;
	unsigned char m_options;
	unsigned int m_mode;
	unsigned int m_settings[2];

	bool usesPoseTransform() const;
	bool usesDefaultLight() const;
	unsigned char options() const;
	unsigned int *materialSecondary() const;
	unsigned char *materialRecordEntry() const;
};

class WpModelResources;
struct WpModelGroupBinding {
	WpPartProgram *program(unsigned part, unsigned variant);
	WpModelResources *m_owner;
	WpModelGroup *m_group;
	WpPartProgram *m_programs;
};

class WpModelTextureManagerBase {
public:
	virtual ~WpModelTextureManagerBase() {}
	virtual const WpModelTexture *load(const char *name) = 0;
	virtual void release(WpModelTexture *texture) = 0;
	virtual void releaseByName(const char *name) = 0;
};

class WpModelTextureManager : public WpModelTextureManagerBase {
public:
	virtual ~WpModelTextureManager();
	virtual const WpModelTexture *load(const char *name);
	virtual void release(WpModelTexture *texture);
	virtual void releaseByName(const char *name);

	std::map<std::string, WpManagedModelTexture *> m_textures;
};

class WpModelResources {
	friend struct WpModelPose;
struct WpLightDesc;
	friend struct WpModelGroupBinding;
public:
	WpModelResources(unsigned int *record, unsigned int *context, unsigned int *manager,
			 unsigned int *params, unsigned int count);
	virtual ~WpModelResources();

private:
	WpModelDirectory *m_directory;
	unsigned char *m_storage;
	unsigned int m_variantCount;
	WpTextureBlock *m_materials;
	WpModelGroupBinding *m_groups;
	WpPartProgram *m_programs;
	WpModelTextureManager *m_manager;
};

struct WpSkeleton;
struct WpModelDefineRecord;
struct WpModelDefineList;

class RenderSystem;
class WpModelInstance : public WpModelResources {
	friend class RenderSystem;
	friend WpModelDefineRecord *wpFindModelDefine(WpModelDefineList *, const char *);
	friend struct WpModelPose;
	friend int wpCharaCreateModelInstance(unsigned int *entry, unsigned int *context,
		unsigned int *manager, unsigned int *params, unsigned int count,
		WpModelInstance **out);
public:
	WpModelInstance(unsigned int *entry, unsigned int *context, unsigned int *manager,
			unsigned int *params, unsigned int count)
		: WpModelResources(&entry[7], context, manager, params, count),
		  m_metadata((WpSkeleton *)&entry[3]), m_entry(entry) {}
	WpModelInstance(unsigned int *entry, unsigned int *context, unsigned int *manager,
			unsigned int *params, unsigned int count, bool)
		: WpModelResources(&entry[7], context, manager, params, count),
		  m_entry(entry) {}
	virtual ~WpModelInstance();

private:
	struct WpSkeleton *m_metadata;
	unsigned int *m_entry;
};

struct WpModelDataHeader {
	unsigned int m_header[2];
	int m_nameOffset;
};

struct WpModelDefineRecord {
	unsigned int *m_entry;
	WpModelInstance *m_model;
	int m_tag;

	WpModelDefineRecord(unsigned int *entry, WpModelInstance *model, int tag)
		: m_entry(entry), m_model(model), m_tag(tag)
	{
	}
};

struct WpSkeletonDefineData {
	std::string m_name;
	void *m_resource;
	void *m_data;

	WpSkeletonDefineData(const std::string &name, void *resource)
		: m_name(name), m_resource(resource), m_data(resource)
	{
	}
};

struct WpAnimationDefineData {
	std::string m_name;
	void *m_resource;
	void *m_data;

	WpAnimationDefineData(const std::string &name, void *resource)
		: m_name(name), m_resource(resource), m_data(resource)
	{
	}
};

struct WpModelDefineList {
	WpModelDefineList();
	~WpModelDefineList();
	std::vector<WpModelDefineRecord *> m_records;
	std::vector<WpSkeletonDefineData *> m_skeletons;
	std::vector<WpAnimationDefineData *> m_animations;
};

bool wpFloatLess(const float *a, const float *b);
unsigned int *wpCharaTextureBlockGetRecord(WpTextureBlock *block);

struct WpSkeleton {
	unsigned m_header[2];
	unsigned m_jointCount;
	int m_jointsOffset;
};

struct WpSkeletonJoint {
	int m_nameOffset;
	int m_parentOffset;
	int m_matrixOffset;
	unsigned m_data[2];
};

struct WpPoseJoint {
	float m_local[16], m_world[16];
	WpSkeletonJoint *m_source;
	WpPoseJoint *m_parent;
	unsigned char m_flags;
	unsigned char m_padding[7];
};

struct WpPoseGroup {
	WpModelGroup *m_group;
	unsigned m_firstPart;
	WpPoseJoint *m_joint;
};

struct WpModelPose;
struct WpPosePartDrawContext;

struct WpPosePart {
	union {
		WpPosePart *m_next;
		void (*m_dispatch)(WpPosePart *, WpPosePartDrawContext *);
	};
	int m_category;
	WpModelPart *m_part;
	WpPoseGroup *m_group;
	WpPartProgram *m_program;
	WpModelPose *m_pose;
	unsigned m_state[2];
	int m_index;
	unsigned m_flags;

	int initialize(WpModelPart *, WpPartProgram *, WpPoseGroup *, WpModelPose *);
	void dispatchPose(WpPosePartDrawContext *ctx);
};

struct WpModelPose {
	float m_transform[16];
	WpSkeleton **m_skeleton;
	void *m_storage;
	WpPoseJoint *m_joints;
	WpPosePart *m_pool, *m_free;
	WpPosePart **m_parts;
	WpPoseGroup *m_groups;
	unsigned m_state;
	struct WpLightDesc *m_renderData;
	unsigned m_groupCapacity, m_groupCount;
	unsigned m_partCapacity, m_partCount, m_variantCount;
	WpModelDefineRecord *m_definition;
	int m_index;

	static unsigned workspaceSize(WpModelInstance *, unsigned, unsigned);
	static int create(WpModelInstance *, WpModelPose **, unsigned, unsigned);
	static int release(WpModelPose *);
	WpModelPose *initialize(WpModelInstance *, unsigned, unsigned, void *);
	int addGroup(WpModelGroupBinding *, WpPoseJoint *);
	WpPosePart *part(unsigned int, unsigned int) const;
};

struct WpShaderVariant {
	unsigned m_key, m_size, m_storedSize, m_offset;
};

struct WpShaderOption {
	unsigned m_hash, m_mask;
	uint8_t m_limit, m_shift;
	uint8_t m_data[6];
};

struct WpShaderArchive {
	unsigned m_magic, m_header, m_version, m_flags;
	unsigned m_variantCount, m_variantsOffset, m_data;
	unsigned m_optionCount, m_optionsOffset;
	unsigned m_flagCount, m_flagsOffset;
};

struct WpShaderFlagEntry {
	unsigned int m_hash;
	unsigned int : 32;
	unsigned int m_value;
	unsigned int : 32;
};

struct WpShaderData {
	unsigned m_hash;
	uint8_t m_bytes[1];
};

struct WpPackedAttribute {
	uint16_t m_streamOffset;
	uint8_t m_formatCount;
	char m_semantic;
};

struct WpVertexLayout {
	uint8_t m_attributeCount, m_streamCount;
	uint16_t m_flags;
	int m_attributesOffset, m_streamsOffset;
};

struct WpShaderEntry {
	unsigned m_id;
	const SceGxmProgram *m_program;
};

struct WpShaderCacheEntry {
	unsigned m_id;
	const SceGxmProgram *m_program;
};

extern void *wpCharaAllocTextureMem(unsigned int size, unsigned int alignment, int mode);
extern void wpCharaFreeTextureObject(void *ptr, int mode);

template <class T>
class WpShaderCacheAllocator : public std::allocator<T> {
public:
	template <class U>
	struct rebind {
		typedef WpShaderCacheAllocator<U> other;
	};
	WpShaderCacheAllocator()
	{
	}
	template <class U>
	WpShaderCacheAllocator(const WpShaderCacheAllocator<U> &)
	{
	}
	T *allocate(size_t count)
	{
		return (T *)wpCharaAllocTextureMem((unsigned int)(count * sizeof(T)), 16, 1);
	}
	void deallocate(T *ptr, size_t)
	{
		wpCharaFreeTextureObject(ptr, 1);
	}
};

typedef std::map<unsigned, WpShaderCacheEntry, std::less<unsigned>,
		 WpShaderCacheAllocator<std::pair<const unsigned, WpShaderCacheEntry> > >
	WpShaderCache;

class WpShaderContext {
public:
	WpShaderContext()
		: m_loading(0), m_vertexArchive(NULL), m_fragmentArchive(NULL),
		  m_vertexCache(NULL), m_fragmentCache(NULL)
	{
	}
	virtual ~WpShaderContext();
	virtual int isActive();
	virtual unsigned adjustVertexBits(WpMaterial *material, unsigned bits);
	virtual unsigned adjustFragmentBits(WpMaterial *material, unsigned bits);

	unsigned char m_loading;
	unsigned char m_padding[3];
	const WpShaderArchive *m_vertexArchive;
	const WpShaderArchive *m_fragmentArchive;
	WpShaderCache *m_vertexCache;
	WpShaderCache *m_fragmentCache;
};

void wpCharaInitShaderContext(WpShaderContext *context,
	const WpShaderArchive *vertexArchive, const WpShaderArchive *fragmentArchive);
void wpCharaDestroyShaderContext(WpShaderContext *context);

struct WpShaderProgramParams {
	unsigned m_unused0;
	unsigned m_vertexAnd;
	unsigned m_vertexOr;
	unsigned m_fragmentAnd;
	unsigned m_fragmentOr;
	const unsigned *m_blend;
	uint8_t m_modeFlag;
	unsigned m_mode;
	unsigned m_setting0, m_setting1;
};

void wpCharaSetSrgbEnabled(bool enabled);
bool wpCharaIsSrgbEnabled();
unsigned int wpCharaTextureLoadFlags();
void wpCharaReleasePartProgram(WpPartProgram *program);
WpTextureCursor *wpCharaTextureCursorInit(WpTextureCursor *cursor);
unsigned int wpCharaTextureRecordGetCountA(unsigned int *record);
unsigned int wpCharaTextureRecordGetCountB(unsigned int *record);
unsigned int wpCharaTextureRecordGetCountC(unsigned int *record);
unsigned int wpCharaTextureRecordGetCountD(unsigned int *record);
unsigned int *wpCharaTextureCursorAlloc(WpTextureCursor *cursor, unsigned int size);
void *wpCharaTextureCursorSetBase(WpTextureCursor *cursor, unsigned char *base,
				  unsigned int size);
unsigned char *wpCharaTextureDataGetEntry(unsigned int *record, int index);
unsigned int *wpCharaTextureBlockGetRecord(WpTextureBlock *block);

extern unsigned int wpCharaCrc32(const unsigned char *data, int length);
unsigned int wpCharaLookupRecordFlagValue(const WpShaderArchive *archive, const char *name);
unsigned int wpCharaLookupRecordFlag(WpShaderContext *context, const WpShaderArchive *archive,
	const char *name);
extern void *wpCharaAllocTextureMem(unsigned int size, unsigned int alignment, int mode);
extern void wpCharaFreeTextureObject(void *ptr, int mode);
int wpCharaInitShaderEnv(unsigned int defaultSize, unsigned int shaderSize,
	unsigned int cdramSize, unsigned int lpddrSize);
extern void wpCharaLinearizeMaterial(WpMaterial *material);
extern unsigned int wpCharaTextureBlockInit(WpTextureBlock *block, unsigned int *record,
					    unsigned int *owner);

int wpCharaTextureSetUAddrModeSafe(void *texture, int mode);
int wpCharaTextureSetVAddrModeSafe(void *texture, int mode);
int wpCharaTextureSetMinFilterSafe(void *texture, int filter);
int wpCharaTextureSetMagFilterSafe(void *texture, int filter);
int wpCharaTextureSetMipFilterSafe(void *texture, int filter);
int wpGxmReleaseVertexProgram(SceGxmVertexProgram *program);
int wpGxmReleaseFragmentProgram(SceGxmFragmentProgram *program);
int wpCharaBuildPartProgram(WpPartProgram *program, WpModelPart *part,
			    WpTextureBlock *material, unsigned int *context, unsigned int *params);
int wpShaderHasOption(WpShaderContext *, const WpShaderArchive *, const char *);
unsigned wpShaderOptionBits(WpShaderContext *, const WpShaderArchive *, const char *, unsigned);
unsigned wpShaderSize(const WpShaderArchive *, unsigned);
unsigned wpShaderHash(const WpShaderArchive *, unsigned);
int wpLoadShader(void *, const WpShaderArchive *, unsigned);
const WpPackedAttribute *wpFindPackedAttribute(const WpVertexLayout *, unsigned, unsigned char);
const WpMaterialTextureEntry *wpFindMaterialTextureEntry(const WpMaterial *, unsigned);
const unsigned *wpFindMaterialColorValue(const WpMaterial *, const char *, int);
unsigned wpVertexShaderOptionBits(WpModelPart *, WpMaterial *, WpShaderContext *);
unsigned wpFragmentShaderOptionBits(WpModelPart *, WpMaterial *, WpShaderContext *);
WpShaderCacheEntry *wpShaderCacheEntryFor(WpShaderCache *, unsigned *);
const SceGxmProgram *wpGetCachedShaderProgram(WpShaderContext *, WpShaderCache *,
	const WpShaderArchive *, unsigned);
WpShaderCacheEntry *wpGetCachedShaderEntry(WpShaderContext *, WpShaderCache *,
	const WpShaderArchive *, unsigned);

WpModelPose *wpCreateModelPose(WpModelDefineRecord *record);
int wpCharaPrint(const char *text);
int wpCharaWidePrint(const wchar_t *text);
int wpCharaPrintf(const char *format, ...);
int wpCharaWidePrintf(const wchar_t *format, ...);
extern int (*g_charaPrintCallback)(const char *);
extern int (*g_charaWidePrintCallback)(const wchar_t *);
int wpCharaCheckShaderEnv(int version);
int wpCharaCheckShaderEnvB(int value);

int wpCharaCreateModelInstance(unsigned int *entry, unsigned int *context,
	unsigned int *manager, unsigned int *params, unsigned int count,
	WpModelInstance **out);
