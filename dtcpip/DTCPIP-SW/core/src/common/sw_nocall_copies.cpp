/*
 * Per-TU out-of-line copies of small inline helpers: byte-flag
 * setters, linked-list cursor operations, and small field updates.
 */

#include <stdint.h>
#include <string.h>
#include <stdlib.h>

#include "../ake/sw_ake_packet.h"
#include "../dep/sw_dep_internal.h"
#include "../engine/sw_engine.h"

extern "C" {

void *swIdentityCopy(void *self);
unsigned char swByteAt10Copy1(void *arg);
void swNoopVoid0Copy2(void);
int swReturnZero0Copy1(void);

/* the CKC worker's busy latch and the timeout thread's flag slots */
#define SW_TIMEOUT_FLAG_CLEAR(n, index)					\
	int swByteClearCopy##n(void *self)				\
	{								\
		((SwTimeoutThread *)self)->m_timeoutFlags[index] = 0;	\
		return 0;						\
	}

#define SW_TIMEOUT_EXTRA_CLEAR(n, index)				\
	int swByteClearCopy##n(void *self)				\
	{								\
		((SwTimeoutThread *)self)->m_timeoutExtra[index].flag = 0;	\
		return 0;						\
	}

int swByteClearCopy01(void *self)
{
	((SwSinkCkcThread *)self)->m_busy = 0;
	return 0;
}

SW_TIMEOUT_FLAG_CLEAR(02, 0)
SW_TIMEOUT_FLAG_CLEAR(03, 1)
SW_TIMEOUT_FLAG_CLEAR(04, 2)
SW_TIMEOUT_FLAG_CLEAR(05, 3)
SW_TIMEOUT_FLAG_CLEAR(06, 4)
SW_TIMEOUT_FLAG_CLEAR(07, 5)
SW_TIMEOUT_FLAG_CLEAR(08, 6)
SW_TIMEOUT_FLAG_CLEAR(09, 7)
SW_TIMEOUT_FLAG_CLEAR(10, 8)
SW_TIMEOUT_EXTRA_CLEAR(11, 0)
SW_TIMEOUT_EXTRA_CLEAR(12, 1)
SW_TIMEOUT_EXTRA_CLEAR(13, 2)

int swByteSetCopy01(void *self)
{
	((SwSinkCkcThread *)self)->m_busy = 1;
	return 1;
}

/* +0x88: move a "1" state to the "0x20" state */
int swWord88AdvanceCopy(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	int result = (int)timeout->m_value;

	if (result == 1) {
		timeout->m_value = 0x20;
		return 0x20;
	}
	return result;
}

/* +0x88: 0x10000 -> 0x20000, disabling the first timeout slot */
int swWord88Advance10000Copy(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	int result = (int)timeout->m_value;

	if (result == 0x10000) {
		swByteClearCopy02(self);
		timeout->m_value = 0x20000;
		return 0x20000;
	}
	return result;
}

/* +0x88: 0x20000 -> 2, disabling the second timeout slot */
int swWord88Advance20000Copy(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	int result = (int)timeout->m_value;

	if (result == 0x20000) {
		swByteClearCopy03(self);
		timeout->m_value = 2;
		return 2;
	}
	return result;
}

/* +0x48 pointer: 8, 8, 10 bytes plus the byte at +26 */
struct SwPtr48Triple {
	unsigned char first[8];
	unsigned char second[8];
	unsigned char third[10];
	unsigned char flag;
};

int swPtr48GetTriple10ByteCopy(void *self, void *out8a, void *out8b,
			       void *out10, unsigned char *outFlag)
{
	SwAkeMoveTriplePacket *pkt = (SwAkeMoveTriplePacket *)self;
	struct SwPtr48Triple *target;

	if (out8a == 0 || out8b == 0 || out10 == 0 || outFlag == 0)
		return 5;
	if (pkt->m_body == 0)
		return 4;
	target = (struct SwPtr48Triple *)pkt->m_body;
	memcpy(out8a, target->first, 8);
	memcpy(out8b, target->second, 8);
	memcpy(out10, target->third, 10);
	*outFlag = target->flag;
	return 0;
}

/* +0x18: store an argument byte and return it */
int swByte18StoreCopy(void *self, unsigned char value)
{
	unsigned char local = value;

	((SwAkeSessionEntry *)self)->label = local;
	return local;
}

/* +0x1c: take a pointer field and clear it */
void *swWord1CTakeCopy(void *self)
{
	SwAkeSessionEntry *entry = (SwAkeSessionEntry *)self;
	void *result = (void *)entry->session;

	entry->session = NULL;
	return result;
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

/* self-link the node's forward/back cursors */
int swLinkSelfCopy(void *reserved, void *node)
{
	SwListNode *link = (SwListNode *)node;

	(void)reserved;
	link->next = link;
	link->prev = link;
	return (int)(uintptr_t)node;
}

/* swap the node's forward/back cursors */
void *swLinkSwapCopy(int reserved, void *node)
{
	SwListNode *link = (SwListNode *)node;
	SwListNode *saved = link->next;

	(void)reserved;
	link->next = link->prev;
	link->prev = saved;
	return saved;
}

/* swap the forward cursor of two nodes */
void *swLinkSwapTwoCopy(void *first, void *second)
{
	SwListNode *firstNode = (SwListNode *)first;
	SwListNode *secondNode = (SwListNode *)second;
	SwListNode *saved = firstNode->next;

	firstNode->next = secondNode->next;
	secondNode->next = saved;
	return saved;
}

/* unlink an intrusive link from a doubly-linked list */
SwListNode *swListNodeUnlinkCopy(void *node)
{
	SwListLink *entry = (SwListLink *)node;
	SwListLink *next = entry->next;
	SwListLink *prev = entry->prev;

	prev->next = next;
	next->prev = prev;
	return (SwListNode *)prev;
}

#define SW_CURSOR_EQUAL_COPY(n)						\
	int swCursorEqualCopy##n(void *self, void *other)		\
	{								\
		return ((SwListIterator *)self)->m_node ==		\
		       ((SwListIterator *)other)->m_node;		\
	}

SW_CURSOR_EQUAL_COPY(1)
SW_CURSOR_EQUAL_COPY(2)
SW_CURSOR_EQUAL_COPY(3)

#define SW_CURSOR_NOT_EQUAL_COPY(n)					\
	int swCursorNotEqualCopy##n(void *self, void *other)		\
	{								\
		return ((SwListIterator *)self)->m_node !=		\
		       ((SwListIterator *)other)->m_node;		\
	}

SW_CURSOR_NOT_EQUAL_COPY(1)
SW_CURSOR_NOT_EQUAL_COPY(2)
SW_CURSOR_NOT_EQUAL_COPY(3)

#define SW_CURSOR_ASSIGN_COPY(n)					\
	void *swCursorAssignCopy##n(void *self, void *other)		\
	{								\
		((SwListIterator *)self)->m_node =			\
			((SwListIterator *)other)->m_node;		\
		return self;						\
	}

SW_CURSOR_ASSIGN_COPY(1)
SW_CURSOR_ASSIGN_COPY(2)

/* advance the iterator to the next node */
#define SW_CURSOR_PREV_COPY(n)						\
	void *swCursorPrevCopy##n(void *self)				\
	{								\
		SwListIterator *it = (SwListIterator *)self;		\
									\
		it->m_node = it->m_node->next;				\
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

int swWord30StoreCopy(void *self)
{
	((SwDepAesEndReq *)self)->markFirst = 1;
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

void *swNodeTail0CCopy(void *self)
{
	SwListNode *node = ((SwListIterator *)self)->m_node;

	return &node->value;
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

unsigned char swByteGetB1Copy(void *self)
{
	return ((SwSinkAuthThread *)self)->m_isMoveAuth;
}

unsigned char swByteGet05Copy2(void *self)
{
	return ((SwAkeProcedureInfo *)self)->m_exchKeyType;
}

unsigned char swByteGet06Copy(void *self)
{
	return ((SwAkeProcedureInfo *)self)->m_akeLabel;
}

unsigned char swByteGet18Copy1(void *self)
{
	return ((SwAkeSessionEntry *)self)->label;
}

unsigned char swByteGet18Copy2(void *self)
{
	return ((SwAkeSessionEntry *)self)->label;
}

unsigned int swWordGet34Copy(void *self)
{
	SwAkeSessionBase *session = (SwAkeSessionBase *)self;

	return (unsigned int)(uintptr_t)session->m_cmdTimer;
}

unsigned int swWordGet60Copy(void *self)
{
	SwAkeSessionBase *session = (SwAkeSessionBase *)self;

	return (unsigned int)(uintptr_t)session->m_responsePacket;
}

unsigned int swWordGet0CCopy(void *self)
{
	SwAkeSessionBase *session = (SwAkeSessionBase *)self;

	return session->m_moveSessionId;
}

unsigned int swWordGet10Copy(void *self)
{
	return (unsigned int)((SwDepAesAddReq *)self)->isHdrActive;
}

unsigned int swWordDerefCopy(void *self)
{
	return *(unsigned int *)self;
}

int swWord30CCheckCopy(void *self)
{
	SwDepAesReqRing *ring = (SwDepAesReqRing *)self;

	if (ring->count != 0)
		return (int)(uintptr_t)ring->head;
	return 0;
}

int swWord30CEq10Copy(void *self)
{
	SwDepAesReqRing *ring = (SwDepAesReqRing *)self;

	if (ring->count == 0x10)
		return 0;
	return (int)(uintptr_t)ring->tail;
}

/* +0x1c pointer or 100 */
int swWord1CTake2Copy(void *self, void **out)
{
	SwAkeSessionEntry *entry = (SwAkeSessionEntry *)self;
	int result = 0;

	if (entry->session == NULL)
		return 100;
	*out = (void *)entry->session;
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

int swPtr3CEmitCopy1(void *self, unsigned char *out)
{
	SwAkeRttSetupPacket *pkt = (SwAkeRttSetupPacket *)self;

	if (pkt->m_body == 0)
		return 4;
	*out = pkt->m_body[0];
	return 0;
}

int swPtr3CEmitCopy2(void *self, unsigned char *out)
{
	SwAkeRttSetupPacket *pkt = (SwAkeRttSetupPacket *)self;

	if (pkt->m_body == 0)
		return 4;
	*out = pkt->m_body[0];
	return 0;
}

int swPtr40EmitCopy(void *self, unsigned char *out)
{
	SwAkeRttVerifyReadyRspPacket *pkt =
		(SwAkeRttVerifyReadyRspPacket *)self;

	if (pkt->m_body == 0)
		return 4;
	*out = pkt->m_body[0];
	return 0;
}

int swDual40GetCopy(void *self, unsigned int *first, unsigned int *second)
{
	SwAkeSrmPacket *pkt = (SwAkeSrmPacket *)self;

	if (first == 0)
		return 5;
	if (pkt->m_body == 0)
		return 4;
	*first = (unsigned int)(uintptr_t)pkt->m_body;
	*second = pkt->m_bodyLength;
	return 0;
}

int swDual44GetCopy(void *self, unsigned int *first, unsigned int *second)
{
	SwAkeGroup05Packet *pkt = (SwAkeGroup05Packet *)self;

	if (first == 0)
		return 5;
	if (pkt->m_body == 0)
		return 4;
	*first = (unsigned int)(uintptr_t)pkt->m_body;
	*second = pkt->m_bodyLength;
	return 0;
}

int swDual3CGetCopy(void *self, unsigned int *first, unsigned int *second)
{
	SwAkeByteValuePacket *pkt = (SwAkeByteValuePacket *)self;

	if (first == 0)
		return 5;
	*first = (unsigned int)(uintptr_t)pkt->m_body;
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

/* body pointer + serialized body length per packet type */
#define SW_WORD_GET_BODY_COPY(n, type, constant)			\
	int swWordGetConstCopy##n(void *self, unsigned int *out,	\
				  unsigned int *out2)			\
	{								\
		type *pkt = (type *)self;				\
									\
		if (out == 0)						\
			return 5;					\
		if (pkt->m_body == 0)					\
			return 4;					\
		*out = (unsigned int)(uintptr_t)pkt->m_body;		\
		*out2 = constant;					\
		return 0;						\
	}

SW_WORD_GET_BODY_COPY(01, SwAkeTriple26Packet, 26)
SW_WORD_GET_BODY_COPY(02, SwAkeTriple26Packet, 26)
SW_WORD_GET_BODY_COPY(03, SwAkeMoveTriplePacket, 27)
SW_WORD_GET_BODY_COPY(04, SwAkeMoveTriplePacket, 27)
SW_WORD_GET_BODY_COPY(05, SwAkeBytePairPacket, 19)
SW_WORD_GET_BODY_COPY(06, SwAkeBytePairPacket, 19)
SW_WORD_GET_BODY_COPY(07, SwAkeRttSetupPacket, 2)
SW_WORD_GET_BODY_COPY(08, SwAkeRttSetupPacket, 2)
SW_WORD_GET_BODY_COPY(09, SwAkeRttTestPacket, 10)
SW_WORD_GET_BODY_COPY(10, SwAkeRttTestPacket, 10)
SW_WORD_GET_BODY_COPY(11, SwAkeByte12Packet, 14)
SW_WORD_GET_BODY_COPY(12, SwAkeByte12Packet, 14)

/* move the iterator back to the previous node */
void *swCursorValueAdvanceCopy1(void *self)
{
	SwListIterator *cursor = (SwListIterator *)self;

	cursor->m_node = cursor->m_node->prev;
	return self;
}

void *swCursorValueAdvanceCopy2(void *self)
{
	SwListIterator *cursor = (SwListIterator *)self;

	cursor->m_node = cursor->m_node->prev;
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
int swClearDcDdCopy(void *self)
{
	SwSinkAuthThread *thread = (SwSinkAuthThread *)self;

	thread->m_moveCompleteLabel = 0;
	thread->m_hasMoveCompleteLabel = 0;
	return 0;
}

/* arm the +0x428 word and clear the +0x418 byte */
/* +0x88 state machine transitions */
void swStateToOneCopy(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;

	if (timeout->m_value == 1 || timeout->m_value == 0x20)
		timeout->m_value = 1;
}

void swStateTo80Copy(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;

	if (timeout->m_value == 1 || timeout->m_value == 0x80)
		timeout->m_value = 0x80;
}

int swCompare988CCopy(void *self)
{
	SwDepAesAddReq *add = (SwDepAesAddReq *)self;
	int result = 0;

	if (add->chunkLen >= add->maxLen)
		result = 1;
	return result;
}

int swTestBit25Copy(void *self)
{
	const SwAkePacket *pkt = (const SwAkePacket *)self;
	unsigned char result = 0;

	if (pkt->rawExchangeKey() & 1)
		result = 1;
	else
		result = 0;
	return result;
}

/* +0xdc gate that latches a byte at +0xdd */
void swByteDcLatchCopy(void *self, unsigned char value)
{
	unsigned char local = value;
	SwSinkAuthThread *thread = (SwSinkAuthThread *)self;

	if (thread->m_hasMoveCompleteLabel == 0) {
		thread->m_moveCompleteLabel = local;
		thread->m_hasMoveCompleteLabel = 1;
	}
}

int swPtr4CBitCopy(void *self, unsigned char *out)
{
	SwAkeMoveInitPacket *pkt = (SwAkeMoveInitPacket *)self;
	int result = 0;

	if (pkt->m_body == 0)
		return 4;
	*out = pkt->m_body[0x2E] & 1;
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

/* the list item's flag gate and payload byte */
int swByteGateCompareCopy(void *self, unsigned char *other)
{
	SwObjectList *item = (SwObjectList *)self;
	unsigned char result = 0;

	if (item->m_flagA != 0) {
		if (*other == item->m_flagB)
			result = 1;
		else
			result = 0;
	} else {
		result = 0;
	}
	return result;
}

/* the list item's flag gate and payload word */
int swWordGateCompareCopy(void *self, unsigned int *other)
{
	SwObjectList *item = (SwObjectList *)self;
	unsigned char result = 0;

	if (item->m_flagA != 0) {
		if (*other == (unsigned int)item->m_word)
			result = 1;
		else
			result = 0;
	} else {
		result = 0;
	}
	return result;
}

void swInit30Copy(void *self)
{
	SwDepAesEndReq *end = (SwDepAesEndReq *)self;

	end->srcMsg = NULL;
	end->srcLen = 0;
	end->dstMsg = NULL;
	end->dst = NULL;
	end->dstLen = 0;
	end->totalOut = 0;
	end->req = NULL;
	end->reqDst = NULL;
	end->reqLen = 0;
	end->reqPadding = 0;
	end->toTmpDst = 0;
	end->markFirst = 1;
}

void swTransferAccountCopy(void *self, unsigned int amount)
{
	SwDepAesAddReq *add = (SwDepAesAddReq *)self;
	SwDepAesReq *req = add->curReq;

	req->src = add->src;
	req->dst = add->dst;
	req->len = amount;
	add->chunkLen += amount;
	add->src += amount;
	add->srcLen -= amount;
	add->dst += amount;
	add->dstLen -= amount;
}

void swRingHeadRetreatCopy(void *self)
{
	SwDepAesReqRing *ring = (SwDepAesReqRing *)self;

	ring->count -= 1;
	ring->head += 1;
	if (ring->head == ring->end)
		ring->head = ring->items;
}

void swRingTailAdvanceCopy(void *self)
{
	SwDepAesReqRing *ring = (SwDepAesReqRing *)self;

	ring->count += 1;
	ring->tail += 1;
	if (ring->tail == ring->end)
		ring->tail = ring->items;
}

SW_WORD_GET_BODY_COPY(13, SwAkeByteValuePacket, 1)
SW_WORD_GET_BODY_COPY(14, SwAkeMoveExtensionRspPacket, 4)
SW_WORD_GET_BODY_COPY(15, SwAkeRttReadyRspPacket, 0xc)
SW_WORD_GET_BODY_COPY(16, SwAkeFlags44Packet, 0x2c)
SW_WORD_GET_BODY_COPY(17, SwAkeByteValuePacket, 1)
SW_WORD_GET_BODY_COPY(18, SwAkeResponsePacket, 0x53)
SW_WORD_GET_BODY_COPY(19, SwAkeMoveInitPacket, 0x5c)
SW_WORD_GET_BODY_COPY(20, SwAkeByteCommandPacket, 1)
SW_WORD_GET_BODY_COPY(21, SwAkeRttVerifyReadyRspPacket, 0xa)

/* wrappers over the already-reproduced helpers */
int swWord0CIsZeroCopy(void *self)
{
	return swWordGet0CCopy(self) == 0;
}

int swByte18GateCopy(void *self)
{
	SwAkeProtocolBase *unit = (SwAkeProtocolBase *)self;
	unsigned char result = 0;

	if (unit->m_reader != NULL)
		return swByteAt10Copy1(unit->m_reader);
	return result;
}

unsigned char g_swAkeStatusGateRelaxed;

int swAkeStatusGateFifteenCopy(void *self)
{
	const SwAkePacket *pkt = (const SwAkePacket *)self;

	return (pkt->rawExchKeyType() == 0 && pkt->rawSubfnParam() == 0x0F) ||
	       g_swAkeStatusGateRelaxed == 0;
}

int swAkeStatusGateZeroCopy(void *self)
{
	const SwAkePacket *pkt = (const SwAkePacket *)self;

	return (pkt->rawExchKeyType() == 0 && pkt->rawSubfnParam() == 0) ||
	       g_swAkeStatusGateRelaxed == 0;
}

extern int _ZNK11SwAkePacket18isVersionSupportedEv(void *self);

/* status gate at 0x810408AE: the three status bytes clear */
int swAkeStatusBytesZeroCopy(void *self, unsigned char *ok, unsigned int *status)
{
	const SwAkePacket *pkt = (const SwAkePacket *)self;
	int allZero;

	*ok = 0;
	*status = 0;
	if (pkt->akeHeader() == NULL)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateZeroCopy(self) == 0)
		return 0;
	allZero = pkt->rawSubfunction() == 0;
	if (pkt->rawAkeLabel() != 0)
		allZero = 0;
	if (pkt->rawExchangeKey() != 0)
		allZero = 0;
	*ok = (allZero || g_swAkeStatusGateRelaxed == 0) ? 1 : 0;
	return 0;
}

int swAkeStatusGateFifteenAllCopy(void *self, unsigned char *ok,
				  unsigned int *status)
{
	const SwAkePacket *pkt = (const SwAkePacket *)self;
	int fifteen;

	*ok = 0;
	*status = 0;
	if (pkt->akeHeader() == NULL)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	fifteen = pkt->rawExchKeyType() == 0x0F;
	if (pkt->rawExchangeKey() != 0xFF)
		fifteen = 0;
	if (pkt->rawAkeInfoFlag() != 0xFF)
		fifteen = 0;
	*ok = (fifteen || g_swAkeStatusGateRelaxed == 0) ? 1 : 0;
	return 0;
}

int swAkeStatusAllZeroCopy(void *self, unsigned char *ok, unsigned int *status)
{
	const SwAkePacket *pkt = (const SwAkePacket *)self;
	int allZero;

	*ok = 0;
	*status = 0;
	if (pkt->akeHeader() == NULL)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateZeroCopy(self) == 0)
		return 0;
	allZero = pkt->rawSubfunction() == 0;
	if (pkt->rawAkeLabel() != 0)
		allZero = 0;
	if (pkt->rawExchangeKey() != 0)
		allZero = 0;
	if (pkt->rawAkeInfoFlag() != 0)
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

unsigned char swByteGet9DCopy(void *self)
{
	return ((SwSinkCkcThread *)self)->m_busy;
}

unsigned int swWordGetD4Copy(void *self)
{
	SwAkeSessionBase *session = (SwAkeSessionBase *)self;

	return (unsigned int)(uintptr_t)session->m_rttSetupPacket;
}

void swInitAesReqCopy(void *dst, void *src)
{
	SwDepAesAddReq *add = (SwDepAesAddReq *)dst;
	const unsigned char *cfg = (const unsigned char *)src;

	add->cci = cfg[8];
	add->isEos = 0;
	add->isEosMsg = 0;
	add->isHdrActive = 0;
	add->hdrSrc = NULL;
	add->hdrSrcLen = 0;
	add->curReq = NULL;
	add->srcMsg = NULL;
	add->src = NULL;
	add->srcLen = 0;
	add->dstMsg = NULL;
	add->dst = NULL;
	add->dstLen = 0;
	add->nextDstMsg = NULL;
	add->tmpSrc = NULL;
	add->tmpSrcLen = 0;
	add->tmpDst = NULL;
	add->tmpDstLen = 0;
	add->maxLen = 0;
	add->srcLimit = 0;
	add->dstLimit = 0;
	add->chunkLen = 0;
}

void swAesRingFill70Copy(void *self)
{
	SwDepAesAddReq *add = (SwDepAesAddReq *)self;
	SwDepAesReq *slot = add->curReq;
	unsigned int count = 0x10;
	unsigned int n;

	slot->src = slot->tmpSrcBuf;
	slot->dst = add->dst;
	slot->len = count;
	if (slot->padding != 0) {
		n = count - slot->padding;
	} else {
		n = count;
		if (add->chunkLen + n > add->maxLen)
			n = add->maxLen - add->chunkLen;
		slot->padding = (unsigned char)(count - n);
	}
	add->chunkLen += n;
	add->dst += n;
	add->dstLen -= n;
	add->tmpSrcLen = 0;
}

void swAesRingFillSlotCopy(void *self)
{
	SwDepAesAddReq *add = (SwDepAesAddReq *)self;
	SwDepAesReq *slot = add->curReq;
	unsigned int count = 0x10;
	unsigned int n;

	slot->src = slot->tmpSrcBuf;
	slot->dst = slot->tmpDstBuf;
	slot->len = count;
	if (slot->padding != 0) {
		n = count - slot->padding;
	} else {
		n = count;
		if (add->chunkLen + n > add->maxLen) {
			n = add->maxLen - add->chunkLen;
			slot->padding = (unsigned char)(count - n);
		}
	}
	add->chunkLen += n;
	add->tmpSrcLen = 0;
	add->tmpDstLen = n;
}

void swAesRingAdvance64Copy(void *self)
{
	SwDepAesAddReq *add = (SwDepAesAddReq *)self;
	SwDepAesReq *slot = add->curReq;
	unsigned int count = 0x10;
	unsigned int n = count;

	slot->src = add->src;
	slot->dst = slot->tmpDstBuf;
	slot->len = count;
	add->src += count;
	add->srcLen -= count;
	if (add->chunkLen + n > add->maxLen) {
		n = add->maxLen - add->chunkLen;
		slot->padding = (unsigned char)(count - n);
	}
	add->chunkLen += n;
	add->tmpDstLen = n;
}

int swByte160GateCopy(void *self)
{
	SwAkeProtocolHost *host = (SwAkeProtocolHost *)self;
	unsigned char result = 0;

	if (host->m_unit != NULL)
		return swByte18GateCopy(host->m_unit);
	return result;
}

int swStoreInlinePayloadCopy(void *self, const void *source, unsigned int length)
{
	SwDepAesAddReq *add = (SwDepAesAddReq *)self;

	memcpy(add->hdrBuf, source, length);
	add->hdrSrc = add->hdrBuf;
	add->hdrSrcLen = length;
	add->isHdrActive = 1;
	return 1;
}

int swPtr4CGet5Copy(void *self, void *out)
{
	SwAkeMoveInitPacket *pkt = (SwAkeMoveInitPacket *)self;

	if (out == 0)
		return 5;
	if (pkt->m_body == 0)
		return 4;
	memcpy(out, pkt->m_body + 0x2F, 5);
	return 0;
}

int swPtr44GetPairCopy(void *self, void *out4, void *out40)
{
	SwAkeRejectRspPacket *pkt = (SwAkeRejectRspPacket *)self;

	if (out4 == 0 || out40 == 0)
		return 5;
	if (pkt->m_body == 0)
		return 4;
	memcpy(out4, pkt->m_body, 4);
	memcpy(out40, pkt->m_body + 4, 0x28);
	return 0;
}

/* flush the remaining bytes of the current 16-byte AES block */
int swAesFlushCopy(void *self)
{
	SwDepAesAddReq *add = (SwDepAesAddReq *)self;
	SwDepAesReq *slot = add->curReq;
	unsigned int amount = 16 - add->tmpSrcLen;

	memset(add->tmpSrc, 0, amount);
	add->tmpSrc += amount;
	add->tmpSrcLen += amount;
	slot->padding = (unsigned char)amount;
	return (int)amount;
}

int swClearB0FieldsCopy(void *self)
{
	SwSinkAuthThread *thread = (SwSinkAuthThread *)self;

	thread->m_moveMsg.label = 0;
	memset(thread->m_moveMsg.key, 0, 8);
	memset(thread->m_moveMsg.first, 0, 10);
	memset(thread->m_moveMsg.second, 0, 10);
	thread->m_hasMoveMsg = 0;
	return 0;
}

int swCopyIntoB0Copy(void *self, void *source)
{
	SwSinkAuthThread *thread = (SwSinkAuthThread *)self;
	const struct SwMwMoveMessage *src =
		(const struct SwMwMoveMessage *)source;
	int result = thread->m_hasMoveMsg;

	if (result == 0) {
		thread->m_moveMsg.label = src->label;
		memcpy(thread->m_moveMsg.key, src->key, 8);
		memcpy(thread->m_moveMsg.first, src->first, 10);
		memcpy(thread->m_moveMsg.second, src->second, 10);
		thread->m_hasMoveMsg = 1;
		return 1;
	}
	return result;
}

int swPtr44GetTripleCopy1(void *self, unsigned char *outByte, void *out8,
			  void *out10)
{
	SwAkeRejectRspPacket *pkt = (SwAkeRejectRspPacket *)self;

	if (out8 == 0 || out10 == 0)
		return 5;
	if (pkt->m_body == 0)
		return 4;
	*outByte = pkt->m_body[0];
	memcpy(out8, pkt->m_body + 1, 8);
	memcpy(out10, pkt->m_body + 9, 10);
	return 0;
}

int swPtr44GetTripleCopy2(void *self, unsigned char *outByte, void *out8,
			  void *out10)
{
	SwAkeRejectRspPacket *pkt = (SwAkeRejectRspPacket *)self;

	if (out8 == 0 || out10 == 0)
		return 5;
	if (pkt->m_body == 0)
		return 4;
	*outByte = pkt->m_body[0];
	memcpy(out8, pkt->m_body + 1, 8);
	memcpy(out10, pkt->m_body + 9, 10);
	return 0;
}

/* copy the next block of AES input into the current 16-byte slot */
unsigned int swAesRingCopyInCopy(void *self, unsigned int amount)
{
	SwDepAesAddReq *add = (SwDepAesAddReq *)self;
	unsigned int space = 16 - add->tmpSrcLen;
	unsigned int n = amount;
	unsigned int result;

	if (space < amount)
		n = space;
	memcpy(add->tmpSrc, add->src, n);
	add->src += n;
	add->srcLen -= n;
	add->tmpSrc += n;
	result = add->tmpSrcLen + n;
	add->tmpSrcLen = result;
	return result;
}

int swPtr44GetTriple8Copy(void *self, void *out8a, void *out8b, void *out10)
{
	SwAkeRejectRspPacket *pkt = (SwAkeRejectRspPacket *)self;

	if (out8a == 0 || out8b == 0 || out10 == 0)
		return 5;
	if (pkt->m_body == 0)
		return 4;
	memcpy(out8a, pkt->m_body, 8);
	memcpy(out8b, pkt->m_body + 8, 8);
	memcpy(out10, pkt->m_body + 16, 10);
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
unsigned char swByteGet24Copy(void *self)
{
	return ((const SwAkePacket *)self)->rawAkeLabel();
}

unsigned char swByteGet25Copy(void *self)
{
	return ((const SwAkePacket *)self)->rawExchangeKey();
}

/* flag setter at +0x110 */
int swByteSet110Copy(void *self)
{
	((SwAkeSessionBase *)self)->m_tailByte2 = 1;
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
extern const unsigned long long g_swAkeStatusCommandMask;

int swPacketTypeStatusCommandCopy(void *self)
{
	unsigned char result = 0;

	if (((const SwAkePacket *)self)->rawTypeMask() == g_swAkeStatusCommandMask)
		result = 1;
	else
		result = 0;
	return result;
}

extern const unsigned long long g_swAkeStatusResponseMask;

int swPacketTypeStatusResponseCopy(void *self)
{
	unsigned char result = 0;

	if (((const SwAkePacket *)self)->rawTypeMask() == g_swAkeStatusResponseMask)
		result = 1;
	else
		result = 0;
	return result;
}

extern const unsigned long long g_swAkeRejectResponseMask;

int swPacketTypeRejectResponseCopy(void *self)
{
	unsigned char result = 0;

	if (((const SwAkePacket *)self)->rawTypeMask() == g_swAkeRejectResponseMask)
		result = 1;
	else
		result = 0;
	return result;
}

extern const unsigned long long g_swAkeMoveTypeMask;

int swPacketTypeMoveCopy(void *self)
{
	unsigned char result = 0;

	if (((const SwAkePacket *)self)->rawTypeMask() == g_swAkeMoveTypeMask)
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

	if (((const SwAkePacket *)self)->rawTypeMask() == g_swAkeChallengeRspMask
	    || ((const SwAkePacket *)self)->rawTypeMask() == g_swAkeResponseRspMask
	    || ((const SwAkePacket *)self)->rawTypeMask() == g_swAkeExchangeKeyRspMask
	    || ((const SwAkePacket *)self)->rawTypeMask() == g_swAkeSrmRspMask
	    || ((const SwAkePacket *)self)->rawTypeMask() == g_swAkeContentKeyReqRspMask
	    || ((const SwAkePacket *)self)->rawTypeMask() == g_swAkeRttReadyRspMask
	    || ((const SwAkePacket *)self)->rawTypeMask() == g_swAkeRttSetupRspMask
	    || ((const SwAkePacket *)self)->rawTypeMask() == g_swAkeRttTestRspMask
	    || ((const SwAkePacket *)self)->rawTypeMask() == g_swAkeRttVerifyRspMask
	    || ((const SwAkePacket *)self)->rawTypeMask() == g_swAkeRttVerifyReadyRspMask
	    || ((const SwAkePacket *)self)->rawTypeMask() == g_swAkeCapabilityExchRspMask
	    || ((const SwAkePacket *)self)->rawTypeMask() == g_swAkeBgSrmRspMask
	    || ((const SwAkePacket *)self)->rawTypeMask() == g_swAkeRejectResponseMask
	    || ((const SwAkePacket *)self)->rawTypeMask() == g_swAkeCapabilityExchCmdMask
	    || ((const SwAkePacket *)self)->rawTypeMask() == g_swAkeHighTypeMask
	    || ((const SwAkePacket *)self)->rawTypeMask() == g_swAkeMoveInitRspMask
	    || ((const SwAkePacket *)self)->rawTypeMask() == g_swAkeMoveFinalizeRspMask
	    || ((const SwAkePacket *)self)->rawTypeMask() == g_swAkeMoveTypeMask
	    || ((const SwAkePacket *)self)->rawTypeMask() == g_swAkeMoveCancelRspMask
	    || ((const SwAkePacket *)self)->rawTypeMask() == g_swAkeMoveCancelCmdMask
	    || ((const SwAkePacket *)self)->rawTypeMask() == g_swAkeMoveStatusMask)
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

int swCallbackInvokeCopy(void *self, int value)
{
	SwDepAesHw *hw = (SwDepAesHw *)self;

	return hw->notify(hw, value, hw->notifyCtx);
}

int swLockGuardUnlockCopy(void *self)
{
	SwAkeFrameReader *reader = (SwAkeFrameReader *)self;

	reader->m_channel->abort();
	reader->m_running = 0;
	return 0;
}

int swLockGuardReleaseCopy(void *self)
{
	SwAkeProtocolBase *protocol = (SwAkeProtocolBase *)self;

	if (protocol->m_reader == NULL)
		return 0;
	return swLockGuardUnlockCopy(protocol->m_reader);
}

int swLockGuardReleaseForwardCopy(void *self)
{
	return swLockGuardReleaseCopy(self);
}

int swSessionErrorNotifyCopy(void *self)
{
	SwSinkCkcThread *thread = (SwSinkCkcThread *)self;

	thread->m_running = 0;
	return thread->m_owner->startMove(1501);
}

int swSessionErrorNotifyForwardCopy(void *self, int status)
{
	(void)status;
	return swSessionErrorNotifyCopy(self);
}

typedef int (*SwStateActionFn)(void *self);

int swState128CallCopy(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;

	if (timeout->m_value == 128)
		return timeout->resetTimeoutState();
	return (int)timeout->m_value;
}

int swState800000CallCopy(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;

	if (timeout->m_value == 0x800000)
		return timeout->resetTimeoutState();
	return (int)timeout->m_value;
}

int swSdiDeviceStartCopy(void *self, int value)
{
	SwMwTransferBase *transfer = (SwMwTransferBase *)self;

	return transfer->setEvent(
		       (struct SwMwStreamEvent *)(uintptr_t)value) == 0;
}

int swSdiDeviceConfigureCopy(void *self, void *arg, void *flags)
{
	SwAkeSessionUnitAux *aux = (SwAkeSessionUnitAux *)self;

	if (arg == NULL)
		return 5;
	return aux->channel()->recvRaw(arg, (unsigned int *)flags, 1000);
}

/* session/thread state helpers used by the sink AKE thread's per-TU copies */
int swByteClearCopy01(void *self);
int swTrackerSetPhaseCopy(void *self, SwAkeStateMask *mask);
int swTrackerMaskPredCopy02(void *self);
int swTrackerMaskPredCopy03(void *self);
int swReturnLocalZeroCopy3(void *arg);
int swLockGuardReleaseCopy(void *self);
int swSessionErrorNotifyForwardCopy(void *self, int status);

int swSessionLockReleaseCopy(void *self)
{
	SwAkeProtocolHost *host = (SwAkeProtocolHost *)self;
	int result = (int)(uintptr_t)host->m_unit;

	if (result != 0)
		return swLockGuardReleaseCopy((void *)host->m_unit);
	return result;
}

int swSessionStateClearCopy(void *self)
{
	SwAkeProtocolHost *host = (SwAkeProtocolHost *)self;
	int result;

	swByteClearCopy01((void *)(uintptr_t)host->m_d);
	result = (int)(uintptr_t)host->m_unit;
	if (result != 0)
		return swLockGuardReleaseCopy((void *)host->m_unit);
	return result;
}

int swSessionStateClearForwardCopy(void *self)
{
	return swSessionStateClearCopy(self);
}

int swSessionClearAndNotifyCopy(void *self, int status)
{
	SwAkeProtocolHost *host = (SwAkeProtocolHost *)self;

	swSessionStateClearCopy(self);
	return swSessionErrorNotifyForwardCopy((void *)(uintptr_t)host->m_d,
					       status);
}

int swSessionFlagReleaseCopy(void *self)
{
	SwAkeProtocolHost *host = (SwAkeProtocolHost *)self;

	host->m_flags = 1;
	return swSessionLockReleaseCopy(self);
}

int swSessionPhaseReleaseCopy(void *self, int status)
{
	SwAkeProtocolHost *host = (SwAkeProtocolHost *)self;
	int result = (int)(uintptr_t)host->m_tracker;

	if (result != 0) {
		result = (int)(uintptr_t)host->m_r3;
		if (result != 0) {
			swTrackerSetPhaseCopy(host->m_tracker, host->m_r3);
			return swSessionClearAndNotifyCopy(self, status);
		}
	}
	return result;
}

int swSessionPhaseBeginCopy(void *self)
{
	SwAkeProtocolHost *host = (SwAkeProtocolHost *)self;
	int result;

	if (host->m_tracker == NULL || host->m_r0 == NULL)
		return 1;
	result = 0;
	if (host->m_flags != 0)
		return 1501;
	swTrackerSetPhaseCopy(host->m_tracker, host->m_r0);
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

int swSessionMaskPhaseCopy(void *self, int status)
{
	SwAkeProtocolUnit *unit = (SwAkeProtocolUnit *)self;
	int result;

	result = swTrackerMaskPredCopy02(unit->tracker());
	if (result == 0) {
		result = swTrackerMaskPredCopy03(unit->tracker());
		if (result == 0)
			return swSessionPhaseReleaseCopy(unit->unitHostValue(),
							 status);
	}
	return result;
}

int swSessionForwardPhaseCopy(void *self, int status)
{
	SwAkeProtocolUnit *unit = (SwAkeProtocolUnit *)self;

	return swSessionPhaseBeginOrReleaseCopy(unit->unitHostValue(), status);
}

int swSessionAdvanceStateCopy(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	int result = swReturnLocalZeroCopy3(self);

	timeout->clearTimeoutFlags();
	return result;
}

int swSessionReleaseObjectCopy(void *self, void **slot)
{
	(void)self;
	if (slot == NULL)
		return 0;
	if (*slot == NULL)
		return 0;
	delete (SwThread *)*slot;
	*slot = NULL;
	return 0;
}

int swSessionIsIdleCopy(void *self)
{
	return ((SwThread *)self)->isStopped() == 0;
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
	int err = ((SwAkePacket *)packet)->build();

	(void)unused;
	if (err == 0)
		return swSessionSendPacketForwardCopy(owner, packet);
	return err;
}

int swSessionCheckAndSendAltCopy(void *unused, void *packet, void *owner)
{
	int err = ((SwAkePacket *)packet)->build();

	(void)unused;
	if (err == 0)
		return swSessionSendPacketForwardCopy(owner, packet);
	return err;
}

} /* extern "C" */
