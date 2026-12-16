#ifndef GAIKAI_CLIENT_STATIC_AUDIO_HEADER_H
#define GAIKAI_CLIENT_STATIC_AUDIO_HEADER_H

#include <stddef.h>
#include <stdint.h>

class StaticAudioHeader {
public:
	StaticAudioHeader();
	~StaticAudioHeader();

	bool init();
	const uint8_t *getData() const;
	size_t getSize() const;
	bool encrypt(const void *inData, size_t size, void *outData);

private:
	const uint8_t *m_data;
	size_t m_size;
};

#endif
