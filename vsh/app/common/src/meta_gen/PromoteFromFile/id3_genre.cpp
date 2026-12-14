/*
 * ID3 genre names, shared by the audio promoters. The original links this after the
 * ID3 parser in Mp3Promoter and AACPromoter (SceMp3Promoter 0x81001AAC..0x81001B50) and
 * after the text encoding converter in RiffPromoter (0x810069D8); no debug record names
 * the file (ours).
 */
#include "music_promoter_common.h"
#include <std/stdlib.h>
#include <std/ctype.h>

namespace metagen {

static const char *const s_id3Genres[148] = {
	"Blues", "Classic Rock", "Country", "Dance", "Disco", "Funk", "Grunge", "Hip-Hop",
	"Jazz", "Metal", "New Age", "Oldies", "Other", "Pop", "R&B", "Rap",
	"Reggae", "Rock", "Techno", "Industrial", "Alternative", "Ska", "Death Metal", "Pranks",
	"Soundtrack", "Euro-Techno", "Ambient", "Trip-Hop", "Vocal", "Jazz+Funk", "Fusion", "Trance",
	"Classical", "Instrumental", "Acid", "House", "Game", "Sound Clip", "Gospel", "Noise",
	"AlternRock", "Bass", "Soul", "Punk", "Space", "Meditative", "Instrumental Pop", "Instrumental Rock",
	"Ethnic", "Gothic", "Darkwave", "Techno-Industrial", "Electronic", "Pop-Folk", "Eurodance", "Dream",
	"Southern Rock", "Comedy", "Cult", "Gangsta", "Top 40", "Christian Rap", "Pop/Funk", "Jungle",
	"Native American", "Cabaret", "New Wave", "Psychadelic", "Rave", "Showtunes", "Trailer", "Lo-Fi",
	"Tribal", "Acid Punk", "Acid Jazz", "Polka", "Retro", "Musical", "Rock & Roll", "Hard Rock",
	"Folk", "Folk/Rock", "National Folk", "Swing", "Fast-Fusion", "Bebob", "Latin", "Revival",
	"Celtic", "Bluegrass", "Avantgarde", "Gothic Rock", "Progressive Rock", "Psychedelic Rock", "Symphonic Rock", "Slow Rock",
	"Big Band", "Chorus", "Easy Listening", "Acoustic", "Humour", "Speech", "Chanson", "Opera",
	"Chamber Music", "Sonata", "Symphony", "Booty Bass", "Primus", "Porn Groove", "Satire", "Slow Jam",
	"Club", "Tango", "Samba", "Folklore", "Ballad", "Power Ballad", "Phythmic Soul", "Freestyle",
	"Duet", "Punk Rock", "Drum Solo", "A Cappella", "Euro-House", "Dance Hall", "Goa", "Drum & Bass",
	"Club-House", "Hardcore", "Terror", "Indie", "BritPop", "Negerpunk", "Polsk Punk", "Beat",
	"Christian Gangsta Rap", "Heavy Metal", "Black Metal", "Crossover", "Contemporary Christian", "Christian Rock", "Merengue", "Salsa",
	"Thrash Metal", "Anime", "JPop", "Synthpop",
};

static const char *const s_id3JapaneseGenres[8] = {
	"Heavy Rock(J)",
	"Doom Rock(J)",
	"J-POP(J)",
	"Seiyu(J)",
	"Tecno Ambient(J)",
	"Moemoe(J)",
	"Tokusatsu(J)",
	"Anime(J)",
};

const char *GetId3GenreName(int32_t genreId)
{
	if (genreId >= 0 && genreId <= 147)
		return s_id3Genres[genreId];
	if (genreId >= 248 && genreId <= 255)
		return s_id3JapaneseGenres[genreId - 248];
	return NULL;
}

const char *ParseId3Genre(const char **inOutStr)
{
	const char *p = *inOutStr;
	if (*p != '(')
		return NULL;

	*inOutStr = p + 1;
	if (p[1] == '(')
		return NULL;

	if ((sce_paf_look_ctype_table(p[1]) & 4) == 0) {
		*inOutStr = p;
		return NULL;
	}

	int32_t id = sce_paf_atoi(*inOutStr);
	const char *name = GetId3GenreName(id);
	if (name != NULL)
		return name;

	--(*inOutStr);
	return NULL;
}

} /* namespace metagen */
