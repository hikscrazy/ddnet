#include "horror.h"

#include <base/math.h>

#include <engine/client.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>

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
			GameClient()->m_Sounds.PlayAt(CSounds::CHN_WORLD, SOUND_PLAYER_JUMP, 0.55f, Pos);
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
	if(!g_Config.m_ClHorror || Client()->State() != IClient::STATE_ONLINE)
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
		m_WindVoice = Sound()->Play(CSounds::CHN_GLOBAL, m_WindSample, ISound::FLAG_LOOP, 0.6f);
		m_WindPlaying = true;
	}

	if(Now >= m_NextScream)
	{
		const int Scream = random_float() < 0.5f ? 0 : 1;
		if(g_Config.m_SndEnable && m_aScreamSample[Scream] >= 0)
			Sound()->Play(CSounds::CHN_GLOBAL, m_aScreamSample[Scream], 0, 0.25f + random_float() * 0.35f);
		m_NextScream = Now + 20.0f + random_float() * 35.0f;
	}

	Steps();
	Ghost(Now, Delta);
	if(!m_Ghost)
		return;

	const CScreenRect Previous = Graphics()->GetScreen();
	const vec2 Center = GameClient()->m_Camera.m_Center;
	Graphics()->MapScreen(Graphics()->MapScreenToWorld(Center.x, Center.y, 100.0f, 100.0f, 100.0f, 0, 0, Graphics()->ScreenAspect(), GameClient()->m_Camera.m_Zoom));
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
