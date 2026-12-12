/*
 * DTCPIP-SW sink AKE session state machine, sink authentication thread,
 * and periodic Content Key Confirmation (CKC) verification thread.
 */

#include "../engine/sw_engine.h"

#include <string.h>
#include <new>

extern "C" int swTrackerMaskPredCopy04(void *self);
extern "C" int swTrackerMaskPredCopy09(void *self);
extern "C" int swTrackerMaskPredCopy10(void *self);
extern "C" int swTrackerMaskPredCopy11(void *self);
extern "C" int swTrackerMaskPredCopy12(void *self);
extern "C" int swTrackerMaskPredCopy13(void *self);
extern "C" int swTrackerMaskPredCopy14(void *self);
extern "C" int swAkeMaskPredAuth(void *self);
extern "C" int swAkeMaskPredSrm(void *self);
extern "C" int swAkeMaskPredMove(void *self);


extern "C" uint32_t g_swDescriptorTable[170];
extern "C" unsigned long long g_swMaskEfd0;
extern "C" unsigned long long g_swMaskEfd8;
extern "C" unsigned long long g_swMaskEfe0;
extern "C" unsigned long long g_swMaskEfe8;
extern "C" unsigned long long g_swMaskEe90;
extern "C" int SwMwContentSupportCreate(SwMwContentSupport **out);
extern "C" uint32_t swDescriptorTableInit(void);

static inline __attribute__((always_inline)) uint64_t swDescriptorMask(uint32_t index)
{
	return *reinterpret_cast<const uint64_t *>(&g_swDescriptorTable[index]);
}

/* ---- SwSinkAkeSession (vtable 0x8109A8AC) ---- */

int SwSinkAkeSession::notifySrmUpdated()
{
	int err;

	if (m_content != NULL && m_peerSrm != NULL) {
		void *data = NULL;
		size_t length = 0;

		err = m_peerSrm->getRaw(&data, &length);
		if (err == 0) {
			if (m_content->observer() != NULL)
				m_content->observer()->onSrmUpdated(m_peerAddr, data,
								    length);
			else
				err = 1;
		}
		return err;
	}
	return 1;
}

int SwSinkAkeSession::sendChallengeCommand()
{
	int err;

	if (m_localCert != NULL && m_procInfo != NULL && m_protocol != NULL) {
		if (m_localNonce != NULL) {
			delete[] m_localNonce;
			m_localNonce = NULL;
		}
		m_localNonce = new (std::nothrow) uint8_t[16];
		if (m_localNonce != NULL) {
			SdiDevice *device = SdiDevice::instance();

			if (device != NULL)
				err = device->getRandom(m_localNonce, 16);
			else
				err = 1;
			if (err == 0) {
				const void *certificate = NULL;
				uint32_t certificateLength = 0;

				err = m_localCert->getRaw(&certificate,
							  &certificateLength);
				if (err == 0) {
					if (m_challengeCmd != NULL) {
						delete m_challengeCmd;
						m_challengeCmd = NULL;
					}
					m_challengeCmd = new (std::nothrow) SwAkeChallengeCmd(
						m_procInfo->akeProcedure(),
						m_procInfo->exchangeKeyType(), 1,
						m_procInfo->akeLabel(), m_localNonce,
						static_cast<const uint8_t *>(certificate),
						certificateLength);
					if (m_challengeCmd != NULL) {
						err = m_challengeCmd->build();
						if (err == 0) {
							err = m_protocol->ownerRun(m_challengeCmd);
							if (err != 0)
								err = 1509;
						}
					} else {
						err = 2;
					}
				}
			}
		} else {
			err = 2;
		}
		return err;
	}
	return 1;
}

void SwSinkAkeSession::loadMoveState(const struct SwMwMoveMessage *msg)
{
	m_moveMsg.label = msg->label;
	memcpy(m_moveMsg.key, msg->key, 8);
	memcpy(m_moveMsg.first, msg->first, 10);
	memcpy(m_moveMsg.second, msg->second, 10);
	m_hasMoveState = 1;
}

void SwSinkAkeSession::setMoveState(uint8_t label)
{
	clearMoveState();
	m_moveMsg.label = label;
	m_hasMoveState = 1;
}

void SwSinkAkeSession::clearMoveState()
{
	m_moveMsg.label = 0;
	memset(m_moveMsg.key, 0, 8);
	memset(m_moveMsg.first, 0, 10);
	memset(m_moveMsg.second, 0, 10);
	m_hasMoveState = 0;
}

int SwSinkAkeSession::initMasks()
{
	createMask(&m_stateMasks[0], swDescriptorMask(78));
	createMask(&m_stateMasks[3], swDescriptorMask(100));
	createMask(&m_stateMasks[4], swDescriptorMask(102));
	createMask(&m_stateMasks[1], swDescriptorMask(104));
	createMask(&m_stateMasks[2], swDescriptorMask(106));
	createMask(&m_stateMasks[7], swDescriptorMask(108));
	createMask(&m_stateMasks[8], swDescriptorMask(110));
	createMask(&m_stateMasks[5], swDescriptorMask(112));
	createMask(&m_stateMasks[6], swDescriptorMask(114));
	createMask(&m_stateMasks[11], swDescriptorMask(120));
	createMask(&m_stateMasks[12], swDescriptorMask(122));
	createMask(&m_stateMasks[9], swDescriptorMask(124));
	createMask(&m_stateMasks[10], swDescriptorMask(126));
	createMask(&m_stateMasks[15], swDescriptorMask(144));
	createMask(&m_stateMasks[16], swDescriptorMask(146));
	createMask(&m_stateMasks[13], swDescriptorMask(148));
	createMask(&m_stateMasks[14], swDescriptorMask(150));
	createMask(&m_stateMasks[17], swDescriptorMask(152));
	createMask(&m_stateMasks[19], swDescriptorMask(156));
	createMask(&m_stateMasks[18], swDescriptorMask(158));
	createMask(&m_stateMasks[20], swDescriptorMask(160));
	createMask(&m_sinkMasks[0], swDescriptorMask(116));
	createMask(&m_sinkMasks[1], swDescriptorMask(118));
	createMask(&m_sinkMasks[2], swDescriptorMask(128));
	createMask(&m_sinkMasks[3], swDescriptorMask(130));
	createMask(&m_sinkMasks[4], swDescriptorMask(132));
	createMask(&m_sinkMasks[5], swDescriptorMask(134));
	createMask(&m_sinkMasks[6], swDescriptorMask(136));
	createMask(&m_sinkMasks[7], swDescriptorMask(138));
	createMask(&m_sinkMasks[8], swDescriptorMask(140));
	createMask(&m_sinkMasks[9], swDescriptorMask(142));
	createMask(&m_sinkMasks[10], swDescriptorMask(80));
	createMask(&m_sinkMasks[11], swDescriptorMask(96));
	createMask(&m_sinkMasks[12], swDescriptorMask(98));
	createMask(&m_sinkMasks[13], swDescriptorMask(84));
	createMask(&m_sinkMasks[14], swDescriptorMask(86));
	createMask(&m_sinkMasks[15], swDescriptorMask(88));
	createMask(&m_sinkMasks[16], swDescriptorMask(90));
	createMask(&m_sinkMasks[17], swDescriptorMask(92));
	createMask(&m_sinkMasks[18], swDescriptorMask(94));
	createMask(&m_sinkMasks[19], swDescriptorMask(154));
	if (m_stateMasks[0] != NULL
	    && m_stateMasks[3] != NULL
	    && m_stateMasks[4] != NULL
	    && m_stateMasks[1] != NULL
	    && m_stateMasks[2] != NULL
	    && m_stateMasks[7] != NULL
	    && m_stateMasks[8] != NULL
	    && m_stateMasks[5] != NULL
	    && m_stateMasks[6] != NULL
	    && m_stateMasks[11] != NULL
	    && m_stateMasks[12] != NULL
	    && m_stateMasks[9] != NULL
	    && m_stateMasks[10] != NULL
	    && m_stateMasks[15] != NULL
	    && m_stateMasks[16] != NULL
	    && m_stateMasks[13] != NULL
	    && m_stateMasks[14] != NULL
	    && m_stateMasks[17] != NULL
	    && m_stateMasks[19] != NULL
	    && m_stateMasks[18] != NULL
	    && m_stateMasks[20] != NULL
	    && m_sinkMasks[0] != NULL
	    && m_sinkMasks[1] != NULL
	    && m_sinkMasks[2] != NULL
	    && m_sinkMasks[3] != NULL
	    && m_sinkMasks[4] != NULL
	    && m_sinkMasks[5] != NULL
	    && m_sinkMasks[6] != NULL
	    && m_sinkMasks[7] != NULL
	    && m_sinkMasks[8] != NULL
	    && m_sinkMasks[9] != NULL
	    && m_sinkMasks[10] != NULL
	    && m_sinkMasks[11] != NULL
	    && m_sinkMasks[12] != NULL
	    && m_sinkMasks[13] != NULL
	    && m_sinkMasks[14] != NULL
	    && m_sinkMasks[15] != NULL
	    && m_sinkMasks[16] != NULL
	    && m_sinkMasks[17] != NULL
	    && m_sinkMasks[18] != NULL
	    && m_sinkMasks[19] != NULL)
		return 0;
	return 2;
}

void SwSinkAkeSession::cleanupMasks()
{
	destroyMask(&m_sinkMasks[19]);
	destroyMask(&m_sinkMasks[18]);
	destroyMask(&m_sinkMasks[17]);
	destroyMask(&m_sinkMasks[16]);
	destroyMask(&m_sinkMasks[15]);
	destroyMask(&m_sinkMasks[14]);
	destroyMask(&m_sinkMasks[13]);
	destroyMask(&m_sinkMasks[12]);
	destroyMask(&m_sinkMasks[11]);
	destroyMask(&m_sinkMasks[10]);
	destroyMask(&m_sinkMasks[9]);
	destroyMask(&m_sinkMasks[8]);
	destroyMask(&m_sinkMasks[7]);
	destroyMask(&m_sinkMasks[6]);
	destroyMask(&m_sinkMasks[5]);
	destroyMask(&m_sinkMasks[4]);
	destroyMask(&m_sinkMasks[3]);
	destroyMask(&m_sinkMasks[2]);
	destroyMask(&m_sinkMasks[1]);
	destroyMask(&m_sinkMasks[0]);
	cleanupStateMasks();
}


void SwSinkAkeSession::cleanupAkeObjects()
{
	cleanupObjects();
}

void SwSinkAkeSession::cleanupCrypto()
{
	cleanupCryptoObjects();
}

void SwSinkAkeSession::onAuthComplete()
{
	uint8_t alreadyRegistered = 0;
	uint8_t apFlag = 1;
	int err;

	if (m_peerCert != NULL)
		err = m_peerCert->getApFlag(&apFlag);
	else
		err = 1;
	if (err == 0) {
		if (m_content != NULL) {
			if (m_isMove) {
				err = m_content->addMoveSession(m_peerAddr, m_sessionId,
								m_moveLabel, m_sessionId,
								apFlag);
				if (err == 0) {
					m_authenticated = 1;
					if (m_thread != NULL)
						m_content->registerAuthenticatedMove(
							m_sessionId, m_peerAddr,
							m_moveLabel, m_thread);
					else
						err = 1;
				}
			} else {
				err = m_content->addSinkSession(m_peerAddr, m_sessionId,
								apFlag);
				if (err == 0 || err == 101) {
					m_authenticated = 1;
					if (m_thread != NULL)
						m_content->registerAuthenticatedSink(
							m_sessionId, m_peerAddr, m_thread);
					else
						err = 1;
					if (err == 101) {
						alreadyRegistered = 1;
						err = 0;
					}
				}
			}
		} else {
			err = 1;
		}
	}
	if (err == 0) {
		if (m_content != NULL) {
			if (m_content->observer() != NULL) {
				m_content->observer()->onLegacySinkAuthSuccess(m_peerAddr,
									       m_localHost);
				if (m_isMove)
					m_content->observer()->onMoveAuthSucceeded(
						m_peerAddr, m_localHost, m_moveLabel,
						m_sessionId);
				else
					m_content->observer()->onSinkAuthSuccess(
						m_peerAddr, m_localHost, m_sessionId);
			} else {
				err = 1;
			}
		} else {
			err = 1;
		}
	}
	if (err != 0) {
		onAuthError(err, 1);
		alreadyRegistered = 0;
	}
	if (alreadyRegistered) {
		SdiDevice *device = SdiDevice::instance();

		if (device != NULL)
			device->closeSession(m_sessionId);
	}
}

void SwSinkAkeSession::onAuthError(int err, uint8_t keepChannel)
{
	if (m_state != NULL && m_stateMasks[20] != NULL)
		m_state->setStateMask(m_stateMasks[20]);
	if (m_sdiSessionOpen) {
		SdiDevice *device = SdiDevice::instance();

		if (device != NULL)
			device->deleteSinkKey(m_sessionId, m_sdiSessionId);
		m_sdiSessionOpen = 0;
	}
	SdiDevice *device = SdiDevice::instance();

	if (device != NULL)
		device->closeSession(m_sessionId);
	if (m_isMoveAuth && m_state != NULL && m_protocol != NULL &&
	    m_procInfo != NULL && m_state->isInSrm()) {
		SwAkeCancelCmd command(m_procInfo->akeProcedure(),
				       m_procInfo->exchangeKeyType(), 1,
				       m_procInfo->akeLabel());

		if (command.build() == 0)
			m_protocol->ownerRun(&command);
	}
	if (m_content != NULL) {
		if (m_isMove) {
			m_content->observer()->onMoveAuthFailed(m_peerAddr, m_sessionId,
								err);
		} else {
			m_content->observer()->onLegacySinkAuthFailed(m_peerAddr, err);
			m_content->observer()->onSinkAuthFailed(m_peerAddr, m_sessionId,
								err);
		}
	}
	if (keepChannel == 0)
		shutdownChannel();
	stopChannel();
}

void SwSinkAkeSession::onSrmError(int err, uint8_t keepChannel)
{
	if (m_state != NULL && m_stateMasks[20] != NULL)
		m_state->setStateMask(m_stateMasks[20]);
	if (m_content != NULL && m_content->observer() != NULL)
		m_content->observer()->onSinkSrmTxFailed(m_peerAddr, err);
	if (keepChannel == 0)
		shutdownChannel();
	stopChannel();
}

void SwSinkAkeSession::onMoveError(int err, uint8_t keepChannel)
{
	if (m_state != NULL && m_content != NULL &&
	    m_content->observer() != NULL) {
		if (swTrackerMaskPredCopy12(m_state))
			m_content->observer()->onMoveFinalizeFailed(m_peerAddr,
								    m_moveMsg.label, err);
		else if (swTrackerMaskPredCopy13(m_state))
			m_content->observer()->onMoveCompleteFailed(m_peerAddr,
								    m_moveMsg.label, err);
	}
	if (m_state != NULL && m_stateMasks[20] != NULL)
		m_state->setStateMask(m_stateMasks[20]);
	if (keepChannel == 0)
		shutdownChannel();
	stopChannel();
}

void SwSinkAkeSession::onMoveFinalizeError(int err, uint8_t label,
					   uint8_t keepChannel)
{
	if (m_state != NULL && m_stateMasks[20] != NULL)
		m_state->setStateMask(m_stateMasks[20]);
	if (m_content != NULL)
		m_content->observer()->onMoveFinalizeFailed(m_peerAddr, label, err);
	if (keepChannel == 0)
		shutdownChannel();
	stopChannel();
}

void SwSinkAkeSession::onMoveCompleteError(int err, uint8_t label,
					   uint8_t keepChannel)
{
	if (m_state != NULL && m_stateMasks[20] != NULL)
		m_state->setStateMask(m_stateMasks[20]);
	if (m_content != NULL)
		m_content->observer()->onMoveCompleteFailed(m_peerAddr, label, err);
	if (keepChannel == 0)
		shutdownChannel();
	stopChannel();
}

void SwSinkAkeSession::handleChallengeResponse(SwAkePacket *pkt)
{
	if (pkt != NULL && m_state != NULL && m_stateMasks[1] != NULL) {
		if (m_challengeRsp != NULL) {
			delete m_challengeRsp;
			m_challengeRsp = NULL;
		}
		m_challengeRsp = pkt;
		m_state->setStateMask(m_stateMasks[1]);
	} else {
		if (pkt != NULL)
			discardPacket(pkt);
		onAuthError(1, 1);
	}
}

void SwSinkAkeSession::handleChallengeCommand(SwAkePacket *pkt)
{
	if (pkt != NULL && m_timeout != NULL && m_protocol != NULL &&
	    m_peerCert != NULL && m_state != NULL && m_stateMasks[2] != NULL &&
	    m_stateMasks[7] != NULL) {
		m_timeout->onChallengeReceived();
		m_state->setStateMask(m_stateMasks[2]);
		if (m_peerChallengeCmd != NULL) {
			delete m_peerChallengeCmd;
			m_peerChallengeCmd = NULL;
		}
		m_peerChallengeCmd = pkt;

		uint8_t reported = 0;
		int err = m_protocol->handlePacket(m_peerChallengeCmd, 1, 0);
		uint8_t revoked = 0;

		if (err != 0) {
			onAuthError(err, 1);
			reported = 1;
		} else {
			const uint8_t *body = NULL;
			uint32_t bodySize = 0;

			err = m_peerChallengeCmd->getBody(&body, &bodySize);
			if (err == 0) {
				err = body != NULL ? m_peerCert->setRaw(&body[16], bodySize - 16)
						   : 1;
				if (err == 0) {
					const void *data = NULL;
					uint32_t length = 0;
					const void *signature = NULL;
					const void *extSignature = NULL;

					err = m_peerCert->getRaw(&data, &length, &signature,
								 &extSignature);
					if (err == 0) {
						SdiDevice *device = SdiDevice::instance();

						err = device != NULL
							? device->verifySignature(data, 48,
										  signature, NULL)
							: 1;
						if (err == 0) {
							err = m_peerCert->validateFormat();
							if (err == 0) {
								SwDeviceId *deviceId = NULL;

								err = m_peerCert->getDeviceIdObj(&deviceId);
								if (err == 0) {
									if (deviceId != NULL) {
										SdiDevice *dev = SdiDevice::instance();

										if (dev != NULL)
											err = dev->checkCertRevoked(&revoked,
														    deviceId);
										else
											err = 1;
									} else {
										err = 1;
									}
								}
							}
						}
					}
				}
			}
		}
		if (err != 0) {
			if (reported == 0) {
				if (err == 10001)
					err = 1558;
				onAuthError(err, 1);
			}
		} else if (revoked) {
			onAuthError(1559, 1);
		} else {
			m_state->setStateMask(m_stateMasks[7]);
		}
	} else {
		if (pkt != NULL)
			discardPacket(pkt);
		onAuthError(1, 1);
	}
}

void SwSinkAkeSession::handleResponseCommand(SwAkePacket *pkt)
{
	if (pkt != NULL && m_timeout != NULL && m_protocol != NULL &&
	    m_peerChallengeCmd != NULL && m_localSrm != NULL &&
	    m_procInfo != NULL && m_localCert != NULL && m_peerCert != NULL &&
	    m_state != NULL && m_stateMasks[8] != NULL &&
	    m_stateMasks[5] != NULL && m_stateMasks[6] != NULL &&
	    m_sinkMasks[0] != NULL && m_sinkMasks[1] != NULL) {
		m_timeout->onResponseReceived();
		m_state->setStateMask(m_stateMasks[8]);
		if (m_peerResponseCmd != NULL) {
			delete m_peerResponseCmd;
			m_peerResponseCmd = NULL;
		}
		m_peerResponseCmd = pkt;

		int err = m_protocol->handlePacket(m_peerResponseCmd, 1, 0);

		if (err != 0) {
			onAuthError(err, 1);
		} else {
			uint8_t idValid = 0;
			uint8_t idFlag = 0;
			uint8_t deviceId[5];

			memset(deviceId, 0, sizeof(deviceId));

			SdiDevice *device = SdiDevice::instance();
			int idErr;

			if (device != NULL)
				idErr = device->getDeviceId(&idValid, &idFlag, deviceId);
			else
				idErr = 1;
			if (idErr != 0) {
				onAuthError(idErr, 1);
			} else {
				uint8_t localAp = 0;
				uint8_t peerAp = 0;

				err = m_localCert->getApFlag(&localAp);
				if (err == 0)
					err = m_peerCert->getApFlag(&peerAp);

				bool useResponse2 = false;

				if (err == 0)
					useResponse2 = idValid && localAp && peerAp;
				if (err == 0) {
					if (useResponse2)
						m_state->setStateMask(m_sinkMasks[0]);
					else
						m_state->setStateMask(m_stateMasks[5]);
					if (m_privateKey != NULL) {
						delete[] m_privateKey;
						m_privateKey = NULL;
					}
					m_privateKey = new (std::nothrow) uint8_t[20];
					if (m_privateKey != NULL) {
						uint8_t publicKey[40];
						uint8_t signature[40];
						uint8_t message[68];

						memset(publicKey, 0, sizeof(publicKey));
						memset(message, 0, sizeof(message));

						uint32_t messageLength;

						if (useResponse2)
							messageLength = 68;
						else
							messageLength = 59;
						memset(signature, 0, sizeof(signature));

						SdiDevice *keyDevice = SdiDevice::instance();

						if (keyDevice != NULL)
							err = keyDevice->genKeyPair(publicKey,
										    m_privateKey);
						else
							err = 1;
						if (err == 0) {
							const uint8_t *body = NULL;
							uint32_t bodySize = 0;

							err = m_peerChallengeCmd->getBody(&body, &bodySize);
							if (err == 0) {
								uint16_t srmVersion = 0;
								uint8_t srmGeneration = 0;

								if (body != NULL) {
									memcpy(message, body, 16);
									memcpy(&message[16], publicKey, 40);
									srmVersion = swHtons(m_localSrm->version());
									memcpy(&message[56], &srmVersion, 2);
									srmGeneration = m_localSrm->generation() & 0xF;
									memcpy(&message[58], &srmGeneration, 1);
									if (useResponse2) {
										uint32_t capability =
											swHtonl(idFlag == 0);

										memcpy(&message[59], &capability, 4);
										memcpy(&message[63], deviceId, 5);
									}

									SdiDevice *signDevice = SdiDevice::instance();

									if (signDevice != NULL)
										err = signDevice->signData(signature,
													   message,
													   messageLength);
									else
										err = 1;
								} else {
									err = 1;
								}
								if (err == 0) {
									if (useResponse2)
										err = sendResponse2Command(
											publicKey, srmGeneration,
											idFlag == 0, deviceId,
											signature);
									else
										err = sendResponseCommand(
											publicKey, srmGeneration,
											signature);
								}
							}
						}
					} else {
						err = 2;
					}
				}
				if (err != 0) {
					onAuthError(err, 1);
					if (m_privateKey != NULL) {
						delete[] m_privateKey;
						m_privateKey = NULL;
					}
				} else {
					m_timeout->onResponseSent(m_isMove);
					if (useResponse2)
						m_state->setStateMask(m_sinkMasks[1]);
					else
						m_state->setStateMask(m_stateMasks[6]);
				}
			}
		}
	} else {
		if (pkt != NULL)
			discardPacket(pkt);
		onAuthError(1, 1);
	}
}

int SwSinkAkeSession::sendResponseCommand(const uint8_t *publicKey,
					  uint8_t srmGeneration,
					  const uint8_t *signature)
{
	if (publicKey == NULL || signature == NULL)
		return 1;
	if (m_procInfo == NULL || m_localSrm == NULL || m_protocol == NULL)
		return 1;
	if (m_responseCmd != NULL) {
		delete m_responseCmd;
		m_responseCmd = NULL;
	}
	m_responseCmd = new (std::nothrow) SwAkeResponseCmd(
		m_procInfo->akeProcedure(), m_procInfo->exchangeKeyType(), 1,
		m_procInfo->akeLabel(), publicKey, m_localSrm->version(),
		srmGeneration, signature);
	if (m_responseCmd == NULL)
		return 2;

	int err = m_responseCmd->build();

	if (err == 0) {
		err = m_protocol->ownerRun(m_responseCmd);
		if (err != 0)
			return 1510;
	}
	return err;
}

int SwSinkAkeSession::sendResponse2Command(const uint8_t *publicKey,
					   uint8_t srmGeneration,
					   uint8_t capability,
					   const uint8_t *deviceId,
					   const uint8_t *signature)
{
	int err;

	if (publicKey != NULL && deviceId != NULL && signature != NULL) {
		if (m_procInfo != NULL && m_localSrm != NULL && m_protocol != NULL) {
			SwAkeResponse2Cmd command(m_procInfo->akeProcedure(),
						  m_procInfo->exchangeKeyType(),
						  m_procInfo->akeLabel(), publicKey,
						  m_localSrm->version(), srmGeneration,
						  capability, deviceId, signature);

			err = command.build();
			if (err == 0) {
				err = m_protocol->ownerRun(&command);
				if (err != 0)
					err = 1511;
			}
		} else {
			err = 1;
		}
	} else {
		err = 1;
	}
	return err;
}

void SwSinkAkeSession::handleResponseResponse(SwAkePacket *pkt)
{
	if (pkt == NULL) {
		onAuthError(1, 1);
	} else {
		if (m_responseRsp != NULL) {
			delete m_responseRsp;
			m_responseRsp = NULL;
		}
		m_responseRsp = pkt;
		verifyResponse();
	}
}

void SwSinkAkeSession::handleResponse2Response()
{
	verifyResponse();
}

void SwSinkAkeSession::verifyResponse()
{
	if (m_localCert == NULL || m_peerCert == NULL || m_state == NULL ||
	    m_stateMasks[11] == NULL || m_sinkMasks[8] == NULL ||
	    m_sinkMasks[11] == NULL || m_peerResponseCmd == NULL ||
	    m_localNonce == NULL || m_privateKey == NULL) {
		onAuthError(1, 1);
	} else {
		uint8_t localAp = 0;
		uint8_t peerAp = 0;
		int err = m_localCert->getApFlag(&localAp);

		if (err == 0)
			err = m_peerCert->getApFlag(&peerAp);
		if (err == 0) {
			if (localAp && peerAp)
				m_state->setStateMask(m_stateMasks[11]);
			else if (m_isMove)
				m_state->setStateMask(m_sinkMasks[11]);
			else
				m_state->setStateMask(m_sinkMasks[8]);
		}
		if (err != 0) {
			onAuthError(err, 1);
		} else {
			SwPubKey *publicKey = NULL;

			err = m_peerCert->getPubKey(&publicKey);
			if (err == 0) {
				const uint8_t *body = NULL;
				uint32_t bodySize = 0;

				err = m_peerResponseCmd->getBody(&body, &bodySize);
				if (err == 0) {
					uint8_t message[59];

					memset(message, 0, sizeof(message));
					if (body != NULL && publicKey != NULL) {
						memcpy(message, m_localNonce, 16);
						memcpy(&message[16], body, 43);

						SdiDevice *device = SdiDevice::instance();

						err = device != NULL
							? device->verifySignature(message, 59,
										  &body[43],
										  publicKey)
							: 1;
					} else {
						err = 1;
					}
					if (err == 0) {
						SdiDevice *device = SdiDevice::instance();

						if (device != NULL)
							err = device->setRemoteKey(m_sessionId,
										   m_sdiSessionId,
										   m_privateKey,
										   body);
						else
							err = 1;
					}
				}
			}
			if (err != 0) {
				if (err == 10001)
					err = 1560;
				onAuthError(err, 1);
			}
		}
	}
}

void SwSinkAkeSession::handleExchangeKeyCommand(SwAkePacket *pkt)
{
	if (m_peerResponseCmd == NULL || m_peerCert == NULL ||
	    m_localCert == NULL || m_localSrm == NULL || m_protocol == NULL ||
	    m_timeout == NULL || m_state == NULL || m_sinkMasks[9] == NULL ||
	    m_stateMasks[15] == NULL || m_stateMasks[13] == NULL ||
	    m_procInfo == NULL || m_stateMasks[14] == NULL) {
		onAuthError(1, 1);
		return;
	}
	m_state->setStateMask(m_sinkMasks[9]);

	int err = checkPeerTtl();
	uint8_t reported = 0;
	int sendErr;

	if (err != 0)
		sendErr = m_protocol->sendStatusResponse(pkt,
							 SwAkeRejectedRsp::ANY_OTHER_ERROR);
	else
		sendErr = m_protocol->handlePacket(pkt, 1, 0);
	if (err != 0) {
		onAuthError(err, 1);
		reported = 1;
	} else if (sendErr != 0) {
		err = sendErr;
		onAuthError(err, 1);
		reported = 1;
	} else {
		SwDeviceId *deviceId = NULL;

		err = m_peerCert->getDeviceIdObj(&deviceId);
		if (err == 0) {
			const uint8_t *body = NULL;
			uint32_t bodySize = 0;

			err = pkt->getBody(&body, &bodySize);

			uint8_t cipherAlgorithm =
				(body[SwAkeExchangeKeyCmd::LABEL_SIZE] >> 4) & 0xF;

			if (err == 0) {
				if (deviceId != NULL && body != NULL) {
					SdiDevice *device = SdiDevice::instance();

					err = device != NULL
						? device->setExchangeKey(
							  m_sessionId, m_sdiSessionId, deviceId,
							  body + SwAkeExchangeKeyCmd::LABEL_SIZE +
								  SwAkeExchangeKeyCmd::CIPHER_ALGORITHM_SIZE,
							  *body, cipherAlgorithm)
						: 1;
				} else {
					err = 1;
				}
				if (err == 0) {
					SdiDevice *device = SdiDevice::instance();

					err = device != NULL
						? device->clearSinkKey(m_sessionId, m_sdiSessionId)
						: 1;
					if (err == 0) {
						m_sdiSessionOpen = 0;
						onAuthComplete();
					}
				}
			}
		}
	}
	if (err != 0) {
		if (reported == 0)
			onAuthError(err, 1);
		return;
	}

	void *srm = NULL;
	uint32_t srmLength = 0;
	int action = 1;
	uint16_t peerVersion = 0;
	uint8_t peerGeneration = 0;

	err = static_cast<SwAkeResponseCmd *>(m_peerResponseCmd)->getSrmInfo(
		&peerVersion, &peerGeneration);
	if (err == 0) {
		uint8_t peerCategory = 0;

		err = m_peerCert->getCategory(&peerCategory);
		if (err == 0) {
			uint8_t localCategory = 0;

			err = m_localCert->getCategory(&localCategory);
			if (err == 0) {
				err = m_localSrm->compareForExchange(
					&action, &srm, &srmLength, &m_srmUpdateRequested,
					peerVersion, peerCategory, peerGeneration,
					localCategory);
				if (err == 0) {
					m_timeout->onExchangeKeyReceived(&action);
					if (action == 2) {
						m_state->setStateMask(m_stateMasks[15]);
					} else if (action == 1) {
						m_srmUpdateRequested = 0;
						resetAndStop();
					} else if (action != 0) {
						m_srmUpdateRequested = 0;
						err = 1;
					} else {
						m_srmUpdateRequested = 0;
						m_state->setStateMask(m_stateMasks[13]);
					}
				}
			}
		}
	}
	if (err == 0) {
		if (action != 0)
			return;
		if (m_srmCmd != NULL) {
			delete m_srmCmd;
			m_srmCmd = NULL;
		}
		m_srmCmd = new (std::nothrow) SwAkeSrmCmd(
			m_procInfo->akeProcedure(), 1, m_procInfo->akeLabel(),
			static_cast<const uint8_t *>(srm), srmLength);
		if (m_srmCmd != NULL) {
			err = m_srmCmd->build();
			if (err == 0) {
				err = m_protocol->ownerRun(m_srmCmd);
				if (err != 0)
					err = 1512;
			}
		} else {
			err = 2;
		}
	}
	if (err != 0)
		onSrmError(err, 1);
	else
		m_state->setStateMask(m_stateMasks[14]);
}

void SwSinkAkeSession::handleRttReadyCommand(SwAkePacket *pkt)
{
	if (m_timeout != NULL && m_protocol != NULL && m_state != NULL &&
	    m_procInfo != NULL && m_stateMasks[12] != NULL &&
	    m_stateMasks[9] != NULL && m_stateMasks[10] != NULL) {
		m_timeout->onRttReadyReceived(m_isMove);
		m_state->setStateMask(m_stateMasks[12]);

		int err = m_protocol->handlePacket(pkt, 1, 0);

		if (err == 0) {
			m_state->setStateMask(m_stateMasks[9]);

			SwAkeRttReadyCmd command(m_procInfo->akeProcedure(), 8,
						 m_config->versionFlag(),
						 m_procInfo->akeLabel());

			err = command.build();
			if (err == 0) {
				err = m_protocol->ownerRun(&command);
				if (err != 0)
					err = 1516;
				if (err == 0) {
					m_timeout->onRttReadySent();
					m_state->setStateMask(m_stateMasks[10]);
				}
			}
		}
		if (err != 0)
			onAuthError(err, 1);
	} else {
		onAuthError(1, 1);
	}
}

void SwSinkAkeSession::handleRttReadyResponse()
{
	if (m_state != NULL && m_sinkMasks[2] != NULL)
		m_state->setStateMask(m_sinkMasks[2]);
	else
		onAuthError(1, 1);
}

void SwSinkAkeSession::handleRttSetupCommand(SwAkePacket *pkt)
{
	if (m_timeout != NULL && m_protocol != NULL && m_state != NULL &&
	    m_procInfo != NULL && m_sinkMasks[3] != NULL &&
	    m_sinkMasks[4] != NULL) {
		m_timeout->onRttSetupReceived();
		m_state->setStateMask(m_sinkMasks[3]);

		uint16_t trialCount = 0;
		int err = static_cast<SwAkeRttSetupCmd *>(pkt)->getTrialCount(&trialCount);

		if (err == 0 && (uint16_t)(m_rttTrial + 1) != trialCount)
			err = 1504;
		if (err == 0)
			err = setRttTrial(trialCount);
		if (err == 0) {
			int ret = createRttTestResponse(m_procInfo->akeProcedure(), 8,
							m_procInfo->akeLabel(), rttMacB());

			if (ret == 2)
				ret = 0;
			err = ret != 0;
		}
		if (err != 0)
			m_protocol->sendStatusResponse(pkt,
						       SwAkeRejectedRsp::ANY_OTHER_ERROR);
		else
			err = m_protocol->handlePacket(pkt, 1, 0);
		if (err != 0)
			onAuthError(err, 1);
		else
			m_state->setStateMask(m_sinkMasks[4]);
	} else {
		onAuthError(1, 1);
	}
}

void SwSinkAkeSession::handleRttTestCommand(SwAkePacket *pkt)
{
	if (m_timeout != NULL && m_protocol != NULL && m_state != NULL &&
	    m_sinkMasks[5] != NULL && m_sinkMasks[6] != NULL) {
		m_timeout->onRttTestReceived();
		m_state->setStateMask(m_sinkMasks[5]);

		int err = m_protocol->handlePacket(pkt, 1, 0);

		if (err == 0) {
			const uint8_t *body = NULL;
			uint32_t bodySize = 0;

			err = pkt->getBody(&body, &bodySize);
			if (err == 0)
				memcpy(m_peerRttMac, body, 10);
		}
		if (err != 0)
			onAuthError(err, 1);
		else
			m_state->setStateMask(m_sinkMasks[6]);
	} else {
		onAuthError(1, 1);
	}
}

void SwSinkAkeSession::handleRttVerifyCommand(SwAkePacket *pkt)
{
	int err = 0;

	if (m_timeout == NULL || m_protocol == NULL || m_state == NULL ||
	    m_sinkMasks[7] == NULL || m_sinkMasks[8] == NULL ||
	    m_sinkMasks[11] == NULL) {
		onAuthError(1, 1);
		return;
	}
	m_timeout->onRttVerifyReceived(m_isMove);
	m_state->setStateMask(m_sinkMasks[7]);
	if (memcmp(m_peerRttMac, rttMacA(), 10) != 0)
		err = 1505;
	if (err != 0)
		m_protocol->sendStatusResponse(pkt, SwAkeRejectedRsp::ANY_OTHER_ERROR);
	else
		err = m_protocol->handlePacket(pkt, 1, 0);
	if (err == 0) {
		if (m_isMove)
			m_state->setStateMask(m_sinkMasks[11]);
		else
			m_state->setStateMask(m_sinkMasks[8]);
	}
	if (err != 0)
		onAuthError(err, 1);
}

void SwSinkAkeSession::handleCancelCommand(SwAkePacket *pkt)
{
	if (m_protocol == NULL) {
		onAuthError(1, 1);
	} else {
		m_protocol->handlePacket(pkt, 1, 0);
		onAuthError(1522, 1);
	}
}

void SwSinkAkeSession::handleMvExchangeKeyCommand(SwAkePacket *pkt)
{
	if (m_peerResponseCmd == NULL || m_peerCert == NULL ||
	    m_localCert == NULL || m_localSrm == NULL || m_protocol == NULL ||
	    m_timeout == NULL || m_state == NULL || m_sinkMasks[12] == NULL ||
	    m_stateMasks[15] == NULL || m_stateMasks[13] == NULL ||
	    m_procInfo == NULL || m_stateMasks[14] == NULL) {
		onAuthError(1, 1);
		return;
	}
	m_state->setStateMask(m_sinkMasks[12]);

	int err = checkPeerTtl();
	uint8_t reported = 0;
	int sendErr;

	if (err != 0)
		sendErr = m_protocol->sendStatusResponse(pkt,
							 SwAkeRejectedRsp::ANY_OTHER_ERROR);
	else
		sendErr = m_protocol->handlePacket(pkt, 1, 0);
	if (err != 0) {
		onAuthError(err, 1);
		reported = 1;
	} else if (sendErr != 0) {
		err = sendErr;
		onAuthError(err, 1);
		reported = 1;
	} else {
		SwDeviceId *deviceId = NULL;

		err = m_peerCert->getDeviceIdObj(&deviceId);
		if (err == 0) {
			const uint8_t *body = NULL;
			uint32_t bodySize = 0;

			err = pkt->getBody(&body, &bodySize);

			uint8_t cipherAlgorithm =
				(body[SwAkeMvExchangeKeyCmd::LABEL_SIZE] >> 4) & 0xF;

			if (err == 0) {
				if (deviceId != NULL && body != NULL) {
					SdiDevice *device = SdiDevice::instance();

					err = device != NULL
						? device->setExchangeKey(
							  m_sessionId, m_sdiSessionId, deviceId,
							  body + SwAkeMvExchangeKeyCmd::LABEL_SIZE +
								  SwAkeMvExchangeKeyCmd::CIPHER_ALGORITHM_SIZE,
							  *body, cipherAlgorithm)
						: 1;
				} else {
					err = 1;
				}
				if (err == 0) {
					SdiDevice *device = SdiDevice::instance();

					err = device != NULL
						? device->clearSinkKey(m_sessionId, m_sdiSessionId)
						: 1;
					if (err == 0) {
						setMoveLabel(*body);
						m_sdiSessionOpen = 0;
						onAuthComplete();
					}
				}
			}
		}
	}
	if (err != 0) {
		if (reported == 0)
			onAuthError(err, 1);
		return;
	}

	void *srm = NULL;
	uint32_t srmLength = 0;
	int action = 1;
	uint16_t peerVersion = 0;
	uint8_t peerGeneration = 0;

	err = static_cast<SwAkeResponseCmd *>(m_peerResponseCmd)->getSrmInfo(
		&peerVersion, &peerGeneration);
	if (err == 0) {
		uint8_t peerCategory = 0;

		err = m_peerCert->getCategory(&peerCategory);
		if (err == 0) {
			uint8_t localCategory = 0;

			err = m_localCert->getCategory(&localCategory);
			if (err == 0) {
				err = m_localSrm->compareForExchange(
					&action, &srm, &srmLength, &m_srmUpdateRequested,
					peerVersion, peerCategory, peerGeneration,
					localCategory);
				if (err == 0) {
					m_timeout->onMvExchangeKeyReceived(&action);
					if (action == 2) {
						m_state->setStateMask(m_stateMasks[15]);
					} else if (action == 1) {
						m_srmUpdateRequested = 0;
						resetAndStop();
					} else if (action != 0) {
						m_srmUpdateRequested = 0;
						err = 1;
					} else {
						m_srmUpdateRequested = 0;
						m_state->setStateMask(m_stateMasks[13]);
					}
				}
			}
		}
	}
	if (err == 0) {
		if (action != 0)
			return;
		if (m_srmCmd != NULL) {
			delete m_srmCmd;
			m_srmCmd = NULL;
		}
		m_srmCmd = new (std::nothrow) SwAkeSrmCmd(
			m_procInfo->akeProcedure(), 1, m_procInfo->akeLabel(),
			static_cast<const uint8_t *>(srm), srmLength);
		if (m_srmCmd != NULL) {
			err = m_srmCmd->build();
			if (err == 0) {
				err = m_protocol->ownerRun(m_srmCmd);
				if (err != 0)
					err = 1512;
			}
		} else {
			err = 2;
		}
	}
	if (err != 0)
		onSrmError(err, 1);
	else
		m_state->setStateMask(m_stateMasks[14]);
}


void SwSinkAkeSession::handleMvCancelCommand(SwAkePacket *pkt)
{
	if (m_state != NULL && m_protocol != NULL && m_content != NULL) {
		SwAkeObserverBase *observer = m_content->observer();

		if (observer != NULL) {
			bool cancelable = false;
			uint8_t label = 0;

			if (static_cast<SwAkeMvCancelCmd *>(pkt)->getCancelCode(&label) == 0) {
				uint8_t moveState = 0;

				if (m_content->getMoveState(&moveState, m_peerAddr, label) == 0)
					cancelable = !(moveState == 0);
			}

			int err;

			if (cancelable)
				err = m_protocol->handlePacket(pkt, 1, 0);
			else
				err = m_protocol->sendStatusResponse(
					pkt, SwAkeRejectedRsp::ANY_OTHER_ERROR);
			if (err != 0) {
				notifyError(1);
			} else {
				if (cancelable)
					observer->onMoveCancelReceived(m_peerAddr, label);
				if (!swAkeMaskPredAuth(m_state) && !swAkeMaskPredSrm(m_state) &&
				    !swAkeMaskPredMove(m_state) &&
				    !swTrackerMaskPredCopy10(m_state) &&
				    !swTrackerMaskPredCopy11(m_state)) {
					if (swTrackerMaskPredCopy09(m_state))
						resetAndStopMove();
					else
						resetAndStopMove();
				}
			}
		} else {
			notifyError(1);
		}
	} else {
		notifyError(1);
	}
}

void SwSinkAkeSession::handleMvInitiateRspResponse()
{
	if (m_state == NULL || m_stateMasks[3] == NULL || m_timeout == NULL ||
	    m_stateMasks[4] == NULL) {
		onAuthError(1, 1);
		return;
	}
	m_state->setStateMask(m_stateMasks[3]);

	int err = sendChallengeCommand();

	if (err != 0) {
		onAuthError(err, 1);
		m_sdiSessionId = 0;
		if (m_localNonce != NULL) {
			delete[] m_localNonce;
			m_localNonce = NULL;
		}
	} else {
		m_timeout->onMoveInitiateAccepted();
		m_timeout->onChallengeSent();
		m_state->setStateMask(m_stateMasks[4]);
	}
}

void SwSinkAkeSession::handleMvFinalizeResponse(SwAkePacket *pkt)
{
	if (m_state != NULL && m_sinkMasks[15] != NULL && m_timeout != NULL &&
	    m_content != NULL) {
		SwAkeObserverBase *observer = m_content->observer();

		if (observer != NULL) {
			uint8_t label = 0;
			uint8_t contentNonce[8];
			uint8_t mac[10];

			memset(contentNonce, 0, sizeof(contentNonce));
			memset(mac, 0, sizeof(mac));

			int err = static_cast<SwAkeMvFinalizeRsp *>(pkt)->getFinalize(
				&label, contentNonce, mac);

			if (err != 0) {
				err = 1;
				label = m_moveMsg.label;
			} else if (label == m_moveMsg.label) {
				if (memcmp(mac, m_moveMsg.second, 10) != 0)
					err = 1019;
			} else {
				err = 1018;
			}
			if (err != 0) {
				onMoveFinalizeError(err, label, 1);
			} else {
				observer->onMoveFinalizeAccepted(m_peerAddr, label);
				m_state->setStateMask(m_sinkMasks[15]);
			}
		} else {
			onMoveFinalizeError(1, m_moveMsg.label, 1);
		}
	} else {
		onMoveFinalizeError(1, m_moveMsg.label, 1);
	}
}

void SwSinkAkeSession::handleMvCompleteResponse(SwAkePacket *pkt)
{
	if (m_state != NULL && m_sinkMasks[18] != NULL && m_timeout != NULL &&
	    m_content != NULL) {
		SwAkeObserverBase *observer = m_content->observer();

		if (observer != NULL) {
			uint8_t label = 0;
			int err = static_cast<SwAkeMvCompleteRsp *>(pkt)->getCompleteStatus(
				&label);

			if (err != 0) {
				err = 1;
				label = m_moveMsg.label;
			} else if (label != m_moveMsg.label) {
				err = 1018;
			}
			if (err != 0) {
				onMoveCompleteError(err, label, 1);
			} else {
				observer->onMoveCompleteAccepted(m_peerAddr, label);
				m_state->setStateMask(m_sinkMasks[18]);
				shutdownChannel();
				stopChannel();
			}
		} else {
			onMoveCompleteError(1, m_moveMsg.label, 1);
		}
	} else {
		onMoveCompleteError(1, m_moveMsg.label, 1);
	}
}

SwSinkAkeSession::SwSinkAkeSession(uint8_t isMoveOperation,
				   uint8_t isMoveFinalize, uint32_t sessionId,
				   const SwAkeConfig &config,
				   SwAkeTcpChannel *channel, SwContent *content,
				   uint8_t isMoveAuth)
	: SwAkeSessionBase(sessionId, config, channel, isMoveAuth),
	  m_thread(NULL), m_sinkMasks(), m_content(content), m_authenticated(0),
	  m_isMoveFinalize(isMoveFinalize), m_hasMoveState(0)
{
	SwMwMoveMessageInit(&m_moveMsg);
	memset(m_peerRttMac, 0, sizeof(m_peerRttMac));
	clearMoveState();
	if (isMoveOperation)
		setMoveOperation();
}

SwSinkAkeSession::SwSinkAkeSession(uint8_t isMoveOperation,
				   uint8_t isMoveFinalize, uint32_t sessionId,
				   const SwAkeConfig &config,
				   SwAkeTcpChannel *channel, SwContent *content,
				   uint8_t moveKeyLabel, uint8_t isMoveAuth)
	: SwAkeSessionBase(sessionId, config, channel, isMoveAuth),
	  m_thread(NULL), m_sinkMasks(), m_content(content), m_authenticated(0),
	  m_isMoveFinalize(isMoveFinalize), m_hasMoveState(0)
{
	(void)isMoveOperation;
	SwMwMoveMessageInit(&m_moveMsg);
	memset(m_peerRttMac, 0, sizeof(m_peerRttMac));
	clearMoveState();
	beginMove(sessionId, moveKeyLabel);
}

SwSinkAkeSession::~SwSinkAkeSession()
{
	cleanupAkeObjects();
	cleanupMasks();
	cleanupCrypto();
	SwMwMoveMessageDone(&m_moveMsg);
}

int SwSinkAkeSession::initSession()
{
	int err;

	cleanupAkeObjects();
	cleanupMasks();
	cleanupCrypto();
	m_timeout = new (std::nothrow) SwTimeoutThread(this);
	m_localSrm = new (std::nothrow) SwSrm();
	m_peerSrm = new (std::nothrow) SwSrm();
	m_localCert = new (std::nothrow) SwCert();
	m_peerCert = new (std::nothrow) SwCert();
	m_procInfo = new (std::nothrow) SwAkeProcedureInfo();
	if (m_timeout != NULL && m_localSrm != NULL && m_peerSrm != NULL &&
	    m_localCert != NULL && m_peerCert != NULL && m_procInfo != NULL) {
		SdiDevice *device = SdiDevice::instance();

		if (device != NULL)
			err = device->getDeviceCert(m_localCert);
		else
			err = 1;
		if (err == 0) {
			SdiDevice *srmDevice = SdiDevice::instance();

			err = srmDevice != NULL ? srmDevice->getSrm(m_localSrm) : 1;
			if (err == 0) {
				err = m_channel->getPeerAddress(m_peerAddr);
				if (err == 0) {
					SwNetAddress localAddr;

					err = m_channel->getLocalAddress(localAddr);
					if (err == 0) {
						err = localAddr.getHost(m_localHost);
						if (err == 0) {
							err = initMasks();
							if (err == 0) {
								if (m_stateMasks[0] != NULL &&
								    m_sinkMasks[13] != NULL &&
								    m_sinkMasks[16] != NULL) {
									if (m_isMoveOperation) {
										if (m_isMoveFinalize)
											m_state = new (std::nothrow)
												SwAkeStateTracker(m_sinkMasks[13]);
										else
											m_state = new (std::nothrow)
												SwAkeStateTracker(m_sinkMasks[16]);
									} else {
										m_state = new (std::nothrow)
											SwAkeStateTracker(m_stateMasks[0]);
									}
									if (m_state != NULL) {
										err = m_timeout->prepare();
										if (err == 0) {
											m_timeout->start();
											m_protocol = new (std::nothrow)
												SwAkeProtocol(m_sessionId, this,
													      m_channel, m_config,
													      m_state, m_procInfo);
											if (m_protocol != NULL)
												err = m_protocol->process();
											else
												err = 2;
										}
									} else {
										err = 2;
									}
								} else {
									err = 1;
								}
							}
						}
					}
				}
			}
		}
	} else {
		err = 2;
	}
	if (err != 0) {
		cleanupAkeObjects();
		cleanupMasks();
		cleanupCrypto();
	}
	return err;
}

int SwSinkAkeSession::attachThread(SwSinkAuthThread *thread)
{
	m_thread = thread;
	return initSession();
}

int SwSinkAkeSession::runAuth(uint8_t akeProcedure, uint8_t exchangeKey)
{
	if (m_procInfo != NULL && m_localCert != NULL && m_state != NULL &&
	    m_stateMasks[4] != NULL && m_protocol != NULL && m_timeout != NULL) {
		int err;
		uint32_t retry = 0;

		do {
			SdiDevice *device = SdiDevice::instance();

			if (device != NULL)
				err = device->getExchangeKeyLabel(&m_sdiSessionId,
								  m_sessionId);
			else
				err = 1;
			if (err == 1507) {
				swSleepMs(1000);
				retry++;
			} else {
				retry = 10;
			}
		} while (retry < 10);
		if (err == 0) {
			m_sdiSessionOpen = 1;
			err = m_isMove ? m_procInfo->set(akeProcedure, exchangeKey,
							 m_moveSessionId)
				       : m_procInfo->set(akeProcedure, exchangeKey,
							 m_sdiSessionId);
			if (err == 0) {
				if (m_isMove) {
					SwAkeMvInitiateRspCmd command(m_procInfo->akeLabel());

					err = command.build();
					if (err == 0) {
						err = m_protocol->ownerRun(&command);
						if (err != 0)
							err = 1517;
					}
				} else {
					err = sendChallengeCommand();
				}
			}
		}
		if (err != 0) {
			onAuthError(err, 1);
			m_sdiSessionId = 0;
			if (m_localNonce != NULL) {
				delete[] m_localNonce;
				m_localNonce = NULL;
			}
		} else {
			if (m_isMove) {
				m_timeout->onMoveInitiateSent();
				m_state->setStateMask(m_sinkMasks[10]);
			} else {
				m_timeout->onChallengeSent();
				m_state->setStateMask(m_stateMasks[4]);
			}
			err = m_protocol->readerRun();
		}
		if (m_timeout != NULL) {
			delete m_timeout;
			m_timeout = NULL;
		}
		return err;
	}
	onAuthError(4, 1);
	if (m_timeout != NULL) {
		delete m_timeout;
		m_timeout = NULL;
	}
	return 4;
}

int SwSinkAkeSession::runMoveFinalize(const struct SwMwMoveMessage *msg,
				      uint8_t akeProcedure, uint8_t exchangeKey)
{
	if (m_procInfo != NULL && m_state != NULL && m_protocol != NULL &&
	    m_timeout != NULL && m_sinkMasks[14] != NULL && m_content != NULL) {
		int err = m_procInfo->set(akeProcedure, exchangeKey, 0xFF);

		if (err == 0) {
			SwAkeMvFinalizeCmd command(msg->label, msg->key, msg->first);

			err = command.build();
			if (err == 0) {
				if (m_protocol->ownerRun(&command) != 0) {
					err = 1017;
				} else {
					err = m_content->deactivateMove(m_peerAddr, msg->label);
					if (err != 0)
						err = 0;
				}
			}
		}
		if (err != 0) {
			onMoveFinalizeError(err, msg->label, 1);
		} else {
			loadMoveState(msg);
			m_timeout->onMoveFinalizeSent();
			m_state->setStateMask(m_sinkMasks[14]);
			err = m_protocol->readerRun();
		}
		if (m_timeout != NULL) {
			delete m_timeout;
			m_timeout = NULL;
		}
		return err;
	}
	onMoveFinalizeError(4, msg->label, 1);
	if (m_timeout != NULL) {
		delete m_timeout;
		m_timeout = NULL;
	}
	return 4;
}

int SwSinkAkeSession::runMoveComplete(uint8_t label, uint8_t akeProcedure,
				      uint8_t exchangeKey)
{
	if (m_procInfo != NULL && m_state != NULL && m_protocol != NULL &&
	    m_timeout != NULL && m_sinkMasks[17] != NULL) {
		int err = m_procInfo->set(akeProcedure, exchangeKey, 0xFF);

		if (err == 0) {
			SwAkeMvCompleteCmd command(label);

			err = command.build();
			if (err == 0) {
				err = m_protocol->ownerRun(&command);
				if (err != 0)
					err = 1017;
			}
		}
		if (err != 0) {
			onMoveCompleteError(err, label, 1);
		} else {
			setMoveState(label);
			m_timeout->onMoveCompleteSent();
			m_state->setStateMask(m_sinkMasks[17]);
			err = m_protocol->readerRun();
		}
		if (m_timeout != NULL) {
			delete m_timeout;
			m_timeout = NULL;
		}
		return err;
	}
	onMoveCompleteError(4, label, 1);
	if (m_timeout != NULL) {
		delete m_timeout;
		m_timeout = NULL;
	}
	return 4;
}

void SwSinkAkeSession::handleCommand(SwAkePacket *pkt)
{
	uint64_t type = pkt->typeMask();

	if (type == SW_AKE_CHALLENGE_CMD) {
		handleChallengeCommand(pkt);
	} else if (type == SW_AKE_RESPONSE_CMD) {
		handleResponseCommand(pkt);
	} else if (type == SW_AKE_EXCHANGE_KEY_CMD) {
		handleExchangeKeyCommand(pkt);
		delete pkt;
	} else if (type == SW_AKE_SRM_CMD) {
		handleSrmCommand(pkt);
	} else if (type == SW_AKE_AKE_CANCEL_CMD) {
		handleCancelCommand(pkt);
		delete pkt;
	} else if (type == SW_AKE_RTT_READY_CMD) {
		handleRttReadyCommand(pkt);
		delete pkt;
	} else if (type == SW_AKE_RTT_SETUP_CMD) {
		handleRttSetupCommand(pkt);
		delete pkt;
	} else if (type == SW_AKE_RTT_TEST_CMD) {
		handleRttTestCommand(pkt);
		delete pkt;
	} else if (type == SW_AKE_RTT_VERIFY_CMD) {
		handleRttVerifyCommand(pkt);
		delete pkt;
	} else if (type == SW_AKE_MV_EXCHANGE_KEY_CMD) {
		handleMvExchangeKeyCommand(pkt);
		delete pkt;
	} else if (type == SW_AKE_MV_CANCEL_CMD) {
		handleMvCancelCommand(pkt);
		delete pkt;
	} else {
		discardPacket(pkt);
		notifyError(1);
	}
}

void SwSinkAkeSession::handleResponse(SwAkePacket *pkt)
{
	uint64_t type = pkt->typeMask();

	if (type == SW_AKE_CHALLENGE_RSP) {
		handleChallengeResponse(pkt);
	} else if (type == SW_AKE_RESPONSE_RSP) {
		handleResponseResponse(pkt);
	} else if (type == SW_AKE_SRM_RSP) {
		handleSrmResponse(pkt);
	} else if (type == SW_AKE_AKE_CANCEL_RSP) {
		delete pkt;
	} else if (type == SW_AKE_CONTENT_KEY_REQ_RSP) {
		delete pkt;
	} else if (type == SW_AKE_STATUS_RSP) {
		delete pkt;
	} else if (type == SW_AKE_RTT_READY_RSP) {
		handleRttReadyResponse();
		delete pkt;
	} else if (type == SW_AKE_BG_RTT_INITIATE_RSP) {
		delete pkt;
	} else if (type == SW_AKE_RESPONSE2_RSP) {
		handleResponse2Response();
		delete pkt;
	} else if (type == SW_AKE_CAPABILITY_REQ_RSP) {
		delete pkt;
	} else if (type == SW_AKE_MV_INITIATE_RSP_RSP) {
		handleMvInitiateRspResponse();
		delete pkt;
	} else if (type == SW_AKE_MV_CANCEL_RSP) {
		delete pkt;
	} else if (type == SW_AKE_MV_FINALIZE_RSP) {
		handleMvFinalizeResponse(pkt);
		delete pkt;
	} else if (type == SW_AKE_MV_COMPLETE_RSP) {
		handleMvCompleteResponse(pkt);
		delete pkt;
	} else {
		discardPacket(pkt);
		notifyError(1);
	}
}

void SwSinkAkeSession::handleControlFrame(SwAkeControlFrame *frame)
{
	int err = 0;
	uint8_t subfunction = 0;
	bool valid = frame->hasValidLength(&subfunction);

	discardPacket(frame);
	if (valid) {
		bool srmFailed = false;

		if (SwAkeChallengeRsp::SUBFUNCTION == subfunction) {
			err = 1543;
		} else if (SwAkeResponseRsp::SUBFUNCTION == subfunction) {
			err = 1544;
		} else if (SwAkeSrmRsp::SUBFUNCTION == subfunction) {
			srmFailed = true;
			err = 1545;
		} else if (SwAkeContentKeyReqRsp::SUBFUNCTION == subfunction) {
			err = 1546;
		} else if (SwAkeCancelRsp::SUBFUNCTION == subfunction) {
			err = 1547;
		} else if (SwAkeStatusRsp::SUBFUNCTION == subfunction) {
			err = 1548;
		} else if (SwAkeRttReadyRsp::SUBFUNCTION == subfunction) {
			err = 1549;
		} else if (SwAkeBgRttInitiateRsp::SUBFUNCTION == subfunction) {
			err = 1550;
		} else if (SwAkeMvInitiateRspRsp::SUBFUNCTION == subfunction) {
			err = 1553;
		} else if (SwAkeMvCancelRsp::SUBFUNCTION == subfunction) {
			err = 1554;
		} else if (SwAkeMvFinalizeRsp::SUBFUNCTION == subfunction) {
			err = 1555;
		} else if (SwAkeMvCompleteRsp::SUBFUNCTION == subfunction) {
			err = 1556;
		} else {
			err = 1;
		}
		if (srmFailed)
			onSrmError(err, 1);
		else
			notifyError(err);
	} else {
		reportStatus(1551);
	}
}

void SwSinkAkeSession::handleRejectedResponse(SwAkePacket *pkt)
{
	int err = 0;
	uint8_t subfunction = pkt->subfunction();
	uint8_t status = pkt->status();

	discardPacket(pkt);

	bool srmFailed = false;

	if (SwAkeChallengeRsp::SUBFUNCTION == subfunction) {
		if (SwAkeRejectedRsp::ANY_OTHER_ERROR == status)
			err = 1524;
		else if (SwAkeRejectedRsp::NO_MORE_AUTHENTICATION == status)
			err = 1523;
		else
			err = 1542;
	} else if (SwAkeResponseRsp::SUBFUNCTION == subfunction) {
		if (SwAkeRejectedRsp::AUTHENTICATION_FAILED == status)
			err = 1525;
		else if (SwAkeRejectedRsp::ANY_OTHER_ERROR == status)
			err = 1526;
		else
			err = 1542;
	} else if (SwAkeSrmRsp::SUBFUNCTION == subfunction) {
		srmFailed = true;
		if (SwAkeRejectedRsp::ANY_OTHER_ERROR == status)
			err = 1527;
		else
			err = 1542;
	} else if (SwAkeContentKeyReqRsp::SUBFUNCTION == subfunction) {
		if (SwAkeRejectedRsp::ANY_OTHER_ERROR == status)
			err = 1528;
		else
			err = 1542;
	} else if (SwAkeCancelRsp::SUBFUNCTION == subfunction) {
		if (SwAkeRejectedRsp::ANY_OTHER_ERROR == status)
			err = 1529;
		else
			err = 1542;
	} else if (SwAkeStatusRsp::SUBFUNCTION == subfunction) {
		if (SwAkeRejectedRsp::NO_INFORMATION == status)
			err = 1530;
		else
			err = 1542;
	} else if (SwAkeRttReadyRsp::SUBFUNCTION == subfunction) {
		if (SwAkeRejectedRsp::ANY_OTHER_ERROR == status)
			err = 1531;
		else
			err = 1542;
	} else if (SwAkeBgRttInitiateRsp::SUBFUNCTION == subfunction) {
		if (SwAkeRejectedRsp::NO_MORE_AUTHENTICATION == status)
			err = 1532;
		else if (SwAkeRejectedRsp::ANY_OTHER_ERROR == status)
			err = 1533;
		else
			err = 1542;
	} else if (SwAkeMvInitiateRspRsp::SUBFUNCTION == subfunction) {
		if (SwAkeRejectedRsp::ANY_OTHER_ERROR == status)
			err = 1535;
		else if (SwAkeRejectedRsp::NO_MORE_AUTHENTICATION == status)
			err = 1534;
		else
			err = 1542;
	} else if (SwAkeMvCancelRsp::SUBFUNCTION == subfunction) {
		if (SwAkeRejectedRsp::ANY_OTHER_ERROR == status)
			err = 1536;
		else
			err = 1542;
	} else if (SwAkeMvFinalizeRsp::SUBFUNCTION == subfunction) {
		if (SwAkeRejectedRsp::ANY_OTHER_ERROR == status)
			err = 1538;
		else if (SwAkeRejectedRsp::NO_MORE_AUTHENTICATION == status)
			err = 1537;
		else
			err = 1542;
	} else if (SwAkeMvCompleteRsp::SUBFUNCTION == subfunction) {
		if (SwAkeRejectedRsp::ANY_OTHER_ERROR == status)
			err = 1540;
		else if (SwAkeRejectedRsp::NO_MORE_AUTHENTICATION == status)
			err = 1539;
		else
			err = 1542;
	} else {
		err = 1;
	}
	if (srmFailed)
		onSrmError(err, 1);
	else
		notifyError(err);
}

int SwSinkAkeSession::setRttTrial(uint16_t trial)
{
	if (trial > 0x3FF)
		return 5;
	m_rttTrial = trial;
	return computeRttMacs(1);
}

int SwSinkAkeSession::getRttVerifyMac(uint8_t *outMac)
{
	if (outMac != NULL)
		return computeRttMac(outMac, 1);
	return 5;
}

uint8_t SwSinkAkeSession::isAuthenticated()
{
	return m_authenticated;
}

bool SwSinkAkeSession::getActiveMoveLabel(uint8_t *outLabel)
{
	if (m_hasMoveState)
		*outLabel = m_moveMsg.label;
	else
		*outLabel = 0;
	return m_hasMoveState;
}

int SwSinkAkeSession::sendMoveFinalize(const struct SwMwMoveMessage *msg)
{
	if (m_state != NULL && m_protocol != NULL && m_timeout != NULL &&
	    m_sinkMasks[14] != NULL && m_content != NULL) {
		if (swTrackerMaskPredCopy14(m_state)) {
			onMoveFinalizeError(8, msg->label, 1);
			return 8;
		}

		SwAkeMvFinalizeCmd command(msg->label, msg->key, msg->first);
		int err = command.build();

		if (err == 0) {
			m_state->setStateMask(m_sinkMasks[14]);
			if (m_protocol->ownerRun(&command) != 0) {
				err = 1017;
			} else {
				err = m_content->deactivateMove(m_peerAddr, msg->label);
				if (err != 0)
					err = 0;
			}
		}
		if (err != 0) {
			onMoveFinalizeError(err, msg->label, 1);
		} else {
			loadMoveState(msg);
			m_timeout->onMoveFinalizeSent();
		}
		return err;
	}
	onMoveFinalizeError(4, msg->label, 1);
	return 4;
}

int SwSinkAkeSession::sendMoveComplete(uint8_t label)
{
	if (m_state != NULL && m_protocol != NULL && m_timeout != NULL &&
	    m_sinkMasks[17] != NULL) {
		if (swTrackerMaskPredCopy04(m_state)) {
			onMoveCompleteError(8, label, 1);
			return 8;
		}

		SwAkeMvCompleteCmd command(label);
		int err = command.build();

		if (err == 0) {
			m_state->setStateMask(m_sinkMasks[17]);
			err = m_protocol->ownerRun(&command);
			if (err != 0)
				err = 1017;
		}
		if (err != 0) {
			onMoveCompleteError(err, label, 1);
		} else {
			setMoveState(label);
			m_timeout->onMoveCompleteSent();
		}
		return err;
	}
	onMoveCompleteError(4, label, 1);
	return 4;
}

int SwSinkAkeSession::sendMoveCancel(uint8_t label)
{
	SwAkeMvCancelCmd command(0, label);
	int err = command.build();

	if (err == 0) {
		err = m_protocol->ownerRun(&command);
		if (err != 0)
			err = 1017;
	}
	return err;
}

void SwSinkAkeSession::resetAndStopMove()
{
	if (m_state != NULL && m_stateMasks[20] != NULL) {
		m_state->setStateMask(m_stateMasks[20]);
		shutdownChannel();
		stopChannel();
	}
}

/* ---- SwAkeProtocolHost (0x8101ED70..0x81020A70) ---- */

/* replace one state mask with a new one for the given mask value */
SwAkeStateMask *SwAkeProtocolHost::createStateMask(SwAkeStateMask **slot,
						   uint64_t mask)
{
	if (slot == NULL)
		return reinterpret_cast<SwAkeStateMask *>(slot);
	if (*slot != NULL) {
		delete *slot;
		*slot = NULL;
	}
	SwAkeStateMask *created = new (std::nothrow) SwAkeStateMask(mask);
	*slot = created;
	return created;
}

int SwAkeProtocolHost::createStateMasks()
{
	int result = 0;

	createStateMask(&m_stateWait, g_swMaskEfd0);
	createStateMask(&m_stateConfirm, g_swMaskEfd8);
	createStateMask(&m_stateDone, g_swMaskEfe0);
	createStateMask(&m_stateError, g_swMaskEfe8);
	createStateMask(&m_stateMoveConfirm, g_swMaskEe90);
	if (m_stateWait == NULL || m_stateConfirm == NULL || m_stateDone == NULL ||
	    m_stateError == NULL || m_stateMoveConfirm == NULL)
		return 2;
	return result;
}

int SwAkeProtocolHost::releaseStateMask(SwAkeStateMask **slot)
{
	if (slot == NULL)
		return 0;
	if (*slot == NULL)
		return 0;
	delete *slot;
	*slot = NULL;
	return 0;
}

int SwAkeProtocolHost::releaseStateMasks()
{
	releaseStateMask(&m_stateMoveConfirm);
	releaseStateMask(&m_stateError);
	releaseStateMask(&m_stateDone);
	releaseStateMask(&m_stateConfirm);
	return releaseStateMask(&m_stateWait);
}

/* release the unit, the tracker, the channel and the wait condition */
int SwAkeProtocolHost::releaseObjects()
{
	releaseUnit();
	if (m_tracker != NULL) {
		delete m_tracker;
		m_tracker = NULL;
	}
	if (m_channel != NULL) {
		closeChannel();
		delete m_channel;
		m_channel = NULL;
	}
	if (m_waitCond != NULL) {
		delete m_waitCond;
		m_waitCond = NULL;
		return 0;
	}
	return 0;
}

int SwAkeProtocolHost::closeChannel()
{
	int result;

	if (m_channel == NULL)
		return 4;
	m_channel->abort();
	result = m_channel->disconnectSocket();
	if (result == 0)
		return m_channel->close();
	return result;
}

int SwAkeProtocolHost::finish()
{
	return stopSession();
}

int SwAkeProtocolHost::notifyError(int error)
{
	stopSession();
	return m_owner->onHostError(error);
}

int SwAkeProtocolHost::setWaiting()
{
	m_waiting = 1;
	return stopReader();
}

int SwAkeProtocolHost::stopSession()
{
	m_owner->clearBusy();
	if (m_unit != NULL)
		return m_unit->readerStop();
	return 0;
}

int SwAkeProtocolHost::stopReader()
{
	if (m_unit != NULL)
		return m_unit->readerStop();
	return 0;
}

/* open the channel, start the unit, check the connection and send the key
 * confirmation, then wait for the answer in the confirm state */
int SwAkeProtocolHost::startSession()
{
	if (m_tracker == NULL || m_stateConfirm == NULL ||
	    m_stateMoveConfirm == NULL)
		return 1;
	releaseUnit();
	if (m_channel != NULL) {
		delete m_channel;
		m_channel = NULL;
	}
	int err = process();
	if (err == 0)
		err = startUnit();
	if (err == 0)
		err = stopUnit();
	if (err == 0)
		err = sendMoveKey();
	if (err != 0)
		return err;
	if (m_unit == NULL)
		return 1;
	if (m_isMove)
		m_tracker->setStateMask(m_stateMoveConfirm);
	else
		m_tracker->setStateMask(m_stateConfirm);
	return m_unit->readerRun();
}

/* check the source's CONT_KEY_CONF answer: a confirmed key ends the
 * session, an unconfirmed one waits for the next confirmation */
void SwAkeProtocolHost::processContKeyConfResponse(SwAkePacket *response)
{
	if (m_tracker == NULL || m_stateError == NULL) {
		notifyError(1);
		return;
	}
	const uint8_t *data = NULL;
	uint32_t size = 0;
	int err = response->getBody(&data, &size);

	if (err == 0) {
		uint8_t counter[8];
		uint8_t contentNonce[8];
		uint8_t mac[10];
		uint8_t confirmed;

		memset(counter, 0, sizeof(counter));
		memset(contentNonce, 0, sizeof(contentNonce));
		memset(mac, 0, sizeof(mac));
		confirmed = 0;
		if (data != NULL) {
			SdiDevice *device;

			memcpy(counter, data, sizeof(counter));
			memcpy(contentNonce, data + 8, sizeof(contentNonce));
			memcpy(mac, data + 8 + 8, sizeof(mac));
			device = SdiDevice::instance();
			if (device != NULL)
				err = device->verifyMoveMac(&confirmed,
							    m_sessionId,
							    counter, contentNonce,
							    mac);
			else
				err = 1;
		} else {
			err = 1;
		}
		if (err == 0) {
			if (confirmed != 0) {
				m_tracker->setStateMask(m_stateDone);
				finish();
			} else {
				err = startWait();
			}
		}
	}
	if (err != 0) {
		m_tracker->setStateMask(m_stateError);
		notifyError(err);
	}
}

void SwAkeProtocolHost::processMvContKeyConfResponse(SwAkePacket *response)
{
	if (m_tracker == NULL || m_stateError == NULL) {
		notifyError(1);
		return;
	}
	const uint8_t *data = NULL;
	uint32_t size = 0;
	int err = response->getBody(&data, &size);

	if (err == 0) {
		uint8_t counter[8];
		uint8_t contentNonce[8];
		uint8_t mac[10];
		uint8_t confirmed;
		uint8_t moveFlag;

		memset(counter, 0, sizeof(counter));
		memset(contentNonce, 0, sizeof(contentNonce));
		memset(mac, 0, sizeof(mac));
		moveFlag = 0;
		confirmed = 0;
		if (data != NULL) {
			SdiDevice *device;

			memcpy(counter, data, sizeof(counter));
			memcpy(contentNonce,
			       data + SwAkeMvContKeyConfRsp::COUNTER_SIZE,
			       sizeof(contentNonce));
			memcpy(mac,
			       data + SwAkeMvContKeyConfRsp::COUNTER_SIZE +
				       SwAkeMvContKeyConfRsp::CONTENT_NONCE_SIZE,
			       sizeof(mac));
			moveFlag = *(data + SwAkeMvContKeyConfRsp::COUNTER_SIZE +
				     SwAkeMvContKeyConfRsp::CONTENT_NONCE_SIZE +
				     SwAkeMvContKeyConfRsp::MAC_SIZE);
			device = SdiDevice::instance();
			if (device != NULL)
				err = device->verifyMoveMac(&confirmed,
							    m_sessionId,
							    counter, contentNonce,
							    mac);
			else
				err = 1;
		} else {
			err = 1;
		}
		if (err == 0) {
			if (confirmed != 0) {
				m_tracker->setStateMask(m_stateDone);
				finish();
			} else {
				err = startWait();
			}
		}
	}
	if (err != 0) {
		m_tracker->setStateMask(m_stateError);
		notifyError(err);
	}
}

/* answer an AKE status command through the unit: the status comes from the
 * config's version flag, then from the tracker's state */
int SwAkeProtocolHost::sendRttSetup(SwAkePacket *pkt)
{
	int err = 0;

	if (m_tracker == NULL || m_unit == NULL)
		return notifyError(1);

	uint8_t status = SwAkeStatusRsp::STATUS_NONE;

	if (m_config->versionFlag())
		status = SwAkeStatusRsp::STATUS;
	else if (m_tracker->stateMaskBit0())
		status = SwAkeStatusRsp::STATUS_NONE;
	else
		status = SwAkeStatusRsp::STATUS;
	err = m_unit->sendRttSetupResponse(pkt, status);
	if (err != 0)
		return notifyError(err);
	return err;
}

/* MV_CANCEL: a cancel for one of our move sessions goes to the unit and the
 * observer, any other one is answered with a status response */
void SwAkeProtocolHost::handleMovePacket(SwAkePacket *pkt)
{
	if (m_unit == NULL) {
		notifyError(1);
		return;
	}
	SwMwContentSupport *support = NULL;
	int err = SwMwContentSupportCreate(&support);

	if (support == NULL) {
		notifyError(1);
		return;
	}
	SwContent *content = NULL;

	if (err != 0) {
		notifyError(1);
		return;
	}
	content = ((SwContentSupport *)support)->content();
	if (content == NULL) {
		notifyError(1);
		return;
	}
	SwAkeObserverBase *observer = content->observer();

	if (observer == NULL) {
		notifyError(1);
		return;
	}
	int result = 0;
	bool isMove = false;
	uint8_t label = 0;

	result = static_cast<SwAkeMvCancelCmd *>(pkt)->getCancelCode(&label);
	if (result == 0) {
		bool notMove = false;

		/* 100: no session found yet; only the move table is searched */
		result = 100;
		if (result == 100) {
			uint8_t found = 0;

			result = content->getMoveState(&found, *m_peerAddress, label);
			if (result == 0)
				notMove = !found;
		}
		if (result == 0) {
			if (notMove)
				isMove = false;
			else
				isMove = true;
		}
	}
	if (isMove)
		result = m_unit->handlePacket(pkt, 1, 0);
	else
		result = m_unit->sendStatusResponse(
			pkt, SwAkeRejectedRsp::ANY_OTHER_ERROR);
	if (result != 0) {
		notifyError(1);
		return;
	}
	if (isMove)
		observer->onMoveCancelReceived(*m_peerAddress, label);
}

/* enter the wait state once; a second confirmation request fails */
int SwAkeProtocolHost::startWait()
{
	int result;

	if (m_tracker == NULL || m_stateWait == NULL)
		return 1;
	result = 0;
	if (m_waiting != 0)
		return 1501;
	m_tracker->setStateMask(m_stateWait);
	setWaiting();
	return result;
}

/* (re)create the TCP channel and connect it to the source */
int SwAkeProtocolHost::process()
{
	if (m_channel != NULL) {
		delete m_channel;
		m_channel = NULL;
	}
	m_channel = new (std::nothrow) SwAkeTcpChannel();
	if (m_channel != NULL)
		return m_channel->connectTo(*m_peerAddress);
	return 2;
}

int SwAkeProtocolHost::startUnit()
{
	if (m_channel == NULL || m_tracker == NULL)
		return 1;
	releaseUnit();
	m_unit = new (std::nothrow) SwAkeProtocolUnit(this, m_channel, m_config,
						      m_tracker);
	if (m_unit != NULL)
		return m_unit->process();
	return 2;
}

void SwAkeProtocolHost::releaseUnit()
{
	SwScopedLock lock;

	if (lock.lock(m_unitMutex) != 0 && m_unit != NULL) {
		delete m_unit;
		m_unit = NULL;
	}
}

/* the connection must still be one the content's observer accepts */
int SwAkeProtocolHost::stopUnit()
{
	int result = 0;
	SwMwContentSupport *support = NULL;
	int err = SwMwContentSupportCreate(&support);

	if (support == NULL)
		return 1;
	SwContent *content = NULL;

	if (err == 0)
		content = ((SwContentSupport *)support)->content();
	if (content == NULL)
		result = 1;
	if (content != NULL) {
		int sock = 0;

		if (m_channel == NULL)
			err = 1;
		else
			err = m_channel->getSocketFd(&sock);
		if (err != 0) {
			result = 1;
		} else {
			SwAkeObserverBase *observer = content->observer();
			uint8_t valid = observer->isValidConnection(sock);

			if (!valid)
				result = 1026;
		}
	}
	return result;
}

/* send CONT_KEY_CONF (or MV_CONT_KEY_CONF) with the next counter value */
int SwAkeProtocolHost::sendMoveKey()
{
	if (m_unit == NULL)
		return 1;
	int sessionId = 0;
	uint8_t haveSession = (uint8_t)m_owner->getSessionData(&sessionId);

	if (haveSession == 0)
		return 1;
	m_owner->nextCounter();

	uint8_t mac[10];
	uint8_t nonce[8];
	int err;

	memset(mac, 0, sizeof(mac));
	memset(nonce, 0, sizeof(nonce));

	SdiDevice *device = SdiDevice::instance();

	if (device != NULL)
		err = device->genMoveKey(mac, nonce, sessionId,
					 m_owner->counter());
	else
		err = 1;
	if (err == 0) {
		if (m_isMove) {
			SwAkeMvContKeyConfCmd command(nonce, m_owner->counter(), mac,
						      m_moveLabel);

			err = command.build();
			if (err == 0) {
				err = m_unit->ownerRun(&command);
				if (err != 0)
					err = 1503;
			}
		} else {
			SwAkeContKeyConfCmd command(nonce, m_owner->counter(), mac);

			err = command.build();
			if (err == 0) {
				err = m_unit->ownerRun(&command);
				if (err != 0)
					err = 1502;
			}
		}
	}
	return err;
}

SwAkeProtocolHost::SwAkeProtocolHost(uint32_t sessionId,
				     const SwAkeConfig *config,
				     const SwNetAddress *peerAddress,
				     SwSinkCkcThread *owner, uint8_t isMove,
				     uint8_t moveLabel)
	: m_sessionId(sessionId), m_config(config), m_peerAddress(peerAddress),
	  m_owner(owner), m_waiting(0), m_stateWait(NULL), m_stateConfirm(NULL),
	  m_stateDone(NULL), m_stateError(NULL), m_stateMoveConfirm(NULL),
	  m_unitMutex(), m_waitMutex(), m_waitCond(NULL), m_isMove(isMove),
	  m_moveLabel(moveLabel), m_tracker(NULL), m_channel(NULL), m_unit(NULL)
{
}

SwAkeProtocolHost::~SwAkeProtocolHost()
{
	releaseObjects();
	releaseStateMasks();
}

/* (re)create the state masks, the wait condition and the tracker */
int SwAkeProtocolHost::init()
{
	int result;

	releaseObjects();
	releaseStateMasks();
	result = createStateMasks();
	if (result == 0) {
		result = m_waitMutex.createCondition(&m_waitCond);
		if (result == 0)
			result = (m_waitCond == NULL);
	}
	if (result == 0) {
		if (m_stateWait != NULL) {
			if (m_tracker != NULL) {
				delete m_tracker;
				m_tracker = NULL;
			}
			m_tracker = new (std::nothrow) SwAkeStateTracker(m_stateWait);
			if (m_tracker == NULL)
				result = 2;
		} else {
			result = 1;
		}
	}
	if (result != 0) {
		releaseObjects();
		releaseStateMasks();
	}
	return result;
}

int SwAkeProtocolHost::fail(int error)
{
	if (m_tracker != NULL && m_stateError != NULL) {
		m_tracker->setStateMask(m_stateError);
		return notifyError(error);
	}
	return 0;
}

/* one confirmation round; a source that asked us to wait gets one more
 * round after the wait (up to 60 s) */
int SwAkeProtocolHost::runStep()
{
	int err = 0;

	err = startSession();
	if (err == 0 && m_waiting != 0) {
		int waitErr = 0;
		uint8_t locked = m_waitMutex.lock();

		if (locked == 0) {
			waitErr = 1;
		} else {
			if (m_waitCond == NULL) {
				waitErr = 1;
			} else if (m_owner->running() != 0) {
				waitErr = m_waitCond->wait(60000);
				if (waitErr != 0 && waitErr == 9)
					waitErr = 0;
			}
			locked = m_waitMutex.unlock();
			if (locked == 0)
				waitErr = 1;
		}
		if (m_owner->isBusy() != 0)
			err = startSession();
	}
	return err;
}

/* handle an MV_CANCEL command; anything else is released and fails the
 * session */
void SwAkeProtocolHost::dispatchMovePacket(SwAkePacket *pkt)
{
	uint64_t type = pkt->typeMask();

	if (type == SW_AKE_MV_CANCEL_CMD) {
		handleMovePacket(pkt);
		delete pkt;
	} else {
		releasePacket(pkt);
		notifyError(1);
	}
}

void SwAkeProtocolHost::handleContKeyConfResponse(SwAkePacket *response)
{
	processContKeyConfResponse(response);
	if (response != NULL)
		delete response;
}

void SwAkeProtocolHost::handleMvContKeyConfResponse(SwAkePacket *response)
{
	processMvContKeyConfResponse(response);
	if (response != NULL)
		delete response;
}

/* answer an AKE status command; anything else is released and fails the
 * session */
void SwAkeProtocolHost::dispatchStatusPacket(SwAkePacket *pkt)
{
	uint64_t type = pkt->typeMask();

	if (type == SW_AKE_STATUS_CMD) {
		sendRttSetup(pkt);
		delete pkt;
	} else {
		releasePacket(pkt);
		notifyError(1);
	}
}

/* end the current phase with a received frame: a failed wait resets the
 * tracker and fails the session; the frame is released either way */
void SwAkeProtocolHost::dispatchPacketWithPhase(SwAkeFrameBase *frame)
{
	int err = 0;

	if (m_tracker == NULL || m_stateError == NULL)
		err = 1;
	else
		err = startWait();
	if (err != 0) {
		m_tracker->setStateMask(m_stateError);
		notifyError(err);
	}
	releasePacket(frame);
}

/* delete a received frame through its own class (0x8102010A) */
void SwAkeProtocolHost::releasePacket(SwAkeFrameBase *frame)
{
	if (frame->isAkeFrame()) {
		SwAkePacket *packet = static_cast<SwAkePacket *>(frame);
		uint64_t type = packet->typeMask();

		if (type == SW_AKE_CHALLENGE_CMD) {
			SwAkeChallengeCmd *received = static_cast<SwAkeChallengeCmd *>(packet);

			delete received;
		} else if (type == SW_AKE_RESPONSE_CMD) {
			SwAkeResponseCmd *received = static_cast<SwAkeResponseCmd *>(packet);

			delete received;
		} else if (type == SW_AKE_EXCHANGE_KEY_CMD) {
			SwAkeExchangeKeyCmd *received = static_cast<SwAkeExchangeKeyCmd *>(packet);

			delete received;
		} else if (type == SW_AKE_SRM_CMD) {
			SwAkeSrmCmd *received = static_cast<SwAkeSrmCmd *>(packet);

			delete received;
		} else if (type == SW_AKE_AKE_CANCEL_CMD) {
			SwAkeCancelCmd *received = static_cast<SwAkeCancelCmd *>(packet);

			delete received;
		} else if (type == SW_AKE_CONTENT_KEY_REQ_CMD) {
			SwAkeContentKeyReqCmd *received = static_cast<SwAkeContentKeyReqCmd *>(packet);

			delete received;
		} else if (type == SW_AKE_STATUS_CMD) {
			SwAkeStatusCmd *received = static_cast<SwAkeStatusCmd *>(packet);

			delete received;
		} else if (type == SW_AKE_RTT_READY_CMD) {
			SwAkeRttReadyCmd *received = static_cast<SwAkeRttReadyCmd *>(packet);

			delete received;
		} else if (type == SW_AKE_RTT_SETUP_CMD) {
			SwAkeRttSetupCmd *received = static_cast<SwAkeRttSetupCmd *>(packet);

			delete received;
		} else if (type == SW_AKE_RTT_TEST_CMD) {
			SwAkeRttTestCmd *received = static_cast<SwAkeRttTestCmd *>(packet);

			delete received;
		} else if (type == SW_AKE_RTT_VERIFY_CMD) {
			SwAkeRttVerifyCmd *received = static_cast<SwAkeRttVerifyCmd *>(packet);

			delete received;
		} else if (type == SW_AKE_BG_RTT_INITIATE_CMD) {
			SwAkeBgRttInitiateCmd *received = static_cast<SwAkeBgRttInitiateCmd *>(packet);

			delete received;
		} else if (type == SW_AKE_CONT_KEY_CONF_CMD) {
			SwAkeContKeyConfCmd *received = static_cast<SwAkeContKeyConfCmd *>(packet);

			delete received;
		} else if (type == SW_AKE_RESPONSE2_CMD) {
			SwAkeResponse2Cmd *received = static_cast<SwAkeResponse2Cmd *>(packet);

			delete received;
		} else if (type == SW_AKE_CAPABILITY_REQ_CMD) {
			SwAkeCapabilityReqCmd *received = static_cast<SwAkeCapabilityReqCmd *>(packet);

			delete received;
		} else if (type == SW_AKE_MV_INITIATE_CMD) {
			SwAkeMvInitiateCmd *received = static_cast<SwAkeMvInitiateCmd *>(packet);

			delete received;
		} else if (type == SW_AKE_MV_INITIATE_RSP_CMD) {
			SwAkeMvInitiateRspCmd *received = static_cast<SwAkeMvInitiateRspCmd *>(packet);

			delete received;
		} else if (type == SW_AKE_MV_EXCHANGE_KEY_CMD) {
			SwAkeMvExchangeKeyCmd *received = static_cast<SwAkeMvExchangeKeyCmd *>(packet);

			delete received;
		} else if (type == SW_AKE_MV_CONT_KEY_CONF_CMD) {
			SwAkeMvContKeyConfCmd *received = static_cast<SwAkeMvContKeyConfCmd *>(packet);

			delete received;
		} else if (type == SW_AKE_MV_CANCEL_CMD) {
			SwAkeMvCancelCmd *received = static_cast<SwAkeMvCancelCmd *>(packet);

			delete received;
		} else if (type == SW_AKE_MV_FINALIZE_CMD) {
			SwAkeMvFinalizeCmd *received = static_cast<SwAkeMvFinalizeCmd *>(packet);

			delete received;
		} else if (type == SW_AKE_MV_COMPLETE_CMD) {
			SwAkeMvCompleteCmd *received = static_cast<SwAkeMvCompleteCmd *>(packet);

			delete received;
		} else if (type == SW_AKE_CHALLENGE_RSP) {
			SwAkeChallengeRsp *received = static_cast<SwAkeChallengeRsp *>(packet);

			delete received;
		} else if (type == SW_AKE_RESPONSE_RSP) {
			SwAkeResponseRsp *received = static_cast<SwAkeResponseRsp *>(packet);

			delete received;
		} else if (type == SW_AKE_EXCHANGE_KEY_RSP) {
			SwAkeExchangeKeyRsp *received = static_cast<SwAkeExchangeKeyRsp *>(packet);

			delete received;
		} else if (type == SW_AKE_SRM_RSP) {
			SwAkeSrmRsp *received = static_cast<SwAkeSrmRsp *>(packet);

			delete received;
		} else if (type == SW_AKE_AKE_CANCEL_RSP) {
			SwAkeCancelRsp *received = static_cast<SwAkeCancelRsp *>(packet);

			delete received;
		} else if (type == SW_AKE_CONTENT_KEY_REQ_RSP) {
			SwAkeContentKeyReqRsp *received = static_cast<SwAkeContentKeyReqRsp *>(packet);

			delete received;
		} else if (type == SW_AKE_STATUS_RSP) {
			SwAkeStatusRsp *received = static_cast<SwAkeStatusRsp *>(packet);

			delete received;
		} else if (type == SW_AKE_REJECTED_RSP) {
			SwAkeRejectedRsp *received = static_cast<SwAkeRejectedRsp *>(packet);

			delete received;
		} else if (type == SW_AKE_RTT_READY_RSP) {
			SwAkeRttReadyRsp *received = static_cast<SwAkeRttReadyRsp *>(packet);

			delete received;
		} else if (type == SW_AKE_RTT_SETUP_RSP) {
			SwAkeRttSetupRsp *received = static_cast<SwAkeRttSetupRsp *>(packet);

			delete received;
		} else if (type == SW_AKE_RTT_TEST_RSP) {
			SwAkeRttTestRsp *received = static_cast<SwAkeRttTestRsp *>(packet);

			delete received;
		} else if (type == SW_AKE_RTT_VERIFY_RSP) {
			SwAkeRttVerifyRsp *received = static_cast<SwAkeRttVerifyRsp *>(packet);

			delete received;
		} else if (type == SW_AKE_BG_RTT_INITIATE_RSP) {
			SwAkeBgRttInitiateRsp *received = static_cast<SwAkeBgRttInitiateRsp *>(packet);

			delete received;
		} else if (type == SW_AKE_CONT_KEY_CONF_RSP) {
			SwAkeContKeyConfRsp *received = static_cast<SwAkeContKeyConfRsp *>(packet);

			delete received;
		} else if (type == SW_AKE_RESPONSE2_RSP) {
			SwAkeResponse2Rsp *received = static_cast<SwAkeResponse2Rsp *>(packet);

			delete received;
		} else if (type == SW_AKE_CAPABILITY_REQ_RSP) {
			SwAkeCapabilityReqRsp *received = static_cast<SwAkeCapabilityReqRsp *>(packet);

			delete received;
		} else if (type == SW_AKE_MV_INITIATE_RSP_RSP) {
			SwAkeMvInitiateRspRsp *received = static_cast<SwAkeMvInitiateRspRsp *>(packet);

			delete received;
		} else if (type == SW_AKE_MV_EXCHANGE_KEY_RSP) {
			SwAkeMvExchangeKeyRsp *received = static_cast<SwAkeMvExchangeKeyRsp *>(packet);

			delete received;
		} else if (type == SW_AKE_MV_CONT_KEY_CONF_RSP) {
			SwAkeMvContKeyConfRsp *received = static_cast<SwAkeMvContKeyConfRsp *>(packet);

			delete received;
		} else if (type == SW_AKE_MV_CANCEL_RSP) {
			SwAkeMvCancelRsp *received = static_cast<SwAkeMvCancelRsp *>(packet);

			delete received;
		} else if (type == SW_AKE_MV_FINALIZE_RSP) {
			SwAkeMvFinalizeRsp *received = static_cast<SwAkeMvFinalizeRsp *>(packet);

			delete received;
		} else if (type == SW_AKE_MV_COMPLETE_RSP) {
			SwAkeMvCompleteRsp *received = static_cast<SwAkeMvCompleteRsp *>(packet);

			delete received;
		} else {
			SwAkeFrameBase *unhandled = frame;

			if (unhandled != NULL) {
				delete unhandled;
				unhandled = NULL;
			}
		}
	} else if (frame->isControlFrame()) {
		SwAkeControlFrame *control = static_cast<SwAkeControlFrame *>(frame);
		SwAkeControlFrame *received = control;

		delete received;
	} else {
		SwAkeFrameBase *unhandled = frame;

		if (unhandled != NULL) {
			delete unhandled;
			unhandled = NULL;
		}
	}
}

uint8_t SwAkeProtocolHost::isReaderRunning()
{
	uint8_t result = 0;

	if (m_unit != NULL)
		return m_unit->readerIsRunning();
	return result;
}

/* stop the session: cancel the channel and wake a waiting round */
void SwAkeProtocolHost::abort()
{
	SwScopedLock lock;

	if (lock.lock(m_unitMutex)) {
		m_owner->clearBusy();
		if (m_channel != NULL)
			m_channel->cancel();
		char locked = m_waitMutex.lock();

		if (m_waitCond != NULL)
			m_waitCond->signal();
		if (locked != 0)
			m_waitMutex.unlock();
	}
}

int SwAkeProtocolHost::waitOrFail(int error)
{
	int result = startWait();

	if (result != 0)
		return fail(error);
	return result;
}

/* ---- SwSinkAuthThread ---- */

SwSinkAuthThread::SwSinkAuthThread()
	: SwWorkerThreadBase(TYPE_SINK_AUTH), m_content(NULL), m_peerAddr(), m_mode(0),
	  m_config(g_swDefaultAkeConfig), m_channel(NULL), m_session(NULL), m_keepRunning(1),
	  m_isMoveAuth(0), m_isMoveSubOp(0), m_isMoveFinalize(0), m_hasMoveMsg(0),
	  m_hasMoveCompleteLabel(0), m_moveCompleteLabel(0),
	  m_sessionId(0xFFFFFFFFu), m_lock()
{
	SwMwMoveMessageInit(&m_moveMsg);
	clearMoveMessage();
	clearMoveCompleteLabel();
}

SwSinkAuthThread::SwSinkAuthThread(uint8_t isMoveAuth, uint8_t isMoveSubOp,
				   uint8_t isMoveFinalize)
	: SwWorkerThreadBase(TYPE_SINK_AUTH), m_content(NULL), m_peerAddr(), m_mode(0),
	  m_config(g_swDefaultAkeConfig), m_channel(NULL), m_session(NULL), m_keepRunning(1),
	  m_isMoveAuth(isMoveAuth), m_isMoveSubOp(isMoveSubOp),
	  m_isMoveFinalize(isMoveFinalize), m_hasMoveMsg(0),
	  m_hasMoveCompleteLabel(0), m_moveCompleteLabel(0),
	  m_sessionId(0xFFFFFFFFu), m_lock()
{
	SwMwMoveMessageInit(&m_moveMsg);
	clearMoveMessage();
	clearMoveCompleteLabel();
}

SwSinkAuthThread::~SwSinkAuthThread()
{
	if (isRunning())
		cancel(0);
	join();
	cleanupChannelAndSession();
	SwMwMoveMessageDone(&m_moveMsg);
}

void SwSinkAuthThread::stop()
{
	cancel(0);
}

bool SwSinkAuthThread::isRunning()
{
	return !isStopped();
}

const SwNetAddress &SwSinkAuthThread::peerAddress() const
{
	return m_peerAddr;
}

bool SwSinkAuthThread::isMoveCapable() const
{
	return true;
}

SwSinkAkeSession *SwSinkAuthThread::session() const
{
	return m_session;
}

bool SwSinkAuthThread::isCanceled() const
{
	return m_keepRunning == 0;
}

bool SwSinkAuthThread::matchesSessionId(const uint32_t *id) const
{
	return *id == m_sessionId;
}

uint8_t SwSinkAuthThread::isMoveAuth() const
{
	return m_isMoveAuth;
}

int SwSinkAuthThread::setMoveMessage(const struct SwMwMoveMessage *msg)
{
	int result = m_hasMoveMsg;

	if (result == 0) {
		m_moveMsg.label = msg->label;
		memcpy(m_moveMsg.key, msg->key, 8);
		memcpy(m_moveMsg.first, msg->first, 10);
		memcpy(m_moveMsg.second, msg->second, 10);
		m_hasMoveMsg = 1;
		return 1;
	}
	return result;
}

int SwSinkAuthThread::clearMoveMessage()
{
	m_moveMsg.label = 0;
	memset(m_moveMsg.key, 0, 8);
	memset(m_moveMsg.first, 0, 10);
	memset(m_moveMsg.second, 0, 10);
	m_hasMoveMsg = 0;
	return 0;
}

void SwSinkAuthThread::setMoveCompleteLabel(uint8_t label)
{
	uint8_t local = label;

	if (m_hasMoveCompleteLabel == 0) {
		m_moveCompleteLabel = local;
		m_hasMoveCompleteLabel = 1;
	}
}

int SwSinkAuthThread::clearMoveCompleteLabel()
{
	m_moveCompleteLabel = 0;
	m_hasMoveCompleteLabel = 0;
	return 0;
}

void SwSinkAuthThread::cleanupChannelAndSession()
{
	SwScopedLock guard;
	guard.lock(m_lock);
	if (m_session != NULL) {
		m_session->cancelSession();
		delete m_session;
		m_session = NULL;
	}
	if (m_channel != NULL) {
		delete m_channel;
		m_channel = NULL;
	}
}

int SwSinkAuthThread::configure(SwContent *content, const SwNetAddress &addr,
				uint32_t mode, const SwAkeConfig &config)
{
	if (!addr.isValid())
		return 5;
	m_content = content;
	m_peerAddr.set(addr.host(), addr.port());
	m_mode = mode;
	m_config = config;
	if (m_channel != NULL) {
		delete m_channel;
		m_channel = NULL;
	}
	m_channel = new (std::nothrow) SwAkeTcpChannel();
	if (m_channel == NULL)
		return 2;
	if (m_isMoveSubOp) {
		m_sessionId = 0xFFFFFFFFu;
		return 0;
	}
	SdiDevice *dev = SdiDevice::instance();
	if (dev == NULL)
		return 1;
	return dev->openSinkSession(&m_sessionId, m_peerAddr, m_mode,
				    m_isMoveAuth ? 1 : 0);
}

int SwSinkAuthThread::configureWithId(uint32_t *outSessionId, SwContent *content,
				      const SwNetAddress &addr, uint32_t mode,
				      const SwAkeConfig &config)
{
	int err = configure(content, addr, mode, config);
	if (outSessionId != NULL)
		*outSessionId = (err == 0) ? m_sessionId : 0;
	return err;
}

int SwSinkAuthThread::configureMoveFinalize(SwContent *content, const SwNetAddress &addr,
					    uint32_t mode, const SwAkeConfig &config,
					    const struct SwMwMoveMessage *msg)
{
	setMoveMessage(msg);
	return configure(content, addr, mode, config);
}

int SwSinkAuthThread::configureMoveComplete(SwContent *content, const SwNetAddress &addr,
					    uint32_t mode, const SwAkeConfig &config,
					    uint8_t label)
{
	setMoveCompleteLabel(label);
	return configure(content, addr, mode, config);
}

void SwSinkAuthThread::cancel(int reason)
{
	SwScopedLock guard;
	guard.lock(m_lock);
	if (!isStopped()) {
		m_keepRunning = 0;
		if (m_result == 0 && reason != 0)
			m_result = reason;
		if (m_session != NULL)
			m_session->stopChannel();
		if (m_channel != NULL)
			m_channel->cancel();
	}
}

int SwSinkAuthThread::run()
{
	int err = 0;
	bool sessionStarted = false;

	if (m_content == NULL || !m_peerAddr.isValid())
		err = 4;
	if (m_session != NULL)
		err = 8;

	if (err == 0) {
		if (m_channel == NULL) {
			err = 2;
		} else {
			err = m_channel->connectTo(m_peerAddr, 5000);
			if (err == 0) {
				if (!m_keepRunning) {
					err = 1026;
				} else if (m_content->observer() != NULL) {
					SwNetAddress peer;
					m_channel->getPeerAddress(peer);
					if (!m_content->observer()->isValidConnection(0))
						err = 1026;
				}
			}
			if (err == 0 && !m_keepRunning)
				err = 8;
			if (err == 0) {
				if (m_isMoveAuth) {
					m_session = new (std::nothrow) SwSinkAkeSession(
						m_isMoveSubOp, m_isMoveFinalize,
						m_sessionId, m_config, m_channel,
						m_content,
						m_sessionId, 0);
				} else {
					m_session = new (std::nothrow) SwSinkAkeSession(
						m_isMoveSubOp, m_isMoveFinalize,
						m_sessionId, m_config, m_channel,
						m_content, 0);
				}
				if (m_session == NULL) {
					err = 2;
				} else {
					err = m_session->attachThread(this);
					if (err == 0) {
						if (!m_keepRunning) {
							m_session->stopChannel();
							err = 8;
						} else {
							sessionStarted = true;
							if (m_isMoveSubOp) {
								if (m_isMoveFinalize) {
									if (m_hasMoveMsg) {
										err = m_session->runMoveFinalize(
											&m_moveMsg, 4, 8);
									} else {
										sessionStarted = false;
										err = 4;
									}
								} else if (m_hasMoveCompleteLabel) {
									err = m_session->runMoveComplete(
										m_moveCompleteLabel, 4, 8);
								} else {
									sessionStarted = false;
									err = 4;
								}
							} else {
								err = m_session->runAuth(4, 8);
							}
						}
					}
				}
			}
		}

		if (err != 0) {
			if (!m_isMoveSubOp &&
			    (m_session == NULL || !m_session->isAuthenticated())) {
				SdiDevice *dev = SdiDevice::instance();
				if (dev != NULL)
					dev->closeSession(m_sessionId);
			}
			cleanupChannelAndSession();
		}
	}

	if (!sessionStarted && m_content != NULL && m_content->observer() != NULL) {
		if (m_isMoveSubOp) {
			if (m_isMoveFinalize && m_hasMoveMsg)
				m_content->observer()->onMoveFinalizeFailed(
					m_peerAddr, m_moveMsg.label, err);
			else if (!m_isMoveFinalize && m_hasMoveCompleteLabel)
				m_content->observer()->onMoveCompleteFailed(
					m_peerAddr, m_moveCompleteLabel, err);
		} else if (m_isMoveAuth) {
			m_content->observer()->onMoveAuthFailed(m_peerAddr, m_sessionId, err);
		} else {
			m_content->observer()->onLegacySinkAuthFailed(m_peerAddr, err);
			m_content->observer()->onSinkAuthFailed(m_peerAddr, m_sessionId, err);
		}
	}

	cleanupChannelAndSession();
	m_result = err;
	return err;
}

/* ---- SwSinkCkcThread (0x8101D840..0x8101E030) ---- */

int SwSinkCkcThread::configureStream()
{
	SdiDevice *dev = SdiDevice::instance();

	if (dev == NULL)
		return 1;
	return dev->getRandom(m_counter, sizeof(m_counter));
}

/* one confirmation round through the host */
int SwSinkCkcThread::step()
{
	int err;

	if (m_running) {
		setBusy();
		if (m_host != NULL) {
			err = m_host->init();
			if (err == 0)
				err = m_host->runStep();
		} else {
			err = 4;
		}
	} else {
		err = 8;
	}
	if (err != 0 && m_host != NULL)
		m_host->abort();
	return err;
}

/* stop confirming and fail the transfer's move */
int SwSinkCkcThread::abortWithError(int error)
{
	m_running = 0;
	return m_owner->startMove(1501);
}

void SwSinkCkcThread::setBusy()
{
	m_busy = 1;
}

SwSinkCkcThread::SwSinkCkcThread(SwTransfer *owner,
				 const SwNetAddress *peerAddress,
				 const SwAkeConfig *config, uint32_t sessionId,
				 SwFlagPair *flags, uint8_t isMove,
				 uint8_t moveLabel)
	: SwThread(TYPE_SINK_CKC), m_owner(owner), m_peerAddress(peerAddress),
	  m_config(config), m_sessionId(sessionId), m_flags(flags), m_host(NULL),
	  m_running(1), m_busy(0), m_isMove(isMove), m_moveLabel(moveLabel)
{
	memset(m_counter, 0, sizeof(m_counter));
}

SwSinkCkcThread::~SwSinkCkcThread()
{
	if (isActive())
		stopCkc();
	join();
	if (m_host != NULL) {
		delete m_host;
		m_host = NULL;
	}
}

int SwSinkCkcThread::init()
{
	if (m_host != NULL) {
		delete m_host;
		m_host = NULL;
	}
	m_host = new (std::nothrow) SwAkeProtocolHost(
		m_sessionId, m_config, m_peerAddress, this, m_isMove,
		m_moveLabel);
	if (m_host != NULL)
		return configureStream();
	return 2;
}

/* run a confirmation round whenever the transfer raises one of its flags,
 * otherwise sleep 50 ms on the thread condition */
int SwSinkCkcThread::run()
{
	uint8_t first = 0;
	uint8_t second = 0;
	int err = 0;

	while (m_running) {
		if (m_flags->first()) {
			m_flags->clearFirst();
			first = 1;
		} else if (m_flags->second()) {
			m_flags->clearSecond();
			second = 1;
		}
		if ((first | second) != 0) {
			first = 0;
			second = 0;
			err = step();
			if (err != 0) {
				if (m_running)
					abortWithError(err);
				else
					err = 0;
			}
		} else if (err == 0) {
			uint8_t locked = m_condMutex.lock();

			if (!locked) {
				err = 1;
			} else {
				if (m_cond == NULL) {
					err = 1;
				} else if (m_running) {
					err = m_cond->wait(50);
					if (err != 0 && err == 9)
						err = 0;
				}
				locked = m_condMutex.unlock();
				if (!locked)
					err = 1;
			}
			if (err != 0)
				m_running = 0;
		}
	}
	m_result = err;
	return err;
}

bool SwSinkCkcThread::isActive()
{
	bool result = false;

	if (isStopped() == 0)
		result = true;
	return result;
}

void SwSinkCkcThread::stopCkc()
{
	m_running = 0;
	if (m_host != NULL)
		m_host->abort();
	if (m_condMutex.lock()) {
		if (m_cond != NULL)
			m_cond->signal();
		m_condMutex.unlock();
	}
}

int SwSinkCkcThread::onHostError(int error)
{
	return abortWithError(error);
}

uint8_t *SwSinkCkcThread::counter()
{
	return m_counter;
}

/* big-endian increment of the 8-byte confirmation counter */
void SwSinkCkcThread::nextCounter()
{
	if (m_counter[7] == 0xFF) {
		if (m_counter[6] == 0xFF) {
			if (m_counter[5] == 0xFF) {
				if (m_counter[4] == 0xFF) {
					if (m_counter[3] == 0xFF) {
						if (m_counter[2] == 0xFF) {
							if (m_counter[1] == 0xFF) {
								if (m_counter[0] == 0xFF)
									m_counter[0] = 0;
								else
									++m_counter[0];
								m_counter[1] = 0;
								m_counter[2] = 0;
								m_counter[3] = 0;
								m_counter[4] = 0;
								m_counter[5] = 0;
								m_counter[6] = 0;
								m_counter[7] = 0;
							} else {
								++m_counter[1];
								m_counter[2] = 0;
								m_counter[3] = 0;
								m_counter[4] = 0;
								m_counter[5] = 0;
								m_counter[6] = 0;
								m_counter[7] = 0;
							}
						} else {
							++m_counter[2];
							m_counter[3] = 0;
							m_counter[4] = 0;
							m_counter[5] = 0;
							m_counter[6] = 0;
							m_counter[7] = 0;
						}
					} else {
						++m_counter[3];
						m_counter[4] = 0;
						m_counter[5] = 0;
						m_counter[6] = 0;
						m_counter[7] = 0;
					}
				} else {
					++m_counter[4];
					m_counter[5] = 0;
					m_counter[6] = 0;
					m_counter[7] = 0;
				}
			} else {
				++m_counter[5];
				m_counter[6] = 0;
				m_counter[7] = 0;
			}
		} else {
			++m_counter[6];
			m_counter[7] = 0;
		}
	} else {
		++m_counter[7];
	}
}

void SwSinkCkcThread::clearBusy()
{
	m_busy = 0;
}

uint8_t SwSinkCkcThread::isBusy()
{
	return m_busy;
}

int SwSinkCkcThread::getSessionData(int *out)
{
	SwTransferLinkControl *link = m_owner;

	return link->rxSessionId(out);
}

volatile uint8_t &SwSinkCkcThread::running()
{
	return m_running;
}
