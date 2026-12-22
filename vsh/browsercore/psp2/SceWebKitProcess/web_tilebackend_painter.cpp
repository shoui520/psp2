/*
 * The painter WebKit draws a page with: each call queues a command, and the end of the scene
 * hands them all to the view's process, which draws them
 * (vsh/app/common/src/webview/tilebackend.cpp). Sony's file name is not known; the names are ours.
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/sysmem/memblock.h>
#include <kernel/threadmgr.h>
#include <libkernel/libkernel.h>
#include <vectormath.h>
#include <kernel/sysmem/memblock_driver.h>
#include <kernel/sysmem/sysmem.h>
#include "web_tilebackend.h"

using sce::Vectormath::Simd::Aos::Matrix4;
using sce::Vectormath::Simd::Aos::Vector4;
using tilebackend::Color;
using tilebackend::FloatRect;
using tilebackend::PlatformSurface;
using tilebackend::Texture;
using tilebackend::TransformationMatrix;

/* how far in a tile's address is from its offset in the pool, so that 0 is no tile */
#define TILE_OFFSET_BASE	0x1000

/* an opened memory block, the function that closes it and where it is */
struct TilebackendMemBlock {
	TilebackendMemBlock(SceUID uid, int (*close)(SceUID uid)) : m_uid(uid), m_close(close),
		m_base(NULL)
	{
		sceKernelGetMemBlockBase(m_uid, &m_base);
	}

	~TilebackendMemBlock()
	{
		m_close(m_uid);
	}

	SceUID m_uid;
	int (*m_close)(SceUID uid);
	void *m_base;
};

/* an opened kernel object and the function that closes it */
struct TilebackendKernelObject {
	TilebackendKernelObject(SceUID uid, SceInt32 (*close)(SceUID uid)) : m_uid(uid),
		m_close(close)
	{
	}

	~TilebackendKernelObject()
	{
		m_close(m_uid);
	}

	SceUID m_uid;
	SceInt32 (*m_close)(SceUID uid);
};

/* the rectangle drawn in */
struct TilebackendRect {
	TilebackendRect() : m_x(0.0f), m_y(0.0f), m_width(0.0f), m_height(0.0f)
	{
	}

	float m_x;
	float m_y;
	float m_width;
	float m_height;
};

/* the view's render target, as its process gave it to drawRect */
struct TilebackendRenderTarget {
	SceInt32 m_width;
	SceInt32 m_height;
	SceInt32 m_stride;
	SceUInt32 m_format;
	void *m_base;
	SceUInt32 m_reserved;
	void *m_data;
};

struct TilebackendBeginScene {
	TilebackendCommandHeader m_header;
	TilebackendRenderTarget m_target;
};

/* only the renderer, which this process does not use, reads it */
static TilebackendRect s_clip;

/* a matrix as the painter holds it: NEON columns over the floats */
struct TilebackendMatrix {
	union {
		float32x4x4_t m_value;
		float m_e[4][4];
	};
};

class TilebackendPainter : public tilebackend::PainterInterface {
public:
	TilebackendPainter(const TilebackendParam *param) : m_param(*param), m_used(0),
		m_overflow(false)
	{
		const char *server = param->m_serverName;

		m_shared = OpenMemBlock(server);
		m_event = OpenEvent(server);
		m_mutex = OpenMutex(server);
	}

	virtual int beginPaint(PlatformSurface *target)
	{
		TilebackendBeginScene command;
		TilebackendMatrix matrix;

		m_matrices[0] = matrix;
		m_matrix = m_matrices;
		command.m_header.m_size = sizeof(command);
		command.m_header.m_type = TILEBACKEND_COMMAND_BEGIN_SCENE;
		command.m_target = *(const TilebackendRenderTarget *)target;
		Queue(&command.m_header);
		return 0;
	}

	virtual int endPaint()
	{
		TilebackendCommandHeader command;

		command.m_size = sizeof(command);
		command.m_type = TILEBACKEND_COMMAND_END_SCENE;
		Queue(&command);
		Flush();
		return 0;
	}

	virtual int drawTexture(const Texture &texture, const FloatRect &rect,
		const TransformationMatrix &matrix, float opacity)
	{
		/* Sony queues a word more than the view's process reads, and never writes it */
		union {
			TilebackendDrawTexture command;
			SceUInt32 words[sizeof(TilebackendDrawTexture) / sizeof(SceUInt32) + 1];
		} storage;
		TilebackendDrawTexture &command = storage.command;
		void *base = GetTilebackendPoolBase(&m_param);

		if (base == NULL)
			return -1;
		StoreWorld(command.m_world, rect, matrix);
		command.m_header.m_size = sizeof(storage);
		command.m_header.m_type = TILEBACKEND_COMMAND_DRAW_TEXTURE;
		command.m_texture.m_width = texture.width;
		command.m_texture.m_height = texture.height;
		command.m_texture.m_stride = texture.stride;
		command.m_texture.m_format = texture.format;
		command.m_texture.m_base = (void *)((char *)texture.buffer - (char *)base
			+ TILE_OFFSET_BASE);
		command.m_opacity = opacity;
		Queue(&command.m_header);
		return 0;
	}

	virtual int drawSolidColor(const FloatRect &rect, const TransformationMatrix &matrix,
		const Color &color)
	{
		QueueColor(TILEBACKEND_COMMAND_FILL, rect, matrix, color);
		return 0;
	}

	virtual ~TilebackendPainter()
	{
		delete m_shared;
		m_shared = NULL;
		delete m_event;
		m_event = NULL;
		delete m_mutex;
		m_mutex = NULL;
	}

	virtual int drawOutline(const FloatRect &rect, const TransformationMatrix &matrix,
		const Color &color)
	{
		QueueColor(TILEBACKEND_COMMAND_OUTLINE, rect, matrix, color);
		return 0;
	}

	virtual int setClip(const FloatRect &rect, bool enabled)
	{
		TilebackendClip command;

		command.m_header.m_size = sizeof(command);
		command.m_header.m_type = TILEBACKEND_COMMAND_CLIP;
		command.m_rect[0] = rect.x;
		command.m_rect[1] = rect.y;
		command.m_rect[2] = rect.w;
		command.m_rect[3] = rect.h;
		command.m_enabled = enabled;
		Queue(&command.m_header);
		return 0;
	}

	/* the memory block, the event and the mutex the view's process made for the server */
	static TilebackendMemBlock *OpenMemBlock(const char *server)
	{
		char name[32];

		sceClibStrlcpy(name, server, sizeof(name));
		sceClibStrlcat(name, "B", sizeof(name));

		SceUID uid = sceKernelOpenMemBlock(name, MEMBLOCK_OPEN_RW);

		if (uid < 0)
			return NULL;

		TilebackendMemBlock *block = new TilebackendMemBlock(uid, sceKernelCloseMemBlock);

		if (block == NULL)
			sceKernelCloseMemBlock(uid);
		return block;
	}

	static TilebackendKernelObject *OpenEvent(const char *server)
	{
		char name[32];

		sceClibStrlcpy(name, server, sizeof(name));
		sceClibStrlcat(name, "E", sizeof(name));

		SceUID uid = sceKernelOpenSimpleEvent(name);

		if (uid < 0)
			return NULL;

		TilebackendKernelObject *event = new TilebackendKernelObject(uid,
			sceKernelCloseSimpleEvent);

		if (event == NULL)
			sceKernelCloseSimpleEvent(uid);
		return event;
	}

	static TilebackendKernelObject *OpenMutex(const char *server)
	{
		char name[32];

		sceClibStrlcpy(name, server, sizeof(name));
		sceClibStrlcat(name, "M", sizeof(name));

		SceUID uid = sceKernelOpenMutex(name);

		if (uid < 0)
			return NULL;

		TilebackendKernelObject *mutex = new TilebackendKernelObject(uid, sceKernelCloseMutex);

		if (mutex == NULL)
			sceKernelCloseMutex(uid);
		return mutex;
	}

	/* the unit quad placed on the rectangle, then by the matrix */
	static void StoreWorld(float *world, const FloatRect &rect,
		const TransformationMatrix &matrix)
	{
		Matrix4 place(Vector4(rect.w, 0.0f, 0.0f, rect.x), Vector4(0.0f, rect.h, 0.0f, rect.y),
			Vector4(0.0f), Vector4(0.0f, 0.0f, 0.0f, 1.0f));
		Matrix4 transform(Vector4(vld1q_f32(matrix.m[0])), Vector4(vld1q_f32(matrix.m[1])),
			Vector4(vld1q_f32(matrix.m[2])), Vector4(vld1q_f32(matrix.m[3])));
		Matrix4 result = place * transform;

		vst1q_f32(&world[0], result.getCol0().get128());
		vst1q_f32(&world[4], result.getCol1().get128());
		vst1q_f32(&world[8], result.getCol2().get128());
		vst1q_f32(&world[12], result.getCol3().get128());
	}

	void QueueColor(SceUInt32 type, const FloatRect &rect, const TransformationMatrix &matrix,
		const Color &color)
	{
		TilebackendDrawColor command;

		command.m_header.m_size = sizeof(command);
		command.m_header.m_type = type;
		StoreWorld(command.m_world, rect, matrix);
		sceClibMemcpy(command.m_color, &color, sizeof(command.m_color));
		Queue(&command.m_header);
	}

	/* the command added; one that does not fit loses the scene */
	void Queue(const TilebackendCommandHeader *command)
	{
		if (m_overflow)
			return;
		if (m_used + command->m_size > TILEBACKEND_COMMAND_BUFFER_SIZE) {
			m_overflow = true;
			return;
		}
		sceClibMemcpy(&m_commands[m_used], command, command->m_size);
		m_used += command->m_size;
	}

	/* the scene handed to the view's process, with its length in the event */
	void Flush()
	{
		TilebackendMemBlock *shared = m_shared;

		if (shared == NULL)
			return;

		TilebackendKernelObject *mutex = m_mutex;

		if (mutex == NULL || m_event == NULL)
			return;
		if (m_overflow)
			m_used = 0;
		if (m_used != 0) {
			sceKernelLockMutex(mutex->m_uid, 1, NULL);
			sceClibMemcpy(shared->m_base, m_commands, sizeof(m_commands));
			sceKernelUnlockMutex(mutex->m_uid, 1);
		}
		sceKernelSetEvent(m_event->m_uid, 0xFF000000, m_used);
		m_used = 0;
		m_overflow = false;
	}

	TilebackendParam m_param;
	SceUInt32 m_used;
	SceUInt8 m_commands[TILEBACKEND_COMMAND_BUFFER_SIZE];
	TilebackendMemBlock *m_shared;
	TilebackendKernelObject *m_event;
	TilebackendKernelObject *m_mutex;
	bool m_overflow;
	/* only the first is set, from nothing: the matrices come with each call */
	TilebackendMatrix m_matrices[4];
	TilebackendMatrix *m_matrix;
	float m_reserved[5];			/* never written; the rest of Sony's size */
};

tilebackend::PainterInterface *CreateTilebackendPainter(const TilebackendParam *param)
{
	return new TilebackendPainter(param);
}
