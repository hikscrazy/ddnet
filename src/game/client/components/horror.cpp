#include "horror.h"

#include "horror_blood.h"

#include <base/math.h>
#include <base/str.h>

#include <engine/client.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/storage.h>

#include <generated/client_data.h>

#include <game/client/animstate.h>
#include <game/client/components/skins.h>
#include <game/client/gameclient.h>
#include <game/client/render.h>
#include <game/collision.h>
#include <game/mapitems.h>

#include <algorithm>

void CHorror::OnInit()
{
	m_WindSample = Sound()->LoadOpus("audio/horror_wind.opus");
	m_BreathSample = Sound()->LoadOpus("audio/horror_breath.opus");
	m_aScreamSample[0] = Sound()->LoadOpus("audio/horror_scream1.opus");
	m_aScreamSample[1] = Sound()->LoadOpus("audio/horror_scream2.opus");
	m_ScareSample = Sound()->LoadOpus("audio/horror_scare.opus");
	m_AmbientSample = Sound()->LoadOpus("audio/horror_ambient.opus");
	m_CrackSample = Sound()->LoadOpus("audio/horror_crack.opus");
	for(int i = 0; i < 4; i++)
	{
		char aPath[64];
		str_format(aPath, sizeof(aPath), "audio/horror_step%d.opus", i + 1);
		m_aStepSample[i] = Sound()->LoadOpus(aPath);
	}
	m_Logo = Graphics()->LoadTexture("gui_logo_horror.png", IStorage::TYPE_ALL);
	for(int i = 0; i < 3; i++)
	{
		char aPath[64];
		str_format(aPath, sizeof(aPath), "audio/horror_hook%d.opus", i + 1);
		m_aHookSample[i] = Sound()->LoadOpus(aPath);
	}
	for(int i = 0; i < 4; i++)
	{
		char aPath[64];
		str_format(aPath, sizeof(aPath), "hik_blood%d.png", i + 1);
		m_aBlood[i] = Graphics()->LoadTexture(aPath, IStorage::TYPE_ALL);
	}
}

void CHorror::Silence()
{
	if(m_WindPlaying)
		Sound()->StopVoice(m_WindVoice);
	m_WindPlaying = false;
	if(m_Ghost)
		Sound()->StopVoice(m_BreathVoice);
	m_Ghost = false;
	m_NextScream = m_NextGhost = 0.0f;
}

void CHorror::OnReset()
{
	Silence();
	for(float &Walked : m_aWalked)
		Walked = 0.0f;
}

void CHorror::OnMapLoad()
{
	for(bool &Placed : m_aShardPlaced)
		Placed = false;
	m_NextPlace = 0.0f;
}

void CHorror::PlayUi(int Sample, float Volume)
{
	if(g_Config.m_SndEnable && Sample >= 0)
		Sound()->Play(CSounds::CHN_GLOBAL, Sample, 0, Volume);
}

void CHorror::PlayScare()
{
	PlayUi(m_ScareSample, 1.0f);
}

void CHorror::PlayStep(vec2 Position, float Volume)
{
	const int Sample = m_aStepSample[std::min((int)(random_float() * 4.0f), 3)];
	if(g_Config.m_SndEnable && Sample >= 0)
		Sound()->PlayAt(CSounds::CHN_WORLD, Sample, 0, Volume, Position);
}

void CHorror::PlayHook(int Type, vec2 Position, float Volume)
{
	if(g_Config.m_SndEnable && m_aHookSample[Type] >= 0)
		Sound()->PlayAt(CSounds::CHN_WORLD, m_aHookSample[Type], 0, Volume, Position);
}

static unsigned HashId(const void *pId)
{
	unsigned Hash = (unsigned)(reinterpret_cast<uintptr_t>(pId) >> 3) * 2654435761u;
	return Hash ^ (Hash >> 15);
}

vec2 CHorror::Shake(const void *pId) const
{
	if(!g_Config.m_ClHorror)
		return vec2(0.0f, 0.0f);
	const unsigned Hash = HashId(pId);
	const float Time = std::fmod(Client()->GlobalTime() + (Hash >> 8) % 100, 40.0f + Hash % 60);
	if(Time >= 3.0f)
		return vec2(0.0f, 0.0f);
	return vec2(std::sin(Time * 70.0f) * 2.5f, std::cos(Time * 53.0f) * 1.5f);
}

void CHorror::DrawBlood(const CUIRect &Rect, const void *pId) const
{
	const unsigned Hash = HashId(pId);
	const int Texture = Hash % 4;
	const float Height = std::clamp(Rect.h * 1.05f, 12.0f, 38.0f);
	// a different part of the texture on every button
	const float Part = std::min(Rect.w / (Height * 8.0f), 1.0f);
	const float Start = ((Hash >> 4) % 1000) / 1000.0f * (1.0f - Part);

	Graphics()->TextureSet(m_aBlood[Texture]);
	Graphics()->WrapClamp();
	Graphics()->QuadsBegin();
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	Graphics()->QuadsSetSubset(Start, 0.0f, Start + Part, 1.0f);
	const IGraphics::CQuadItem Quad(Rect.x, Rect.y, Rect.w, Height);
	Graphics()->QuadsDrawTL(&Quad, 1);
	Graphics()->QuadsEnd();
	Graphics()->WrapNormal();
	Graphics()->TextureClear();

	// drops grow at the ends of the drips and fall
	int Drops = 0;
	for(int i = 0; i < 10 && Drops < 4; i++)
	{
		const float x = (HORROR_BLOOD_TIPS[Texture][i][0] - Start) / Part;
		if(x < 0.02f || x > 0.98f || (Hash >> i) % 3 == 0)
			continue;
		Drops++;
		const unsigned Own = Hash * (2 * i + 7);
		const float Period = 2.0f + (Own % 300) / 100.0f;
		const float Phase = std::fmod(Client()->GlobalTime() + (Own >> 9) % 50 / 10.0f, Period) / Period;
		const float Grow = std::min(Phase / 0.6f, 1.0f);
		const float Fall = std::max((Phase - 0.6f) / 0.4f, 0.0f);
		const float Size = 1.5f + 2.5f * Grow;
		const CUIRect Drop = {Rect.x + x * Rect.w - Size / 2.0f, Rect.y + HORROR_BLOOD_TIPS[Texture][i][1] * Height - Size / 2.0f + Fall * Fall * 55.0f, Size, Size * (1.2f + Fall)};
		Drop.Draw(ColorRGBA(0.42f, 0.01f, 0.02f, 1.0f - Fall * 0.6f), IGraphics::CORNER_ALL, Size / 2.0f);
	}
}

void CHorror::FindSpots(std::vector<vec2> &vSpots, int MinDistance, int MaxDistance) const
{
	const int Width = Collision()->GetWidth();
	const int Height = Collision()->GetHeight();
	const vec2 Tee = GameClient()->m_LocalCharacterPos;
	const auto &&Center = [](int x, int y) { return vec2(x * 32.0f + 16.0f, y * 32.0f + 16.0f); };
	const auto &&Deadly = [](int Tile) { return Tile == TILE_DEATH || Tile == TILE_FREEZE || Tile == TILE_DFREEZE || Tile == TILE_LFREEZE; };
	const auto &&Open = [&](int x, int y) {
		const vec2 Pos = Center(x, y);
		return !Collision()->CheckPoint(Pos.x, Pos.y) && !Deadly(Collision()->GetTile((int)Pos.x, (int)Pos.y)) && !Deadly(Collision()->GetFrontTile((int)Pos.x, (int)Pos.y));
	};
	std::vector<int> vDistance(Width * Height, -1);
	std::vector<int> vQueue = {std::clamp((int)(Tee.y / 32.0f), 0, Height - 1) * Width + std::clamp((int)(Tee.x / 32.0f), 0, Width - 1)};
	vDistance[vQueue[0]] = 0;
	vSpots.clear();
	for(size_t Head = 0; Head < vQueue.size(); Head++)
	{
		const int Index = vQueue[Head];
		const int x = Index % Width, y = Index / Width;
		if(vDistance[Index] >= MinDistance && y + 1 < Height && Collision()->CheckPoint(Center(x, y + 1).x, Center(x, y + 1).y))
			vSpots.push_back(Center(x, y));
		if(vDistance[Index] >= MaxDistance)
			continue;
		const int aaNext[4][2] = {{x - 1, y}, {x + 1, y}, {x, y - 1}, {x, y + 1}};
		for(const auto &aNext : aaNext)
		{
			if(aNext[0] < 0 || aNext[1] < 0 || aNext[0] >= Width || aNext[1] >= Height)
				continue;
			const int Next = aNext[1] * Width + aNext[0];
			if(vDistance[Next] < 0 && Open(aNext[0], aNext[1]))
			{
				vDistance[Next] = vDistance[Index] + 1;
				vQueue.push_back(Next);
			}
		}
	}
}

// places the pieces of the broken button and collects the touched ones
void CHorror::Shards(float Now)
{
	if(!g_Config.m_ClHorrorBroken || !GameClient()->m_Snap.m_pLocalCharacter)
		return;
	const vec2 Tee = GameClient()->m_LocalCharacterPos;
	bool Missing = false;
	for(int i = 0; i < 4; i++)
		Missing |= !m_aShardPlaced[i] && !((g_Config.m_ClHorrorShards >> i) & 1);
	if(Missing && Now >= m_NextPlace)
	{
		m_NextPlace = Now + 2.0f;
		std::vector<vec2> vSpots;
		FindSpots(vSpots, 12, 80);
		if(vSpots.size() < 8)
			FindSpots(vSpots, 3, 400);
		for(int i = 0; i < 4 && !vSpots.empty(); i++)
		{
			if(m_aShardPlaced[i] || ((g_Config.m_ClHorrorShards >> i) & 1))
				continue;
			vec2 Spot = vSpots[0];
			// away from the other pieces if the map allows it
			for(int Try = 0; Try < 30; Try++)
			{
				Spot = vSpots[std::min((size_t)(random_float() * vSpots.size()), vSpots.size() - 1)];
				bool Far = true;
				for(int j = 0; j < 4; j++)
					Far &= !m_aShardPlaced[j] || distance(Spot, m_aShardPos[j]) > 320.0f;
				if(Far)
					break;
			}
			m_aShardPos[i] = Spot;
			m_aShardPlaced[i] = true;
		}
	}
	for(int i = 0; i < 4; i++)
	{
		if(m_aShardPlaced[i] && !((g_Config.m_ClHorrorShards >> i) & 1) && distance(Tee, m_aShardPos[i]) < 36.0f)
			CollectShard(i);
	}
}

void CHorror::RenderTint(float Width, float Height)
{
	if(!g_Config.m_ClHorror)
		return;
	Graphics()->DrawRect(0.0f, 0.0f, Width, Height, ColorRGBA(0.45f, 0.0f, 0.0f, 0.13f), IGraphics::CORNER_NONE, 0.0f);

	if(!g_Config.m_ClHorrorBroken || !GameClient()->m_Snap.m_pLocalCharacter)
		return;
	const vec2 Tee = GameClient()->m_LocalCharacterPos;
	int Nearest = -1;
	for(int i = 0; i < 4; i++)
	{
		if(m_aShardPlaced[i] && !((g_Config.m_ClHorrorShards >> i) & 1) && (Nearest < 0 || distance(Tee, m_aShardPos[i]) < distance(Tee, m_aShardPos[Nearest])))
			Nearest = i;
	}
	if(Nearest < 0 || distance(Tee, m_aShardPos[Nearest]) < 250.0f)
		return;
	const vec2 Direction = normalize(m_aShardPos[Nearest] - Tee);
	const vec2 Side(-Direction.y, Direction.x);
	const vec2 Tip = vec2(Width / 2.0f, Height / 2.0f) + Direction * (Height * 0.36f);
	const vec2 Left = Tip - Direction * 12.0f + Side * 6.0f;
	const vec2 Right = Tip - Direction * 12.0f - Side * 6.0f;
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	Graphics()->SetColor(0.8f, 0.0f, 0.0f, 0.8f);
	const IGraphics::CFreeformItem Arrow(Tip.x, Tip.y, Left.x, Left.y, Right.x, Right.y, Right.x, Right.y);
	Graphics()->QuadsDrawFreeform(&Arrow, 1);
	Graphics()->QuadsEnd();
}

bool CHorror::Blackout() const
{
	return Client()->GlobalTime() < m_BlackoutEnd;
}

void CHorror::RenderBlackout()
{
	if(!Blackout())
		return;
	const float Width = 300.0f * Graphics()->ScreenAspect();
	Graphics()->MapScreenToSize(Width, 300.0f);
	Graphics()->DrawRect(0.0f, 0.0f, Width, 300.0f, ColorRGBA(0.0f, 0.0f, 0.0f, 1.0f), IGraphics::CORNER_NONE, 0.0f);
}

void CHorror::Enable()
{
	g_Config.m_ClHorror = 1;
	g_Config.m_ClHorrorBroken = 0;
	g_Config.m_ClHorrorShards = 0;
	OnMapLoad();
	m_FallStart = -1.0f;
	for(float &Since : m_aCursedSince)
		Since = 0.0f;
	m_CrackAt = 0.0f;
	m_BlackoutEnd = Client()->GlobalTime() + 3.0f;
	GameClient()->m_MusicPlayer.Stop();
}

void CHorror::PressAgain()
{
	// nothing happens for 3 seconds, then it cracks
	if(!g_Config.m_ClHorrorBroken && m_CrackAt <= 0.0f)
		m_CrackAt = Client()->GlobalTime() + 3.0f;
}

void CHorror::Disable()
{
	g_Config.m_ClHorror = 0;
	g_Config.m_ClHorrorBroken = 0;
	g_Config.m_ClHorrorShards = 0;
	m_CrackAt = 0.0f;
	m_BlackoutEnd = Client()->GlobalTime() + 3.0f;
}

void CHorror::CollectShard(int Index)
{
	g_Config.m_ClHorrorShards |= 1 << Index;
	PlayUi(m_CrackSample, 0.7f);
}

// scary ambient while a menu is open
void CHorror::Ambient()
{
	const bool Wanted = g_Config.m_ClHorror && !Blackout() && g_Config.m_SndEnable && m_AmbientSample >= 0 &&
			    (Client()->State() == IClient::STATE_OFFLINE || GameClient()->m_Menus.IsActive());
	if(Wanted && (!m_AmbientPlaying || !Sound()->IsPlaying(m_AmbientSample)))
	{
		m_AmbientVoice = Sound()->Play(CSounds::CHN_GLOBAL, m_AmbientSample, ISound::FLAG_LOOP, 0.9f);
		m_AmbientPlaying = true;
	}
	else if(!Wanted && m_AmbientPlaying)
	{
		Sound()->StopVoice(m_AmbientVoice);
		m_AmbientPlaying = false;
	}
}

// steps of walking tees, with the feet sounds of the game
void CHorror::Steps()
{
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		if(!GameClient()->m_Snap.m_aCharacters[i].m_Active)
			continue;
		const vec2 Pos = GameClient()->m_aClients[i].m_RenderPos;
		const float Moved = std::abs(Pos.x - m_aLastPos[i].x);
		m_aLastPos[i] = Pos;
		const bool Grounded = Collision()->CheckPoint(Pos.x - 13.0f, Pos.y + 19.0f) || Collision()->CheckPoint(Pos.x + 13.0f, Pos.y + 19.0f);
		// standing or teleported
		if(!Grounded || Moved < 0.1f || Moved > 100.0f)
			continue;
		m_aWalked[i] += Moved;
		if(m_aWalked[i] >= 56.0f)
		{
			m_aWalked[i] = 0.0f;
			PlayStep(Pos, 1.0f);
		}
	}
}

void CHorror::Ghost(float Now, float Delta)
{
	if(!GameClient()->m_Snap.m_pLocalCharacter)
	{
		if(m_Ghost)
			Sound()->StopVoice(m_BreathVoice);
		m_Ghost = false;
		return;
	}
	const vec2 Tee = GameClient()->m_LocalCharacterPos;
	const vec2 Aim = GameClient()->m_Controls.m_aMousePos[g_Config.m_ClDummy];

	// it stands somewhere on the map, at a place where a tee can get to
	if(!m_Ghost)
	{
		if(Now < m_NextGhost)
			return;
		std::vector<vec2> vSpots;
		FindSpots(vSpots, 8, 30);
		// not right next to the tee behind a wall
		vSpots.erase(std::remove_if(vSpots.begin(), vSpots.end(), [&](vec2 Spot) { return distance(Spot, Tee) < 250.0f; }), vSpots.end());
		if(vSpots.empty())
		{
			m_NextGhost = Now + 5.0f;
			return;
		}
		m_GhostPos = vSpots[std::min((size_t)(random_float() * vSpots.size()), vSpots.size() - 1)];
		m_Ghost = true;
		m_GhostSince = m_NextBreath = Now;
	}

	if(Now >= m_NextBreath)
	{
		if(g_Config.m_SndEnable && m_BreathSample >= 0)
			m_BreathVoice = Sound()->PlayAt(CSounds::CHN_WORLD, m_BreathSample, 0, 1.0f, m_GhostPos);
		m_NextBreath = Now + 4.5f;
	}

	const float Distance = distance(Tee, m_GhostPos);
	const bool Looked = Now - m_GhostSince > 1.0f && Distance < 550.0f && length(Aim) > 1.0f && Distance > 1.0f && dot(normalize(Aim), normalize(m_GhostPos - Tee)) > 0.96f;
	const bool Caught = Looked || Distance < 100.0f;
	if(Caught || Now - m_GhostSince > 40.0f)
	{
		Sound()->StopVoice(m_BreathVoice);
		if(Caught)
			PlayScare();
		m_Ghost = false;
		m_NextGhost = Now + (Caught ? 20.0f + random_float() * 40.0f : 3.0f + random_float() * 10.0f);
	}
}

void CHorror::OnRender()
{
	if(m_CrackAt > 0.0f && Client()->GlobalTime() >= m_CrackAt)
	{
		m_CrackAt = 0.0f;
		if(g_Config.m_ClHorror)
		{
			g_Config.m_ClHorrorBroken = 1;
			m_FallStart = -1.0f;
			OnMapLoad();
			PlayUi(m_CrackSample, 1.0f);
		}
	}
	Ambient();

	if(!g_Config.m_ClHorror || Blackout() || Client()->State() != IClient::STATE_ONLINE)
	{
		Silence();
		return;
	}

	const float Now = Client()->LocalTime();
	const float Delta = std::clamp(Client()->RenderFrameTime(), 0.0f, 0.1f);
	if(m_NextScream <= 0.0f)
	{
		m_NextScream = Now + 12.0f + random_float() * 20.0f;
		m_NextGhost = Now + 15.0f + random_float() * 25.0f;
	}

	if(g_Config.m_SndEnable && m_WindSample >= 0 && (!m_WindPlaying || !Sound()->IsPlaying(m_WindSample)))
	{
		m_WindVoice = Sound()->Play(CSounds::CHN_GLOBAL, m_WindSample, ISound::FLAG_LOOP, 1.0f);
		m_WindPlaying = true;
	}

	if(Now >= m_NextScream)
	{
		const int Scream = random_float() < 0.5f ? 0 : 1;
		if(g_Config.m_SndEnable && m_aScreamSample[Scream] >= 0)
			Sound()->Play(CSounds::CHN_GLOBAL, m_aScreamSample[Scream], 0, 0.35f + random_float() * 0.35f);
		m_NextScream = Now + 20.0f + random_float() * 35.0f;
	}

	Steps();
	Ghost(Now, Delta);
	Shards(Now);

	const CScreenRect Previous = Graphics()->GetScreen();
	const vec2 Center = GameClient()->m_Camera.m_Center;
	Graphics()->MapScreen(Graphics()->MapScreenToWorld(Center.x, Center.y, 100.0f, 100.0f, 100.0f, 0, 0, Graphics()->ScreenAspect(), GameClient()->m_Camera.m_Zoom));
	// blood running down the tees
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	Graphics()->SetColor(0.5f, 0.0f, 0.0f, 0.9f);
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		if(!GameClient()->m_Snap.m_aCharacters[i].m_Active)
			continue;
		const vec2 Pos = GameClient()->m_aClients[i].m_RenderPos;
		for(int Drop = 0; Drop < 5; Drop++)
		{
			const float Progress = std::fmod(Now * (0.25f + 0.07f * Drop) + i * 0.37f + Drop * 0.53f, 1.0f);
			const IGraphics::CQuadItem Quad(Pos.x - 16.0f + Drop * 7.0f + (i + Drop) % 3, Pos.y - 14.0f + Progress * 26.0f, 2.5f, 4.0f + 5.0f * Progress);
			Graphics()->QuadsDrawTL(&Quad, 1);
		}
	}
	Graphics()->QuadsEnd();

	// the pieces of the broken button
	for(int i = 0; i < 4 && g_Config.m_ClHorrorBroken; i++)
	{
		if(!m_aShardPlaced[i] || ((g_Config.m_ClHorrorShards >> i) & 1))
			continue;
		const float Pulse = 0.5f + 0.5f * std::sin(Now * 3.0f + i);
		const float x = m_aShardPos[i].x - 14.0f;
		const float y = m_aShardPos[i].y - 14.0f + std::sin(Now * 2.0f + i) * 3.0f;
		Graphics()->DrawRect(x - 6.0f, y - 6.0f, 40.0f, 40.0f, ColorRGBA(0.9f, 0.0f, 0.0f, 0.15f + 0.25f * Pulse), IGraphics::CORNER_ALL, 20.0f);
		Graphics()->TextureClear();
		Graphics()->QuadsBegin();
		Graphics()->SetColor(0.55f, 0.0f, 0.0f, 1.0f);
		const IGraphics::CFreeformItem Edge(x - 3.0f, y + 4.0f, x + 22.0f, y - 3.0f, x + 5.0f, y + 31.0f, x + 32.0f, y + 21.0f);
		Graphics()->QuadsDrawFreeform(&Edge, 1);
		Graphics()->SetColor(0.5f, 0.5f, 0.5f, 1.0f);
		const IGraphics::CFreeformItem Piece(x + 1.0f, y + 6.0f, x + 21.0f, y + 1.0f, x + 7.0f, y + 26.0f, x + 28.0f, y + 20.0f);
		Graphics()->QuadsDrawFreeform(&Piece, 1);
		Graphics()->QuadsEnd();
	}

	if(!m_Ghost)
	{
		Graphics()->MapScreen(Previous);
		return;
	}
	// a black tee, half visible
	CTeeRenderInfo Info;
	Info.Apply(GameClient()->m_Skins.Find("default"));
	Info.m_CustomColoredSkin = true;
	Info.m_ColorBody = ColorRGBA(0.0f, 0.0f, 0.0f, 1.0f);
	Info.m_ColorFeet = ColorRGBA(0.0f, 0.0f, 0.0f, 1.0f);
	Info.m_Size = 64.0f;
	RenderTools()->RenderTee(CAnimState::GetIdle(), &Info, EMOTE_ANGRY, vec2(GameClient()->m_LocalCharacterPos.x > m_GhostPos.x ? 1.0f : -1.0f, 0.0f), m_GhostPos, 0.6f);
	Graphics()->MapScreen(Previous);
}
