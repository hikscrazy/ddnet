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
	m_Glitch = 0.0f;
	m_LastAttackTick = -1;
	if(m_WindPlaying)
		Sound()->StopVoice(m_WindVoice);
	m_WindPlaying = false;
	if(m_Ghost)
		Sound()->StopVoice(m_BreathVoice);
	m_Ghost = false;
	m_NextScream = m_NextGhost = 0.0f;
	m_Glitch = 0.0f;
	m_LastAttackTick = -1;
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
	m_Ghost = false;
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

static bool DeadlyTile(const CCollision *pCollision, vec2 Pos)
{
	const auto &&Deadly = [](int Tile) { return Tile == TILE_DEATH || Tile == TILE_FREEZE || Tile == TILE_DFREEZE || Tile == TILE_LFREEZE; };
	return Deadly(pCollision->GetTile((int)Pos.x, (int)Pos.y)) || Deadly(pCollision->GetFrontTile((int)Pos.x, (int)Pos.y));
}

static vec2 TileCenter(int Index, int Width)
{
	return vec2((Index % Width) * 32.0f + 16.0f, (Index / Width) * 32.0f + 16.0f);
}

// all free tiles which are connected with the start, the nearest first
void CHorror::Flood(vec2 Start, int MaxDistance, std::vector<int> &vDistance, std::vector<int> &vParent, std::vector<int> &vOrder) const
{
	const int Width = Collision()->GetWidth();
	const int Height = Collision()->GetHeight();
	vDistance.assign(Width * Height, -1);
	vParent.assign(Width * Height, -1);
	vOrder = {std::clamp((int)(Start.y / 32.0f), 0, Height - 1) * Width + std::clamp((int)(Start.x / 32.0f), 0, Width - 1)};
	vDistance[vOrder[0]] = 0;
	for(size_t Head = 0; Head < vOrder.size(); Head++)
	{
		const int Index = vOrder[Head];
		const int x = Index % Width, y = Index / Width;
		if(vDistance[Index] >= MaxDistance)
			continue;
		const int aaNext[4][2] = {{x - 1, y}, {x + 1, y}, {x, y - 1}, {x, y + 1}};
		for(const auto &aNext : aaNext)
		{
			if(aNext[0] < 0 || aNext[1] < 0 || aNext[0] >= Width || aNext[1] >= Height)
				continue;
			const int Next = aNext[1] * Width + aNext[0];
			const vec2 Pos = TileCenter(Next, Width);
			if(vDistance[Next] < 0 && !Collision()->CheckPoint(Pos.x, Pos.y) && !DeadlyTile(Collision(), Pos))
			{
				vDistance[Next] = vDistance[Index] + 1;
				vParent[Next] = Index;
				vOrder.push_back(Next);
			}
		}
	}
}

void CHorror::FindSpots(std::vector<vec2> &vSpots, int MinDistance, int MaxDistance) const
{
	const int Width = Collision()->GetWidth();
	std::vector<int> vDistance, vParent, vOrder;
	Flood(GameClient()->m_LocalCharacterPos, MaxDistance, vDistance, vParent, vOrder);
	vSpots.clear();
	for(const int Index : vOrder)
	{
		const vec2 Pos = TileCenter(Index, Width);
		if(vDistance[Index] >= MinDistance && Collision()->CheckPoint(Pos.x, Pos.y + 32.0f))
			vSpots.push_back(Pos);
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

	if(m_Glitch > 0.0f)
	{
		// torn stripes and blocks which change 16 times a second
		unsigned Seed = (unsigned)(Client()->GlobalTime() * 16.0f) * 2654435761u + 1;
		const auto &&Random = [&Seed]() {
			Seed ^= Seed << 13;
			Seed ^= Seed >> 17;
			Seed ^= Seed << 5;
			return (Seed % 1000) / 1000.0f;
		};
		const ColorRGBA aColors[4] = {ColorRGBA(1.0f, 0.0f, 0.0f, 1.0f), ColorRGBA(0.0f, 0.9f, 0.9f, 1.0f), ColorRGBA(0.0f, 0.0f, 0.0f, 1.0f), ColorRGBA(0.8f, 0.8f, 0.8f, 1.0f)};
		const int Stripes = 3 + (int)(m_Glitch * 28.0f);
		for(int i = 0; i < Stripes; i++)
		{
			ColorRGBA Color = aColors[(int)(Random() * 3.99f)];
			Color.a = 0.15f + 0.45f * m_Glitch * Random();
			const bool Block = Random() < 0.2f;
			const float w = Block ? 10.0f + Random() * 50.0f : Width * (0.3f + Random() * 0.7f);
			const float x = Random() * (Width - w * 0.5f) - w * 0.25f;
			const float y = Random() * Height;
			const float h = Block ? 4.0f + Random() * 18.0f : 0.6f + Random() * 3.5f * m_Glitch;
			Graphics()->DrawRect(x, y, w, h, Color, IGraphics::CORNER_NONE, 0.0f);
		}
		if(Random() < 0.12f * m_Glitch)
			Graphics()->DrawRect(0.0f, 0.0f, Width, Height, ColorRGBA(0.0f, 0.0f, 0.0f, 0.45f * m_Glitch), IGraphics::CORNER_NONE, 0.0f);
	}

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

// a way for the figure to a random place near the own tee
bool CHorror::NewPath()
{
	std::vector<vec2> vSpots;
	FindSpots(vSpots, 1, 30);
	if(vSpots.empty())
		return false;
	const int Width = Collision()->GetWidth();
	std::vector<int> vDistance, vParent, vOrder;
	Flood(m_GhostCore.m_Pos, 90, vDistance, vParent, vOrder);
	for(int Try = 0; Try < 10; Try++)
	{
		const vec2 Target = vSpots[std::min((size_t)(random_float() * vSpots.size()), vSpots.size() - 1)];
		int Index = (int)(Target.y / 32.0f) * Width + (int)(Target.x / 32.0f);
		if(vDistance[Index] < 4)
			continue;
		m_vPath.clear();
		for(; Index >= 0; Index = vParent[Index])
			m_vPath.push_back(TileCenter(Index, Width));
		std::reverse(m_vPath.begin(), m_vPath.end());
		m_PathAt = 0;
		m_StuckTicks = 0;
		return true;
	}
	return false;
}

bool CHorror::SpawnGhost()
{
	const vec2 Tee = GameClient()->m_LocalCharacterPos;
	std::vector<vec2> vSpots;
	FindSpots(vSpots, 10, 35);
	// not right next to the tee behind a wall
	vSpots.erase(std::remove_if(vSpots.begin(), vSpots.end(), [&](vec2 Spot) { return distance(Spot, Tee) < 320.0f; }), vSpots.end());
	if(vSpots.empty())
		return false;
	m_GhostCore.Init(nullptr, Collision());
	m_GhostCore.Reset();
	m_GhostCore.m_Tuning = CTuningParams();
	m_GhostCore.m_Input = CNetObj_PlayerInput{};
	m_GhostCore.m_Input.m_TargetY = -1;
	m_GhostCore.m_Pos = vSpots[std::min((size_t)(random_float() * vSpots.size()), vSpots.size() - 1)];
	m_GhostPos = m_GhostLastPos = m_GhostCore.m_Pos;
	m_vPath.clear();
	m_PathAt = 0;
	m_TickTime = 0.0f;
	m_Stuck = m_StuckTicks = m_HookTicks = m_HookPause = m_PathWait = 0;
	return true;
}

// one tick: the figure presses left, right, jump and hook like a player
void CHorror::TickGhost()
{
	CCharacterCore &Core = m_GhostCore;
	m_GhostLastPos = Core.m_Pos;

	// how far on the way it is
	const size_t Last = m_vPath.size();
	for(size_t i = std::min(Last, m_PathAt + 9); i > m_PathAt + 1; i--)
	{
		if(distance(Core.m_Pos, m_vPath[i - 1]) < 48.0f)
		{
			m_PathAt = i - 1;
			m_StuckTicks = 0;
			break;
		}
	}
	if(m_PathWait > 0)
		m_PathWait--;
	if((m_PathAt + 1 >= Last || ++m_StuckTicks > 150) && m_PathWait == 0)
	{
		m_Stuck = m_StuckTicks > 150 ? m_Stuck + 1 : 0;
		if(m_Stuck > 3)
		{
			m_Ghost = SpawnGhost();
			return;
		}
		// not every tick if there is no way, searching takes time
		m_PathWait = 50;
		NewPath();
	}

	// the farthest point of the way which is visible from here
	vec2 Aim = m_vPath.empty() ? Core.m_Pos : m_vPath[std::min(m_PathAt + 1, m_vPath.size() - 1)];
	for(size_t i = m_PathAt + 2; i < std::min(m_vPath.size(), m_PathAt + 8); i++)
	{
		if(!Collision()->IntersectLine(Core.m_Pos, m_vPath[i], nullptr, nullptr))
			Aim = m_vPath[i];
	}
	const vec2 Way = Aim - Core.m_Pos;
	const bool Grounded = Collision()->IsOnGround(Core.m_Pos, CCharacterCore::PhysicalSize());
	Core.m_Input.m_Direction = Way.x > 10.0f ? 1 : (Way.x < -10.0f ? -1 : 0);
	const bool Wall = Core.m_Input.m_Direction != 0 && Collision()->CheckPoint(Core.m_Pos.x + Core.m_Input.m_Direction * 30.0f, Core.m_Pos.y);
	const bool Jump = (Grounded && (Way.y < -24.0f || Wall)) || (!Grounded && Core.m_Vel.y > 1.0f && (Way.y < -40.0f || Wall));
	// jump has to be released before the next one
	Core.m_Input.m_Jump = Jump && !Core.m_Input.m_Jump;

	if(Core.m_Input.m_Hook)
	{
		// let go when high enough, after a while or when it did not catch
		if(++m_HookTicks > 45 || Core.m_Pos.y < Aim.y - 16.0f || Core.m_HookState == HOOK_RETRACTED || (m_HookTicks > 10 && Core.m_HookState != HOOK_GRABBED))
		{
			Core.m_Input.m_Hook = 0;
			m_HookPause = 20;
		}
	}
	else if(m_HookPause > 0)
	{
		m_HookPause--;
	}
	else if(Way.y < -70.0f || (!Grounded && Way.y < 30.0f) || random_float() < 0.01f)
	{
		const vec2 Target(Way.x + Core.m_Input.m_Direction * 60.0f, std::min(Way.y, 0.0f) - 130.0f);
		if(Collision()->IntersectLine(Core.m_Pos, Core.m_Pos + normalize(Target) * 370.0f, nullptr, nullptr))
		{
			Core.m_Input.m_TargetX = (int)Target.x;
			Core.m_Input.m_TargetY = (int)Target.y;
			Core.m_Input.m_Hook = 1;
			m_HookTicks = 0;
		}
	}

	Core.Tick(true);
	Core.Move();
	Core.Quantize();

	// fallen into death or freeze: it comes back somewhere else
	if(DeadlyTile(Collision(), Core.m_Pos) || Core.m_Pos.x < 0.0f || Core.m_Pos.y < 0.0f || Core.m_Pos.x > Collision()->GetWidth() * 32.0f || Core.m_Pos.y > Collision()->GetHeight() * 32.0f)
		m_Ghost = SpawnGhost();
}

void CHorror::Ghost(float Now, float Delta)
{
	const CNetObj_Character *pCharacter = GameClient()->m_Snap.m_pLocalCharacter;
	m_Glitch = 0.0f;
	if(!pCharacter)
	{
		if(m_Ghost)
			Sound()->StopVoice(m_BreathVoice);
		m_Ghost = false;
		return;
	}
	const vec2 Tee = GameClient()->m_LocalCharacterPos;
	const bool Attacked = pCharacter->m_Weapon == WEAPON_HAMMER && m_LastAttackTick >= 0 && pCharacter->m_AttackTick != m_LastAttackTick;
	m_LastAttackTick = pCharacter->m_AttackTick;

	if(!m_Ghost)
	{
		if(Now < m_NextGhost)
			return;
		m_Ghost = SpawnGhost();
		if(!m_Ghost)
		{
			m_NextGhost = Now + 3.0f;
			return;
		}
		m_NextBreath = Now;
	}

	m_TickTime += Delta;
	for(int i = 0; i < 6 && m_TickTime >= 0.02f && m_Ghost; i++)
	{
		m_TickTime -= 0.02f;
		TickGhost();
	}
	if(!m_Ghost)
		return;
	m_GhostPos = mix(m_GhostLastPos, m_GhostCore.m_Pos, std::clamp(m_TickTime / 0.02f, 0.0f, 1.0f));

	if(Now >= m_NextBreath)
	{
		if(g_Config.m_SndEnable && m_BreathSample >= 0)
			m_BreathVoice = Sound()->PlayAt(CSounds::CHN_WORLD, m_BreathSample, 0, 1.0f, m_GhostPos);
		m_NextBreath = Now + 4.5f;
	}

	m_Glitch = std::clamp((380.0f - distance(Tee, m_GhostPos)) / 300.0f, 0.0f, 1.0f);

	// only a hit with the hammer makes it disappear
	const vec2 Mouse = GameClient()->m_Controls.m_aMousePos[g_Config.m_ClDummy];
	const vec2 Hit = Tee + (length(Mouse) > 0.1f ? normalize(Mouse) : vec2(1.0f, 0.0f)) * 21.0f;
	if(Attacked && distance(Hit, m_GhostPos) < 52.0f)
	{
		Sound()->StopVoice(m_BreathVoice);
		PlayScare();
		GameClient()->m_Shop.AddCoins(CShop::FIGURE_REWARD);
		m_Ghost = false;
		m_Glitch = 0.0f;
		m_NextGhost = Now + 4.0f + random_float() * 8.0f;
	}
}

// a black tee, half visible, with its hook
void CHorror::RenderGhost()
{
	const CCharacterCore &Core = m_GhostCore;
	if(Core.m_HookState == HOOK_FLYING || Core.m_HookState == HOOK_GRABBED)
	{
		const vec2 Side = length(Core.m_HookPos - m_GhostPos) > 0.1f ? normalize(Core.m_HookPos - m_GhostPos) : vec2(1.0f, 0.0f);
		const vec2 Offset(-Side.y * 3.0f, Side.x * 3.0f);
		const vec2 A = m_GhostPos + Offset, B = m_GhostPos - Offset, D = Core.m_HookPos + Offset, E = Core.m_HookPos - Offset;
		Graphics()->TextureClear();
		Graphics()->QuadsBegin();
		Graphics()->SetColor(0.0f, 0.0f, 0.0f, 0.55f);
		const IGraphics::CFreeformItem Chain(A.x, A.y, B.x, B.y, D.x, D.y, E.x, E.y);
		Graphics()->QuadsDrawFreeform(&Chain, 1);
		Graphics()->QuadsEnd();
	}

	const bool InAir = !Collision()->IsOnGround(Core.m_Pos, CCharacterCore::PhysicalSize());
	CAnimState State;
	State.Set(&g_pData->m_aAnimations[ANIM_BASE], 0.0f);
	if(InAir)
		State.Add(&g_pData->m_aAnimations[ANIM_INAIR], 0.0f, 1.0f);
	else if(std::abs(Core.m_Vel.x) < 1.0f)
		State.Add(&g_pData->m_aAnimations[ANIM_IDLE], 0.0f, 1.0f);
	else
		State.Add(&g_pData->m_aAnimations[ANIM_WALK], std::fmod(std::abs(m_GhostPos.x), 100.0f) / 100.0f, 1.0f);

	CTeeRenderInfo Info;
	Info.Apply(GameClient()->m_Skins.Find("default"));
	Info.m_CustomColoredSkin = true;
	Info.m_ColorBody = ColorRGBA(0.0f, 0.0f, 0.0f, 1.0f);
	Info.m_ColorFeet = ColorRGBA(0.0f, 0.0f, 0.0f, 1.0f);
	Info.m_Size = 64.0f;
	const float Facing = Core.m_Vel.x != 0.0f ? Core.m_Vel.x : GameClient()->m_LocalCharacterPos.x - m_GhostPos.x;
	RenderTools()->RenderTee(&State, &Info, EMOTE_ANGRY, vec2(Facing > 0.0f ? 1.0f : -1.0f, 0.0f), m_GhostPos, 0.6f);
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
		m_NextGhost = Now + 5.0f + random_float() * 5.0f;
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

	if(m_Ghost)
		RenderGhost();
	Graphics()->MapScreen(Previous);
}
