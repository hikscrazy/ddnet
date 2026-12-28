#ifndef GAME_CLIENT_COMPONENTS_HORROR_H
#define GAME_CLIENT_COMPONENTS_HORROR_H

#include <base/vmath.h>

#include <engine/graphics.h>
#include <engine/shared/protocol.h>
#include <engine/sound.h>

#include <game/client/component.h>
#include <game/client/ui_rect.h>
#include <game/gamecore.h>

#include <vector>

// Scary atmosphere: wind, distant screams, breathing, a dark figure
// which walks over the map until the tee hits it, and steps.
class CHorror : public CComponent
{
	int m_WindSample = -1;
	int m_BreathSample = -1;
	int m_aScreamSample[2] = {-1, -1};
	int m_ScareSample = -1;
	int m_aStepSample[4] = {-1, -1, -1, -1};
	int m_aHookSample[3] = {-1, -1, -1};
	IGraphics::CTextureHandle m_aBlood[4];

	ISound::CVoiceHandle m_WindVoice;
	ISound::CVoiceHandle m_BreathVoice;
	bool m_WindPlaying = false;

	float m_NextScream = 0.0f;
	float m_NextGhost = 0.0f;
	float m_NextBreath = 0.0f;
	bool m_Ghost = false;
	// the figure is a tee with the normal physics, so it only gets where a tee gets
	CCharacterCore m_GhostCore;
	vec2 m_GhostPos = vec2(0.0f, 0.0f); // for drawing, between two ticks
	vec2 m_GhostLastPos = vec2(0.0f, 0.0f);
	std::vector<vec2> m_vPath;
	size_t m_PathAt = 0;
	float m_TickTime = 0.0f;
	int m_StuckTicks = 0;
	int m_Stuck = 0;
	int m_PathWait = 0;
	int m_HookTicks = 0;
	int m_HookPause = 0;
	int m_LastAttackTick = -1;
	float m_Glitch = 0.0f; // how much the screen is broken near the figure
	bool SpawnGhost();
	bool NewPath();
	void TickGhost();
	void RenderGhost();

	// the pieces of the broken button on the map
	vec2 m_aShardPos[4];
	bool m_aShardPlaced[4] = {false};
	float m_NextPlace = 0.0f;
	void Shards(float Now);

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
	// reachable places where a tee can stand, by the way to them from the start
	void FindSpots(std::vector<vec2> &vSpots, int MinDistance, int MaxDistance) const;
	void Flood(vec2 Start, int MaxDistance, std::vector<int> &vDistance, std::vector<int> &vParent, std::vector<int> &vOrder) const;
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnReset() override;
	void OnMapLoad() override;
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
	// hook on a block, on a tee, into the air, with echo
	void PlayHook(int Type, vec2 Position, float Volume);
	// blood running down from the top of a button, with falling drops
	void DrawBlood(const CUIRect &Rect, const void *pId) const;
	// buttons shake rarely for 3 seconds
	vec2 Shake(const void *pId) const;
	// since when the broken button is falling, set when it is seen for the first time
	float m_FallStart = -1.0f;
	// a step with a strong echo
	void PlayStep(vec2 Position, float Volume);
	// slightly red screen, like blood
	void RenderTint(float Width, float Height);

	// buttons of settings which do not work in this mode, time of the first press
	static constexpr int NUM_CURSED = 10;
	float m_aCursedSince[NUM_CURSED] = {0.0f};
};

#endif
