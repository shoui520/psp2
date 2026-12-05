/*
 * Per-TU out-of-line copies of small inline helpers: byte-flag
 * setters, linked-list cursor operations, and small field updates.
 */

#include <stdint.h>

#define SW_BYTE_CLEAR_COPY(n, offset)					\
	struct SwByteClearCopy##n {					\
		unsigned char gap[offset];				\
		unsigned char value;					\
	};								\
									\
	int swByteClearCopy##n(void *self)				\
	{								\
		((struct SwByteClearCopy##n *)self)->value = 0;		\
		return 0;						\
	}

#define SW_BYTE_SET_COPY(n, offset)					\
	struct SwByteSetCopy##n {					\
		unsigned char gap[offset];				\
		unsigned char value;					\
	};								\
									\
	int swByteSetCopy##n(void *self)				\
	{								\
		((struct SwByteSetCopy##n *)self)->value = 1;		\
		return 1;						\
	}

SW_BYTE_CLEAR_COPY(01, 0x9d)
SW_BYTE_CLEAR_COPY(02, 0xd8)
SW_BYTE_CLEAR_COPY(03, 0xd9)
SW_BYTE_CLEAR_COPY(04, 0xda)
SW_BYTE_CLEAR_COPY(05, 0xdb)
SW_BYTE_CLEAR_COPY(06, 0xdc)
SW_BYTE_CLEAR_COPY(07, 0xdd)
SW_BYTE_CLEAR_COPY(08, 0xde)
SW_BYTE_CLEAR_COPY(09, 0xdf)
SW_BYTE_CLEAR_COPY(10, 0xe0)
SW_BYTE_CLEAR_COPY(11, 0xec)
SW_BYTE_CLEAR_COPY(12, 0xf8)
SW_BYTE_CLEAR_COPY(13, 0x104)
SW_BYTE_SET_COPY(01, 0x9d)

/* +0x88: move a "1" state to the "0x20" state */
struct SwWord88View {
	unsigned char gap[0x88];
	unsigned int value;
};

int swWord88AdvanceCopy(void *self)
{
	int result = ((struct SwWord88View *)self)->value;

	if (result == 1) {
		((struct SwWord88View *)self)->value = 0x20;
		return 0x20;
	}
	return result;
}

/* +0x18: store an argument byte and return it */
struct SwByte18View {
	unsigned char gap[0x18];
	unsigned char value;
};

int swByte18StoreCopy(void *self, unsigned char value)
{
	unsigned char local = value;

	((struct SwByte18View *)self)->value = local;
	return local;
}

/* +0x1c: take a pointer field and clear it */
struct SwWord1CView {
	unsigned char gap[0x1c];
	void *value;
};

void *swWord1CTakeCopy(void *self)
{
	void *result = ((struct SwWord1CView *)self)->value;

	((struct SwWord1CView *)self)->value = 0;
	return result;
}

/* +0x04: set the field when it is currently clear */
struct SwListLinkView {
	void *next;
	void *prev;
};

void *swListLinkSetIfClearCopy(void *self, void *value)
{
	void *result = ((struct SwListLinkView *)self)->prev;

	if (result == 0) {
		((struct SwListLinkView *)self)->prev = value;
		return value;
	}
	return result;
}

/* +0x08 / +0x14: initialize a link and a value */
struct SwLinkInitView {
	unsigned char gap[8];
	void *link;
	unsigned char gap2[8];
	void *value;
};

int swLinkInitCopy(void *self, void *source, void *value)
{
	((struct SwLinkInitView *)self)->link = *(void **)source;
	((struct SwLinkInitView *)self)->value = value;
	return 0;
}

/* +0x08 gate, +0x11 payload, +0x12 armed flag */
int swArmGateCopy(unsigned char *self, unsigned char value)
{
	int result = self[8];

	if (result != 0) {
		result = self[0x12];
		if (result == 0) {
			self[0x11] = value;
			self[0x12] = 1;
			return 1;
		}
	}
	return result;
}

/* four-argument stub that sets a flag through the last pointer */
int swFourArgFlagCopy(int a, int b, int c, unsigned char *flag)
{
	int result = 0;

	(void)a;
	(void)b;
	(void)c;
	*flag = 1;
	return result;
}

/* a 16-bit truncation through a local */
unsigned short swShortTruncateCopy(unsigned int value)
{
	unsigned short local = (unsigned short)value;

	return local;
}

/* +0x04 / +0x08: self-link the two cursor fields */
struct SwLinkPairView {
	unsigned char gap[4];
	void *first;
	void *second;
};

int swLinkSelfCopy(int reserved, void *node)
{
	struct SwLinkPairView *link = (struct SwLinkPairView *)node;

	(void)reserved;
	link->first = node;
	link->second = node;
	return (int)(uintptr_t)node;
}

/* +0x04 / +0x08: swap the two cursor fields */
void *swLinkSwapCopy(int reserved, void *node)
{
	struct SwLinkPairView *link = (struct SwLinkPairView *)node;
	void *saved = link->first;

	(void)reserved;
	link->first = link->second;
	link->second = saved;
	return saved;
}

/* swap the second word of two cursor objects */
void *swLinkSwapTwoCopy(void *first, void *second)
{
	void *saved = ((struct SwLinkPairView *)first)->first;

	((struct SwLinkPairView *)first)->first = ((struct SwLinkPairView *)second)->first;
	((struct SwLinkPairView *)second)->first = saved;
	return saved;
}

/* unlink a node from a doubly-linked list */
struct SwListNodeView {
	struct SwListNodeView *next;
	struct SwListNodeView *prev;
};

struct SwListNodeView *swListNodeUnlinkCopy(void *node)
{
	struct SwListNodeView *entry = (struct SwListNodeView *)node;
	struct SwListNodeView *next = entry->next;
	struct SwListNodeView *prev = entry->prev;

	next->prev = prev;
	prev->next = next;
	return next;
}

/* cursor comparisons and assignment */
struct SwCursorView {
	void *vptr;
	void *node;
};

#define SW_CURSOR_EQUAL_COPY(n)						\
	int swCursorEqualCopy##n(void *self, void *other)		\
	{								\
		return ((struct SwCursorView *)self)->node ==		\
		       ((struct SwCursorView *)other)->node;		\
	}

SW_CURSOR_EQUAL_COPY(1)
SW_CURSOR_EQUAL_COPY(2)
SW_CURSOR_EQUAL_COPY(3)

#define SW_CURSOR_NOT_EQUAL_COPY(n)					\
	int swCursorNotEqualCopy##n(void *self, void *other)		\
	{								\
		return ((struct SwCursorView *)self)->node !=		\
		       ((struct SwCursorView *)other)->node;		\
	}

SW_CURSOR_NOT_EQUAL_COPY(1)
SW_CURSOR_NOT_EQUAL_COPY(2)
SW_CURSOR_NOT_EQUAL_COPY(3)

#define SW_CURSOR_ASSIGN_COPY(n)					\
	void *swCursorAssignCopy##n(void *self, void *other)		\
	{								\
		((struct SwCursorView *)self)->node =			\
			((struct SwCursorView *)other)->node;		\
		return self;						\
	}

SW_CURSOR_ASSIGN_COPY(1)
SW_CURSOR_ASSIGN_COPY(2)

#define SW_CURSOR_PREV_COPY(n)						\
	void *swCursorPrevCopy##n(void *self)				\
	{								\
		struct SwCursorView *cursor =				\
			(struct SwCursorView *)self;			\
									\
		cursor->node =						\
			((struct SwListNodeView *)cursor->node)->prev;	\
		return self;						\
	}

SW_CURSOR_PREV_COPY(1)
SW_CURSOR_PREV_COPY(2)
SW_CURSOR_PREV_COPY(3)

/* byte conversion and constant return with a stored local */
#define SW_BYTE_RETURN_ONE_COPY(n)					\
	int swByteReturnOneCopy##n(void *self, unsigned char value)	\
	{								\
		unsigned char local = value;				\
									\
		(void)self;						\
		(void)local;						\
		return 1;						\
	}

SW_BYTE_RETURN_ONE_COPY(1)
SW_BYTE_RETURN_ONE_COPY(2)
SW_BYTE_RETURN_ONE_COPY(3)

#define SW_BYTE_RETURN_ZERO_COPY(n)					\
	int swByteReturnZeroCopy##n(void *self, unsigned char value)	\
	{								\
		unsigned char local = value;				\
									\
		(void)self;						\
		(void)local;						\
		return 0;						\
	}

SW_BYTE_RETURN_ZERO_COPY(1)
SW_BYTE_RETURN_ZERO_COPY(2)

/* +0x18: no-op with a discarded byte argument and its local */
void swByteArgNoopCopy(void *self, unsigned char value)
{
	unsigned char local = value;

	(void)self;
	(void)local;
}

/* +0x4c: store the constant 4 */
struct SwWord4CView {
	unsigned char gap[0x4c];
	unsigned int value;
};

int swWord4CStoreCopy(void *self)
{
	((struct SwWord4CView *)self)->value = 4;
	return 4;
}

/* +0x04 / +0x05: set a flag byte */
struct SwByte04View {
	unsigned char gap[4];
	unsigned char value;
};

struct SwByte05View {
	unsigned char gap[5];
	unsigned char value;
};

int swByte04SetCopy(void *self)
{
	((struct SwByte04View *)self)->value = 1;
	return 1;
}

int swByte05SetCopy(void *self)
{
	((struct SwByte05View *)self)->value = 1;
	return 1;
}

int swByte05ClearCopy(void *self)
{
	((struct SwByte05View *)self)->value = 0;
	return 0;
}

/* +0x30: store the constant 1 */
struct SwWord30View {
	unsigned char gap[0x30];
	unsigned int value;
};

int swWord30StoreCopy(void *self)
{
	((struct SwWord30View *)self)->value = 1;
	return 1;
}

/* two-argument no-op with a discarded byte argument (two copies) */
#define SW_BYTE_ARG2_NOOP_COPY(n)					\
	void swByteArg2NoopCopy##n(void *self, unsigned char value)	\
	{								\
		unsigned char local = value;				\
									\
		(void)self;						\
		(void)local;						\
	}

SW_BYTE_ARG2_NOOP_COPY(1)
SW_BYTE_ARG2_NOOP_COPY(2)

/* three-argument no-op with a discarded byte argument (three copies) */
#define SW_BYTE_ARG3_NOOP_COPY(n)					\
	void swByteArg3NoopCopy##n(void *a, void *b,			\
				  unsigned char value)			\
	{								\
		unsigned char local = value;				\
									\
		(void)a;						\
		(void)b;						\
		(void)local;						\
	}

SW_BYTE_ARG3_NOOP_COPY(1)
SW_BYTE_ARG3_NOOP_COPY(2)
SW_BYTE_ARG3_NOOP_COPY(3)

/* four-argument no-op with a discarded byte argument (two copies) */
#define SW_BYTE_ARG4_NOOP_COPY(n)					\
	void swByteArg4NoopCopy##n(void *a, void *b, void *c,		\
				  unsigned char value)			\
	{								\
		unsigned char local = value;				\
									\
		(void)a;						\
		(void)b;						\
		(void)c;						\
		(void)local;						\
	}

SW_BYTE_ARG4_NOOP_COPY(1)
SW_BYTE_ARG4_NOOP_COPY(2)
