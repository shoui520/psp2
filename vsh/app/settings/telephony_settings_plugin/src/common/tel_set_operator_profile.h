#ifndef TEL_SET_OPERATOR_PROFILE_H
#define TEL_SET_OPERATOR_PROFILE_H

#include "tel_common.h"

namespace telephony {
namespace settings {

class TelSetShellServiceClientInterface;

bool IsUseDebugSettings();
bool IsOperatorAtt(TelSetShellServiceClientInterface *client);

class TelSetOperatorProfile {
public:
	TelSetOperatorProfile() {}
	virtual ~TelSetOperatorProfile();

	bool IsShowApnWhenSimLocked(int operatorCode, bool isSimLocked);
	bool IsPermitSimCardLock(int operatorCode, const TelPhoneNumber &phoneNumber);
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_SET_OPERATOR_PROFILE_H */
