#include "weather.h"

#include <base/math.h>

#include <engine/client.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/storage.h>

#include <game/client/components/sounds.h>
#include <game/client/gameclient.h>
#include <game/collision.h>

#include <algorithm>
#include <cmath>

static constexpr float BOLT_DURATION = 0.6f;

// cheap deterministic pseudo random number in [0, 1)
static float Hash(int Value)
{
	unsigned x = (unsigned)Value * 2654435761u;
	x ^= x >> 15;
	x *= 2246822519u;
	x ^= x >> 13;
	return (x & 0xffffff) / (float)0x1000000;
}

static float Wrap(float Value, float Size)
{
	const float Result = std::fmod(Value, Size);
	return Result < 0.0f ? Result + Size : Result;
}

void CWeather::OnInit()
{
	m_RainSample = Sound()->LoadOpus("audio/weather_rain.opus");
	m_ThunderSample = Sound()->LoadOpus("audio/weather_thunder.opus");
}

void CWeather::OnReset()
{
	m_BoltTime = -10.0f;
	m_vBolt.clear();
	m_vBoltWidth.clear();
	m_Wetness = 0.0f;
	m_WasFrozen = false;
	m_FrozenClientId = -1;
}

void CWeather::OnStateChange(int NewState, int OldState)
{
	if(NewState != IClient::STATE_ONLINE && NewState != IClient::STATE_DEMOPLAYBACK && m_RainPlaying)
	{
		Sound()->StopVoice(m_RainVoice);
		m_RainPlaying = false;
	}
}

void CWeather::UpdateSound()
{
	const float Volume = std::min(m_Intensity / 3.0f, 1.0f) * g_Config.m_ClRainVolume / 100.0f;
	const bool Wanted = g_Config.m_SndEnable && Volume > 0.01f && m_RainSample >= 0;
	if(Wanted && (!m_RainPlaying || !Sound()->IsPlaying(m_RainSample)))
	{
		m_RainVoice = Sound()->Play(CSounds::CHN_GLOBAL, m_RainSample, ISound::FLAG_LOOP, Volume);
		m_RainPlaying = true;
	}
	else if(Wanted)
	{
		Sound()->SetVoiceVolume(m_RainVoice, Volume);
	}
	else if(m_RainPlaying)
	{
		Sound()->StopVoice(m_RainVoice);
		m_RainPlaying = false;
	}
}

bool CWeather::UnderOpenSky(vec2 Pos, vec2 FallDir) const
{
	// go back along the way of the drop and look for a block which would have stopped it
	for(int i = 1; i <= 40; i++)
	{
		const vec2 Point = Pos - FallDir * (i * 24.0f);
		if(Point.y < 0.0f)
			return true;
		if(Collision()->CheckPoint(Point.x, Point.y))
			return false;
	}
	return true;
}

void CWeather::AddSegments(vec2 From, vec2 To, float Width, int Depth)
{
	if(Depth == 0)
	{
		m_vBolt.emplace_back(From, To);
		m_vBoltWidth.push_back(Width);
		return;
	}
	const vec2 Diff = To - From;
	const vec2 Normal = normalize(vec2(-Diff.y, Diff.x));
	const vec2 Middle = From + Diff * 0.5f + Normal * ((random_float() - 0.5f) * length(Diff) * 0.35f);
	AddSegments(From, Middle, Width, Depth - 1);
	AddSegments(Middle, To, Width, Depth - 1);
	// side branches
	if(Depth >= 3 && random_float() < 0.6f)
		AddSegments(Middle, Middle + vec2((random_float() - 0.5f) * 220.0f, 60.0f + random_float() * 120.0f), Width * 0.45f, Depth - 2);
}

void CWeather::Strike(vec2 Top, vec2 Target)
{
	m_vBolt.clear();
	m_vBoltWidth.clear();
	AddSegments(Top, Target, 1.0f + g_Config.m_ClLightningStrength * 1.3f, 5);
	m_BoltTime = Client()->LocalTime();
	if(g_Config.m_SndEnable && m_ThunderSample >= 0)
		Sound()->Play(CSounds::CHN_GLOBAL, m_ThunderSample, 0, 0.3f + g_Config.m_ClLightningStrength * 0.07f);
}

ColorRGBA CWeather::BoltColor(float Alpha) const
{
	const ColorRGBA Color = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ClLightningHue / 360.0f, 1.0f, 0.65f));
	return Color.WithAlpha(Alpha);
}

void CWeather::DrawLine(vec2 From, vec2 To, float Width)
{
	const vec2 Diff = To - From;
	if(length(Diff) < 0.001f)
		return;
	const vec2 Side = normalize(vec2(-Diff.y, Diff.x)) * (Width / 2.0f);
	const IGraphics::CFreeformItem Item(From - Side, From + Side, To - Side, To + Side);
	Graphics()->QuadsDrawFreeform(&Item, 1);
}

void CWeather::OnRender()
{
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;

	const float Now = Client()->LocalTime();
	const float Delta = std::clamp(Client()->RenderFrameTime(), 0.0f, 0.1f);

	// rain strength changes smoothly
	float Target = g_Config.m_ClRainMode;
	if(g_Config.m_ClRainAuto)
	{
		if(Now > m_NextAutoChange)
		{
			m_AutoTarget = random_float() < 0.45f ? 0.0f : 1.0f + random_float() * 2.0f;
			m_NextAutoChange = Now + 120.0f + random_float() * 60.0f;
		}
		Target = m_AutoTarget;
	}
	const float Step = Delta * 0.35f;
	m_Intensity += std::clamp(Target - m_Intensity, -Step, Step);
	UpdateSound();

	const CScreenRect Previous = Graphics()->GetScreen();
	const vec2 Center = GameClient()->m_Camera.m_Center;
	const CScreenRect World = Graphics()->MapScreenToWorld(Center.x, Center.y, 100.0f, 100.0f, 100.0f, 0, 0, Graphics()->ScreenAspect(), GameClient()->m_Camera.m_Zoom);
	Graphics()->MapScreen(World);
	const float Width = World.m_BottomRight.x - World.m_TopLeft.x + 200.0f;
	const float Height = World.m_BottomRight.y - World.m_TopLeft.y + 200.0f;

	const float Angle = g_Config.m_ClRainAngle * pi / 180.0f;
	const vec2 FallDir(std::sin(Angle), std::cos(Angle));
	m_Fall = std::fmod(m_Fall + Delta * (650.0f + 150.0f * m_Intensity), 1000000.0f);

	// the own tee gets wet in the rain and needs 5 seconds to dry
	const bool HasTee = GameClient()->m_Snap.m_pLocalCharacter != nullptr;
	const vec2 Tee = GameClient()->m_LocalCharacterPos;
	const bool InRain = HasTee && m_Intensity > 0.2f && UnderOpenSky(Tee, FallDir);
	m_Wetness = std::clamp(m_Wetness + (InRain ? Delta * 0.4f * m_Intensity : -Delta / 5.0f), 0.0f, 1.0f);

	Graphics()->TextureClear();
	Graphics()->QuadsBegin();

	if(m_Intensity > 0.01f)
	{
		const float Count = m_Intensity <= 1.0f ? 140.0f * m_Intensity : (m_Intensity <= 2.0f ? 140.0f + 220.0f * (m_Intensity - 1.0f) : 360.0f + 440.0f * (m_Intensity - 2.0f));
		const vec2 Start = World.m_TopLeft - vec2(100.0f, 100.0f);
		for(int i = 0; i < (int)Count; i++)
		{
			const float Fall = m_Fall * (0.85f + 0.3f * Hash(i * 3 + 2));
			const vec2 Pos(
				Start.x + Wrap(Hash(i * 3) * 4000.0f + Fall * FallDir.x - Start.x, Width),
				Start.y + Wrap(Hash(i * 3 + 1) * 4000.0f + Fall * FallDir.y - Start.y, Height));
			if(Collision()->CheckPoint(Pos.x, Pos.y) || !UnderOpenSky(Pos, FallDir))
				continue;
			Graphics()->SetColor(0.7f, 0.8f, 1.0f, 0.3f + 0.3f * Hash(i));
			DrawLine(Pos - FallDir * (16.0f + 8.0f * m_Intensity), Pos, 1.6f);
			// splash on the ground
			const vec2 Ground = Pos + FallDir * 14.0f;
			if(Collision()->CheckPoint(Ground.x, Ground.y))
			{
				DrawLine(Pos + vec2(0.0f, 8.0f), Pos + vec2(-7.0f, 2.0f), 1.5f);
				DrawLine(Pos + vec2(0.0f, 8.0f), Pos + vec2(7.0f, 2.0f), 1.5f);
			}
		}
	}

	// drops running down the wet tee
	if(HasTee && m_Wetness > 0.02f)
	{
		Graphics()->SetColor(0.45f, 0.7f, 1.0f, 0.9f * m_Wetness);
		for(int i = 0; i < 6; i++)
		{
			const float Progress = Wrap(Now * (0.8f + Hash(i + 50)) + Hash(i + 90), 1.0f);
			const vec2 Drop = Tee + vec2((Hash(i + 10) - 0.5f) * 30.0f, -12.0f + Progress * 30.0f);
			DrawLine(Drop, Drop + vec2(0.0f, 5.0f), 3.0f);
		}
	}
	Graphics()->QuadsEnd();

	// lightning when the own tee gets frozen
	const int LocalId = GameClient()->m_Snap.m_LocalClientId;
	if(HasTee && LocalId >= 0)
	{
		const auto &Character = GameClient()->m_Snap.m_aCharacters[LocalId];
		const bool Frozen = Character.m_HasExtendedData && Character.m_ExtendedData.m_FreezeEnd != 0;
		// no strike after switching to a tee which is already frozen
		if(Frozen && !m_WasFrozen && m_FrozenClientId == LocalId && g_Config.m_ClFreezeLightning && Now - m_BoltTime > 1.0f)
			Strike(vec2(Tee.x + (random_float() - 0.5f) * 200.0f, World.m_TopLeft.y - 50.0f), Tee);
		m_WasFrozen = Frozen;
		m_FrozenClientId = LocalId;
	}

	// random lightning into a block while it rains
	if(g_Config.m_ClRainLightning && m_Intensity > 0.5f)
	{
		if(Now > m_NextRandomBolt)
		{
			const float x = mix(World.m_TopLeft.x, World.m_BottomRight.x, random_float());
			for(float y = World.m_TopLeft.y + 40.0f; y < World.m_BottomRight.y; y += 16.0f)
			{
				if(Collision()->CheckPoint(x, y) && !Collision()->CheckPoint(x, y - 32.0f))
				{
					// the first strike waits until the timer has been started
					if(m_NextRandomBolt > 0.0f)
						Strike(vec2(x + (random_float() - 0.5f) * 250.0f, World.m_TopLeft.y - 50.0f), vec2(x, std::floor(y / 32.0f) * 32.0f));
					break;
				}
			}
			m_NextRandomBolt = Now + 5.0f + random_float() * 18.0f;
		}
	}

	const float Age = Now - m_BoltTime;
	if(Age >= 0.0f && Age < BOLT_DURATION)
	{
		// short flicker, then fading out
		const float Flicker = (Age > 0.08f && Age < 0.14f) ? 0.35f : 1.0f;
		const float Alpha = (1.0f - Age / BOLT_DURATION) * Flicker * g_Config.m_ClLightningBrightness / 100.0f;
		Graphics()->TextureClear();
		Graphics()->BlendAdditive();
		Graphics()->QuadsBegin();
		for(size_t i = 0; i < m_vBolt.size(); i++)
		{
			const auto &[From, To] = m_vBolt[i];
			Graphics()->SetColor(BoltColor(Alpha * 0.18f));
			DrawLine(From, To, m_vBoltWidth[i] * 5.0f);
			Graphics()->SetColor(BoltColor(Alpha * 0.8f));
			DrawLine(From, To, m_vBoltWidth[i] * 1.8f);
			Graphics()->SetColor(1.0f, 1.0f, 1.0f, Alpha);
			DrawLine(From, To, m_vBoltWidth[i] * 0.6f);
		}
		Graphics()->QuadsEnd();
		Graphics()->BlendNormal();
	}

	Graphics()->MapScreen(Previous);
}

void CWeather::RenderFlash(float Width, float Height)
{
	const float Age = Client()->LocalTime() - m_BoltTime;
	if(Age < 0.0f || Age >= BOLT_DURATION || g_Config.m_ClLightningFlash <= 0)
		return;
	const float Fade = 1.0f - Age / BOLT_DURATION;
	const ColorRGBA Color = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ClLightningHue / 360.0f, 1.0f, 0.88f));
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	Graphics()->SetColor(Color.WithAlpha(Fade * Fade * g_Config.m_ClLightningFlash / 100.0f));
	const IGraphics::CQuadItem Quad(0.0f, 0.0f, Width, Height);
	Graphics()->QuadsDrawTL(&Quad, 1);
	Graphics()->QuadsEnd();
}
