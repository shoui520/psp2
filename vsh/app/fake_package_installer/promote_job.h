/*
 * fake_package_installer (vs0:app/NPXS10031/eboot.bin): PromotePkg job
 * declaration shared across promote_job.cpp, batch_util.cpp, fs_view.cpp,
 * and mtp_host_view.cpp.
 */
#ifndef FPKG_PROMOTE_JOB_H
#define FPKG_PROMOTE_JOB_H

#include "fpkg_common.h"

class PromotePkg : public paf::job::JobItem {
public:
	PromotePkg(const paf::string &name, const paf::string &filePath,
		   bool isInstall, FpkgPromoteCallback callback,
		   FpkgPromoteReadCallback readCb);
	virtual ~PromotePkg();
	virtual int32_t Run();
	virtual void Finish(int32_t result);

private:
	int32_t m_result;			/* +0x1C */
	paf::string m_name;			/* +0x20 */
	paf::string m_filePath;			/* +0x2C */
	paf::string m_workDir;			/* +0x38 */
	bool m_isInstall;			/* +0x44 */
	bool m_workDirMounted;			/* +0x45 */
	bool m_removeWorkDir;			/* +0x46 */
	FpkgPromoteCallback m_callback;		/* +0x48 */
	FpkgPromoteReadCallback m_readCb;	/* +0x4C */
	char m_mountPoint[16];			/* +0x50 */
};

#endif /* FPKG_PROMOTE_JOB_H */
