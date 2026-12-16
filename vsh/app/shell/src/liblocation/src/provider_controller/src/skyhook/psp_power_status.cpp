#include "wps_spi.h"

extern "C" int sceLocationGetPowerSupply(int *outSupply);

namespace WPS {
namespace SPI {

/* vtable 0x810813cc */
class PspPowerStatus : public PowerStatus {
public:
	PspPowerStatus()
		: _logger("WPS.SPI.PspPowerStatus")
	{
	}

	/* 0x8103c07c / 0x8103c138 */
	virtual ~PspPowerStatus() {}

	/* 0x8103c0b4 */
	virtual State getPowerStatus()
	{
		int supply;
		int ret = sceLocationGetPowerSupply(&supply);
		if (ret < 0) {
			_logger.warn("sceLocationGetPowerSupply failed: %x", ret);
			return POWER_UNKNOWN;
		}
		if (supply == 0 || supply == 1) {
			_logger.debug("on battery power");
			return POWER_BATTERY;
		}
		if (supply == 2) {
			_logger.debug("on external power");
			return POWER_EXTERNAL;
		}
		_logger.error("received unknown power status type: %d", supply);
		return POWER_UNKNOWN;
	}

private:
	Logger _logger;
};

/* 0x8100f8d4 */
PowerStatus *PowerStatus::newInstance()
{
	return new PspPowerStatus();
}

} /* namespace SPI */
} /* namespace WPS */
