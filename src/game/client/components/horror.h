#ifndef GAME_CLIENT_COMPONENTS_HORROR_H
#define GAME_CLIENT_COMPONENTS_HORROR_H

#include <base/vmath.h>

#include <engine/graphics.h>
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
	int m_aStepSample[4] = {-1, -1, -1, -1};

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

	int m_AmbientSample = -1;
	int m_CrackSample = -1;
	ISound::CVoiceHandle m_AmbientVoice;
	bool m_AmbientPlaying = false;
	IGraphics::CTextureHandle m_Logo;

	float m_BlackoutEnd = 0.0f; // the screen is black until this time
	float m_CrackAt = 0.0f; // the button breaks at this time, 0 = not pressed

	void Ambient();
	void PlayUi(int Sample, float Volume);
	void Silence();
	void Steps();
	void Ghost(float Now, float Delta);

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnReset() override;
	void OnRender() override;

	bool Blackout() const;
	// drawn above everything, also above the menus
	void RenderBlackout();
	IGraphics::CTextureHandle Logo() const { return m_Logo; }

	// the story of the mode: enable, press the button again, it breaks, find 4 pieces, disable
	void Enable();
	void PressAgain();
	void Disable();
	void CollectShard(int Index);
	void PlayScare();
	void PlayCrack(float Volume) { PlayUi(m_CrackSample, Volume); }
	// a step with a strong echo
	void PlayStep(vec2 Position, float Volume);
	// slightly red screen, like blood
	void RenderTint(float Width, float Height);

	// buttons of settings which do not work in this mode, time of the first press
	static constexpr int NUM_CURSED = 10;
	float m_aCursedSince[NUM_CURSED] = {0.0f};
};

#endif
