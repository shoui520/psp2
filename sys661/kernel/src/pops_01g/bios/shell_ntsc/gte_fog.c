/*
 * PlayStation 1 System ROM (NTSC Shell 0x80039AC0..0x80039B10)
 * PS-X SDK libgte SetFogNear.
 */

extern void SetDQA(int dqa);
extern void SetDQB(int dqb);

void
SetFogNear(long a, long h)
{
	SetDQA(-(a * 320) / h);
	SetDQB(0x01400000);
}
