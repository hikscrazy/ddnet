#ifndef GAME_CLIENT_COMPONENTS_WEATHER_H
#define GAME_CLIENT_COMPONENTS_WEATHER_H

#include <base/color.h>
#include <base/vmath.h>

#include <engine/sound.h>

#include <game/client/component.h>

#include <vector>

// Rain with sound, wet tee and lightning. Purely visual.
class CWeather : public CComponent
{
	int m_RainSample = -1;
	int m_ThunderSample = -1;
	ISound::CVoiceHandle m_RainVoice;
	bool m_RainPlaying = false;

	float m_Intensity = 0.0f; // 0 = dry, 3 = downpour
	float m_AutoTarget = 0.0f;
	float m_NextAutoChange = 0.0f;
	float m_Wetness = 0.0f;
	float m_Fall = 0.0f;

	float m_BoltTime = -10.0f;
	float m_NextRandomBolt = 0.0f;
	std::vector<std::pair<vec2, vec2>> m_vBolt;
	std::vector<float> m_vBoltWidth;
	bool m_WasFrozen = false;
	int m_FrozenClientId = -1;

	bool UnderOpenSky(vec2 Pos, vec2 FallDir) const;
	void Strike(vec2 Top, vec2 Target);
	void AddSegments(vec2 From, vec2 To, float Width, int Depth);
	void DrawLine(vec2 From, vec2 To, float Width);
	void UpdateSound();
	ColorRGBA BoltColor(float Alpha) const;

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnReset() override;
	void OnStateChange(int NewState, int OldState) override;
	void OnRender() override;
	// drawn on top of the whole world
	void RenderFlash(float Width, float Height);
	float Wetness() const { return m_Wetness; }
};

#endif
