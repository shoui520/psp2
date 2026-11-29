/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC02200..0xBFC02240)
 * Linear congruential PRNG: rand, srand (compiled with cc2.11 -EL -O2 -G 0).
 */

static unsigned long g_randSeed;

int
rand()
{
	g_randSeed = g_randSeed * 1103515245 + 12345;
	return (unsigned int)(g_randSeed >> 16) & 0x7fff;
}

void
srand(seed)
	unsigned int seed;
{
	g_randSeed = seed;
}
