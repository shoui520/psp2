/*
 * power_manage_auth_state.cpp: static SharedPtr handle for power_manage auth state
 * (3.650.011-TOOL: __sti__ 0x8122C294).
 */
#include <common/shared_ptr.h>
#include <file/file.h>

namespace power_manage {

static paf::common::SharedPtr<paf::File> s_authStateHandle;

} /* namespace power_manage */
