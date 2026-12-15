#include "stitch_core_internal.h"

VtCamera::VtCamera()
	: m_currentIdx(0),
	  m_prevIdx(2),
	  m_resolution(1),
	  m_autoISO(true),
	  m_autoWB(true) {
	m_memBufs = new VtCameraMemBuf[3];
	for (int i = 0; i < 3; ++i) {
		memset(&m_memBufs[i], 0, sizeof(VtCameraMemBuf));
		m_memBufs[i].uid = -1;
	}
	m_readBufs = new SceCameraRead[3];
	for (int i = 0; i < 3; ++i) {
		memset(&m_readBufs[i], 0, sizeof(SceCameraRead));
	}
}

VtCamera *VtCamera::GetInstance() {
	static VtCamera s_instance;
	return &s_instance;
}

void VtCamera::Init() {
	for (int i = 0; i < 3; ++i) {
		m_memBufs[i].type = SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RWDATA;
		m_memBufs[i].size = 0x12C000;
		m_memBufs[i].align = 0x40000;
		m_memBufs[i].size = StitchAlignUp(0x12C000, 0x40000);
		m_memBufs[i].uid = sceKernelAllocMemBlock(
			"CameraBuffer", m_memBufs[i].type, m_memBufs[i].size, NULL);
		sceKernelGetMemBlockBase(m_memBufs[i].uid, &m_memBufs[i].base);
	}

	SceCameraInfo info;
	memset(&info, 0, sizeof(info));
	info.sizeThis = sizeof(SceCameraInfo);
	info.wPriority = SCE_CAMERA_PRIORITY_SHARE;
	info.wFormat = SCE_CAMERA_FORMAT_YUV422_TO_ABGR;
	info.wResolution = SCE_CAMERA_RESOLUTION_VGA;
	info.wFramerate = SCE_CAMERA_FRAMERATE_60;
	info.wRange = SCE_CAMERA_DATA_RANGE_FULL;
	info.wBuffer = SCE_CAMERA_BUFFER_SETBYREAD;
	sceCameraOpen(SCE_CAMERA_DEVICE_BACK, &info);
	m_resolution = info.wResolution;
	sceCameraStart(SCE_CAMERA_DEVICE_BACK);
	sceSysmoduleLoadModule(SCE_SYSMODULE_SHUTTER_SOUND);

	bool autoISO = m_autoISO;
	bool autoWB = m_autoWB;
	if (autoISO && autoWB) {
		sceCameraSetAutoControlHold(SCE_CAMERA_DEVICE_BACK, 0);
	} else {
		sceCameraSetAutoControlHold(SCE_CAMERA_DEVICE_BACK, 1);
		if (autoISO)
			sceCameraSetISO(SCE_CAMERA_DEVICE_BACK, 1);
		if (autoWB)
			sceCameraSetWhiteBalance(SCE_CAMERA_DEVICE_BACK, 0);
	}
	m_autoISO = autoISO;
	m_autoWB = autoWB;
}

void VtCamera::Term() {
	sceSysmoduleUnloadModule(SCE_SYSMODULE_SHUTTER_SOUND);
	sceCameraStop(SCE_CAMERA_DEVICE_BACK);
	sceCameraClose(SCE_CAMERA_DEVICE_BACK);
	for (int i = 0; i < 3; ++i) {
		if (m_memBufs[i].uid >= 0) {
			sceKernelFreeMemBlock(m_memBufs[i].uid);
			m_memBufs[i].uid = -1;
		}
	}
}

void VtCamera::Read() {
	if (sceCameraIsActive(SCE_CAMERA_DEVICE_BACK) == 1) {
		int nextIdx = (m_currentIdx + 1) % 3;
		SceCameraRead &readInfo = m_readBufs[nextIdx];
		memset(&readInfo, 0, sizeof(SceCameraRead));
		readInfo.sizeThis = sizeof(SceCameraRead);
		readInfo.dwMode = SCE_CAMERA_READ_MODE_WAIT_NEXTFRAME_OFF;
		readInfo.dwExposureTimeMode = SCE_CAMERA_READ_GET_EXPOSURE_TIME_OFF;
		readInfo.sizeIBase = m_memBufs[nextIdx].size;
		readInfo.pvIBase = m_memBufs[nextIdx].base;
		sceCameraRead(SCE_CAMERA_DEVICE_BACK, &readInfo);
		if (readInfo.dwStatus == 0) {
			m_prevIdx = m_currentIdx;
			m_currentIdx = nextIdx;
		}
	}
}

int VtCamera::MapGxmMemory() {
	int ret = 0;
	for (int i = 0; i < 3; ++i) {
		m_memBufs[i].mapped = 1;
		ret = sceGxmMapMemory(m_memBufs[i].base, m_memBufs[i].size, SCE_GXM_MEMORY_ATTRIB_READ);
	}
	return ret;
}

int VtCamera::UnmapGxmMemory() {
	int ret = 0;
	for (int i = 0; i < 3; ++i) {
		ret = sceGxmUnmapVertexUsseMemory(m_memBufs[i].base);
	}
	return ret;
}

void *VtCamera::GetCurrentBuffer() {
	return m_memBufs[m_prevIdx].base;
}

uint64_t VtCamera::GetCurrentTimestamp() {
	return m_readBufs[m_prevIdx].qwTimestamp;
}

double VtCamera::GetEV() {
	int level = 0;
	sceCameraGetEV(SCE_CAMERA_DEVICE_BACK, &level);
	double ev = 0.0;
	switch (level) {
	case SCE_CAMERA_ATTRIBUTE_EV_PLUS_2:    ev = 2.0; break;
	case SCE_CAMERA_ATTRIBUTE_EV_PLUS_1_7:  ev = 1.7; break;
	case SCE_CAMERA_ATTRIBUTE_EV_PLUS_1_5:  ev = 1.5; break;
	case SCE_CAMERA_ATTRIBUTE_EV_PLUS_1_3:  ev = 1.3; break;
	case SCE_CAMERA_ATTRIBUTE_EV_PLUS_1:    ev = 1.0; break;
	case SCE_CAMERA_ATTRIBUTE_EV_PLUS_0_7:  ev = 0.7; break;
	case SCE_CAMERA_ATTRIBUTE_EV_PLUS_0_5:  ev = 0.5; break;
	case SCE_CAMERA_ATTRIBUTE_EV_PLUS_0_3:  ev = 0.3; break;
	case SCE_CAMERA_ATTRIBUTE_EV_0:         ev = 0.0; break;
	case SCE_CAMERA_ATTRIBUTE_EV_MINUS_0_3: ev = -0.3; break;
	case SCE_CAMERA_ATTRIBUTE_EV_MINUS_0_5: ev = -0.5; break;
	case SCE_CAMERA_ATTRIBUTE_EV_MINUS_0_7: ev = -0.7; break;
	case SCE_CAMERA_ATTRIBUTE_EV_MINUS_1:   ev = -1.0; break;
	case SCE_CAMERA_ATTRIBUTE_EV_MINUS_1_3: ev = -1.3; break;
	case SCE_CAMERA_ATTRIBUTE_EV_MINUS_1_5: ev = -1.5; break;
	case SCE_CAMERA_ATTRIBUTE_EV_MINUS_1_7: ev = -1.7; break;
	case SCE_CAMERA_ATTRIBUTE_EV_MINUS_2:   ev = -2.0; break;
	default: break;
	}
	return ev;
}

void VtCamera::GetResolution(int *width, int *height) {
	switch (m_resolution) {
	case SCE_CAMERA_RESOLUTION_VGA:   *width = 640; *height = 480; break;
	case SCE_CAMERA_RESOLUTION_QVGA:  *width = 320; *height = 240; break;
	case SCE_CAMERA_RESOLUTION_QQVGA: *width = 160; *height = 120; break;
	case SCE_CAMERA_RESOLUTION_CIF:   *width = 352; *height = 288; break;
	case SCE_CAMERA_RESOLUTION_QCIF:  *width = 176; *height = 144; break;
	case SCE_CAMERA_RESOLUTION_PSP1:  *width = 480; *height = 272; break;
	case SCE_CAMERA_RESOLUTION_NGP1:  *width = 640; *height = 360; break;
	default: break;
	}
}

VtCamera::~VtCamera() {
	delete[] m_readBufs;
	m_readBufs = NULL;
	delete[] m_memBufs;
	m_memBufs = NULL;
}
