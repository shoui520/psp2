#ifndef MANX_GLOBAL_STORAGE_H
#define MANX_GLOBAL_STORAGE_H

namespace Manx {

struct GlobalStorage {
	unsigned char sharedMemoryArea[0x1a0];
	unsigned char pipeArea[0xe60];

	bool init();
	static GlobalStorage *get();
};

} // namespace Manx

#endif /* MANX_GLOBAL_STORAGE_H */
