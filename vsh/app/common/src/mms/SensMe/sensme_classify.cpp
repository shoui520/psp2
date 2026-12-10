/*
 * SceSensMe audio feature classifier: 48-cluster L1 matcher, channel rules, and 5-key Gaussian CDF scorer.
 */
#include "sensme_internal.h"

using namespace sensme;


static const double kClusterCentroids[48][16] = {
	{ 31.46875, 65.73912966, 116.4266858, 147.1659608, 57.18423557, 60.4375, 97.55100429, 59.94197905, 137.7915401, 48.0625, 144.7380869, 32.61148703, 43.07324237, 55.96875, 78.25969613, 26.09283888 },
	{ 22.47222222, 58.56758722, 138.1580662, 155.1747981, 72.77706994, 42.02777778, 98.0284143, 49.12018813, 168.6678446, 29.55555556, 142.4858757, 56.21977064, 27.44187661, 73.13888889, 67.13632912, 21.60017875 },
	{ 28.09259259, 80.45111847, 120.3436209, 98.96975313, 47.87338151, 40.94444444, 97.98126263, 64.12913435, 144.0957293, 32.46296296, 152.1927066, 40.85119954, 36.72922337, 61.68518519, 73.61910347, 26.01464164 },
	{ 39.60526316, 78.17399432, 108.3335413, 119.2990666, 45.08819259, 37.60526316, 79.73603078, 64.50256237, 137.3739231, 31.18421053, 122.1153721, 50.57474152, 52.26879371, 40.31578947, 56.3878986, 57.51536841 },
	{ 26.47058824, 78.27760854, 137.9394363, 102.0423439, 49.8139718, 36.82352941, 99.40136203, 57.42727829, 168.7927549, 30.85294118, 153.5485663, 71.84888907, 34.20000858, 49.94117647, 69.73254518, 19.27144188 },
	{ 41.91666667, 79.50671747, 105.4128085, 131.2723804, 39.6889392, 41.27777778, 85.7218168, 59.35356034, 132.7197499, 32.30555556, 120.280284, 71.77172036, 33.27163416, 42.44444444, 54.76709265, 21.75952442 },
	{ 50.79310345, 64.62630384, 120.7943949, 169.405123, 53.75752035, 52.55172414, 77.32230903, 50.39053739, 131.6161499, 35.55172414, 98.89749592, 30.96819003, 35.33713255, 91.06896552, 39.56111066, 24.5282303 },
	{ 36.68421053, 101.9113772, 131.706146, 75.02312419, 68.90686748, 45.68421053, 82.8182642, 62.75750371, 161.5149468, 36.71052632, 115.2414816, 32.75431136, 37.56586296, 71.44736842, 50.62563169, 29.3699069 },
	{ 42.05, 94.02687454, 116.9889934, 93.81507807, 72.65094042, 54.4, 84.57602997, 82.73681555, 145.5897747, 32.6, 106.6306641, 44.18023376, 20.67988341, 52.95, 54.48852959, 22.51553073 },
	{ 38.2, 99.58197392, 143.8850525, 85.61669127, 58.50995331, 37.71428571, 91.66293345, 88.52159533, 161.8639234, 32.17142857, 111.4453535, 63.70223846, 38.08474835, 57.54285714, 47.78877002, 21.76205373 },
	{ 33.92857143, 95.19367328, 165.3763579, 92.39140634, 81.21877773, 45.53571429, 88.35894551, 72.62770653, 177.6602819, 39.28571429, 114.2627915, 43.5545283, 41.64675265, 83.48214286, 67.22760146, 25.70016619 },
	{ 34.34615385, 94.27205673, 156.1598209, 90.08785189, 66.36383908, 46.46153846, 80.43357101, 60.59730926, 176.4151764, 56.65384615, 123.9961994, 61.96365665, 59.08538041, 56.65384615, 69.63887801, 36.37982273 },
	{ 34.83870968, 94.23251096, 136.1074809, 81.76533299, 56.63648507, 69.09677419, 82.24475836, 68.25329387, 166.0158938, 33.80645161, 132.0459809, 45.82654971, 27.50710361, 51.61290323, 69.00193627, 26.72893635 },
	{ 54.84444444, 87.40426712, 96.14673513, 130.4323592, 42.81696591, 64.93333333, 73.1417394, 76.7639378, 114.2451614, 44.33333333, 95.9125707, 35.36111412, 32.28950428, 50.57777778, 54.95620901, 28.27144725 },
	{ 44.55, 108.7949382, 147.4497706, 84.81158009, 90.93980446, 61.03333333, 75.53704681, 70.52840328, 169.5020813, 47.33333333, 86.77711245, 33.30021632, 39.7053757, 64.78333333, 53.39216512, 29.30896428 },
	{ 41.125, 99.60474034, 130.3402147, 89.89752608, 37.72551403, 69.3, 80.50212278, 68.36916156, 159.6504826, 47.725, 110.6189045, 33.03995924, 35.19125276, 58.4, 50.94642997, 25.38375149 },
	{ 54.62264151, 54.96678252, 123.0277565, 180.2515161, 85.4733737, 66.62264151, 75.07264688, 42.33140701, 133.3693983, 50.22641509, 65.49216029, 35.18321797, 34.81801141, 45.22641509, 38.51957181, 25.38705835 },
	{ 50.61702128, 88.49987127, 138.119889, 124.1216409, 72.48992303, 66.89361702, 73.85764288, 52.15100779, 147.4907726, 42.38297872, 85.15458777, 39.49641605, 22.56810114, 51.65957447, 37.97553428, 23.06781584 },
	{ 61.17073171, 85.86414598, 105.7238356, 139.335466, 37.10070857, 59.31707317, 62.80608387, 55.64957921, 125.4576215, 49.29268293, 86.11436499, 39.8142308, 46.53045775, 46.73170732, 31.99894689, 34.29427849 },
	{ 17.4, 25.65818138, 135.0693741, 214.159549, 98.83554993, 41.2, 157.8639397, 47.15538044, 155.0773407, 41.3, 62.76001282, 47.60800953, 32.14244681, 46.5, 48.20935288, 26.83379593 },
	{ 49.6, 89.98956299, 124.4191551, 121.9710571, 30.92710139, 42.43333333, 70.6144076, 62.91477375, 143.2463231, 82.96666667, 108.5736534, 39.8129921, 62.99289424, 39.56666667, 50.0187377, 36.28830083 },
	{ 45.55737705, 100.2709496, 141.496567, 100.0063219, 89.15123811, 36.54098361, 82.09036236, 61.64180968, 160.0544241, 78.75409836, 83.6876806, 35.83868577, 68.26783083, 44.63934426, 47.82626039, 37.5951085 },
	{ 50.70588235, 102.323364, 138.7875631, 104.7915037, 99.00471249, 42.70588235, 77.38428475, 98.9266133, 159.7187401, 55.23529412, 74.96965049, 35.57718608, 54.74781844, 48.0, 43.75534551, 40.54876406 },
	{ 41.19444444, 106.2598133, 162.5301048, 81.04930394, 77.94840421, 43.31481481, 83.45853463, 63.98131915, 178.628143, 59.0462963, 96.69496073, 35.19466266, 51.80256042, 55.61111111, 59.0264717, 38.72687797 },
	{ 46.25423729, 105.7768588, 138.7467385, 90.76886956, 66.23754475, 45.98305085, 81.30553947, 76.0114095, 162.2870124, 49.23728814, 87.23766553, 35.40099357, 50.8094216, 50.79661017, 53.87608848, 40.63042259 },
	{ 41.8245614, 101.9113772, 167.2304833, 87.97311435, 81.09501829, 43.26315789, 90.82909293, 89.60125398, 171.1426172, 49.92982456, 94.41989564, 38.7412273, 48.8604998, 67.36842105, 56.54123594, 32.3164023 },
	{ 41.21875, 108.1209463, 173.7629232, 80.35565034, 86.46218646, 46.3125, 83.79449065, 65.46800065, 174.87723, 47.51041667, 97.22250565, 34.00798899, 53.75784884, 71.39583333, 36.70519702, 31.07902771 },
	{ 44.12962963, 86.44215845, 146.9584864, 121.4212251, 75.06142652, 49.33333333, 71.10478592, 52.41760812, 158.0502633, 51.85185185, 81.84253672, 33.98154015, 43.97702969, 59.2037037, 42.03155044, 32.16420082 },
	{ 50.34782609, 104.8015107, 136.8346586, 97.65493767, 57.71274832, 56.63043478, 70.26015489, 61.37353939, 157.4039758, 57.63043478, 89.59727403, 34.24464881, 50.55653423, 56.15217391, 33.50094041, 31.82754774 },
	{ 59.92857143, 100.4015784, 104.2227383, 114.1883166, 75.11047711, 55.01785714, 73.35459559, 69.77698135, 133.0014417, 51.67857143, 70.43596833, 32.35984479, 49.09151067, 46.69642857, 35.3717073, 32.19918949 },
	{ 55.609375, 99.05691445, 119.9230914, 109.837525, 63.59322172, 46.390625, 82.08818805, 89.58677948, 134.8480071, 53.5, 78.36783975, 32.96854719, 42.58578765, 50.78125, 54.18089592, 35.70336938 },
	{ 52.37254902, 79.87128419, 106.637882, 139.5063854, 53.06367695, 48.09803922, 85.205922, 70.71862382, 118.5243133, 51.88235294, 95.83465635, 33.53097527, 53.84879438, 50.76470588, 56.89728359, 37.38059885 },
	{ 50.30645161, 62.15335834, 119.7172825, 167.8317723, 72.3579926, 45.93548387, 81.75194716, 49.53612478, 134.4860852, 53.37096774, 75.43868846, 34.5112001, 57.16415313, 43.0483871, 41.77214072, 41.97471025 },
	{ 78.4375, 71.16758752, 89.06821644, 173.7125342, 52.92734492, 38.34375, 63.8139512, 52.80420178, 103.3223257, 57.125, 54.12612832, 44.34686113, 66.58922446, 31.3125, 35.19098747, 47.72400194 },
	{ 72.17647059, 77.10578739, 92.64943426, 158.4809781, 85.96137574, 39.02941176, 61.90742796, 65.04813194, 112.742639, 77.76470588, 56.87174965, 36.18208767, 60.86489397, 35.41176471, 31.3079379, 36.49951116 },
	{ 77.17021277, 83.82056881, 84.30025222, 152.5491224, 54.16617113, 43.63829787, 68.223515, 63.38594469, 105.4916273, 50.42553191, 70.16021834, 33.48362513, 51.08999711, 42.89361702, 27.58119987, 38.58197301 },
	{ 63.65909091, 78.70585485, 87.50515695, 152.0160408, 71.82536082, 42.72727273, 78.81623416, 70.86145314, 100.3981816, 55.93181818, 66.81598637, 37.09962398, 55.23945982, 39.95454545, 46.58676191, 35.12845794 },
	{ 74.31746032, 58.78893135, 84.93443728, 186.6810441, 79.97849843, 47.80952381, 77.70602556, 54.46103353, 105.4824067, 49.9047619, 51.64608631, 36.09140596, 44.76233385, 45.57142857, 33.42760507, 31.88935098 },
	{ 67.81132075, 57.6730243, 94.77903409, 188.5508668, 52.28925748, 52.1509434, 71.74177839, 42.67895555, 110.1881573, 45.98113208, 76.10982859, 29.47744283, 39.4734935, 63.32075472, 37.04405866, 25.13451065 },
	{ 55.44444444, 49.97059199, 94.30120926, 194.2128696, 72.0791492, 51.31111111, 76.98932003, 47.15538021, 114.1844889, 47.0, 61.98086912, 34.44704068, 48.57080888, 46.28888889, 42.70964343, 30.53769552 },
	{ 63.11111111, 43.73754841, 97.35999694, 204.9651371, 77.02345092, 49.0, 81.79250816, 40.88800784, 114.7709845, 76.0, 46.42397019, 31.42833985, 55.6015317, 41.03703704, 40.92411168, 27.07694555 },
	{ 66.75757576, 32.25986244, 91.08785179, 221.682251, 76.91643073, 48.33333333, 63.73197245, 31.96533417, 111.9396295, 45.15151515, 40.21443194, 27.39913111, 42.19770432, 59.15151515, 38.83624187, 29.26164344 },
	{ 70.76470588, 94.12062103, 96.93530528, 132.498722, 87.10396606, 44.05882353, 75.81995684, 83.62471106, 117.5607014, 61.01960784, 59.26074166, 34.21802412, 50.97562266, 43.84313725, 35.8449276, 39.1177784 },
	{ 69.58333333, 84.22134145, 87.58234421, 148.8746396, 66.84895526, 58.27777778, 74.97122611, 76.97201655, 106.3274793, 54.23611111, 63.01323382, 34.3306654, 39.50842441, 45.40277778, 36.96714913, 28.72646754 },
	{ 50.08, 33.56281357, 88.12382675, 215.8640283, 80.1884742, 52.24, 90.33891258, 36.56997971, 110.0284647, 35.58, 53.57391037, 37.3094455, 32.76638878, 51.6, 45.26527046, 24.10579958 },
	{ 53.23809524, 39.65217291, 121.8540942, 207.0379163, 81.33589881, 52.45238095, 82.85229846, 40.46567853, 125.3957866, 38.0, 60.23057879, 31.17644564, 36.7792427, 94.23809524, 40.83162194, 26.34513628 },
	{ 40.19230769, 27.09248946, 98.44279656, 222.8934197, 88.77618848, 42.69230769, 89.11673957, 35.42321256, 124.4357047, 42.5, 40.05097463, 29.91247889, 49.8498811, 45.88461538, 44.86895194, 39.44416024 },
	{ 10.087629, 35.759129, 115.59504, 154.689838, 83.62816, 53.664948, 169.912419, 38.51124, 133.584481, 46.262887, 124.305525, 46.500756, 31.46997, 45.860825, 35.828841, 20.442231 }
};

static const int32_t kClusterToChannel[48] = {
	6, 0, 6, 0, 0, 3, 5, 0, 6, 0, 0, 0, 6, 2, 0, 0,
	9, 9, 5, 9, 3, 3, 3, 0, 3, 0, 0, 3, 3, 3, 3, 3,
	9, 1, 1, 1, 2, 1, 1, 1, 5, 1, 4, 4, 1, 1, 1, 9
};

static const int32_t kClusterToTimeZone[48] = {
	1, 1, 1, 0, 1, 2, 4, 1, 1, 1, 1, 1, 1, 2, 1, 1,
	2, 1, 2, 4, 0, 0, 1, 1, 0, 1, 1, 0, 0, 0, 2, 2,
	2, 3, 3, 3, 3, 3, 3, 3, 4, 4, 2, 3, 4, 3, 4, 4
};

static const int32_t kStmoIdMap[10][2] = {
	{ 256, 0 }, { 257, 1 }, { 258, 2 }, { 259, 3 }, { 260, 4 },
	{ 261, 5 }, { 262, 6 }, { 263, 7 }, { 264, 8 }, { 265, 9 }
};

static const int32_t kSthfIdMap[40][2] = {
	{ 2048, 15 }, { 2049, 16 }, { 2050, 12 }, { 2051,  1 }, { 2052, 17 },
	{ 2053,  4 }, { 2054,  0 }, { 2055, 13 }, { 2056,  5 }, { 2057,  7 },
	{ 2058, 18 }, { 2059, 10 }, { 2060,  9 }, { 2061, 19 }, { 2062,  6 },
	{ 2063,  8 }, { 2064, 20 }, { 2065, 21 }, { 2066, 22 }, { 2067,  2 },
	{ 2068, 23 }, { 2069, 24 }, { 2070, 25 }, { 2071, 26 }, { 2072, 27 },
	{ 2073,  3 }, { 2074, 28 }, { 2075, 29 }, { 2076, 30 }, { 2077, 31 },
	{ 2078, 32 }, { 2079, 14 }, { 2080, 33 }, { 2081, 34 }, { 2082, 35 },
	{ 2083, 36 }, { 2084, 11 }, { 2085, 37 }, { 2086, 38 }, { 2087, 39 }
};

struct RawSmfmfEntry {
	char chunkId[5];
	char vendorId[5];
	char versionId[5];
	uint8_t flagHi;
	uint8_t flagLo;
	uint8_t pad;
	uint16_t reserved;
	uint32_t payloadSize;
	const uint8_t *payload;
};

static void *AllocSmfmf(size_t size)
{
	return sce_paf_malloc(size);
}

static void FreeSmfmf(void *ptr)
{
	sce_paf_free(ptr);
}

static inline uint16_t SwapU16(uint16_t v)
{
	return (uint16_t)((v >> 8) | (v << 8));
}

static inline uint32_t SwapU32(uint32_t v)
{
	return ((v & 0x000000FFu) << 24) |
	       ((v & 0x0000FF00u) << 8)  |
	       ((v & 0x00FF0000u) >> 8)  |
	       ((v & 0xFF000000u) >> 24);
}

static int32_t EnumerateSmfmfEntries(const uint8_t *buf, int32_t size, RawSmfmfEntry *outEntries)
{
	const uint8_t *p = buf;
	const uint8_t *end = buf + size;
	int32_t count = 0;

	RawSmfmfEntry entry;
	sce_paf_memset(&entry, 0, sizeof(entry));
	if (size < 20)
		return 0;

	for (;;) {
		sce_paf_memcpy(entry.chunkId, p, 4);
		sce_paf_memcpy(entry.vendorId, p + 4, 4);
		sce_paf_memcpy(entry.versionId, p + 8, 4);
		entry.flagHi = p[12];
		entry.flagLo = p[13];
		uint16_t rsv = 0;
		sce_paf_memcpy(&rsv, p + 14, 2);
		entry.reserved = SwapU16(rsv);
		uint32_t sz = 0;
		sce_paf_memcpy(&sz, p + 16, 4);
		sz = SwapU32(sz);
		entry.payloadSize = sz;
		p += 20;

		if (sz > (uint32_t)(end - p))
			return 0;

		if (sz != 0) {
			entry.payload = p;
			p += sz;
		} else {
			entry.payload = NULL;
		}

		if (outEntries != NULL)
			sce_paf_memcpy(&outEntries[count], &entry, sizeof(entry));

		if (p > end)
			return 0;
		count++;
		if ((int32_t)(end - p) < 20)
			return count;
	}
}

static int32_t LoadAnalysisData(const uint8_t *buf, int32_t size, SensMeAnalysisData *outData)
{
	if ((buf == NULL && size != 0) || outData == NULL)
		return 3;

	int32_t count = EnumerateSmfmfEntries(buf, size, NULL);
	if (count == 0)
		return 1;

	RawSmfmfEntry *entries = (RawSmfmfEntry *)AllocSmfmf((size_t)count * sizeof(RawSmfmfEntry));
	if (entries == NULL)
		return 2;

	EnumerateSmfmfEntries(buf, size, entries);

	outData->bestSabi = 0;
	outData->bpm = 0;
	outData->stnmFlag = 0;
	outData->stnmValue = 0;
	for (int i = 0; i < 10; i++)
		outData->stmo[i] = 255;
	for (int i = 0; i < 40; i++)
		outData->sthf[i] = 255;
	for (int i = 0; i < 36; i++)
		outData->stbf[i] = 255;

	int32_t err = 0;
	for (int32_t i = 0; i < count; i++) {
		const RawSmfmfEntry *e = &entries[i];
		if (sce_paf_strcmp(e->chunkId, "STBF") == 0) {
			if (e->payloadSize != 36) {
				err = 1;
				break;
			}
			for (int j = 0; j < 36; j++)
				outData->stbf[j] = e->payload[j];
		} else if (sce_paf_strcmp(e->chunkId, "STSA") == 0) {
			if ((e->payloadSize >> 2) != 0) {
				uint32_t raw = 0;
				sce_paf_memcpy(&raw, e->payload, 4);
				raw = SwapU32(raw);
				if (raw < 0x80000000u)
					outData->bestSabi = (int32_t)raw;
			}
		} else if (sce_paf_strcmp(e->chunkId, "GBPM") == 0) {
			uint32_t raw = 0;
			float bpm = 0.0f;
			sce_paf_memcpy(&raw, e->payload, 4);
			raw = SwapU32(raw);
			sce_paf_memcpy(&bpm, &raw, 4);
			if (bpm < 0.0f) {
				err = 1;
				break;
			}
			outData->bpm = (int32_t)bpm;
		} else if (sce_paf_strcmp(e->chunkId, "STNM") == 0) {
			uint32_t raw = 0, val = 0;
			sce_paf_memcpy(&raw, e->payload, 4);
			raw = SwapU32(raw);
			sce_paf_memcpy(&val, &raw, 4);
			outData->stnmValue = val;
			uint16_t rawFlag = 0;
			int16_t flag = 0;
			sce_paf_memcpy(&rawFlag, e->payload + 4, 2);
			rawFlag = SwapU16(rawFlag);
			sce_paf_memcpy(&flag, &rawFlag, 2);
			outData->stnmFlag = flag;
		} else if (sce_paf_strcmp(e->chunkId, "STMO") == 0) {
			if ((e->payloadSize & 0xFu) != 0) {
				err = 1;
				break;
			}
			int32_t numGroups = (int32_t)(e->payloadSize >> 4);
			const uint8_t *p = e->payload;
			for (int32_t j = 0; j < numGroups && j < 10; j++, p += 16) {
				outData->stmo[j] = 255;
				uint16_t id = 0;
				sce_paf_memcpy(&id, p, 2);
				id = SwapU16(id);
				if (p[2] != 0) {
					err = 1;
					break;
				}
				for (int k = 0; k < 10; k++) {
					if (kStmoIdMap[k][0] == (int32_t)id) {
						outData->stmo[kStmoIdMap[k][1]] = p[3];
						break;
					}
				}
			}
			if (err != 0)
				break;
		} else if (sce_paf_strcmp(e->chunkId, "STHF") == 0) {
			if ((e->payloadSize & 3u) != 0) {
				err = 1;
				break;
			}
			int32_t numItems = (int32_t)(e->payloadSize >> 2);
			for (int32_t j = 0; j < numItems && j < 40; j++) {
				uint16_t id = 0;
				sce_paf_memcpy(&id, e->payload + j * 4, 2);
				id = SwapU16(id);
				for (int k = 0; k < 40; k++) {
					if (kSthfIdMap[k][0] == (int32_t)id) {
						outData->sthf[kSthfIdMap[k][1]] = e->payload[j * 4 + 2];
						break;
					}
				}
			}
		}
	}

	if (entries != NULL)
		FreeSmfmf(entries);
	return err;
}

static int32_t GetClusterCount()
{
	return 48;
}

static int32_t MatchCluster(const int32_t *info, uint32_t *outCluster)
{
	if (info == NULL || outCluster == NULL)
		return -1;

	*outCluster = 0;
	if (info[81] == 255 || info[79] == 255 || info[55] == 255 || info[86] == 255 ||
	    info[88] == 255 || info[63] == 255 || info[76] == 255 || info[84] == 255 ||
	    info[56] == 255 || info[61] == 255 || info[87] == 255 || info[77] == 255 ||
	    info[58] == 255 || info[75] == 255 || info[89] == 255 || info[60] == 255)
		return -1;

	double feat[16];
	feat[0]  = (double)info[81];
	feat[1]  = (double)info[79] * 1.5936758518219;
	feat[2]  = (double)info[55] * 1.15345323085785;
	feat[3]  = (double)info[86] * 2.74915981292725;
	feat[4]  = (double)info[88] * 1.5135612487793;
	feat[5]  = (double)info[63];
	feat[6]  = (double)info[76] * 1.69746172428131;
	feat[7]  = (double)info[84] * 1.22800469398499;
	feat[8]  = (double)info[56] * 2.7302348613739;
	feat[9]  = (double)info[61];
	feat[10] = (double)info[87] * 1.75307297706604;
	feat[11] = (double)info[77] * 0.761728167533875;
	feat[12] = (double)info[58] * 0.945366084575653;
	feat[13] = (double)info[75];
	feat[14] = (double)info[89] * 0.920025825500488;
	feat[15] = (double)info[60] * 0.637382328510284;

	uint32_t best = 0;
	double bestDist = 0.0;
	for (uint32_t c = 0; c < 48; c++) {
		double dist = 0.0;
		for (int i = 0; i < 16; i++) {
			float diff = (float)(feat[i] - kClusterCentroids[c][i]);
			dist += (double)(diff < 0.0f ? -diff : diff);
		}
		if (best == 0 || dist < bestDist) {
			bestDist = dist;
			best = c + 1;
			*outCluster = best;
		}
	}
	return (best == 0) ? -1 : 0;
}

static int32_t ClusterToTimeZone(uint32_t cluster, int32_t *outTz)
{
	if (outTz == NULL || cluster == 0 || cluster > 48)
		return -1;
	*outTz = kClusterToTimeZone[cluster - 1];
	return 0;
}

static int32_t ClusterToDefaultChannel(const int32_t *info, int32_t *outCh)
{
	if (info == NULL || outCh == NULL)
		return -1;
	uint32_t cluster = 0;
	int32_t ret = MatchCluster(info, &cluster);
	if (ret != 0)
		return ret;
	if (cluster == 0 || cluster > (uint32_t)GetClusterCount())
		return -1;
	*outCh = kClusterToChannel[cluster - 1];
	return 0;
}

static int32_t MapSlotToRule(int32_t slot, int32_t *outSubId, int32_t *outGroup)
{
	if (outSubId == NULL || outGroup == NULL)
		return -1;
	switch (slot) {
	case 0:  *outSubId = 0; *outGroup = 1; return 0;
	case 1:  *outSubId = 1; *outGroup = 1; return 0;
	case 2:  *outSubId = 2; *outGroup = 1; return 0;
	case 3:  *outSubId = 3; *outGroup = 1; return 0;
	case 4:  *outSubId = 4; *outGroup = 1; return 0;
	case 5:  *outSubId = 0; *outGroup = 4; return 0;
	case 6:  *outSubId = 1; *outGroup = 4; return 0;
	case 7:  *outSubId = 2; *outGroup = 4; return 0;
	case 8:  *outSubId = 3; *outGroup = 4; return 0;
	case 9:  *outSubId = 4; *outGroup = 4; return 0;
	case 10: *outSubId = 5; *outGroup = 4; return 0;
	case 11: *outSubId = 6; *outGroup = 4; return 0;
	case 12: *outSubId = 7; *outGroup = 4; return 0;
	default: return -1;
	}
}

static int32_t EvaluateChannelRule(int32_t rule, const int32_t *features)
{
	if (features == NULL)
		return -1;

	uint32_t cluster = 0;
	int32_t ret = MatchCluster(features, &cluster);
	if (ret != 0)
		return ret;

	if (features[78] == 0 || cluster == 48)
		return (rule == 9) ? 1 : 0;

	if (features[34] != 255 && features[32] != 255 && features[24] != 255 &&
	    features[34] > 57 && features[32] < 76 && features[24] < 42)
		return (rule == 9) ? 1 : 0;

	if (features[20] != 255 && features[55] != 255 && features[34] != 255 &&
	    features[20] > 75 && (features[34] > 48 || features[55] > 195))
		return (rule == 9) ? 1 : 0;

	int32_t res = -1;
	switch (rule) {
	case 0:
		if (EvaluateChannelRule(7, features) == 1 || EvaluateChannelRule(6, features) == 1) {
			res = 0;
		} else {
			if (features[8] != 255 && features[55] != 255 && features[79] != 255 &&
			    features[56] != 255 && features[5] != 255 && features[10] != 255 && features[19] != 255) {
				res = (features[8] > 49 && features[55] > 120 && features[79] > 45 && features[19] < 55 &&
				       (features[56] > 55 || features[5] > 45 || features[10] > 55)) ? 1 : 0;
			}
			if (res != 1 && features[55] != 255 && features[79] != 255 && features[29] != 255)
				res = (features[55] > 125 && features[79] > 46 && features[29] > 56) ? 1 : 0;
		}
		break;
	case 1:
		if (EvaluateChannelRule(2, features) == 1) {
			res = 0;
		} else {
			if (features[19] != 255 && features[55] != 255 && features[6] != 255)
				res = (features[19] > 54 && features[55] < 110 && features[6] < 48) ? 1 : 0;
			if (res != 1 && features[4] != 255 && features[57] != 255 && features[78] != 255)
				res = (features[4] > 50 && features[57] > 30 && features[78] < 50) ? 1 : 0;
			if (res != 1 && features[11] != 255 && features[26] != 255)
				res = (features[11] > 48 && features[26] < 50) ? 1 : 0;
		}
		break;
	case 2:
		if (features[6] != 255 && features[55] != 255 && features[58] != 255 && features[27] != 255)
			res = (features[6] > 49 && features[55] < 100 && features[58] < 51 && features[27] < 51) ? 1 : 0;
		break;
	case 3:
		if (EvaluateChannelRule(7, features) == 1 || EvaluateChannelRule(4, features) == 1 ||
		    EvaluateChannelRule(1, features) == 1 || EvaluateChannelRule(2, features) == 1) {
			res = 0;
		} else {
			if (features[9] != 255 && features[55] != 255 && features[78] != 255 && features[27] != 255 && features[32] != 255)
				res = (features[9] > 48 && features[55] < 121 && features[78] > 40 && features[27] > 50 && features[32] < 76) ? 1 : 0;
			if (res != 1 && features[9] != 255 && features[6] != 255 && features[58] != 255 && features[55] != 255 &&
			    features[52] != 255 && features[28] != 255 && features[83] != 255 && features[81] != 255) {
				res = (features[9] > 48 && features[6] < 50 && features[55] > 70 && features[55] < 130 &&
				       features[58] > 45 && features[52] < 48 && features[28] < 75 && features[83] < 70 && features[81] > 40) ? 1 : 0;
			}
		}
		break;
	case 4:
		if (cluster == 43 || cluster == 44) {
			res = 1;
		} else if (features[19] != 255 && features[11] != 255 && features[78] != 255 && features[55] != 255) {
			res = (features[19] > 54 && features[11] < 48 && features[78] > 50 && features[55] < 130) ? 1 : 0;
		}
		break;
	case 5:
		if (cluster == 44) {
			res = 0;
		} else {
			if (features[23] != 255 && features[51] != 255 && features[18] != 255 && features[25] != 255 &&
			    features[20] != 255 && features[48] != 255 && features[42] != 255 &&
			    features[29] != 255 && features[57] != 255 && features[34] != 255) {
				res = ((features[23] > 40 || features[51] > 48) && features[18] > 50 && features[25] < 51 &&
				       features[20] < 70 && (features[48] > 50 || features[42] > 68)) ? 1 : 0;
			}
			if (res != 1 && features[51] != 255 && features[33] != 255 && features[55] != 255 &&
			    features[79] != 255 && features[24] != 255) {
				res = ((features[51] > 48 || features[33] > 39) && features[55] < 135 &&
				       features[79] < 60 && features[24] <= 41) ? 1 : 0;
			}
		}
		break;
	case 6:
		if (EvaluateChannelRule(7, features) == 1)
			res = 0;
		else if (cluster == 3)
			res = 1;
		else if (features[19] != 255 && features[24] != 255 && features[53] != 255)
			res = (features[19] <= 54 && (features[24] > 42 || features[53] > 50)) ? 1 : 0;
		break;
	case 7:
		if (features[52] != 255 && features[80] != 255)
			res = (features[52] > 48 && features[80] > 50) ? 1 : 0;
		break;
	case 8:
		if (features[20] != 255 && features[16] != 255)
			res = (features[20] > 82 || features[16] > 74) ? 1 : 0;
		if (res != 1 && features[16] != 255)
			res = (features[16] > 74) ? 1 : 0;
		break;
	default:
		break;
	}
	return res;
}

static int32_t ClassifyChannels(const int32_t *info, int32_t mode, uint32_t *outChannels,
				uint32_t maxChannels, uint32_t *outCluster)
{
	(void)mode;
	int32_t flags[13];
	for (int i = 0; i < 13; i++)
		flags[i] = -1;

	if (outChannels != NULL && maxChannels != 0) {
		for (uint32_t i = 0; i < maxChannels; i++)
			outChannels[i] = 0xFFFFFFFFu;
	}
	if (outCluster != NULL)
		*outCluster = 0;

	uint32_t cluster = 0;
	int32_t ret = MatchCluster(info, &cluster);
	if (ret != 0)
		return ret;
	if (cluster == 0)
		ret = -1;
	if (outCluster != NULL)
		*outCluster = cluster;
	if (ret != 0)
		return ret;

	int32_t tz = 0;
	int32_t tzRet = ClusterToTimeZone(cluster, &tz);
	int32_t moodCount = 0;

	for (int32_t slot = 0; slot < 13; slot++) {
		int32_t subId = 0, grp = 0;
		if (MapSlotToRule(slot, &subId, &grp) == 0) {
			if (grp == 4) {
				int32_t r = EvaluateChannelRule(subId, info);
				if (r >= 0) {
					flags[slot] = r;
					if (r == 1)
						moodCount++;
				}
			} else if (grp == 1 && tzRet == 0 && EvaluateChannelRule(9, info) <= 0) {
				flags[slot] = (subId == tz) ? 1 : 0;
			}
		}
	}

	if (moodCount == 0 && EvaluateChannelRule(9, info) <= 0) {
		int32_t defCh = 0;
		if (ClusterToDefaultChannel(info, &defCh) == 0) {
			for (int32_t slot = 0; slot < 13; slot++) {
				int32_t subId = 0, grp = 0;
				if (MapSlotToRule(slot, &subId, &grp) == 0 && grp == 4 && subId == defCh) {
					flags[slot] = 1;
					break;
				}
			}
		}
	}

	uint32_t count = 0;
	for (uint32_t slot = 0; slot < 13; slot++) {
		if (flags[slot] == 1) {
			if (outChannels != NULL && count < maxChannels)
				outChannels[count] = slot;
			count++;
		}
	}
	return (int32_t)count;
}

static inline double NormalCdf(double z)
{
	float e = sce_paf_expf((float)(z * z * -0.5));
	double term = z * (double)e / 2.5066282749176025;
	double sum = term;
	for (int k = 3; k < 200; k += 2) {
		term *= (z * z / (double)k);
		double prev = sum;
		sum += term;
		if (sum == prev)
			return sum + 0.5;
	}
	return (z > 0.0) ? 1.0 : 0.0;
}

static inline double ClampRange(double v, double lo, double hi)
{
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

static double ComputeSensMeKey(int32_t keyIndex, const int32_t *info)
{
	if (info == NULL)
		return -1.0;

	double result = -1.0;
	switch (keyIndex) {
	case 0:
		if (info[55] != 255)
			result = ClampRange((double)info[55], 60.0, 180.0);
		break;
	case 1:
		if (info[9] != 255 && info[6] != 255) {
			double a = (info[9] == 0) ? 20.0 : (double)info[9];
			double b = (info[6] == 0) ? 20.0 : (double)info[6];
			double z = ((a - 50.0) / 16.6 - (b - 50.0) / 16.6) / 1.4142135381698608;
			result = ClampRange(NormalCdf(z) * 100.0, 0.0, 100.0);
		}
		break;
	case 2:
		if (info[83] != 255 && info[57] != 255 && info[18] != 255 &&
		    info[18] > 50 && info[57] < 50 && info[83] < 40) {
			double z = ((double)info[18] - 50.0) / 16.6;
			result = ClampRange((1.0 - NormalCdf(z)) * 100.0, 0.0, 100.0);
		}
		if (result < 0.0 && info[57] != 255 && info[18] != 255) {
			double zScoreA = ((double)info[57] - 45.75878147) / 16.6;
			double probA = NormalCdf(zScoreA);
			double zScoreB = ((double)info[18] - 50.0) / 16.6;
			double probB = NormalCdf(zScoreB);
			result = ClampRange(((1.0 - probA) + (1.0 - probB)) * 100.0 * 0.5, 0.0, 100.0);
		}
		break;
	case 3:
		if (info[17] != 255 && info[17] > 61) {
			double probA = NormalCdf(((double)info[83] - 50.0) / 16.6);
			double probB = NormalCdf(((double)info[27] - 50.0) / 16.6);
			double probC = NormalCdf(((double)info[17] - 50.0) / 16.6);
			result = ClampRange((probA + probB + probC) * 100.0 / 3.0, 0.0, 100.0);
		} else if (info[83] != 255 && info[27] != 255) {
			double probA = NormalCdf(((double)info[83] - 50.0) / 16.6);
			double probB = NormalCdf(((double)info[27] - 50.0) / 16.6);
			result = ClampRange((probA + probB * 2.0) * 100.0 / 3.0, 0.0, 100.0);
		}
		break;
	case 4: {
		bool fastRule = false;
		if (info[22] != 255 && info[57] != 255 && info[55] != 255) {
			if (info[22] > 40 && info[57] < 50 && info[55] > 120)
				fastRule = true;
		}
		if (!fastRule && info[22] != 255 && info[57] != 255 && info[55] != 255 && info[18] != 255) {
			if (info[22] > 35 && info[57] < 30 && info[55] > 120 && info[18] < 30)
				fastRule = true;
		}
		if (fastRule && info[8] != 255) {
			double a = (info[8] == 0) ? 20.0 : (double)info[8];
			double q = 1.0 - NormalCdf((a - 50.0) / 16.6);
			if (q > 1.0)
				result = 100.0;
			else if (q < 0.0)
				result = 80.0;
			else
				result = q * 20.0 + 80.0;
		}
		if (result < 0.0) {
			uint32_t cluster = 0;
			int32_t tz = 0;
			if (MatchCluster(info, &cluster) == 0 && ClusterToTimeZone(cluster, &tz) == 0) {
				switch (tz) {
				case 0:
					if (info[9] != 255 && info[8] != 255) {
						double a = (info[9] == 0) ? 20.0 : (double)info[9];
						double b = (info[8] == 0) ? 20.0 : (double)info[8];
						double z = ((b - 50.0) / 16.6 - (a - 50.0) / 16.6) / 1.4142135381698608;
						double p = NormalCdf(z);
						result = (p > 1.0) ? 50.0 : ((p < 0.0) ? 0.0 : p * 50.0);
					}
					break;
				case 1:
					if (info[12] != 255 && info[19] != 255) {
						double a = (info[12] == 0) ? 20.0 : (double)info[12];
						double z = (((double)info[19] - 50.0) / 16.6 - (a - 50.0) / 16.6) / 1.4142135381698608;
						double p = NormalCdf(z);
						result = (p > 1.0) ? 80.0 : ((p < 0.0) ? 20.0 : p * 60.0 + 20.0);
					}
					break;
				case 2:
					if (info[8] != 255 && info[11] != 255) {
						double a = (info[8] == 0) ? 20.0 : (double)info[8];
						double b = (info[11] == 0) ? 20.0 : (double)info[11];
						double z = ((b - 50.0) / 16.6 - (a - 50.0) / 16.6) / 1.4142135381698608;
						double p = NormalCdf(z);
						result = (p > 1.0) ? 100.0 : ((p < 0.0) ? 40.0 : p * 60.0 + 40.0);
					}
					break;
				case 3:
					if (info[27] != 255) {
						double q = 1.0 - NormalCdf(((double)info[27] - 50.0) / 16.6);
						result = (q > 1.0) ? 100.0 : ((q < 0.0) ? 30.0 : q * 70.0 + 30.0);
					}
					break;
				case 4:
					if (info[11] != 255) {
						double a = (info[11] == 0) ? 20.0 : (double)info[11];
						double p = NormalCdf((a - 50.0) / 16.6);
						result = (p > 1.0) ? 100.0 : ((p < 0.0) ? 60.0 : p * 40.0 + 60.0);
					}
					break;
				default:
					break;
				}
			}
		}
		break;
	}
	default:
		break;
	}
	return result;
}


extern "C" {

const char *SceSensMe_45B246B7(void)
{
	return "1.1.0.20100226";
}

const char *SceSensMe_90E815D2(void)
{
	return "1.01.100322";
}

int32_t SceSensMe_A08C3E30(const void *buf, uint32_t size, int32_t mode, uint32_t *outChannels,
			   uint32_t maxChannels, uint32_t *outCluster)
{
	if (buf == NULL || size == 0)
		return -1;

	SensMeAnalysisData data;
	if (LoadAnalysisData((const uint8_t *)buf, (int32_t)size, &data) != 0)
		return -1;

	int32_t count = ClassifyChannels((const int32_t *)&data, mode, outChannels, maxChannels, outCluster);
	return (count < 0) ? 0 : count;
}

int32_t SceSensMe_9362AB22(const void *buf, uint32_t size)
{
	if (buf == NULL || size == 0)
		return -1;

	SensMeAnalysisData data;
	if (LoadAnalysisData((const uint8_t *)buf, (int32_t)size, &data) != 0)
		return -1;

	return data.bestSabi;
}

int32_t SceSensMe_16E0EFB7(const void *buf, uint32_t size)
{
	if (buf == NULL || size == 0)
		return -1;

	SensMeAnalysisData data;
	if (LoadAnalysisData((const uint8_t *)buf, (int32_t)size, &data) != 0)
		return -1;

	return (data.bpm >= 0) ? data.bpm : 0;
}

int32_t SceSensMe_936ECE67(const void *buf, uint32_t size, double *outKeys, uint32_t count)
{
	SensMeAnalysisData data;
	sce_paf_memset(&data, 0, sizeof(data));

	int32_t status = 0;
	if (buf != NULL && size != 0 && outKeys != NULL) {
		int32_t ret = LoadAnalysisData((const uint8_t *)buf, (int32_t)size, &data);
		switch (ret) {
		case 0:
			for (uint32_t i = 0; i < 5 && i < count; i++)
				outKeys[i] = ComputeSensMeKey((int32_t)i, (const int32_t *)&data);
			break;
		case 1:  status = 1; break;
		case 2:  status = 2; break;
		case 3:  status = 3; break;
		case 4:  status = 4; break;
		default: status = 5; break;
		}
	} else {
		status = 3;
	}
	return status;
}

int32_t SceSensMe_CE5504BE(const void *buf, uint32_t size, int32_t *outBestSabi)
{
	SensMeAnalysisData data;
	sce_paf_memset(&data, 0, sizeof(data));

	int32_t status = 0;
	if (buf != NULL && size != 0 && outBestSabi != NULL) {
		int32_t ret = LoadAnalysisData((const uint8_t *)buf, (int32_t)size, &data);
		switch (ret) {
		case 0:
			*outBestSabi = data.bestSabi;
			break;
		case 1:  status = 1; break;
		case 2:  status = 2; break;
		case 3:  status = 3; break;
		case 4:  status = 4; break;
		default: status = 5; break;
		}
	} else {
		status = 3;
	}
	return status;
}

} /* extern "C" */
