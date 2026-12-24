/* What authorizes a session: its key, its first vector and the PREMO-Auth header. */
#include <skeleton.h>
#include "precli.h"

/* PLACEHOLDER: cryptographic routine, deferred: makes the session's vector and key */
STUB_VOID(precliAuthInit, (PrecliAuth *auth, const PrecliRecord *record))

/* PLACEHOLDER: cryptographic routine, deferred: the PREMO-Auth header of a control request */
STUB_VOID(precliAuthMakeHeaderWithIv,
	  (PrecliAuth *auth, const PrecliClient *client, const void *iv))

/* PLACEHOLDER: cryptographic routine, deferred: the PREMO-Auth header of the streams */
STUB_VOID(precliAuthMakeHeader, (PrecliAuth *auth, const PrecliClient *client))
