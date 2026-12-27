#ifndef GAME_CLIENT_COMPONENTS_HORROR_H
#define GAME_CLIENT_COMPONENTS_HORROR_H

#include <base/vmath.h>

#include <engine/shared/protocol.h>
#include <engine/sound.h>

#include <game/client/component.h>

// Scary atmosphere: wind, distant screams, breathing behind the own tee together
// with a dark figure which disappears when the tee looks at it, and steps.
class CHorror : public CComponent
{
	int m_WindSample = -1;
	int m_BreathSample = -1;
	int m_aScreamSample[2] = {-1, -1};
	int m_ScareSample = -1;

	ISound::CVoiceHandle m_WindVoice;
	ISound::CVoiceHandle m_BreathVoice;
	bool m_WindPlaying = false;

	float m_NextScream = 0.0f;
	float m_NextGhost = 0.0f;
	float m_NextBreath = 0.0f;
	float m_GhostSince = 0.0f;
	bool m_Ghost = false;
	float m_GhostSide = 1.0f;
	vec2 m_GhostPos = vec2(0.0f, 0.0f);

	vec2 m_aLastPos[MAX_CLIENTS];
	float m_aWalked[MAX_CLIENTS] = {0.0f};

	void Silence();
	void Steps();
	void Ghost(float Now, float Delta);

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnReset() override;
	void OnRender() override;
};

#endif
