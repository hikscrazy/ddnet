#ifndef GAME_CLIENT_COMPONENTS_WEATHER_H
#define GAME_CLIENT_COMPONENTS_WEATHER_H

#include <base/color.h>
#include <base/vmath.h>

#include <engine/graphics.h>
#include <engine/sound.h>

#include <game/client/component.h>

#include <vector>

// Rain with sound, wet tee and lightning. Purely visual.
class CWeather : public CComponent
{
	int m_RainSample = -1;
	int m_ThunderSample = -1;
	int m_SplashSample = -1;
	int m_TabSample = -1;
	float m_Snow = 0.0f; // like m_Intensity
	float m_PuddleLevel = 0.0f;
	int m_LastPuddleX = -1;
	int m_LastPuddleY = -1;
	ISound::CVoiceHandle m_RainVoice;
	bool m_RainPlaying = false;

	float m_Intensity = 0.0f; // 0 = dry, 3 = downpour
	float m_AutoTarget = 0.0f;
	float m_NextAutoChange = 0.0f;
	float m_Wetness = 0.0f;

	float m_BoltTime = -10.0f;
	float m_NextRandomBolt = 0.0f;
	std::vector<std::pair<vec2, vec2>> m_vBolt;
	std::vector<float> m_vBoltWidth;

	float m_FogLevel = 0.0f; // fades in and out
	void RenderFog(const CScreenRect &World, float Delta);

	// tiles which can be reached by a tee, only these make a block a roof
	std::vector<unsigned char> m_vReachable;
	std::vector<float> m_vShelterY; // per visible column, everything below is dry
	int m_ShelterFirstColumn = 0;
	void UpdateReachable(vec2 Tee);
	void UpdateShelter(const CScreenRect &World);
	bool IsRoof(vec2 Pos) const;

	// single drops and flakes: a roof stops only those which reach it while it is visible
	std::vector<vec2> m_vRain;
	std::vector<vec2> m_vSnowFlakes;
	std::vector<std::pair<vec2, float>> m_vSplashes; // position and time
	void UpdateDrops(std::vector<vec2> &vDrops, int Count, vec2 Velocity, float Spread, float Delta, const CScreenRect &World, bool Splash);
	bool Sheltered(vec2 Pos) const;

	void Strike(vec2 Top, vec2 Target);
	void AddSegments(vec2 From, vec2 To, float Width, int Depth);
	void DrawLine(vec2 From, vec2 To, float Width);
	void UpdateSound();
	bool HasPuddle(int TileX, int TileY) const;
	void RenderPuddles(const CScreenRect &World);
	void RenderSnow(const CScreenRect &World, vec2 FallDir, float Delta);
	void RenderSun(const CScreenRect &World);
	ColorRGBA BoltColor(float Alpha) const;

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnReset() override;
	void OnMapLoad() override;
	void OnStateChange(int NewState, int OldState) override;
	void OnRender() override;
	void RenderFogLayer();
	// drawn on top of the whole world
	void RenderFlash(float Width, float Height);
	float Wetness() const { return m_Wetness; }
	void PlayTabSound();
};

// draws the fog after the sight shadows
class CFogLayer : public CComponent
{
public:
	int Sizeof() const override { return sizeof(*this); }
	void OnRender() override;
};

#endif
