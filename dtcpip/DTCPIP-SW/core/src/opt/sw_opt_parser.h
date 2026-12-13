/*
 * MPEG-TS PAT/PMT section reassembler and DTCP descriptor parser: the section buffer,
 * the parse result and the entry points the dep layer's opt processors use.
 */
#ifndef DTCPIP_SW_OPT_PARSER_H
#define DTCPIP_SW_OPT_PARSER_H

#ifdef __cplusplus
extern "C" {
#endif

/* one PAT or PMT section being reassembled (1036 bytes) */
struct SwOptSectionBuffer {
	unsigned char tableId;		/* 0xFF: none */
	unsigned char packetCount;
	unsigned char continuityCounter;
	unsigned char crcBytes[4];
	unsigned char pad;
	unsigned int sectionLength;
	unsigned char sectionData[1024];
};

/* what the PAT/PMT parse found (20 bytes): the PMT PID, the PMT's CCI and EPN and its
 * DTCP descriptor, or the error bits a failed parse reports */
struct SwOptParseResult {
	unsigned short pmtPid;
	unsigned short pad;
	int hasPmt;
	unsigned char cci;
	unsigned char epn;
	unsigned char dtcpDescriptor[6];
	unsigned int errorFlags;
};

int swOptSectionInit(struct SwOptSectionBuffer *section);
void swOptSectionFini(struct SwOptSectionBuffer *section);
struct SwOptSectionBuffer *swOptSectionReset(struct SwOptSectionBuffer *section);
int swOptParseResultInit(struct SwOptParseResult *result);
void swOptParseResultFini(struct SwOptParseResult *result);
int sw_opt_section_put(struct SwOptSectionBuffer *section, unsigned char *packet,
		       unsigned int packetLen, int rewriteMove, int *complete,
		       unsigned char **outData, unsigned int *outLen);
int swOptCciToEemi(unsigned char cci, unsigned char epn);
int swOptCheckEemiCompatibility(unsigned char streamEemi, unsigned char embeddedEemi);
int sw_opt_parser_parsepat(struct SwOptParseResult *out, const unsigned char *section,
			   unsigned int length);
int sw_opt_parser_parsepmt(struct SwOptParseResult *out, const unsigned char *section,
			   unsigned int length);

#ifdef __cplusplus
}
#endif

#endif
