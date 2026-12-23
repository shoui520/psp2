/* sce_sys/livearea/contents/template.xml: what an application's live area shows. */
#ifndef CHECKER_PUB_LIVE_AREA_TEMPLATE_H
#define CHECKER_PUB_LIVE_AREA_TEMPLATE_H

#include <std/vector>
#include "pub_stream.h"

/* the texts are its own */
struct LiveAreaTemplate {
	LiveAreaTemplate()
	{
		clear();
	}
	~LiveAreaTemplate()
	{
		clear();
	}

	void clear();

	char m_style[16];
	char m_formatVersion[8];
	paf::vector<char *> m_images;
	paf::vector<char *> m_targets;
	paf::vector<char *> m_frames;
};

class CLiveAreaTemplate {
public:
	/* one that is not strict may lack its background and gate */
	CLiveAreaTemplate(CStream *stream, bool isLax);
	virtual ~CLiveAreaTemplate()
	{
	}

	int getImageNum() const;
	const char *getImage(int index) const;
	int getTargetNum() const;
	const char *getTarget(int index) const;
	int getFrameNum() const;
	const char *getFrame(int index) const;

	bool m_isValid;
	LiveAreaTemplate m_template;
};

#endif
