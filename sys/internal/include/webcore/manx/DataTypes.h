#ifndef MANX_DATA_TYPES_H
#define MANX_DATA_TYPES_H

union VarData {
	int type_int;
	bool type_bool;
	float type_float;
	void *type_void_ptr;
	char *type_char_ptr;
	const char *type_const_char_ptr;
	const unsigned char *type_const_uchar_ptr;
};

namespace Manx {

struct Point {
	int x;
	int y;

	Point() : x(0), y(0) {}
	Point(int xValue, int yValue) : x(xValue), y(yValue) {}
};

struct Size {
	int width;
	int height;

	Size() : width(0), height(0) {}
	Size(int widthValue, int heightValue) : width(widthValue), height(heightValue) {}
};

struct Rect {
	int x;
	int y;
	int width;
	int height;

	Rect() : x(0), y(0), width(0), height(0) {}
	Rect(int xValue, int yValue, int widthValue, int heightValue)
		: x(xValue), y(yValue), width(widthValue), height(heightValue) {}
};

} // namespace Manx

#endif /* MANX_DATA_TYPES_H */
