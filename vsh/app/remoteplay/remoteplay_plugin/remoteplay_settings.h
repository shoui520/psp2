/* What Remote Play keeps: the registered PS3 and the application's settings. */
#ifndef REMOTEPLAY_SETTINGS_H
#define REMOTEPLAY_SETTINGS_H

#include <stdint.h>
#include <scetypes.h>
#include "precli/precli.h"

class AppSettings;

class RemotePlaySettings {
public:
	/* how the user last connected */
	enum ConnectMode {
		CONNECT_NONE,
		CONNECT_DIRECT,
		CONNECT_INTERNET,
		CONNECT_INTERNET_GUEST
	};

	RemotePlaySettings();
	virtual ~RemotePlaySettings();

	void Flush();
	bool IsRegistered() const;
	void Reset();

	/* the application's settings, which app_settings_plugin keeps */
	int8_t GetQuality() const;
	void SetQuality(int8_t value);
	int8_t GetPadType() const;
	void SetPadType(int8_t value);
	int8_t GetOmit() const;
	void SetOmit(int8_t value);
	int8_t GetViewSize() const;
	void SetViewSize(int8_t value);
	int8_t GetPsHint() const;
	void SetPsHint(int8_t value);
	int8_t GetFirstHint() const;
	void SetFirstHint(int8_t value);

	void SetRecord(const PrecliRecord *record, const uint8_t *mac, bool save);
	void SetNickname(const char *nickname);

	/* the next revision of the LiveArea frame, which is never 0 */
	void AdvanceRevision()
	{
		uint32_t revision = m_revision + 1;

		if (revision == 0)
			revision++;
		m_revision = revision;
	}

	AppSettings *m_settings;
	/* the LiveArea frame's, which shows the PS3's nickname */
	uint32_t m_revision;
	PrecliRecord m_record;
	int8_t m_connectMode;
	/* this system's address when the PS3 was registered */
	uint8_t m_mac[6];

private:
	int Load();
	int Save();
};

#endif /* REMOTEPLAY_SETTINGS_H */
