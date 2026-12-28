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

static constexpr float BOLT_DURATION = 0.9f;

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
	m_SplashSample = Sound()->LoadOpus("audio/weather_splash.opus");
	m_TabSample = Sound()->LoadOpus("audio/menu_tab.opus");
}

void CWeather::OnReset()
{
	m_BoltTime = -10.0f;
	m_vBolt.clear();
	m_vBoltWidth.clear();
	m_Wetness = 0.0f;
	m_PuddleLevel = 0.0f;
	m_LastPuddleX = m_LastPuddleY = -1;
	m_vRain.clear();
	m_vSnowFlakes.clear();
	m_vSplashes.clear();
	m_FogLevel = 0.0f;
	m_vReachable.clear();
}

void CWeather::OnMapLoad()
{
	m_vReachable.clear();
}

// flood fill from the tee over all open tiles, done again only when the tee
// reaches a part of the map which is not connected to the known ones
void CWeather::UpdateReachable(vec2 Tee)
{
	const int Width = Collision()->GetWidth();
	const int Height = Collision()->GetHeight();
	if((int)m_vReachable.size() != Width * Height)
		m_vReachable.assign(Width * Height, 0);
	const int StartX = std::clamp((int)(Tee.x / 32.0f), 0, Width - 1);
	const int StartY = std::clamp((int)(Tee.y / 32.0f), 0, Height - 1);
	const auto &&Open = [&](int x, int y) { return !Collision()->CheckPoint(x * 32.0f + 16.0f, y * 32.0f + 16.0f); };
	if(m_vReachable[StartY * Width + StartX] || !Open(StartX, StartY))
		return;
	std::vector<int> vStack = {StartY * Width + StartX};
	m_vReachable[vStack.back()] = 1;
	while(!vStack.empty())
	{
		const int Index = vStack.back();
		vStack.pop_back();
		const int x = Index % Width, y = Index / Width;
		const int aaNext[4][2] = {{x - 1, y}, {x + 1, y}, {x, y - 1}, {x, y + 1}};
		for(const auto &aNext : aaNext)
		{
			if(aNext[0] < 0 || aNext[1] < 0 || aNext[0] >= Width || aNext[1] >= Height)
				continue;
			const int Next = aNext[1] * Width + aNext[0];
			if(!m_vReachable[Next] && Open(aNext[0], aNext[1]))
			{
				m_vReachable[Next] = 1;
				vStack.push_back(Next);
			}
		}
	}
}

// a block is a roof if a tee can get on top of it, the ceiling of the map is not
void CWeather::UpdateShelter(const CScreenRect &World)
{
	const int Width = Collision()->GetWidth();
	const int Height = Collision()->GetHeight();
	m_ShelterFirstColumn = (int)std::floor((World.m_TopLeft.x - 150.0f) / 32.0f);
	const int Columns = (int)std::ceil((World.m_BottomRight.x - World.m_TopLeft.x + 300.0f) / 32.0f) + 1;
	m_vShelterY.assign(Columns, 1e9f);
	if((int)m_vReachable.size() != Width * Height)
		return;
	const int Top = std::clamp((int)(World.m_TopLeft.y / 32.0f), 0, Height - 1);
	const int Bottom = std::clamp((int)(World.m_BottomRight.y / 32.0f) + 1, 0, Height - 1);
	const auto &&Solid = [&](int x, int y) { return Collision()->CheckPoint(x * 32.0f + 16.0f, y * 32.0f + 16.0f); };
	for(int i = 0; i < Columns; i++)
	{
		const int x = std::clamp(m_ShelterFirstColumn + i, 0, Width - 1);
		for(int y = Top; y <= Bottom; y++)
		{
			if(!Solid(x, y))
				continue;
			int Above = y;
			while(Above >= 0 && Solid(x, Above))
				Above--;
			if(Above >= 0 && m_vReachable[Above * Width + x])
			{
				m_vShelterY[i] = y * 32.0f;
				break;
			}
			// a ceiling, go on below it
			while(y < Bottom && Solid(x, y + 1))
				y++;
		}
	}
}

// a solid tile with room for a tee on top of it
bool CWeather::IsRoof(vec2 Pos) const
{
	const int Width = Collision()->GetWidth();
	const int Height = Collision()->GetHeight();
	const int x = (int)std::floor(Pos.x / 32.0f);
	int y = (int)std::floor(Pos.y / 32.0f);
	if(x < 0 || y < 0 || x >= Width || y >= Height || (int)m_vReachable.size() != Width * Height || !Collision()->CheckPoint(Pos.x, Pos.y))
		return false;
	while(y >= 0 && Collision()->CheckPoint(x * 32.0f + 16.0f, y * 32.0f + 16.0f))
		y--;
	return y >= 0 && m_vReachable[y * Width + x];
}

void CWeather::UpdateDrops(std::vector<vec2> &vDrops, int Count, vec2 Velocity, float Spread, float Delta, const CScreenRect &World, bool Splash)
{
	const float Left = World.m_TopLeft.x - 150.0f;
	const float Width = World.m_BottomRight.x - World.m_TopLeft.x + 300.0f;
	const float Top = World.m_TopLeft.y;
	const float Height = World.m_BottomRight.y - Top;
	const auto &&Above = [&](float Range) {
		return vec2(Left + random_float() * Width, Top - 20.0f - random_float() * Range);
	};
	// new ones start above the screen, so it begins to rain from the top
	while((int)vDrops.size() < Count)
		vDrops.push_back(Above(Height));

	size_t Kept = 0;
	for(size_t i = 0; i < vDrops.size(); i++)
	{
		vec2 Pos = vDrops[i];
		const vec2 Move = Velocity * (1.0f - Spread + 2.0f * Spread * Hash((int)i * 3 + 2)) * Delta;
		const int Steps = (int)(length(Move) / 16.0f) + 1;
		bool Landed = false;
		for(int Step = 0; Step < Steps && !Landed; Step++)
		{
			Pos += Move / (float)Steps;
			Landed = Pos.y >= Top && IsRoof(Pos);
		}
		if(Landed && Splash)
			m_vSplashes.emplace_back(vec2(Pos.x, std::floor(Pos.y / 32.0f) * 32.0f), Client()->LocalTime());

		bool Respawn = Landed || Pos.y > World.m_BottomRight.y + 100.0f;
		if(!Respawn)
		{
			// the camera moved away: come back on the other side, but not below a roof
			bool Placed = false;
			if(Pos.x < Left || Pos.x > Left + Width)
			{
				Pos.x = Left + Wrap(Pos.x - Left, Width);
				Placed = true;
			}
			if(Pos.y < Top - Height - 200.0f)
			{
				Pos.y = Top + random_float() * Height;
				Placed = true;
			}
			Respawn = Placed && Sheltered(Pos);
		}
		if(Respawn)
		{
			// too many drops disappear when they are done, so the rain stops slowly
			if((int)i >= Count)
				continue;
			Pos = Above(150.0f);
		}
		vDrops[Kept++] = Pos;
	}
	vDrops.resize(Kept);
}

bool CWeather::Sheltered(vec2 Pos) const
{
	const int i = (int)std::floor(Pos.x / 32.0f) - m_ShelterFirstColumn;
	return i >= 0 && i < (int)m_vShelterY.size() && Pos.y >= m_vShelterY[i];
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
	// in the scary mode the rain always has the volume 30, the setting stays as it is
	const float Volume = g_Config.m_ClHorror ? (m_Intensity > 0.2f ? 0.3f : 0.0f) : std::min(m_Intensity / 3.0f, 1.0f) * g_Config.m_ClRainVolume / 100.0f;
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
	AddSegments(Top, Target, 2.0f + g_Config.m_ClLightningStrength * 2.2f, 5);
	m_BoltTime = Client()->LocalTime();
	if(!g_Config.m_ClHorror && g_Config.m_SndEnable && m_ThunderSample >= 0)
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

bool CWeather::HasPuddle(int TileX, int TileY) const
{
	// some places of the ground collect water
	if(Hash(TileX * 7919 + TileY * 104729) > 0.3f)
		return false;
	const vec2 Ground(TileX * 32.0f + 16.0f, TileY * 32.0f + 16.0f);
	return Collision()->CheckPoint(Ground.x, Ground.y) && !Collision()->CheckPoint(Ground.x, Ground.y - 32.0f);
}

void CWeather::RenderPuddles(const CScreenRect &World)
{
	if(m_PuddleLevel < 0.1f)
		return;
	for(int y = (int)(World.m_TopLeft.y / 32.0f); y * 32.0f < World.m_BottomRight.y; y++)
	{
		for(int x = (int)(World.m_TopLeft.x / 32.0f); x * 32.0f < World.m_BottomRight.x; x++)
		{
			if(!HasPuddle(x, y))
				continue;
			const float Half = 11.0f + 11.0f * m_PuddleLevel;
			const float Middle = x * 32.0f + 16.0f, Top = y * 32.0f;
			Graphics()->SetColor(0.35f, 0.6f, 0.95f, 0.95f * m_PuddleLevel);
			const IGraphics::CFreeformItem Water(Middle - Half + 5.0f, Top - 3.0f, Middle + Half - 5.0f, Top - 3.0f, Middle - Half, Top + 3.0f, Middle + Half, Top + 3.0f);
			Graphics()->QuadsDrawFreeform(&Water, 1);
			Graphics()->SetColor(1.0f, 1.0f, 1.0f, 0.5f * m_PuddleLevel);
			DrawLine(vec2(Middle - Half * 0.5f, Top - 1.5f), vec2(Middle + Half * 0.1f, Top - 1.5f), 1.2f);
		}
	}
}

void CWeather::RenderSnow(const CScreenRect &World, vec2 FallDir, float Delta)
{
	const float Step = Delta * 0.35f;
	m_Snow += std::clamp((float)g_Config.m_ClSnowMode - m_Snow, -Step, Step);
	const int Count = m_Snow <= 0.01f ? 0 : (int)(m_Snow * m_Snow * 100.0f + m_Snow * 120.0f);
	const float Speed = 60.0f + 45.0f * m_Snow;
	UpdateDrops(m_vSnowFlakes, Count, vec2(Speed * FallDir.x / FallDir.y, Speed), 0.3f, Delta, World, false);
	const float Now = Client()->LocalTime();
	for(int i = 0; i < (int)m_vSnowFlakes.size(); i++)
	{
		const vec2 Pos = m_vSnowFlakes[i] + vec2(std::sin(Now * (0.8f + Hash(i * 5 + 3)) + i) * 14.0f, 0.0f);
		if(Collision()->CheckPoint(Pos.x, Pos.y))
			continue;
		const float Size = 2.5f + 4.5f * Hash(i * 5 + 4);
		Graphics()->SetColor(1.0f, 1.0f, 1.0f, 0.55f + 0.4f * Hash(i));
		const IGraphics::CFreeformItem Flake(Pos.x, Pos.y - Size, Pos.x + Size, Pos.y, Pos.x - Size, Pos.y, Pos.x, Pos.y + Size);
		Graphics()->QuadsDrawFreeform(&Flake, 1);
	}
}

void CWeather::RenderSun(const CScreenRect &World)
{
	// clouds take away the sun while it rains or snows
	const float Strength = g_Config.m_ClSunBrightness / 100.0f * (1.0f - 0.8f * std::min(std::max(m_Intensity, m_Snow) / 3.0f, 1.0f));
	if(Strength <= 0.01f)
		return;
	const float Angle = g_Config.m_ClSunAngle * pi / 180.0f;
	const vec2 Dir(std::sin(Angle), std::cos(Angle));
	const vec2 Side(Dir.y, -Dir.x);
	const float Reflect = g_Config.m_ClSunReflect / 100.0f;
	const float Now = Client()->LocalTime();
	const ColorRGBA Color = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ClSunHue / 360.0f, 1.0f, 0.72f));

	Graphics()->TextureClear();
	Graphics()->BlendAdditive();
	Graphics()->QuadsBegin();

	// beams from the sky, fixed in the world
	const float Spacing = 520.0f / g_Config.m_ClSunRays;
	const float Height = World.m_BottomRight.y - World.m_TopLeft.y;
	const float Shift = Dir.x / Dir.y * Height;
	const int First = (int)std::floor((World.m_TopLeft.x - std::max(Shift, 0.0f) - 100.0f) / Spacing);
	const int Last = (int)std::ceil((World.m_BottomRight.x - std::min(Shift, 0.0f) + 100.0f) / Spacing);
	for(int i = First; i <= Last; i++)
	{
		const vec2 Top((i + 0.7f * Hash(i + 777)) * Spacing, World.m_TopLeft.y - 20.0f);
		const float Length = Height * 1.6f;
		const vec2 End = Top + Dir * Length;
		const float Pulse = 0.75f + 0.25f * std::sin(Now * (0.4f + Hash(i)) + i);
		const float BeamWidth = 22.0f + 44.0f * Hash(i + 31);
		Graphics()->SetColor4(Color.WithAlpha(0.36f * Strength * Pulse), Color.WithAlpha(0.36f * Strength * Pulse), Color.WithAlpha(0.14f * Strength * Pulse), Color.WithAlpha(0.14f * Strength * Pulse));
		const IGraphics::CFreeformItem Beam(Top - Side * BeamWidth * 0.5f, Top + Side * BeamWidth * 0.5f, End - Side * BeamWidth, End + Side * BeamWidth);
		Graphics()->QuadsDrawFreeform(&Beam, 1);

		// the light bounces off the floors
		bool WasSolid = true;
		for(float Distance = 0.0f; Reflect > 0.0f && Distance < Length; Distance += 8.0f)
		{
			const vec2 Point = Top + Dir * Distance;
			const bool Solid = Collision()->CheckPoint(Point.x, Point.y);
			if(Solid && !WasSolid)
			{
				const vec2 Back = Point + vec2(Dir.x, -Dir.y) * (40.0f + 90.0f * Reflect);
				Graphics()->SetColor4(Color.WithAlpha(0.65f * Strength * Reflect), Color.WithAlpha(0.65f * Strength * Reflect), Color.WithAlpha(0.0f), Color.WithAlpha(0.0f));
				const IGraphics::CFreeformItem Bounce(Point - vec2(6.0f, 0.0f), Point + vec2(6.0f, 0.0f), Back - vec2(16.0f, 0.0f), Back + vec2(16.0f, 0.0f));
				Graphics()->QuadsDrawFreeform(&Bounce, 1);
			}
			WasSolid = Solid;
		}
	}

	// shining edges of all surfaces which the sun reaches
	for(int y = (int)(World.m_TopLeft.y / 32.0f); y * 32.0f < World.m_BottomRight.y; y++)
	{
		for(int x = (int)(World.m_TopLeft.x / 32.0f); x * 32.0f < World.m_BottomRight.x; x++)
		{
			const float Left = x * 32.0f, Top = y * 32.0f;
			if(!Collision()->CheckPoint(Left + 16.0f, Top + 16.0f) || Collision()->CheckPoint(Left + 16.0f, Top - 16.0f))
				continue;
			const float Glint = 0.6f + 0.4f * std::sin(Now * 1.7f + Hash(x * 31 + y) * 20.0f);
			Graphics()->SetColor(Color.WithAlpha(Strength * Reflect * Glint));
			DrawLine(vec2(Left, Top + 2.0f), vec2(Left + 32.0f, Top + 2.0f), 5.0f);
		}
	}

	// flare on the side of the own tee which faces the sun
	const vec2 Tee = GameClient()->m_LocalCharacterPos;
	if(GameClient()->m_Snap.m_pLocalCharacter && Reflect > 0.0f)
	{
		const vec2 Spot = Tee - Dir * 17.0f;
		for(int i = 0; i < 8; i++)
		{
			const float a = i * pi / 4.0f + Now * 0.3f;
			const float Length = (i % 2 == 0 ? 62.0f : 32.0f) * (0.85f + 0.15f * std::sin(Now * 3.0f + i));
			const vec2 Ray(std::cos(a), std::sin(a));
			const vec2 Edge(-Ray.y * 4.0f, Ray.x * 4.0f);
			Graphics()->SetColor4(Color.WithAlpha(Strength * Reflect), Color.WithAlpha(Strength * Reflect), Color.WithAlpha(0.0f), Color.WithAlpha(0.0f));
			const IGraphics::CFreeformItem Flare(Spot - Edge, Spot + Edge, Spot + Ray * Length, Spot + Ray * Length);
			Graphics()->QuadsDrawFreeform(&Flare, 1);
		}
	}
	Graphics()->QuadsEnd();
	Graphics()->BlendNormal();
}

void CWeather::PlayTabSound()
{
	if(!g_Config.m_ClHorror && g_Config.m_SndEnable && m_TabSample >= 0)
		Sound()->Play(CSounds::CHN_GUI, m_TabSample, 0, 0.8f);
}

void CWeather::RenderFog(const CScreenRect &World, float Delta)
{
	// there is always fog in the scary mode
	const bool Horror = g_Config.m_ClHorror;
	const bool Active = Horror || (g_Config.m_ClFogOpacity > 0 && (!g_Config.m_ClFogRainOnly || m_Intensity > 0.2f));
	m_FogLevel = std::clamp(m_FogLevel + (Active ? Delta : -Delta) * 0.5f, 0.0f, 1.0f);
	const float Alpha = m_FogLevel * (Horror ? std::max(g_Config.m_ClFogOpacity, 65) : g_Config.m_ClFogOpacity) / 100.0f;
	if(Alpha <= 0.0f)
		return;

	// clear around the middle of the screen, then fading into white
	const vec2 Center = (World.m_TopLeft + World.m_BottomRight) / 2.0f;
	const float Clear = (Horror ? std::min(g_Config.m_ClFogDistance, 5) : g_Config.m_ClFogDistance) * 32.0f;
	const float Full = Clear + (Horror ? 9 : g_Config.m_ClFogSoftness) * 32.0f;
	const float Far = std::max(length(World.m_BottomRight - World.m_TopLeft), Full) + 100.0f;
	const ColorRGBA White = Horror ? ColorRGBA(0.5f, 0.52f, 0.55f, Alpha) : ColorRGBA(0.93f, 0.94f, 0.96f, Alpha);
	const ColorRGBA None = White.WithAlpha(0.0f);

	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	constexpr int SEGMENTS = 64;
	for(int i = 0; i < SEGMENTS; i++)
	{
		const vec2 From = direction(2.0f * pi * i / SEGMENTS);
		const vec2 To = direction(2.0f * pi * (i + 1) / SEGMENTS);
		const auto &&Ring = [&](float Inner, float Outer, ColorRGBA InnerColor, ColorRGBA OuterColor) {
			Graphics()->SetColor4(InnerColor, InnerColor, OuterColor, OuterColor);
			const vec2 A = Center + From * Inner, B = Center + To * Inner;
			const vec2 D = Center + From * Outer, E = Center + To * Outer;
			const IGraphics::CFreeformItem Item(A.x, A.y, B.x, B.y, D.x, D.y, E.x, E.y);
			Graphics()->QuadsDrawFreeform(&Item, 1);
		};
		Ring(Clear, Full, None, White);
		Ring(Full, Far, White, White);
	}
	Graphics()->QuadsEnd();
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

	// the own tee gets wet in the rain and needs 5 seconds to dry
	const bool HasTee = GameClient()->m_Snap.m_pLocalCharacter != nullptr;
	const vec2 Tee = GameClient()->m_LocalCharacterPos;
	if(HasTee)
		UpdateReachable(Tee);
	UpdateShelter(World);
	const bool InRain = HasTee && m_Intensity > 0.2f && !Sheltered(Tee);

	m_Wetness = std::clamp(m_Wetness + (InRain ? Delta * 0.4f * m_Intensity : -Delta / 5.0f), 0.0f, 1.0f);

	RenderSun(World);

	// puddles fill up while it rains and dry slowly afterwards
	m_PuddleLevel = std::clamp(m_PuddleLevel + (m_Intensity > 0.3f ? Delta * m_Intensity / 40.0f : -Delta / 45.0f), 0.0f, 1.0f);
	if(HasTee && m_PuddleLevel >= 0.1f && g_Config.m_ClPuddles)
	{
		const int TileX = (int)std::floor(Tee.x / 32.0f);
		const int TileY = (int)std::floor((Tee.y + 18.0f) / 32.0f);
		if(HasPuddle(TileX, TileY))
		{
			m_Wetness = 1.0f;
			// splash once when stepping into the puddle
			if(!g_Config.m_ClHorror && (TileX != m_LastPuddleX || TileY != m_LastPuddleY) && g_Config.m_SndEnable && m_SplashSample >= 0)
				Sound()->Play(CSounds::CHN_GLOBAL, m_SplashSample, 0, 0.7f);
			m_LastPuddleX = TileX;
			m_LastPuddleY = TileY;
		}
		else
		{
			m_LastPuddleX = m_LastPuddleY = -1;
		}
	}

	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	if(g_Config.m_ClPuddles)
		RenderPuddles(World);
	RenderSnow(World, FallDir, Delta);

	const float Count = m_Intensity <= 0.01f ? 0.0f : (m_Intensity <= 1.0f ? 220.0f * m_Intensity : (m_Intensity <= 2.0f ? 220.0f + 380.0f * (m_Intensity - 1.0f) : 600.0f + 700.0f * (m_Intensity - 2.0f)));
	UpdateDrops(m_vRain, (int)Count, FallDir * (650.0f + 150.0f * m_Intensity), 0.15f, Delta, World, true);
	for(int i = 0; i < (int)m_vRain.size(); i++)
	{
		const vec2 Pos = m_vRain[i];
		// inside of the ceiling
		if(Collision()->CheckPoint(Pos.x, Pos.y))
			continue;
		Graphics()->SetColor(0.7f, 0.8f, 1.0f, 0.5f + 0.35f * Hash(i));
		DrawLine(Pos - FallDir * (22.0f + 14.0f * m_Intensity), Pos, 2.4f);
	}
	// splashes where drops hit a floor or a roof
	m_vSplashes.erase(std::remove_if(m_vSplashes.begin(), m_vSplashes.end(), [&](const auto &Splash) { return Now - Splash.second > 0.12f; }), m_vSplashes.end());
	Graphics()->SetColor(0.75f, 0.85f, 1.0f, 0.8f);
	for(const auto &[Pos, Time] : m_vSplashes)
	{
		DrawLine(Pos, Pos + vec2(-7.0f, -6.0f), 1.5f);
		DrawLine(Pos, Pos + vec2(7.0f, -6.0f), 1.5f);
	}

	// drops running down the wet tee
	if(HasTee && m_Wetness > 0.02f)
	{
		Graphics()->SetColor(0.45f, 0.7f, 1.0f, 0.9f * m_Wetness);
		for(int i = 0; i < 12; i++)
		{
			const float Progress = Wrap(Now * (0.8f + Hash(i + 50)) + Hash(i + 90), 1.0f);
			const vec2 Drop = Tee + vec2((Hash(i + 10) - 0.5f) * 30.0f, -12.0f + Progress * 30.0f);
			DrawLine(Drop, Drop + vec2(0.0f, 5.0f), 3.0f);
		}
	}
	Graphics()->QuadsEnd();

	// random lightning into a block while it rains
	if(g_Config.m_ClRainLightning && m_Intensity > 0.5f)
	{
		if(Now > m_NextRandomBolt)
		{
			// the lightning hits the own tee with the chosen chance
			const bool HitsTee = m_NextRandomBolt > 0.0f && HasTee &&
					     Client()->State() == IClient::STATE_ONLINE && random_float() * 100.0f < g_Config.m_ClLightningKillChance;
			if(HitsTee)
			{
				Strike(vec2(Tee.x + (random_float() - 0.5f) * 200.0f, World.m_TopLeft.y - 50.0f), Tee);
				GameClient()->m_Chat.SendChat(0, "/kill");
			}
			float x = mix(World.m_TopLeft.x, World.m_BottomRight.x, random_float());
			// the other ones keep away from the tee
			if(HasTee && std::abs(x - Tee.x) < 80.0f)
				x = Tee.x + (x < Tee.x ? -80.0f : 80.0f);
			for(float y = World.m_TopLeft.y + 40.0f; !HitsTee && y < World.m_BottomRight.y; y += 16.0f)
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
	Graphics()->SetColor(Color.WithAlpha(std::min(Fade * 1.3f, 1.0f) * g_Config.m_ClLightningFlash / 100.0f));
	const IGraphics::CQuadItem Quad(0.0f, 0.0f, Width, Height);
	Graphics()->QuadsDrawTL(&Quad, 1);
	Graphics()->QuadsEnd();
}

// above the sight shadows, so they do not cover the fog; lightning shines through
void CWeather::RenderFogLayer()
{
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;
	const float Now = Client()->LocalTime();
	const float Delta = std::clamp(Client()->RenderFrameTime(), 0.0f, 0.1f);
	const CScreenRect Previous = Graphics()->GetScreen();
	const vec2 Center = GameClient()->m_Camera.m_Center;
	const CScreenRect World = Graphics()->MapScreenToWorld(Center.x, Center.y, 100.0f, 100.0f, 100.0f, 0, 0, Graphics()->ScreenAspect(), GameClient()->m_Camera.m_Zoom);
	Graphics()->MapScreen(World);
	RenderFog(World, Delta);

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
			DrawLine(From, To, m_vBoltWidth[i] * 7.0f);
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

void CFogLayer::OnRender()
{
	GameClient()->m_Weather.RenderFogLayer();
}
