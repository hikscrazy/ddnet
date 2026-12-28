#include "horror.h"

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

void CHorror::PlayUi(int Sample, float Volume)
{
	if(g_Config.m_SndEnable && Sample >= 0)
		Sound()->Play(CSounds::CHN_GLOBAL, Sample, 0, Volume);
}

void CHorror::PlayScare()
{
	PlayUi(m_ScareSample, 0.8f);
}

void CHorror::PlayStep(vec2 Position, float Volume)
{
	const int Sample = m_aStepSample[std::min((int)(random_float() * 4.0f), 3)];
	if(g_Config.m_SndEnable && Sample >= 0)
		Sound()->PlayAt(CSounds::CHN_WORLD, Sample, 0, Volume, Position);
}

void CHorror::RenderTint(float Width, float Height)
{
	if(g_Config.m_ClHorror)
		Graphics()->DrawRect(0.0f, 0.0f, Width, Height, ColorRGBA(0.45f, 0.0f, 0.0f, 0.13f), IGraphics::CORNER_NONE, 0.0f);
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
	g_Config.m_ClHorrorSeed = 1 + (int)(random_float() * 999998.0f);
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
			PlayStep(Pos, 0.7f);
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

	if(!m_Ghost)
	{
		if(Now < m_NextGhost)
			return;
		// it comes from the side the tee does not look at
		m_Ghost = true;
		m_GhostSide = Aim.x >= 0.0f ? -1.0f : 1.0f;
		m_GhostPos = Tee + vec2(m_GhostSide * 230.0f, -8.0f);
		m_GhostSince = m_NextBreath = Now;
	}

	const vec2 Target = Tee + vec2(m_GhostSide * 90.0f, -8.0f);
	m_GhostPos += (Target - m_GhostPos) * std::min(Delta * 2.5f, 1.0f);
	if(Now >= m_NextBreath)
	{
		if(g_Config.m_SndEnable && m_BreathSample >= 0)
			m_BreathVoice = Sound()->PlayAt(CSounds::CHN_WORLD, m_BreathSample, 0, 1.0f, m_GhostPos);
		m_NextBreath = Now + 4.5f;
	}

	const bool Looked = Now - m_GhostSince > 1.0f && length(Aim) > 1.0f && dot(normalize(Aim), normalize(m_GhostPos - Tee)) > 0.85f;
	if(Looked || Now - m_GhostSince > 30.0f)
	{
		Sound()->StopVoice(m_BreathVoice);
		if(Looked && g_Config.m_SndEnable && m_ScareSample >= 0)
			Sound()->Play(CSounds::CHN_GLOBAL, m_ScareSample, 0, 1.0f);
		m_Ghost = false;
		m_NextGhost = Now + 25.0f + random_float() * 40.0f;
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
	RenderTools()->RenderTee(CAnimState::GetIdle(), &Info, EMOTE_ANGRY, vec2(-m_GhostSide, 0.0f), m_GhostPos, 0.5f);
	Graphics()->MapScreen(Previous);
}
