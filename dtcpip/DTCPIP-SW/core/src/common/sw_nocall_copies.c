/*
 * Per-TU out-of-line copies of small inline helpers: byte-flag
 * setters, linked-list cursor operations, and small field updates.
 */

#include <stdint.h>
#include <string.h>
#include <stdlib.h>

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

/* +0x88: 0x10000 -> 0x20000, disabling the first timeout slot */
struct SwWord88TransitionView {
	unsigned char gap[0x88];
	unsigned int value;
};

int swWord88Advance10000Copy(void *self)
{
	struct SwWord88TransitionView *view = (struct SwWord88TransitionView *)self;
	int result = view->value;

	if (result == 0x10000) {
		swByteClearCopy02(self);
		view->value = 0x20000;
		return 0x20000;
	}
	return result;
}

/* +0x88: 0x20000 -> 2, disabling the second timeout slot */
int swWord88Advance20000Copy(void *self)
{
	struct SwWord88TransitionView *view = (struct SwWord88TransitionView *)self;
	int result = view->value;

	if (result == 0x20000) {
		swByteClearCopy03(self);
		view->value = 2;
		return 2;
	}
	return result;
}

struct SwPtr48View {
	unsigned char gap[0x48];
	unsigned char *pointer;
};

/* +0x48 pointer: 8, 8, 10 bytes plus the byte at +26 */
struct SwPtr48TripleView {
	unsigned char first[8];
	unsigned char second[8];
	unsigned char third[10];
	unsigned char flag;
};

int swPtr48GetTriple10ByteCopy(void *self, void *out8a, void *out8b,
			       void *out10, unsigned char *outFlag)
{
	struct SwPtr48View *view = (struct SwPtr48View *)self;

	if (out8a == 0 || out8b == 0 || out10 == 0 || outFlag == 0)
		return 5;
	if (view->pointer == 0)
		return 4;
	memcpy(out8a, ((struct SwPtr48TripleView *)view->pointer)->first, 8);
	memcpy(out8b, ((struct SwPtr48TripleView *)view->pointer)->second, 8);
	memcpy(out10, ((struct SwPtr48TripleView *)view->pointer)->third, 10);
	*outFlag = ((struct SwPtr48TripleView *)view->pointer)->flag;
	return 0;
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

/* identity through a local, preserving the call boundary */
void *swIdentityTailCopy(void *self)
{
	void *local = self;

	return swIdentityCopy(local);
}

/* +0x04 / +0x08: self-link the two cursor fields */
struct SwLinkPairView {
	unsigned char gap[4];
	void *first;
	void *second;
};

int swLinkSelfCopy(void *reserved, void *node)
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

/* +0x04 / +0x05: set a flag byte */
struct SwByte04View {
	unsigned char gap[4];
	unsigned char value;
};

struct SwByte05View {
	unsigned char gap[5];
	unsigned char value;
};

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

/* address-of-subobject getters */
#define SW_TAIL_GETTER(n, offset)					\
	struct SwTail##n {						\
		unsigned char prefix[offset];				\
		unsigned char tail[];					\
	};								\
									\
	void *swTail##n##Copy(void *self)				\
	{								\
		return ((struct SwTail##n *)self)->tail;		\
	}

SW_TAIL_GETTER(A0, 0xa0)
SW_TAIL_GETTER(9C, 0x9c)
SW_TAIL_GETTER(D8, 0xd8)
SW_TAIL_GETTER(E2, 0xe2)
SW_TAIL_GETTER(48, 0x48)

struct SwNodeTail0CView {
	unsigned char prefix[0xc];
	unsigned char tail[];
};

void *swNodeTail0CCopy(void *self)
{
	void *node = ((struct SwCursorView *)self)->node;

	return ((struct SwNodeTail0CView *)node)->tail;
}

/* identity and constant returns */
void *swIdentityCopy(void *self)
{
	return self;
}

int swReturnOneArgCopy(void *self)
{
	(void)self;
	return 1;
}

/* single byte fields */
struct SwByteB1View {
	unsigned char gap[0xb1];
	unsigned char value;
};

struct SwByte06View {
	unsigned char gap[6];
	unsigned char value;
};

unsigned char swByteGetB1Copy(void *self)
{
	return ((struct SwByteB1View *)self)->value;
}

unsigned char swByteGet05Copy2(void *self)
{
	return ((struct SwByte05View *)self)->value;
}

unsigned char swByteGet06Copy(void *self)
{
	return ((struct SwByte06View *)self)->value;
}

unsigned char swByteGet18Copy1(void *self)
{
	return ((struct SwByte18View *)self)->value;
}

unsigned char swByteGet18Copy2(void *self)
{
	return ((struct SwByte18View *)self)->value;
}

/* single word fields */
struct SwWord34View {
	unsigned char gap[0x34];
	unsigned int value;
};

struct SwWord60View {
	unsigned char gap[0x60];
	unsigned int value;
};

struct SwWord0CView {
	unsigned char gap[0xc];
	unsigned int value;
};

struct SwWord10View {
	unsigned char gap[0x10];
	unsigned int value;
};

unsigned int swWordGet34Copy(void *self)
{
	return ((struct SwWord34View *)self)->value;
}

unsigned int swWordGet60Copy(void *self)
{
	return ((struct SwWord60View *)self)->value;
}

unsigned int swWordGet0CCopy(void *self)
{
	return ((struct SwWord0CView *)self)->value;
}

unsigned int swWordGet10Copy(void *self)
{
	return ((struct SwWord10View *)self)->value;
}

unsigned int swWordDerefCopy(void *self)
{
	return *(unsigned int *)self;
}

/* +0x30c gates two related word reads */
struct SwWord30CView {
	unsigned char gap[0x300];
	unsigned int primary;
	unsigned int secondary;
	unsigned char gap2[0x30c - 0x308];
	unsigned int state;
};

int swWord30CCheckCopy(void *self)
{
	struct SwWord30CView *view = (struct SwWord30CView *)self;

	if (view->state != 0)
		return view->primary;
	return 0;
}

int swWord30CEq10Copy(void *self)
{
	struct SwWord30CView *view = (struct SwWord30CView *)self;

	if (view->state == 0x10)
		return 0;
	return view->secondary;
}

/* +0x1c pointer or 100 */
struct SwWord1CView2 {
	unsigned char gap[0x1c];
	void *value;
};

int swWord1CTake2Copy(void *self, void **out)
{
	struct SwWord1CView2 *view = (struct SwWord1CView2 *)self;
	int result = 0;

	if (view->value == 0)
		return 100;
	*out = view->value;
	return result;
}

/* +0x10 gate and +0x11 payload byte */
int swByteGateCopy(void *self, unsigned char *out)
{
	unsigned char *bytes = (unsigned char *)self;

	if (bytes[0x10] != 0)
		*out = bytes[0x11];
	else
		*out = 0;
	return bytes[0x10];
}

/* +0x1c store with a negative check */
struct SwWord1CSetView {
	unsigned char gap[0x1c];
	int value;
};

int swWord1CSetCheckedCopy(void *self, int value)
{
	if (value < 0)
		return 5;
	((struct SwWord1CSetView *)self)->value = value;
	return 0;
}

/* +0x3c / +0x40: emit the first byte of a pointed-to buffer */
struct SwPtr3CView {
	unsigned char gap[0x3c];
	unsigned char *buffer;
};

struct SwPtr40View {
	unsigned char gap[0x40];
	unsigned char *buffer;
};

int swPtr3CEmitCopy1(void *self, unsigned char *out)
{
	struct SwPtr3CView *view = (struct SwPtr3CView *)self;

	if (view->buffer == 0)
		return 4;
	*out = view->buffer[0];
	return 0;
}

int swPtr3CEmitCopy2(void *self, unsigned char *out)
{
	struct SwPtr3CView *view = (struct SwPtr3CView *)self;

	if (view->buffer == 0)
		return 4;
	*out = view->buffer[0];
	return 0;
}

int swPtr40EmitCopy(void *self, unsigned char *out)
{
	struct SwPtr40View *view = (struct SwPtr40View *)self;

	if (view->buffer == 0)
		return 4;
	*out = view->buffer[0];
	return 0;
}

/* two-word reads with an out-pointer precondition */
struct SwDual40View {
	unsigned char gap[0x40];
	unsigned int first;
	unsigned int second;
};

int swDual40GetCopy(void *self, unsigned int *first, unsigned int *second)
{
	struct SwDual40View *view = (struct SwDual40View *)self;

	if (first == 0)
		return 5;
	if (view->first == 0)
		return 4;
	*first = view->first;
	*second = view->second;
	return 0;
}

struct SwDual44View {
	unsigned char gap[0x44];
	unsigned int first;
	unsigned int second;
};

int swDual44GetCopy(void *self, unsigned int *first, unsigned int *second)
{
	struct SwDual44View *view = (struct SwDual44View *)self;

	if (first == 0)
		return 5;
	if (view->first == 0)
		return 4;
	*first = view->first;
	*second = view->second;
	return 0;
}

struct SwDual3CView {
	unsigned char gap[0x3c];
	unsigned int value;
};

int swDual3CGetCopy(void *self, unsigned int *first, unsigned int *second)
{
	struct SwDual3CView *view = (struct SwDual3CView *)self;

	if (first == 0)
		return 5;
	*first = view->value;
	*second = 1;
	return 0;
}

/* unsigned delta with an underflow guard */
unsigned int swUnsignedDeltaCopy(unsigned int a, unsigned int b)
{
	if (b > a)
		return a - b - 1;
	return a - b;
}

/* validate an out-pointer pair and clear both words */
#define SW_CLEAR_PAIR_COPY(n)						\
	int swClearPairCopy##n(void *unused, unsigned int *first,	\
			      unsigned int *second)			\
	{								\
		(void)unused;						\
		if (first == 0)						\
			return 5;					\
		*first = 0;						\
		*second = 0;						\
		return 0;						\
	}

SW_CLEAR_PAIR_COPY(01)

SW_CLEAR_PAIR_COPY(02)

SW_CLEAR_PAIR_COPY(03)

SW_CLEAR_PAIR_COPY(04)

SW_CLEAR_PAIR_COPY(05)

SW_CLEAR_PAIR_COPY(06)

SW_CLEAR_PAIR_COPY(07)

SW_CLEAR_PAIR_COPY(08)

SW_CLEAR_PAIR_COPY(09)

SW_CLEAR_PAIR_COPY(10)

SW_CLEAR_PAIR_COPY(11)

SW_CLEAR_PAIR_COPY(12)

SW_CLEAR_PAIR_COPY(13)

SW_CLEAR_PAIR_COPY(14)

SW_CLEAR_PAIR_COPY(15)

SW_CLEAR_PAIR_COPY(16)

SW_CLEAR_PAIR_COPY(17)

SW_CLEAR_PAIR_COPY(18)

SW_CLEAR_PAIR_COPY(19)

SW_CLEAR_PAIR_COPY(20)

/* test a byte argument for zero through a bool local */
#define SW_IS_ZERO_COPY(n)						\
	int swIsZeroCopy##n(void *unused, unsigned char value)		\
	{								\
		unsigned char local = value;				\
		unsigned char result = 0;				\
									\
		(void)unused;						\
		if (local == 0)						\
			result = 1;					\
		else							\
			result = 0;					\
		return result;						\
	}

SW_IS_ZERO_COPY(1)

SW_IS_ZERO_COPY(2)

SW_IS_ZERO_COPY(3)

SW_IS_ZERO_COPY(4)

SW_IS_ZERO_COPY(5)

SW_IS_ZERO_COPY(6)

SW_IS_ZERO_COPY(7)

SW_IS_ZERO_COPY(8)

/* additional one-return byte-local copies */
int swByteReturnOneCopy4(void *self, unsigned char value)
{
	unsigned char local = value;

	(void)self;
	(void)local;
	return 1;
}

int swByteReturnOneCopy5(void *self, unsigned char value)
{
	unsigned char local = value;

	(void)self;
	(void)local;
	return 1;
}

int swByteReturnOneCopy6(void *self, unsigned char value)
{
	unsigned char local = value;

	(void)self;
	(void)local;
	return 1;
}

/* word field with a null-checked out pointer and a constant payload */
struct SwWord3CGet { unsigned char gap[0x3c]; unsigned int value; };
struct SwWord40Get { unsigned char gap[0x40]; unsigned int value; };
struct SwWord44Get { unsigned char gap[0x44]; unsigned int value; };
struct SwWord48Get { unsigned char gap[0x48]; unsigned int value; };

#define SW_WORD_GET_CONST_COPY(n, type, constant)			\
	int swWordGetConstCopy##n(void *self, unsigned int *out,	\
				  unsigned int *out2)			\
	{								\
		struct type *view = (struct type *)self;		\
									\
		if (out == 0)						\
			return 5;					\
		if (view->value == 0)					\
			return 4;					\
		*out = view->value;					\
		*out2 = constant;					\
		return 0;						\
	}

SW_WORD_GET_CONST_COPY(01, SwWord44Get, 26)
SW_WORD_GET_CONST_COPY(02, SwWord44Get, 26)
SW_WORD_GET_CONST_COPY(03, SwWord48Get, 27)
SW_WORD_GET_CONST_COPY(04, SwWord48Get, 27)
SW_WORD_GET_CONST_COPY(05, SwWord44Get, 19)
SW_WORD_GET_CONST_COPY(06, SwWord44Get, 19)
SW_WORD_GET_CONST_COPY(07, SwWord3CGet, 2)
SW_WORD_GET_CONST_COPY(08, SwWord3CGet, 2)
SW_WORD_GET_CONST_COPY(09, SwWord3CGet, 10)
SW_WORD_GET_CONST_COPY(10, SwWord3CGet, 10)
SW_WORD_GET_CONST_COPY(11, SwWord40Get, 14)
SW_WORD_GET_CONST_COPY(12, SwWord40Get, 14)

/* advance a cursor through a node's third word */
struct SwValueCursorView {
	void *vptr;
	void *node;
};

struct SwListNodeValueView {
	void *next;
	void *prev;
	void *value;
};

void *swCursorValueAdvanceCopy1(void *self)
{
	struct SwValueCursorView *cursor = (struct SwValueCursorView *)self;

	cursor->node = ((struct SwListNodeValueView *)cursor->node)->value;
	return self;
}

void *swCursorValueAdvanceCopy2(void *self)
{
	struct SwValueCursorView *cursor = (struct SwValueCursorView *)self;

	cursor->node = ((struct SwListNodeValueView *)cursor->node)->value;
	return self;
}

/* additional zero-test copies (54- and 52-byte codegen) */
#define SW_IS_ZERO_COPY2(n)						\
	int swIsZeroCopy##n(void *unused, unsigned char value)		\
	{								\
		unsigned char local = value;				\
		unsigned char result = 0;				\
									\
		(void)unused;						\
		if (local == 0)						\
			result = 1;					\
		else							\
			result = 0;					\
		return result;						\
	}

SW_IS_ZERO_COPY2(9)
SW_IS_ZERO_COPY2(10)
SW_IS_ZERO_COPY2(11)
SW_IS_ZERO_COPY2(12)
SW_IS_ZERO_COPY2(13)

/* clear the two flag bytes at +0xdc / +0xdd */
struct SwBytesDCView {
	unsigned char gap[0xdc];
	unsigned char dc;
	unsigned char dd;
};

int swClearDcDdCopy(void *self)
{
	struct SwBytesDCView *view = (struct SwBytesDCView *)self;

	view->dd = 0;
	view->dc = 0;
	return 0;
}

/* arm the +0x428 word and clear the +0x418 byte */
struct SwArm428View {
	unsigned char gap[0x418];
	unsigned char byte418;
	unsigned char pad[0x428 - 0x419];
	unsigned int word428;
};

int swArm428Copy(void *self)
{
	struct SwArm428View *view = (struct SwArm428View *)self;

	view->word428 = 1;
	view->byte418 = 0;
	return 0;
}

/* +0x88 state machine transitions */
struct SwWord88StateView {
	unsigned char gap[0x88];
	unsigned int state;
};

void swStateToOneCopy(void *self)
{
	struct SwWord88StateView *view = (struct SwWord88StateView *)self;

	if (view->state == 1 || view->state == 0x20)
		view->state = 1;
}

void swStateTo80Copy(void *self)
{
	struct SwWord88StateView *view = (struct SwWord88StateView *)self;

	if (view->state == 1 || view->state == 0x80)
		view->state = 0x80;
}

/* compare +0x98 against +0x8c (unsigned) */
struct SwCompare988CView {
	unsigned char gap[0x8c];
	unsigned int limit;
	unsigned char pad[0x98 - 0x90];
	unsigned int value;
};

int swCompare988CCopy(void *self)
{
	struct SwCompare988CView *view = (struct SwCompare988CView *)self;
	int result = 0;

	if (view->value >= view->limit)
		result = 1;
	return result;
}

/* test bit 0 of the byte at +0x25 */
struct SwByte25View {
	unsigned char gap[0x25];
	unsigned char value;
};

int swTestBit25Copy(void *self)
{
	struct SwByte25View *view = (struct SwByte25View *)self;
	unsigned char result = 0;

	if (view->value & 1)
		result = 1;
	else
		result = 0;
	return result;
}

/* +0xdc gate that latches a byte at +0xdd */
struct SwByteDcView {
	unsigned char gap[0xdc];
	unsigned char dc;
	unsigned char dd;
};

void swByteDcLatchCopy(void *self, unsigned char value)
{
	unsigned char local = value;
	struct SwByteDcView *view = (struct SwByteDcView *)self;

	if (view->dc == 0) {
		view->dd = local;
		view->dc = 1;
	}
}

/* +0x4c pointer's +0x2e bit */
struct SwPtr4CView {
	unsigned char gap[0x4c];
	unsigned char *pointer;
};

struct SwPtr4CTargetView {
	unsigned char gap[0x2e];
	unsigned char value;
};

int swPtr4CBitCopy(void *self, unsigned char *out)
{
	struct SwPtr4CView *view = (struct SwPtr4CView *)self;
	int result = 0;

	if (view->pointer == 0)
		return 4;
	*out = ((struct SwPtr4CTargetView *)view->pointer)->value & 1;
	return result;
}

/* four-argument byte stub returning a zero local */
int swFourArgByteStubCopy(void *self, unsigned char first,
			  unsigned char second, unsigned char third)
{
	unsigned char localFirst = first;
	unsigned char localSecond = second;
	unsigned char localThird = third;
	unsigned char result = 0;

	(void)self;
	(void)localFirst;
	(void)localSecond;
	(void)localThird;
	return result;
}

/* +0x10 gate comparing a byte pointed to by the caller */
struct SwByte10GateView {
	unsigned char gap[0x10];
	unsigned char gate;
	unsigned char payload;
};

int swByteGateCompareCopy(void *self, unsigned char *other)
{
	struct SwByte10GateView *view = (struct SwByte10GateView *)self;
	unsigned char result = 0;

	if (view->gate != 0) {
		if (*other == view->payload)
			result = 1;
		else
			result = 0;
	} else {
		result = 0;
	}
	return result;
}

/* +0x10 gate comparing a word pointed to by the caller */
struct SwByte10WordGateView {
	unsigned char gap[0x10];
	unsigned char gate;
	unsigned char pad[3];
	unsigned int payload;
};

int swWordGateCompareCopy(void *self, unsigned int *other)
{
	struct SwByte10WordGateView *view = (struct SwByte10WordGateView *)self;
	unsigned char result = 0;

	if (view->gate != 0) {
		if (*other == view->payload)
			result = 1;
		else
			result = 0;
	} else {
		result = 0;
	}
	return result;
}

/* zero-fill a fixed state block and arm its +0x30 word */
struct SwInit30View {
	unsigned char gap0[4];
	unsigned int zero04;
	unsigned int zero08;
	unsigned int zero0C;
	unsigned int zero10;
	unsigned int zero14;
	unsigned int zero18;
	unsigned int zero1C;
	unsigned int zero20;
	unsigned int zero24;
	unsigned char zero28;
	unsigned char pad[3];
	unsigned int zero2C;
	unsigned int armed30;
};

void swInit30Copy(void *self)
{
	struct SwInit30View *view = (struct SwInit30View *)self;

	view->zero04 = 0;
	view->zero08 = 0;
	view->zero0C = 0;
	view->zero10 = 0;
	view->zero14 = 0;
	view->zero18 = 0;
	view->zero1C = 0;
	view->zero20 = 0;
	view->zero24 = 0;
	view->zero28 = 0;
	view->zero2C = 0;
	view->armed30 = 1;
}

/* account a transfer into the +0x5c output block and update counters */
struct SwTransferOut {
	unsigned int first;
	unsigned int second;
	unsigned int third;
};

struct SwTransferAccountView {
	unsigned char gap5C[0x5c];
	unsigned int *out;
	unsigned int unused60;
	unsigned int word64;
	unsigned int word68;
	unsigned int unused6C;
	unsigned int word70;
	unsigned int word74;
	unsigned char gap78[0x20];
	unsigned int word98;
};

void swTransferAccountCopy(void *self, unsigned int amount)
{
	struct SwTransferAccountView *view = (struct SwTransferAccountView *)self;
	struct SwTransferOut *out = (struct SwTransferOut *)view->out;

	out->first = view->word64;
	out->second = view->word70;
	out->third = amount;
	view->word98 += amount;
	view->word64 += amount;
	view->word68 -= amount;
	view->word70 += amount;
	view->word74 -= amount;
}

/* ring slot cursor used by the AES request ring */
struct SwRingSlot {
	unsigned char bytes[0x30];
};

struct SwRingView {
	struct SwRingSlot items[16];
	struct SwRingSlot *head;
	struct SwRingSlot *tail;
	struct SwRingSlot *end;
	unsigned int count;
};

void swRingHeadRetreatCopy(void *self)
{
	struct SwRingView *ring = (struct SwRingView *)self;

	ring->count -= 1;
	ring->head += 1;
	if (ring->head == ring->end)
		ring->head = ring->items;
}

void swRingTailAdvanceCopy(void *self)
{
	struct SwRingView *ring = (struct SwRingView *)self;

	ring->count += 1;
	ring->tail += 1;
	if (ring->tail == ring->end)
		ring->tail = ring->items;
}

/* additional word-field getter variants */
struct SwWord4CGet { unsigned char gap[0x4c]; unsigned int value; };

SW_WORD_GET_CONST_COPY(13, SwWord3CGet, 1)
SW_WORD_GET_CONST_COPY(14, SwWord3CGet, 4)
SW_WORD_GET_CONST_COPY(15, SwWord44Get, 0xc)
SW_WORD_GET_CONST_COPY(16, SwWord44Get, 0x2c)
SW_WORD_GET_CONST_COPY(17, SwWord3CGet, 1)
SW_WORD_GET_CONST_COPY(18, SwWord44Get, 0x53)
SW_WORD_GET_CONST_COPY(19, SwWord4CGet, 0x5c)
SW_WORD_GET_CONST_COPY(20, SwWord40Get, 1)
SW_WORD_GET_CONST_COPY(21, SwWord40Get, 0xa)

/* wrappers over the already-reproduced helpers */
int swWord0CIsZeroCopy(void *self)
{
	return swWordGet0CCopy(self) == 0;
}

struct SwPtr18View {
	unsigned char gap[0x18];
	void *pointer;
};

int swByte18GateCopy(void *self)
{
	struct SwPtr18View *view = (struct SwPtr18View *)self;
	unsigned char result = 0;

	if (view->pointer != 0)
		return swByteAt10Copy1(view->pointer);
	return result;
}

/* expected-procedure gates on the AKE session state (0x8103034A/0x8103B0AA) */
struct SwAkeStatusGateView {
	unsigned char gap[0x27];
	unsigned char procedure;
	unsigned char statusCode;
};

unsigned char g_swAkeStatusGateRelaxed;

int swAkeStatusGateFifteenCopy(void *self)
{
	struct SwAkeStatusGateView *view = (struct SwAkeStatusGateView *)self;

	return (view->procedure == 0 && view->statusCode == 0x0F) ||
	       g_swAkeStatusGateRelaxed == 0;
}

int swAkeStatusGateZeroCopy(void *self)
{
	struct SwAkeStatusGateView *view = (struct SwAkeStatusGateView *)self;

	return (view->procedure == 0 && view->statusCode == 0) ||
	       g_swAkeStatusGateRelaxed == 0;
}

/* packet/session status gate at 0x810402EE: all four status bytes clear */
struct SwAkeSessionStatusView {
	unsigned char gap[0x23];
	unsigned char byte23;
	unsigned char byte24;
	unsigned char byte25;
	unsigned char byte26;
	unsigned char gap27[5];
	unsigned int word2c;
};

extern int _ZNK11SwAkePacket18isVersionSupportedEv(void *self);

/* status gate at 0x810408AE: the three status bytes clear */
int swAkeStatusBytesZeroCopy(void *self, unsigned char *ok, unsigned int *status)
{
	struct SwAkeSessionStatusView *view = (struct SwAkeSessionStatusView *)self;
	int allZero;

	*ok = 0;
	*status = 0;
	if (view->word2c == 0)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateZeroCopy(self) == 0)
		return 0;
	allZero = view->byte23 == 0;
	if (view->byte24 != 0)
		allZero = 0;
	if (view->byte25 != 0)
		allZero = 0;
	*ok = (allZero || g_swAkeStatusGateRelaxed == 0) ? 1 : 0;
	return 0;
}

/* status gate at 0x8103B53A: status 15 with both tail bytes 0xFF */
struct SwAkeStatusGateTailView {
	unsigned char gap[0x25];
	unsigned char byte25;
	unsigned char byte26;
	unsigned char statusCode;
	unsigned char gap28[4];
	unsigned int word2c;
};

int swAkeStatusGateFifteenAllCopy(void *self, unsigned char *ok,
				  unsigned int *status)
{
	struct SwAkeStatusGateTailView *view =
		(struct SwAkeStatusGateTailView *)self;
	int fifteen;

	*ok = 0;
	*status = 0;
	if (view->word2c == 0)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	fifteen = view->statusCode == 0x0F;
	if (view->byte25 != 0xFF)
		fifteen = 0;
	if (view->byte26 != 0xFF)
		fifteen = 0;
	*ok = (fifteen || g_swAkeStatusGateRelaxed == 0) ? 1 : 0;
	return 0;
}

int swAkeStatusAllZeroCopy(void *self, unsigned char *ok, unsigned int *status)
{
	struct SwAkeSessionStatusView *view = (struct SwAkeSessionStatusView *)self;
	int allZero;

	*ok = 0;
	*status = 0;
	if (view->word2c == 0)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateZeroCopy(self) == 0)
		return 0;
	allZero = view->byte23 == 0;
	if (view->byte24 != 0)
		allZero = 0;
	if (view->byte25 != 0)
		allZero = 0;
	if (view->byte26 != 0)
		allZero = 0;
	*ok = (allZero || g_swAkeStatusGateRelaxed == 0) ? 1 : 0;
	return 0;
}

int *swReturnZeroFlagCopy(int *out)
{
	*out = 1;
	if (swReturnZero0Copy1() != 0)
		*out = 0;
	return out;
}

/* byte at +0x9d and word at +0xd4 getters */
struct SwByte9DGetView {
	unsigned char gap[0x9d];
	unsigned char value;
};

struct SwWordD4View {
	unsigned char gap[0xd4];
	unsigned int value;
};

unsigned char swByteGet9DCopy(void *self)
{
	return ((struct SwByte9DGetView *)self)->value;
}

unsigned int swWordGetD4Copy(void *self)
{
	return ((struct SwWordD4View *)self)->value;
}

/* initialize the fields at +4/+8/+c/+10 and +54..+98 */
struct SwInitAesReqView {
	unsigned char lead0[4];
	unsigned char byte4;
	unsigned char gap5[3];
	unsigned int word8;
	unsigned int wordC;
	unsigned int word10;
	unsigned char gap14[0x54 - 0x14];
	unsigned int word54;
	unsigned int word58;
	unsigned int word5C;
	unsigned int word60;
	unsigned int word64;
	unsigned int word68;
	unsigned int word6C;
	unsigned int word70;
	unsigned int word74;
	unsigned int word78;
	unsigned int word7C;
	unsigned int word80;
	unsigned int word84;
	unsigned int word88;
	unsigned int word8C;
	unsigned int word90;
	unsigned int word94;
	unsigned int word98;
};

struct SwInitAesReqSrcView {
	unsigned char pad[8];
	unsigned char byte8;
};

void swInitAesReqCopy(void *dst, void *src)
{
	struct SwInitAesReqView *view = (struct SwInitAesReqView *)dst;

	view->byte4 = ((struct SwInitAesReqSrcView *)src)->byte8;
	view->wordC = 0;
	view->word8 = 0;
	view->word10 = 0;
	view->word54 = 0;
	view->word58 = 0;
	view->word5C = 0;
	view->word60 = 0;
	view->word64 = 0;
	view->word68 = 0;
	view->word6C = 0;
	view->word70 = 0;
	view->word74 = 0;
	view->word78 = 0;
	view->word7C = 0;
	view->word80 = 0;
	view->word84 = 0;
	view->word88 = 0;
	view->word8C = 0;
	view->word90 = 0;
	view->word94 = 0;
	view->word98 = 0;
}

/* AES request ring slot and owner (16-byte slot header) */
struct SwAesRingSlotView {
	unsigned int src;
	unsigned int dst;
	unsigned int count;
	unsigned char consumed;
	unsigned char gapD[3];
};

struct SwAesRingView {
	unsigned char lead5C[0x5c];
	struct SwAesRingSlotView *slot;
	unsigned int word60;
	unsigned int word64;
	unsigned int word68;
	unsigned char gap6C[4];
	unsigned int word70;
	unsigned int word74;
	unsigned char gap78[8];
	unsigned int word80;
	unsigned char gap84[4];
	unsigned int word88;
	unsigned int word8C;
	unsigned char gap90[8];
	unsigned int word98;
};

void swAesRingFill70Copy(void *self)
{
	struct SwAesRingView *ring = (struct SwAesRingView *)self;
	struct SwAesRingSlotView *slot = ring->slot;
	unsigned int count = 0x10;
	unsigned int n;

	slot->src = (unsigned int)(slot + 1);
	slot->dst = ring->word70;
	slot->count = count;
	if (slot->consumed != 0) {
		n = count - slot->consumed;
	} else {
		n = count;
		if (ring->word98 + n > ring->word8C)
			n = ring->word8C - ring->word98;
		slot->consumed = (unsigned char)(count - n);
	}
	ring->word98 += n;
	ring->word70 += n;
	ring->word74 -= n;
	ring->word80 = 0;
}

void swAesRingFillSlotCopy(void *self)
{
	struct SwAesRingView *ring = (struct SwAesRingView *)self;
	struct SwAesRingSlotView *slot = ring->slot;
	unsigned int count = 0x10;
	unsigned int n;

	slot->src = (unsigned int)(slot + 1);
	slot->dst = (unsigned int)(slot + 2);
	slot->count = count;
	if (slot->consumed != 0) {
		n = count - slot->consumed;
	} else {
		n = count;
		if (ring->word98 + n > ring->word8C) {
			n = ring->word8C - ring->word98;
			slot->consumed = (unsigned char)(count - n);
		}
	}
	ring->word98 += n;
	ring->word80 = 0;
	ring->word88 = n;
}

void swAesRingAdvance64Copy(void *self)
{
	struct SwAesRingView *ring = (struct SwAesRingView *)self;
	struct SwAesRingSlotView *slot = ring->slot;
	unsigned int count = 0x10;
	unsigned int n = count;

	slot->src = ring->word64;
	slot->dst = (unsigned int)(slot + 2);
	slot->count = count;
	ring->word64 += count;
	ring->word68 -= count;
	if (ring->word98 + n > ring->word8C) {
		n = ring->word8C - ring->word98;
		slot->consumed = (unsigned char)(count - n);
	}
	ring->word98 += n;
	ring->word88 = n;
}

/* +0xa0 pointer gate forwarding to the byte gate */
struct SwPtr160View {
	unsigned char gap[0xa0];
	void *pointer;
};

int swByte160GateCopy(void *self)
{
	struct SwPtr160View *view = (struct SwPtr160View *)self;
	unsigned char result = 0;

	if (view->pointer != 0)
		return swByte18GateCopy(view->pointer);
	return result;
}

/* inline payload store with pointer/length metadata */
struct SwInlinePayloadView {
	unsigned int lead0;
	unsigned int lead1;
	unsigned int lead2;
	unsigned int lead3;
	unsigned int present;
	unsigned char payload[64];
	unsigned int payloadPtr;
	unsigned int payloadLength;
};

int swStoreInlinePayloadCopy(void *self, const void *source, unsigned int length)
{
	struct SwInlinePayloadView *view = (struct SwInlinePayloadView *)self;

	memcpy(view->payload, source, length);
	view->payloadPtr = (unsigned int)view->payload;
	view->payloadLength = length;
	view->present = 1;
	return 1;
}

/* +0x4c pointer's +0x2f five-byte field */
struct SwPtr4CTarget2FView {
	unsigned char gap[0x2f];
	unsigned char value[5];
};

int swPtr4CGet5Copy(void *self, void *out)
{
	struct SwPtr4CView *view = (struct SwPtr4CView *)self;

	if (out == 0)
		return 5;
	if (view->pointer == 0)
		return 4;
	memcpy(out, ((struct SwPtr4CTarget2FView *)view->pointer)->value, 5);
	return 0;
}

/* +0x44 pointer split into a word and a 0x28-byte body */
struct SwPtr44View {
	unsigned char gap[0x44];
	unsigned char *pointer;
};

struct SwPtr44TargetView {
	unsigned int header;
	unsigned char body[0x28];
};

int swPtr44GetPairCopy(void *self, void *out4, void *out40)
{
	struct SwPtr44View *view = (struct SwPtr44View *)self;

	if (out4 == 0 || out40 == 0)
		return 5;
	if (view->pointer == 0)
		return 4;
	memcpy(out4, &((struct SwPtr44TargetView *)view->pointer)->header, 4);
	memcpy(out40, ((struct SwPtr44TargetView *)view->pointer)->body, 0x28);
	return 0;
}

/* flush the remaining bytes of the current 16-byte AES block */
struct SwAesFlushSlotView {
	unsigned char gapC[0xc];
	unsigned char consumed;
};

struct SwAesFlushView {
	unsigned char gap5C[0x5c];
	unsigned char *slot;
	unsigned char gap60[0x1c];
	unsigned char *cursor;
	unsigned int count;
};

int swAesFlushCopy(void *self)
{
	struct SwAesFlushView *view = (struct SwAesFlushView *)self;
	struct SwAesFlushSlotView *slot =
		(struct SwAesFlushSlotView *)view->slot;
	unsigned int amount = 16 - view->count;

	memset(view->cursor, 0, amount);
	view->cursor += amount;
	view->count += amount;
	slot->consumed = (unsigned char)amount;
	return (int)amount;
}

/* flag/payload block at +0xb4 (present), +0xbc and three arrays */
struct SwFlagB0View {
	unsigned char gap[180];
	unsigned char present;
	unsigned char gapB5[7];
	unsigned char byte188;
	unsigned char first[8];
	unsigned char second[10];
	unsigned char third[10];
};

struct SwFlagB0SrcView {
	unsigned char gap[4];
	unsigned char value;
	unsigned char first[8];
	unsigned char second[10];
	unsigned char third[10];
};

int swClearB0FieldsCopy(void *self)
{
	struct SwFlagB0View *view = (struct SwFlagB0View *)self;

	view->byte188 = 0;
	memset(view->first, 0, 8);
	memset(view->second, 0, 10);
	memset(view->third, 0, 10);
	view->present = 0;
	return 0;
}

int swCopyIntoB0Copy(void *self, void *source)
{
	struct SwFlagB0View *view = (struct SwFlagB0View *)self;
	struct SwFlagB0SrcView *src = (struct SwFlagB0SrcView *)source;
	int result = view->present;

	if (result == 0) {
		view->byte188 = src->value;
		memcpy(view->first, src->first, 8);
		memcpy(view->second, src->second, 10);
		memcpy(view->third, src->third, 10);
		view->present = 1;
		return 1;
	}
	return result;
}

/* +0x44 pointer: byte followed by 8- and 10-byte arrays */
struct SwPtr44TripleView {
	unsigned char value;
	unsigned char first[8];
	unsigned char second[10];
};

int swPtr44GetTripleCopy1(void *self, unsigned char *outByte, void *out8,
			  void *out10)
{
	struct SwPtr44View *view = (struct SwPtr44View *)self;
	if (out8 == 0 || out10 == 0)
		return 5;
	if (view->pointer == 0)
		return 4;
	*outByte = ((struct SwPtr44TripleView *)view->pointer)->value;
	memcpy(out8, ((struct SwPtr44TripleView *)view->pointer)->first, 8);
	memcpy(out10, ((struct SwPtr44TripleView *)view->pointer)->second, 10);
	return 0;
}

int swPtr44GetTripleCopy2(void *self, unsigned char *outByte, void *out8,
			  void *out10)
{
	struct SwPtr44View *view = (struct SwPtr44View *)self;
	if (out8 == 0 || out10 == 0)
		return 5;
	if (view->pointer == 0)
		return 4;
	*outByte = ((struct SwPtr44TripleView *)view->pointer)->value;
	memcpy(out8, ((struct SwPtr44TripleView *)view->pointer)->first, 8);
	memcpy(out10, ((struct SwPtr44TripleView *)view->pointer)->second, 10);
	return 0;
}

/* copy the next block of AES input into the current 16-byte slot */
struct SwAesRingCopyView {
	unsigned char gap64[0x64];
	unsigned char *source;
	unsigned int remaining;
	unsigned char gap6C[0x10];
	unsigned char *cursor;
	unsigned int count;
};

unsigned int swAesRingCopyInCopy(void *self, unsigned int amount)
{
	struct SwAesRingCopyView *view = (struct SwAesRingCopyView *)self;
	unsigned int space = 16 - view->count;
	unsigned int n = amount;
	unsigned int result;

	if (space < amount)
		n = space;
	memcpy(view->cursor, view->source, n);
	view->source += n;
	view->remaining -= n;
	view->cursor += n;
	result = view->count + n;
	view->count = result;
	return result;
}

/* +0x44 pointer: three consecutive blocks of 8, 8 and 10 bytes */
struct SwPtr44Triple8View {
	unsigned char first[8];
	unsigned char second[8];
	unsigned char third[10];
};

int swPtr44GetTriple8Copy(void *self, void *out8a, void *out8b, void *out10)
{
	struct SwPtr44View *view = (struct SwPtr44View *)self;

	if (out8a == 0 || out8b == 0 || out10 == 0)
		return 5;
	if (view->pointer == 0)
		return 4;
	memcpy(out8a, ((struct SwPtr44Triple8View *)view->pointer)->first, 8);
	memcpy(out8b, ((struct SwPtr44Triple8View *)view->pointer)->second, 8);
	memcpy(out10, ((struct SwPtr44Triple8View *)view->pointer)->third, 10);
	return 0;
}

char *swStrStrCopy(const char *haystack, const char *needle)
{
	return strstr(haystack, needle);
}

void *swMallocArg3Copy(int unused1, int unused2, size_t size)
{
	(void)unused1;
	(void)unused2;
	return malloc(size);
}

struct SwPtrValueView {
	void *value;
};

void *swConditionalNoopCopy(void *self)
{
	struct SwPtrValueView *view = (struct SwPtrValueView *)self;

	if (view->value != 0)
		swNoopVoid0Copy2();
	return self;
}

/* byte getters at +0x24 and +0x25 */
struct SwByte24GetView {
	unsigned char gap[0x24];
	unsigned char value;
};

struct SwByte25GetView {
	unsigned char gap[0x25];
	unsigned char value;
};

unsigned char swByteGet24Copy(void *self)
{
	return ((struct SwByte24GetView *)self)->value;
}

unsigned char swByteGet25Copy(void *self)
{
	return ((struct SwByte25GetView *)self)->value;
}

/* flag setter at +0x110 */
struct SwByte110View {
	unsigned char gap[0x110];
	unsigned char value;
};

int swByteSet110Copy(void *self)
{
	((struct SwByte110View *)self)->value = 1;
	return 1;
}

/* per-TU free wrappers */
void swFreeSelfCopy(void *self, void *unused)
{
	(void)unused;
	free(self);
}

void swFreeIgnoredArgCopy(void *unused, void *self)
{
	(void)unused;
	free(self);
}


/* 64-bit packet type-mask predicates at +0x18 */
struct SwPacketTypeMaskView {
	unsigned char gap[0x18];
	unsigned long long value;
};

extern const unsigned long long g_swAkeStatusCommandMask;

int swPacketTypeStatusCommandCopy(void *self)
{
	unsigned char result = 0;

	if (((struct SwPacketTypeMaskView *)self)->value == g_swAkeStatusCommandMask)
		result = 1;
	else
		result = 0;
	return result;
}

extern const unsigned long long g_swAkeStatusResponseMask;

int swPacketTypeStatusResponseCopy(void *self)
{
	unsigned char result = 0;

	if (((struct SwPacketTypeMaskView *)self)->value == g_swAkeStatusResponseMask)
		result = 1;
	else
		result = 0;
	return result;
}

extern const unsigned long long g_swAkeRejectResponseMask;

int swPacketTypeRejectResponseCopy(void *self)
{
	unsigned char result = 0;

	if (((struct SwPacketTypeMaskView *)self)->value == g_swAkeRejectResponseMask)
		result = 1;
	else
		result = 0;
	return result;
}

extern const unsigned long long g_swAkeMoveTypeMask;

int swPacketTypeMoveCopy(void *self)
{
	unsigned char result = 0;

	if (((struct SwPacketTypeMaskView *)self)->value == g_swAkeMoveTypeMask)
		result = 1;
	else
		result = 0;
	return result;
}

extern const unsigned long long g_swAkeChallengeRspMask;
extern const unsigned long long g_swAkeResponseRspMask;
extern const unsigned long long g_swAkeExchangeKeyRspMask;
extern const unsigned long long g_swAkeSrmRspMask;
extern const unsigned long long g_swAkeContentKeyReqRspMask;
extern const unsigned long long g_swAkeRttReadyRspMask;
extern const unsigned long long g_swAkeRttSetupRspMask;
extern const unsigned long long g_swAkeRttTestRspMask;
extern const unsigned long long g_swAkeRttVerifyRspMask;
extern const unsigned long long g_swAkeRttVerifyReadyRspMask;
extern const unsigned long long g_swAkeCapabilityExchRspMask;
extern const unsigned long long g_swAkeBgSrmRspMask;
extern const unsigned long long g_swAkeCapabilityExchCmdMask;
extern const unsigned long long g_swAkeHighTypeMask;
extern const unsigned long long g_swAkeMoveInitRspMask;
extern const unsigned long long g_swAkeMoveFinalizeRspMask;
extern const unsigned long long g_swAkeMoveTypeMask;
extern const unsigned long long g_swAkeMoveCancelRspMask;
extern const unsigned long long g_swAkeMoveCancelCmdMask;
extern const unsigned long long g_swAkeMoveStatusMask;
extern const unsigned long long g_swAkeRejectResponseMask;

int swPacketTypeIsAkeMessageCopy(void *self)
{
	unsigned char result = 0;

	if (((struct SwPacketTypeMaskView *)self)->value == g_swAkeChallengeRspMask
	    || ((struct SwPacketTypeMaskView *)self)->value == g_swAkeResponseRspMask
	    || ((struct SwPacketTypeMaskView *)self)->value == g_swAkeExchangeKeyRspMask
	    || ((struct SwPacketTypeMaskView *)self)->value == g_swAkeSrmRspMask
	    || ((struct SwPacketTypeMaskView *)self)->value == g_swAkeContentKeyReqRspMask
	    || ((struct SwPacketTypeMaskView *)self)->value == g_swAkeRttReadyRspMask
	    || ((struct SwPacketTypeMaskView *)self)->value == g_swAkeRttSetupRspMask
	    || ((struct SwPacketTypeMaskView *)self)->value == g_swAkeRttTestRspMask
	    || ((struct SwPacketTypeMaskView *)self)->value == g_swAkeRttVerifyRspMask
	    || ((struct SwPacketTypeMaskView *)self)->value == g_swAkeRttVerifyReadyRspMask
	    || ((struct SwPacketTypeMaskView *)self)->value == g_swAkeCapabilityExchRspMask
	    || ((struct SwPacketTypeMaskView *)self)->value == g_swAkeBgSrmRspMask
	    || ((struct SwPacketTypeMaskView *)self)->value == g_swAkeRejectResponseMask
	    || ((struct SwPacketTypeMaskView *)self)->value == g_swAkeCapabilityExchCmdMask
	    || ((struct SwPacketTypeMaskView *)self)->value == g_swAkeHighTypeMask
	    || ((struct SwPacketTypeMaskView *)self)->value == g_swAkeMoveInitRspMask
	    || ((struct SwPacketTypeMaskView *)self)->value == g_swAkeMoveFinalizeRspMask
	    || ((struct SwPacketTypeMaskView *)self)->value == g_swAkeMoveTypeMask
	    || ((struct SwPacketTypeMaskView *)self)->value == g_swAkeMoveCancelRspMask
	    || ((struct SwPacketTypeMaskView *)self)->value == g_swAkeMoveCancelCmdMask
	    || ((struct SwPacketTypeMaskView *)self)->value == g_swAkeMoveStatusMask)
		result = 1;
	else
		result = 0;
	return result;
}

uint32_t *swAkeEmptyWordAddressCopy(void)
{
	static uint32_t emptyWord;

	return &emptyWord;
}

struct SwCallbackView {
	unsigned char gap38[0x38];
	int (*callback)(void *self, int value, int context);
	int context;
};

int swCallbackInvokeCopy(void *self, int value)
{
	struct SwCallbackView *view = (struct SwCallbackView *)self;

	return view->callback(self, value, view->context);
}

struct SwLockGuardView {
	unsigned char gap4[4];
	void *mutex;
	unsigned char gap8[8];
	unsigned char locked;
};

typedef void (*SwLockVtableUnlock)(void *);

int swLockGuardUnlockCopy(void *self)
{
	struct SwLockGuardView *view = (struct SwLockGuardView *)self;
	SwLockVtableUnlock unlock =
		((SwLockVtableUnlock *)(*(void ***)view->mutex))[10];

	unlock(view->mutex);
	view->locked = 0;
	return 0;
}

struct SwLockHolderView {
	unsigned char gap24[24];
	void *guard;
};

int swLockGuardReleaseCopy(void *self)
{
	struct SwLockHolderView *view = (struct SwLockHolderView *)self;

	if (view->guard == NULL)
		return 0;
	return swLockGuardUnlockCopy(view->guard);
}

int swLockGuardReleaseForwardCopy(void *self)
{
	return swLockGuardReleaseCopy(self);
}

struct SwSessionErrorView {
	unsigned char gap84[0x84];
	void *notifier;
	unsigned char gap88[0x18];
	unsigned char flag;
};

typedef int (*SwSessionNotifyFn)(void *self, int status);

int swSessionErrorNotifyCopy(void *self)
{
	struct SwSessionErrorView *view = (struct SwSessionErrorView *)self;
	SwSessionNotifyFn notify =
		((SwSessionNotifyFn *)(*(void ***)view->notifier))[10];

	view->flag = 0;
	return notify(view->notifier, 1501);
}

int swSessionErrorNotifyForwardCopy(void *self, int status)
{
	(void)status;
	return swSessionErrorNotifyCopy(self);
}

struct SwStateMachineView {
	void *vptr;
	unsigned char gap[0x84];
	unsigned int state;		/* +0x88 */
};

typedef int (*SwStateActionFn)(void *self);

int swState128CallCopy(void *self)
{
	struct SwStateMachineView *view = (struct SwStateMachineView *)self;
	SwStateActionFn action =
		((SwStateActionFn *)(*(void ***)self))[11];

	if (view->state == 128)
		return action(self);
	return (int)view->state;
}

int swState800000CallCopy(void *self)
{
	struct SwStateMachineView *view = (struct SwStateMachineView *)self;
	SwStateActionFn action =
		((SwStateActionFn *)(*(void ***)self))[11];

	if (view->state == 0x800000)
		return action(self);
	return (int)view->state;
}

struct SwSdiDeviceIoView {
	unsigned char gap4[4];
	void *device;
};

typedef int (*SwSdiSlot2Fn)(void *self, int value);
typedef int (*SwSdiSlot8Fn)(void *self, void *arg, int flags, int timeout);

int swSdiDeviceStartCopy(void *self, int value)
{
	SwSdiSlot2Fn fn = ((SwSdiSlot2Fn *)(*(void ***)self))[2];

	return fn(self, value) == 0;
}

int swSdiDeviceConfigureCopy(void *self, void *arg, int flags)
{
	struct SwSdiDeviceIoView *view = (struct SwSdiDeviceIoView *)self;
	SwSdiSlot8Fn fn;

	if (arg == NULL)
		return 5;
	fn = ((SwSdiSlot8Fn *)(*(void ***)view->device))[8];
	return fn(view->device, arg, flags, 1000);
}

/* session/thread state helpers used by the sink AKE thread's per-TU copies */
struct SwSessionStateView {
	unsigned char gap10[0x10];
	int notifyTarget;		/* +0x10 */
	unsigned char abortRequested;	/* +0x14 */
	unsigned char gap15[3];
	unsigned int phase18;		/* +0x18 */
	unsigned char gap1c[8];
	unsigned int phase24;		/* +0x24 */
	unsigned char gap28[0x70];
	void *tracker;			/* +0x98 */
	unsigned char gap9c[4];
	void *lock;			/* +0xa0 */
};

int swByteClearCopy01(void *self);
int swTrackerSetPhaseCopy(void *self, unsigned int phase);
int swTrackerMaskPredCopy02(void *self);
int swTrackerMaskPredCopy03(void *self);
int swReturnLocalZeroCopy3(void *arg);
int swLockGuardReleaseCopy(void *self);
int swSessionErrorNotifyForwardCopy(void *self, int status);

int swSessionLockReleaseCopy(void *self)
{
	struct SwSessionStateView *view = (struct SwSessionStateView *)self;
	int result = (int)(uintptr_t)view->lock;

	if (result != 0)
		return swLockGuardReleaseCopy(view->lock);
	return result;
}

int swSessionStateClearCopy(void *self)
{
	struct SwSessionStateView *view = (struct SwSessionStateView *)self;
	int result;

	swByteClearCopy01((void *)(uintptr_t)view->notifyTarget);
	result = (int)(uintptr_t)view->lock;
	if (result != 0)
		return swLockGuardReleaseCopy(view->lock);
	return result;
}

int swSessionStateClearForwardCopy(void *self)
{
	return swSessionStateClearCopy(self);
}

int swSessionClearAndNotifyCopy(void *self, int status)
{
	struct SwSessionStateView *view = (struct SwSessionStateView *)self;

	swSessionStateClearCopy(self);
	return swSessionErrorNotifyForwardCopy((void *)(uintptr_t)view->notifyTarget,
					       status);
}

int swSessionFlagReleaseCopy(void *self)
{
	struct SwSessionStateView *view = (struct SwSessionStateView *)self;

	view->abortRequested = 1;
	return swSessionLockReleaseCopy(self);
}

int swSessionPhaseReleaseCopy(void *self, int status)
{
	struct SwSessionStateView *view = (struct SwSessionStateView *)self;
	int result = (int)(uintptr_t)view->tracker;

	if (result != 0) {
		result = (int)view->phase24;
		if (result != 0) {
			swTrackerSetPhaseCopy(view->tracker, view->phase24);
			return swSessionClearAndNotifyCopy(self, status);
		}
	}
	return result;
}

int swSessionPhaseBeginCopy(void *self)
{
	struct SwSessionStateView *view = (struct SwSessionStateView *)self;
	int result;

	if (view->tracker == NULL || view->phase18 == 0)
		return 1;
	result = 0;
	if (view->abortRequested != 0)
		return 1501;
	swTrackerSetPhaseCopy(view->tracker, view->phase18);
	swSessionFlagReleaseCopy(self);
	return result;
}

int swSessionPhaseBeginOrReleaseCopy(void *self, int status)
{
	int result = swSessionPhaseBeginCopy(self);

	if (result != 0)
		return swSessionPhaseReleaseCopy(self, status);
	return result;
}

/* the phase tracker and its owning session live at +0x0C and +0x1C */
struct SwSessionPhaseView {
	unsigned char gap0c[0x0C];
	void *tracker;			/* +0x0C */
	unsigned char gap10[0x0C];
	void *owner;			/* +0x1C */
};

int swSessionMaskPhaseCopy(void *self, int status)
{
	struct SwSessionPhaseView *view = (struct SwSessionPhaseView *)self;
	int result;

	result = swTrackerMaskPredCopy02(view->tracker);
	if (result == 0) {
		result = swTrackerMaskPredCopy03(view->tracker);
		if (result == 0)
			return swSessionPhaseReleaseCopy(view->owner, status);
	}
	return result;
}

int swSessionForwardPhaseCopy(void *self, int status)
{
	struct SwSessionPhaseView *view = (struct SwSessionPhaseView *)self;

	return swSessionPhaseBeginOrReleaseCopy(view->owner, status);
}

int swSessionAdvanceStateCopy(void *self)
{
	int result = swReturnLocalZeroCopy3(self);

	((void (*)(void *))(*(void ***)self)[8])(self);
	return result;
}

int swSessionReleaseObjectCopy(void *self, void **slot)
{
	(void)self;
	if (slot == NULL)
		return 0;
	if (*slot == NULL)
		return 0;
	if (*slot != NULL)
		((void (*)(void *))(*(void ***)*slot)[1])(*slot);
	*slot = NULL;
	return 0;
}

int swSessionIsIdleCopy(void *self)
{
	return ((int (*)(void *))(*(void ***)self)[4])(self) == 0;
}

extern const unsigned char g_swDeviceIdXorKey;

unsigned int swDeviceIdXorCopy(const unsigned char *src, unsigned char *dst)
{
	unsigned int i;

	for (i = 0; i < 5; ++i)
		dst[i] = src[i] ^ g_swDeviceIdXorKey;
	return i;
}

int swSessionSendPacketForwardCopy(void *self, void *pkt);

/* verify the packet through slot 3, then hand it to the session owner */
int swSessionCheckAndSendCopy(void *unused, void *packet, void *owner)
{
	int err = ((int (*)(void *))(*(void ***)packet)[3])(packet);

	(void)unused;
	if (err == 0)
		return swSessionSendPacketForwardCopy(owner, packet);
	return err;
}

int swSessionCheckAndSendAltCopy(void *unused, void *packet, void *owner)
{
	int err = ((int (*)(void *))(*(void ***)packet)[3])(packet);

	(void)unused;
	if (err == 0)
		return swSessionSendPacketForwardCopy(owner, packet);
	return err;
}
