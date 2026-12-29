/*
 * LiveArea XML updater (NPXS10025 0x81007672..0x81007e20).
 */
#include "auto_checkin.h"

#include <kernel/regmgr.h>
#include <std/stdio.h>
#include <std/string.h>
#include "../near_common/near_common_ext.h"

extern "C" {
int SceLiveAreaUtil_31A5E6AB(const char *formatVer, const char **frameXmlStrList,
			     SceSize frameCount, const char *resDirPath,
			     void *opt, const char *titleId);
int SceLiveAreaUtil_876A649B(const char *formatVer, const char **frameXmlStrList,
			     SceSize frameCount, const char *resDirPath,
			     void *opt, const char *titleId);
}

static const char *const s_liveAreaStrings[20][5] = {
	/* 0  JP */ { "\xe4\xbb\x8a\xe3\x81\xbe\xe3\x81\xa7\xe3\x81\xae\xe8\xa8\x98\xe9\x8c\xb2", "\xe3\x82\xa2\xe3\x82\xa4\xe3\x83\x86\xe3\x83\xa0 \xc3\x97 %s", "\xe3\x82\xb2\xe3\x83\xbc\xe3\x83\xa0 \xc3\x97 %s", "\xe3\x83\x97\xe3\x83\xac\xe3\x83\xbc\xe3\x83\xa4\xe3\x83\xbc \xc3\x97 %s", "\xe7\xa7\xbb\xe5\x8b\x95\xe8\xb7\x9d\xe9\x9b\xa2 %s %s" },
	/* 1  EN */ { "Discoveries so far:", "Game Goods \xc3\x97 %s", "Games \xc3\x97 %s", "Players \xc3\x97 %s", "Distance Traveled: %s %s" },
	/* 2  FR */ { "Vos d\xc3\xa9couvertes jusqu'ici :", "\xc3\x89l\xc3\xa9ments \xc3\x97 %s", "Jeux \xc3\x97 %s", "Joueurs \xc3\x97 %s", "Distance parcourue: %s %s" },
	/* 3  ES */ { "Descubiertos hasta ahora", "Objetos \xc3\x97 %s", "Juegos \xc3\x97 %s", "Jugadores \xc3\x97 %s", "Distancia recorrida: %s %s" },
	/* 4  DE */ { "Bisherige Entdeckungen", "Spielobjekte \xc3\x97 %s", "Spiele \xc3\x97 %s", "Spieler \xc3\x97 %s", "Zur\xc3\xbcckgelegte Strecke: %s %s" },
	/* 5  IT */ { "Le tue scoperte finora", "Oggetti gioco \xc3\x97 %s", "Giochi \xc3\x97 %s", "Giocatori \xc3\x97 %s", "Distanza percorsa: %s %s" },
	/* 6  NL */ { "Je ontdekkingen tot zover:", "Game-goodies \xc3\x97 %s", "Games \xc3\x97 %s", "Spelers \xc3\x97 %s", "Afgelegde afstand: %s %s" },
	/* 7  PT */ { "Descobertas at\xc3\xa9 agora:", "Itens de Jogo \xc3\x97 %s", "Jogos \xc3\x97 %s", "Jogadores \xc3\x97 %s", "Dist\xc3\xa2ncia Percorrida: %s %s" },
	/* 8  RU */ { "\xd0\x92\xd0\xb0\xd1\x88\xd0\xb8 \xd0\xbd\xd0\xb0\xd1\x85\xd0\xbe\xd0\xb4\xd0\xba\xd0\xb8 \xd0\xb4\xd0\xbe \xd1\x8d\xd1\x82\xd0\xbe\xd0\xb3\xd0\xbe \xd0\xbc\xd0\xbe\xd0\xbc\xd0\xb5\xd0\xbd\xd1\x82\xd0\xb0:", "\xd0\x98\xd0\xb3\xd1\x80\xd0\xbe\xd0\xb2\xd1\x8b\xd0\xb5 \xd1\x82\xd0\xbe\xd0\xb2\xd0\xb0\xd1\x80\xd1\x8b \xc3\x97 %s", "\xd0\x98\xd0\xb3\xd1\x80\xd1\x8b \xc3\x97 %s", "\xd0\x98\xd0\xb3\xd1\x80\xd0\xbe\xd0\xba\xd0\xb8 \xc3\x97 %s", "\xd0\x9f\xd1\x80\xd0\xbe\xd0\xb9\xd0\xb4\xd0\xb5\xd0\xbd\xd0\xbd\xd1\x8b\xd0\xb9 \xd0\xbf\xd1\x83\xd1\x82\xd1\x8c: %s %s" },
	/* 9  KO */ { "\xec\xa7\x80\xea\xb8\x88\xea\xb9\x8c\xec\xa7\x80\xec\x9d\x98 \xea\xb8\xb0\xeb\xa1\x9d", "\xec\x95\x84\xec\x9d\xb4\xed\x85\x9c \xc3\x97 %s", "\xea\xb2\x8c\xec\x9e\x84 \xc3\x97 %s", "\xed\x94\x8c\xeb\xa0\x88\xec\x9d\xb4\xec\x96\xb4 \xc3\x97 %s", "\xec\x9d\xb4\xeb\x8f\x99\xea\xb1\xb0\xeb\xa6\xac %s %s" },
	/* 10 ZH-T */ { "\xe7\x9b\xae\xe5\x89\x8d\xe7\x82\xba\xe6\xad\xa2\xe7\x9a\x84\xe7\xb4\x80\xe9\x8c\x84", "\xe9\x81\x93\xe5\x85\xb7 \xc3\x97 %s", "\xe9\x81\x8a\xe6\x88\xb2 \xc3\x97 %s", "\xe7\x8e\xa9\xe8\x80\x85 \xc3\x97 %s", "\xe7\xa7\xbb\xe5\x8b\x95\xe8\xb7\x9d\xe9\x9b\xa2 %s %s" },
	/* 11 ZH-S */ { "\xe7\x9b\xae\xe5\x89\x8d\xe4\xb8\xba\xe6\xad\xa2\xe7\x9a\x84\xe8\xae\xb0\xe5\xbd\x95", "\xe9\x81\x93\xe5\x85\xb7 \xc3\x97 %s", "\xe6\xb8\xb8\xe6\x88\x8f \xc3\x97 %s", "\xe7\x8e\xa9\xe5\xae\xb6 \xc3\x97 %s", "\xe7\xa7\xbb\xe5\x8a\xa8\xe8\xb7\x9d\xe7\xa6\xbb %s %s" },
	/* 12 FI */ { "T\xc3\xa4h\xc3\xa4nastiset l\xc3\xb6yd\xc3\xb6t:", "Pelitavarat \xc3\x97 %s", "Pelit \xc3\x97 %s", "Pelaajat \xc3\x97 %s", "Kuljettu matka: %s %s" },
	/* 13 SV */ { "Dina uppt\xc3\xa4ckter hittills", "Spelgods \xc3\x97 %s", "Spel \xc3\x97 %s", "Spelare \xc3\x97 %s", "F\xc3\xa4rdavst\xc3\xa5nd: %s %s" },
	/* 14 DA */ { "Dine opdagelser indtil nu:", "Spilgenstande \xc3\x97 %s", "Spil \xc3\x97 %s", "Spillere \xc3\x97 %s", "Afstand tilbagelagt: %s %s" },
	/* 15 NO */ { "Oppdagelsene dine s\xc3\xa5 langt:", "Spillgodsaker \xc3\x97 %s", "Spill \xc3\x97 %s", "Spillere \xc3\x97 %s", "Distanse tilbakelagt: %s %s" },
	/* 16 PL */ { "Dotychczasowe odkrycia:", "Elementy gry \xc3\x97 %s", "Gry \xc3\x97 %s", "Gracze \xc3\x97 %s", "Pokonana odleg\xc5\x82o\xc5\x9b\xc4\x87: %s %s" },
	/* 17 PT-BR */ { "Descobertas at\xc3\xa9 agora:", "Produtos \xc3\x97 %s", "Jogos \xc3\x97 %s", "Jogadores \xc3\x97 %s", "Dist\xc3\xa2ncia percorrida: %s %s" },
	/* 18 EN-GB */ { "Discoveries so far:", "Game Goods \xc3\x97 %s", "Games \xc3\x97 %s", "Players \xc3\x97 %s", "Distance Travelled: %s %s" },
	/* 19 TR */ { "\xc5\x9eimdiye kadar ki ke\xc5\x9fifler:", "Oyun E\xc5\x9fyalar\xc4\xb1 \xc3\x97 %s", "Oyunlar\xc4\xb1 \xc3\x97 %s", "Oyuncular \xc3\x97 %s", "Kat edilen Mesafe: %s %s" },
};

static const char *const s_liveAreaUnits[20][3] = {
	/* 0  JP */ { "km", "\xe3\x83\x9e\xe3\x82\xa4\xe3\x83\xab", "\xe3\x83\x9e\xe3\x82\xa4\xe3\x83\xab" },
	/* 1  EN */ { "km", "miles", "mile" },
	/* 2  FR */ { "km", "miles", "mile" },
	/* 3  ES */ { "km", "millas", "milla" },
	/* 4  DE */ { "km", "Meilen", "Meile" },
	/* 5  IT */ { "km", "miglia", "miglio" },
	/* 6  NL */ { "km", "mijl", "mijl" },
	/* 7  PT */ { "km", "milhas", "milha" },
	/* 8  RU */ { "\xd0\xba\xd0\xbc", "\xd0\xbc\xd0\xb8\xd0\xbb\xd0\xb8", "\xd0\xbc\xd0\xb8\xd0\xbb\xd1\x8f" },
	/* 9  KO */ { "km", "miles", "mile" },
	/* 10 ZH-T */ { "km", "miles", "mile" },
	/* 11 ZH-S */ { "km", "miles", "mile" },
	/* 12 FI */ { "km", "mailia", "maili" },
	/* 13 SV */ { "km", "miles", "mile" },
	/* 14 DA */ { "km", "mil", "mil" },
	/* 15 NO */ { "km", "miles", "mile" },
	/* 16 PL */ { "km", "mile", "mila" },
	/* 17 PT-BR */ { "km", "milhas", "milha" },
	/* 18 EN-GB */ { "km", "miles", "mile" },
	/* 19 TR */ { "km", "mil", "mil" },
};

/* 0x81007672 */
static int sendLiveAreaFrames(const char **lines, bool async)
{
	char *buf = new char[10240];
	if (buf == NULL)
		return -1;

	const char *frames[5];
	for (SceUInt32 i = 0; i < 5; ++i) {
		frames[i] = NULL;
		int frameNum = 0;
		int itemIdx = 0;
		switch (i) {
		case 0: frameNum = 1; itemIdx = 0; break;
		case 1: frameNum = 2; itemIdx = 1; break;
		case 2: frameNum = 3; itemIdx = 2; break;
		case 3: frameNum = 4; itemIdx = 3; break;
		case 4: frameNum = 5; itemIdx = 4; break;
		}
		if (i == 0) {
			sce_paf_snprintf(buf, 10240,
				"<frame id=\"frame1\" multi=\"o\" autoflip=\"0\"><liveitem><text origin=\"frame\" align=\"left\" valign=\"bottom\" text-align=\"left\" text-valign=\"bottom\" margin-left=\"26\" margin-bottom=\"0\" word-wrap=\"off\" line-space=\"0\"><str size=\"18\" color=\"#351c02\">%s</str></text></liveitem></frame>",
				lines[i]);
		} else {
			sce_paf_snprintf(buf, 10240,
				"<frame id=\"frame%d\" multi=\"o\" autoflip=\"0\" ><liveitem><background align=\"right\" valign=\"center\" width=\"464\">item_line.png</background><image origin=\"frame\" x=\"-188\">item%02d.png</image><text origin=\"image\" align=\"outside-right\" text-align=\"left\" margin-left=\"8\" word-wrap=\"off\" line-space=\"0\"><str size=\"19\" bold=\"on\" color=\"#351c02\">%s</str></text></liveitem></frame>",
				frameNum, itemIdx, lines[i]);
		}
		SceSize len = sce_paf_strlen(buf) + 1;
		char *copy = new char[len];
		if (copy != NULL)
			sce_paf_strncpy(copy, buf, len);
		frames[i] = copy;
	}

	int ret;
	if (async) {
		ret = SceLiveAreaUtil_31A5E6AB("01.00", frames, 5,
			"vs0:app/NPXS10000/sce_sys/livearea/contents", NULL, "NPXS10000");
	} else {
		ret = SceLiveAreaUtil_876A649B("01.00", frames, 5,
			"vs0:app/NPXS10000/sce_sys/livearea/contents", NULL, "NPXS10000");
	}

	delete[] buf;
	for (int i = 0; i < 5; ++i) {
		delete[] frames[i];
		frames[i] = NULL;
	}
	return ret;
}

/* 0x810077d8 */
static int formatLiveAreaLines(const NearLiveAreaStats *stats, paf::string outLines[5])
{
	int language = 0;
	int ret = sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "language", &language);
	if (ret != 0)
		return ret;

	char country[3] = { 0 };
	ret = sceRegMgrGetKeyStr("/CONFIG/NP", "country", country, sizeof(country));
	if (ret != 0)
		return ret;

	outLines[0] = s_liveAreaStrings[language][0];

	int items = stats->numItems > 9999 ? 9999 : stats->numItems;
	paf::string numStr = nearFormatLocaleInt(items, language, paf::string(country));
	outLines[1] = near_common::formatString(s_liveAreaStrings[language][1], numStr.c_str());

	int titles = stats->numTitles > 9999 ? 9999 : stats->numTitles;
	numStr = nearFormatLocaleInt(titles, language, paf::string(country));
	outLines[2] = near_common::formatString(s_liveAreaStrings[language][2], numStr.c_str());

	int users = stats->numUsers > 9999 ? 9999 : stats->numUsers;
	numStr = nearFormatLocaleInt(users, language, paf::string(country));
	outLines[3] = near_common::formatString(s_liveAreaStrings[language][3], numStr.c_str());

	int unitIdx = 0;
	int dist;
	if (stats->useMiles != 0) {
		dist = (int)((float)stats->distanceMeters * 0.00062f);
		unitIdx = (dist == 1) ? 2 : 1;
	} else {
		dist = (int)((float)stats->distanceMeters * 0.001f);
		unitIdx = 0;
	}
	if (dist > 999999)
		dist = 999999;

	numStr = nearFormatLocaleInt(dist, language, paf::string(country));
	outLines[4] = near_common::formatString(s_liveAreaStrings[language][4],
		numStr.c_str(), s_liveAreaUnits[language][unitIdx]);
	return 0;
}

/* 0x81007c2a */
int nearUpdateLiveArea(const NearLiveAreaUpdateParam *param)
{
	paf::string lines[5];
	NearLiveAreaStats stats;
	stats.numItems = param->numItems;
	stats.numTitles = param->numTitles;
	stats.numUsers = param->numUsers;
	stats.distanceMeters = param->distanceMeters;
	stats.useMiles = param->useMiles;

	int ret = formatLiveAreaLines(&stats, lines);
	if (ret != 0)
		return ret;

	const char *ptrs[5];
	for (int i = 0; i < 5; ++i)
		ptrs[i] = lines[i].c_str();
	return sendLiveAreaFrames(ptrs, param->async);
}
