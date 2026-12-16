#include "wps_spi.h"
#include <zlib.h>

namespace WPS {
namespace SPI {

/* vtable 0x81083390 */
class ZlibGzipCompression : public Compression {
public:
	ZlibGzipCompression()
		: _logger("WPS.SPI.ZlibGzipCompression")
	{
	}

	/* 0x81056620 / 0x810568b0 */
	virtual ~ZlibGzipCompression() {}

	/* 0x810566b0 */
	virtual int compress(const unsigned char *src, size_t srcLen,
		unsigned char *dst, size_t *dstLen, Level level)
	{
		_logger.debug("starting compression of %zuB", srcLen);
		z_stream strm;
		strm.zalloc = Z_NULL;
		strm.zfree = Z_NULL;
		strm.opaque = Z_NULL;
		int ret = deflateInit2(&strm, toZlibLevel(level), Z_DEFLATED, 15 + 9, 1, Z_DEFAULT_STRATEGY);
		if (ret != Z_OK) {
			_logger.error("deflateInit2() failed (%d)", ret);
			return toSpiError(ret);
		}
		if (dst == NULL) {
			*dstLen = deflateBound(&strm, (uLong)srcLen);
			deflateEnd(&strm);
			_logger.debug("deflateBound() returned %zuB for %zuB source buffer", *dstLen, srcLen);
			return 0;
		}
		strm.next_in = (Bytef *)src;
		strm.avail_in = (uInt)srcLen;
		strm.next_out = (Bytef *)dst;
		strm.avail_out = (uInt)*dstLen;
		ret = deflate(&strm, Z_FINISH);
		if (ret != Z_STREAM_END) {
			_logger.error("deflate() failed (%d)", ret);
			delete[] strm.next_out;
			deflateEnd(&strm);
			return toSpiError(ret);
		}
		deflateEnd(&strm);
		*dstLen -= strm.avail_out;
		_logger.debug("%zuB compressed successfully to %zuB", srcLen, *dstLen);
		return 0;
	}

	/* 0x810567dc */
	virtual int decompress(const unsigned char *src, size_t srcLen,
		unsigned char *dst, size_t *dstLen)
	{
		_logger.debug("starting decompression of %zuB to %zuB buffer", srcLen, *dstLen);
		z_stream strm;
		strm.next_in = (Bytef *)src;
		strm.avail_in = (uInt)srcLen;
		strm.next_out = (Bytef *)dst;
		strm.avail_out = (uInt)*dstLen;
		strm.zalloc = Z_NULL;
		strm.zfree = Z_NULL;
		strm.opaque = Z_NULL;
		int ret = inflateInit2(&strm, 15 + 9);
		if (ret != Z_OK) {
			_logger.error("inflateInit() failed (%d)", ret);
			return toSpiError(ret);
		}
		ret = inflate(&strm, Z_FINISH);
		if (ret != Z_STREAM_END) {
			_logger.error("inflate() failed (%d)", ret);
			inflateEnd(&strm);
			return toSpiError(ret);
		}
		inflateEnd(&strm);
		*dstLen -= strm.avail_out;
		_logger.debug("%zuB decompressed successfully to %zuB", srcLen, *dstLen);
		return 0;
	}

private:
	/* 0x81056688 */
	static int toZlibLevel(Level level)
	{
		switch (level) {
		case LEVEL_FAST:
			return Z_BEST_SPEED;
		case LEVEL_BEST:
			return Z_BEST_COMPRESSION;
		case LEVEL_NONE:
			return Z_NO_COMPRESSION;
		default:
			return Z_DEFAULT_COMPRESSION;
		}
	}

	/* 0x81056658 */
	static int toSpiError(int zerr)
	{
		switch (zerr) {
		case Z_OK:
			return 0;
		case Z_MEM_ERROR:
			return 9;
		case Z_DATA_ERROR:
			return 7;
		default:
			return -1;
		}
	}

	Logger _logger;
};

/* 0x8101fb14 */
Compression *Compression::newInstance(Type type)
{
	if (type != TYPE_GZIP)
		return NULL;
	return new ZlibGzipCompression();
}

} /* namespace SPI */
} /* namespace WPS */
