#ifndef WEBCORE_TILEBACKEND_TILEBACKEND_H
#define WEBCORE_TILEBACKEND_TILEBACKEND_H

#include <stddef.h>
#include <stdint.h>

namespace tilebackend {

enum PixelFormat {
	kARGB32 = 0,
	kRGB24  = 1,
};

template <PixelFormat Format>
struct BytesPerPixel;

template <>
struct BytesPerPixel<kARGB32> {
	static const int value = 4;
};

template <>
struct BytesPerPixel<kRGB24> {
	static const int value = 3;
};

struct IntSize {
	IntSize()
		: width(0)
		, height(0)
	{
	}

	IntSize(int w, int h)
		: width(w)
		, height(h)
	{
	}

	int width;
	int height;
};

typedef IntSize TileSize;

struct FloatRect {
	float x;
	float y;
	float w;
	float h;
};

struct Color {
	float rgba[4];
};

struct TransformationMatrix {
	float m[4][4];
};

struct Texture {
	Texture()
		: width(0)
		, height(0)
		, stride(0)
		, format(kARGB32)
		, buffer(0)
	{
	}

	bool isValid() const { return buffer != 0; }
	size_t memSize() const { return static_cast<size_t>(stride) * static_cast<size_t>(height); }

	int width;
	int height;
	int stride;
	PixelFormat format;
	void *buffer;
};

struct PlatformSurface : public Texture {
};

class PoolInterface {
public:
	virtual TileSize getTileSize() const = 0;
	virtual Texture allocateTileTexture() = 0;
	virtual void freeTileTexture(Texture &texture) = 0;
	virtual ~PoolInterface() {}
};

class PainterInterface {
public:
	virtual int beginPaint(PlatformSurface *target) = 0;
	virtual int endPaint() = 0;
	virtual int drawTexture(const Texture &texture, const FloatRect &rect,
	                        const TransformationMatrix &matrix, float opacity) = 0;
	virtual int drawSolidColor(const FloatRect &rect,
	                           const TransformationMatrix &matrix, const Color &color) = 0;
	virtual ~PainterInterface() {}
};

} // namespace tilebackend

#endif /* WEBCORE_TILEBACKEND_TILEBACKEND_H */
