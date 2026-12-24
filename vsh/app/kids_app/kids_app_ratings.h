/*
 * The rating organisations' marks: the name of each, its icon in the resource and the parental
 * control level it takes. Every file that includes this header has tables of its own.
 */
#ifndef KIDS_APP_RATINGS_H
#define KIDS_APP_RATINGS_H

#include <stddef.h>
#include <stdint.h>
#include <versatileparam/idparam.h>

/* a rating mark; a table ends with one without a name */
class KidsAppRating {
public:
	const char *name;
	paf::IDParam icon;
	int32_t level;
};

static KidsAppRating s_ratingsCero[] = {
	{ "cero_a", paf::IDParam((uint32_t)0x0C71F4EB), 3 },
	{ "cero_b", paf::IDParam((uint32_t)0x985F1FF2), 5 },
	{ "cero_c", paf::IDParam((uint32_t)0x4849717A), 7 },
	{ "cero_d", paf::IDParam((uint32_t)0xE5B66A69), 8 },
	{ "cero_z", paf::IDParam((uint32_t)0x33B7718D), 9 },
	{ NULL, paf::IDParam(), 0 }
};

static KidsAppRating s_ratingsEsrb[] = {
	{ "esrb_c", paf::IDParam((uint32_t)0xC73C3B7B), 2 },
	{ "esrb_e", paf::IDParam((uint32_t)0x7ED542AC), 3 },
	{ "esrb_e10", paf::IDParam((uint32_t)0xF9B9131E), 4 },
	{ "esrb_t", paf::IDParam((uint32_t)0x842E856E), 5 },
	{ "esrb_m", paf::IDParam((uint32_t)0xBABF2FF4), 9 },
	{ "esrb_a", paf::IDParam((uint32_t)0xD837E6DC), 10 },
	{ NULL, paf::IDParam(), 0 }
};

static KidsAppRating s_ratingsPegi[] = {
	{ "pegi_3", paf::IDParam((uint32_t)0x102655DD), 2 },
	{ "pegi_7", paf::IDParam((uint32_t)0x6176E82D), 3 },
	{ "pegi_12", paf::IDParam((uint32_t)0x1A81A453), 5 },
	{ "pegi_16", paf::IDParam((uint32_t)0xE25CE4A5), 7 },
	{ "pegi_18", paf::IDParam((uint32_t)0x5AB20749), 9 },
	{ NULL, paf::IDParam(), 0 }
};

static KidsAppRating s_ratingsPegiPt[] = {
	{ "pegip_4", paf::IDParam((uint32_t)0x2010BB43), 2 },
	{ "pegip_6", paf::IDParam((uint32_t)0x4123D8E1), 3 },
	{ "pegip_12", paf::IDParam((uint32_t)0x79D3135F), 5 },
	{ "pegip_16", paf::IDParam((uint32_t)0xFC3F9DB6), 7 },
	{ "pegip_18", paf::IDParam((uint32_t)0xD4168B2A), 9 },
	{ NULL, paf::IDParam(), 0 }
};

static KidsAppRating s_ratingsUsk[] = {
	{ "usk_0", paf::IDParam((uint32_t)0x99AF14A4), 1 },
	{ "usk_6", paf::IDParam((uint32_t)0x76F1E52F), 3 },
	{ "usk_12", paf::IDParam((uint32_t)0x255DB374), 5 },
	{ "usk_16", paf::IDParam((uint32_t)0xC3F88D3C), 7 },
	{ "usk_18", paf::IDParam((uint32_t)0x55B60018), 9 },
	{ NULL, paf::IDParam(), 0 }
};

static KidsAppRating s_ratingsCb[] = {
	{ "cb_g", paf::IDParam((uint32_t)0x8472F047), 1 },
	{ "cb_pg", paf::IDParam((uint32_t)0xCC894D17), 3 },
	{ "cb_m", paf::IDParam((uint32_t)0x2F8B3542), 7 },
	{ "cb_ma", paf::IDParam((uint32_t)0xCEE06EBC), 8 },
	{ "cb_r", paf::IDParam((uint32_t)0xFE7DB74C), 9 },
	{ NULL, paf::IDParam(), 0 }
};

static KidsAppRating s_ratingsOflc[] = {
	{ "oflc_g", paf::IDParam((uint32_t)0x0A742406), 1 },
	{ "oflc_pg", paf::IDParam((uint32_t)0x90B62534), 3 },
	{ "oflc_m", paf::IDParam((uint32_t)0xDF95B654), 7 },
	{ "oflc_13", paf::IDParam((uint32_t)0xBCDC3F1E), 7 },
	{ "oflc_16", paf::IDParam((uint32_t)0x578DF3A0), 9 },
	{ "oflc_18", paf::IDParam((uint32_t)0xD6702CE7), 9 },
	{ NULL, paf::IDParam(), 0 }
};

static KidsAppRating s_ratingsPcpb[] = {
	{ "pcpb_0", paf::IDParam((uint32_t)0x71DAD560), 1 },
	{ "pcpb_6", paf::IDParam((uint32_t)0xAF4533DD), 3 },
	{ "pcpb_12", paf::IDParam((uint32_t)0xE0EE9E17), 5 },
	{ "pcpb_16", paf::IDParam((uint32_t)0x69869720), 7 },
	{ "pcpb_18", paf::IDParam((uint32_t)0x562B133C), 9 },
	{ NULL, paf::IDParam(), 0 }
};

static KidsAppRating s_ratingsGrb[] = {
	{ "grb_a", paf::IDParam((uint32_t)0xBC3BCAEC), 3 },
	{ "grb_12", paf::IDParam((uint32_t)0xFEC92D95), 5 },
	{ "grb_15", paf::IDParam((uint32_t)0x20583351), 7 },
	{ "grb_18", paf::IDParam((uint32_t)0x428580B7), 9 },
	{ NULL, paf::IDParam(), 0 }
};

static KidsAppRating s_ratingsIdb[] = {
	{ "idb_0", paf::IDParam((uint32_t)0xBD353BF4), 1 },
	{ "idb_6", paf::IDParam((uint32_t)0xC3A6E76D), 3 },
	{ "idb_12", paf::IDParam((uint32_t)0xF09E4052), 5 },
	{ "idb_15", paf::IDParam((uint32_t)0x3DB03805), 7 },
	{ "idb_18", paf::IDParam((uint32_t)0xF15768FF), 9 },
	{ NULL, paf::IDParam(), 0 }
};

static KidsAppRating s_ratingsMda[] = {
	{ "mda_16", paf::IDParam((uint32_t)0xA0F4C8AD), 7 },
	{ "mda_18", paf::IDParam((uint32_t)0xCCF9B745), 9 },
	{ NULL, paf::IDParam(), 0 }
};

static KidsAppRating s_ratingsPsm[] = {
	{ "psm_3", paf::IDParam((uint32_t)0xB26E6BDD), 2 },
	{ "psm_7", paf::IDParam((uint32_t)0x5B554092), 3 },
	{ "psm_12", paf::IDParam((uint32_t)0xBF476150), 5 },
	{ "psm_16", paf::IDParam((uint32_t)0x5317DA17), 7 },
	{ "psm_18", paf::IDParam((uint32_t)0x12B916ED), 9 },
	{ NULL, paf::IDParam(), 0 }
};

#endif
