/*
 * Per-TU out-of-line copies of tiny inline helpers (stubs and field accessors).
 */

#include <stdint.h>

/* the tiny entry accessors read one field after an opaque list-entry prefix */
struct SwByteAt10 {	unsigned char header[0x10];	unsigned char value;	};
struct SwWordAt04 {	unsigned char header[4];	unsigned int value;	};
struct SwWordAt30 {	unsigned char header[0x30];	unsigned int value;	};

unsigned char swByteAt10Copy1(void *arg)
{
	return ((struct SwByteAt10 *)arg)->value;
}

uint32_t swWordAt04Copy1(void *arg)
{
	return ((struct SwWordAt04 *)arg)->value;
}

uint32_t swWordAt04Copy4(void *arg)
{
	return ((struct SwWordAt04 *)arg)->value;
}

void swEmpty3Copy1(void *a, void *b, void *c)
{
	(void)a;
	(void)b;
	(void)c;
}

void swEmpty3Copy2(void *a, void *b, void *c)
{
	(void)a;
	(void)b;
	(void)c;
}

void swEmpty4Copy1(void *a, void *b, void *c, void *d)
{
	(void)a;
	(void)b;
	(void)c;
	(void)d;
}

void swEmpty4Copy2(void *a, void *b, void *c, void *d)
{
	(void)a;
	(void)b;
	(void)c;
	(void)d;
}

void swEmpty4Copy3(void *a, void *b, void *c, void *d)
{
	(void)a;
	(void)b;
	(void)c;
	(void)d;
}

void swEmpty4Copy4(void *a, void *b, void *c, void *d)
{
	(void)a;
	(void)b;
	(void)c;
	(void)d;
}

void swNoopVoid0Copy1(void)
{
}

void swNoopVoid0Copy2(void)
{
}

void swNoopVoid1Copy1(void *a)
{
	(void)a;
}

int swReturnZero0Copy1(void)
{
	return 0;
}

int swReturnZero2Copy1(void *a, void *b)
{
	(void)a;
	(void)b;
	return 0;
}

int swReturnOne2Copy1(void *a, void *b)
{
	(void)a;
	(void)b;
	return 1;
}
