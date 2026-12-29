#ifndef GAME_CLIENT_COMPONENTS_VOICE_CHAT_H
#define GAME_CLIENT_COMPONENTS_VOICE_CHAT_H

#include <base/hash.h>

#include <engine/input.h>

#include <game/client/component.h>

#include <cstdint>
#include <map>
#include <memory>
#include <vector>

struct OpusEncoder;
struct OpusDecoder;
struct SVoiceNet;

// Voice chat between players of this client on the same game server. The game
// server knows nothing about it: the sound goes through a public relay (MQTT).
class CVoiceChat : public CComponent
{
public:
	int Sizeof() const override { return sizeof(*this); }
	void OnRender() override;
	void OnShutdown() override;
	void OnStateChange(int NewState, int OldState) override;
	bool OnTouchState(std::vector<IInput::CTouchFingerState> &vTouchFingerStates) override;

	// the round button, also shown in the settings to place it
	void RenderButton();
	bool Connected() const;
	bool MicFailed() const { return m_MicFailed; }

private:
	struct CPeer
	{
		OpusDecoder *m_pDecoder = nullptr;
		int64_t m_Position = 0; // where its sound goes in the mixer
		float m_LastTime = 0.0f;
		int m_ClientId = -1;
	};
	std::shared_ptr<SVoiceNet> m_pNet;
	std::map<uint32_t, CPeer> m_Peers;
	OpusEncoder *m_pEncoder = nullptr;
	unsigned m_Microphone = 0; // SDL audio device, 0 = closed
	bool m_MicFailed = false;
	std::vector<short> m_vCaptured;
	uint32_t m_Id = 0;
	uint32_t m_Sequence = 0;
	char m_aRoomKey[256] = "";
	SHA256_DIGEST m_Key = {};

	std::vector<IInput::CTouchFinger> m_vHeldFingers;
	std::vector<IInput::CTouchFinger> m_vSeenFingers;

	bool Active() const;
	void Connect(const char *pRoomKey);
	void Disconnect();
	void StartMicrophone();
	void StopMicrophone();
	void SendSound();
	void ReceiveSound();
	void Crypt(uint32_t Sender, uint32_t Sequence, unsigned char *pData, int Size) const;
	// position of the button on a screen with height 300
	void ButtonCenter(float &x, float &y) const;
};

#endif
