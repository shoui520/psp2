#ifndef SKYHOOK_TILE_SEARCH_H
#define SKYHOOK_TILE_SEARCH_H

#include "bit_reader.h"

#include <stdint.h>
#include <vector>

namespace std {
template <>
inline __attribute__((noinline)) vector<unsigned long long>::size_type
vector<unsigned long long>::size() const _NOEXCEPT
{
	return static_cast<size_type>(this->_Mylast - this->_Myfirst);
}

template <>
inline __attribute__((noinline)) vector<unsigned long long>::size_type
vector<unsigned long long>::_Unused_capacity() const _NOEXCEPT
{
	return static_cast<size_type>(this->_Myend - this->_Mylast);
}

template <>
inline __attribute__((noinline)) unsigned long long *
vector<unsigned long long>::_Umove<unsigned long long *>(
	unsigned long long *first, unsigned long long *last, unsigned long long *ptr)
{
	return _Uninitialized_move(first, last, ptr, this->_Getal());
}

template <>
inline __attribute__((noinline)) void
vector<unsigned long long>::_Reserve(size_type count)
{
	size_type unused = this->_Unused_capacity();
	if (unused < count) {
		if (this->max_size() - this->size() < count)
			this->_Xlen();
		this->_Reallocate(this->_Grow_to(this->size() + count));
	}
}

template <>
inline __attribute__((noinline)) void
_Uninitialized_default_fill_n<unsigned long long *, size_t, allocator<unsigned long long> >(
	unsigned long long *first, size_t count, allocator<unsigned long long> &al)
{
	_Uninit_def_fill_n(first, count, al, _Val_type(first), _Ptr_cat(first, first));
}
template <>
inline __attribute__((noinline))
_Vector_iterator<_Vector_val<_Simple_types<unsigned long long>, allocator<unsigned long long> > >
_Vector_iterator<_Vector_val<_Simple_types<unsigned long long>, allocator<unsigned long long> > >::operator+(
	difference_type off) const
{
	_Myiter tmp = *this;
	return tmp += off;
}
} /* namespace std */

namespace WPS {

struct TileSubheader {
	double resolution;
	std::vector<uint64_t> extraValues;
	std::vector<uint8_t> attrBitWidths;
	uint32_t numBlocks;
	uint32_t indexBitOffset;
	uint32_t totalDataBits;
	int32_t baseLat;
	int32_t baseLon;
	uint8_t latBits;
	uint8_t lonBits;

	/* 0x810243b0 */
	size_t entryPayloadBits() const;
};

/* 0x810243da */
bool searchTile(uint64_t targetKey,
                SPI::FileView *fileView,
                const TileSubheader &subheader,
                const uint8_t &keyBits,
                double &outLat,
                double &outLon,
                std::vector<uint32_t> &outAttrs,
                bool &outCorrupt);

/* 0x81024728 */
uint64_t shiftRight64(uint64_t val, uint32_t shift);

/* 0x81024732 */
uint64_t replaceHighBits64(uint64_t val, uint32_t highBits, uint32_t shift);

/* 0x81024772 */
bool fitsInInt32(int64_t val);

} /* namespace WPS */

#endif /* SKYHOOK_TILE_SEARCH_H */
