#include "music_player.h"

#include <base/color.h>
#include <base/detect.h>
#include <base/io.h>
#include <base/math.h>
#include <base/str.h>

#include <engine/client.h>
#include <engine/font_icons.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/shared/linereader.h>
#include <engine/storage.h>
#include <engine/textrender.h>

#include <game/client/gameclient.h>

#if defined(CONF_PLATFORM_ANDROID)
#include <android/android_main.h>
#endif

#include <algorithm>
#include <cmath>

static constexpr const char *ORDER_FILE = "hikclient_playlist.txt";
static constexpr float BAR_TOP = 22.0f;
static constexpr float BAR_HEIGHT = 18.0f;
static constexpr float BUTTON_WIDTH = 22.0f;

void CMusicPlayer::OnInit()
{
	Refresh();
}

bool CMusicPlayer::HasAccess() const
{
#if defined(CONF_PLATFORM_ANDROID)
	return AndroidMusicHasAccess();
#else
	return false;
#endif
}

void CMusicPlayer::RequestAccess()
{
#if defined(CONF_PLATFORM_ANDROID)
	AndroidMusicRequestAccess();
#endif
}

void CMusicPlayer::LoadOrder(std::vector<std::string> &vOrder)
{
	CLineReader Reader;
	if(!Reader.OpenFile(Storage()->OpenFile(ORDER_FILE, IOFLAG_READ, IStorage::TYPE_SAVE)))
		return;
	while(const char *pLine = Reader.Get())
		vOrder.emplace_back(pLine);
}

void CMusicPlayer::SaveOrder()
{
	IOHANDLE File = Storage()->OpenFile(ORDER_FILE, IOFLAG_WRITE, IStorage::TYPE_SAVE);
	if(!File)
		return;
	for(const std::string &Track : m_vTracks)
	{
		io_write(File, Track.c_str(), Track.size());
		io_write_newline(File);
	}
	io_close(File);
}

void CMusicPlayer::Refresh()
{
	std::vector<std::string> vFiles;
#if defined(CONF_PLATFORM_ANDROID)
	vFiles = AndroidMusicList();
#endif
	const std::string Playing = m_Current >= 0 ? m_vTracks[m_Current] : "";
	// keep the saved order, new files come at the end
	std::vector<std::string> vOrder;
	LoadOrder(vOrder);
	m_vTracks.clear();
	for(const std::string &Track : vOrder)
	{
		const auto It = std::find(vFiles.begin(), vFiles.end(), Track);
		if(It != vFiles.end())
		{
			m_vTracks.push_back(Track);
			vFiles.erase(It);
		}
	}
	m_vTracks.insert(m_vTracks.end(), vFiles.begin(), vFiles.end());
	const auto It = std::find(m_vTracks.begin(), m_vTracks.end(), Playing);
	m_Current = It == m_vTracks.end() ? -1 : (int)(It - m_vTracks.begin());
}

void CMusicPlayer::Play(int Index)
{
	if(Index < 0 || Index >= (int)m_vTracks.size())
		return;
	m_Current = Index;
	m_Paused = false;
#if defined(CONF_PLATFORM_ANDROID)
	AndroidMusicPlay(m_vTracks[Index].c_str());
#endif
}

void CMusicPlayer::TogglePause()
{
	if(m_Current < 0)
	{
		Play(0);
		return;
	}
	m_Paused = !m_Paused;
#if defined(CONF_PLATFORM_ANDROID)
	AndroidMusicPause(m_Paused);
#endif
}

void CMusicPlayer::Stop()
{
	m_Current = -1;
	m_Paused = false;
#if defined(CONF_PLATFORM_ANDROID)
	AndroidMusicStop();
#endif
}

void CMusicPlayer::Skip(int Direction)
{
	const int Num = m_vTracks.size();
	if(Num > 0)
		Play(m_Current < 0 ? 0 : (m_Current + Direction + Num) % Num);
}

void CMusicPlayer::Shuffle()
{
	const std::string Playing = m_Current >= 0 ? m_vTracks[m_Current] : "";
	for(int i = (int)m_vTracks.size() - 1; i > 0; i--)
		std::swap(m_vTracks[i], m_vTracks[std::min((int)(random_float() * (i + 1)), i)]);
	const auto It = std::find(m_vTracks.begin(), m_vTracks.end(), Playing);
	m_Current = It == m_vTracks.end() ? -1 : (int)(It - m_vTracks.begin());
	SaveOrder();
}

void CMusicPlayer::Move(int Index, int Direction)
{
	const int Other = Index + Direction;
	if(Index < 0 || Other < 0 || Index >= (int)m_vTracks.size() || Other >= (int)m_vTracks.size())
		return;
	std::swap(m_vTracks[Index], m_vTracks[Other]);
	if(m_Current == Index)
		m_Current = Other;
	else if(m_Current == Other)
		m_Current = Index;
	SaveOrder();
}

void CMusicPlayer::OnUpdate()
{
#if defined(CONF_PLATFORM_ANDROID)
	if(m_Volume != g_Config.m_ClMusicVolume)
	{
		m_Volume = g_Config.m_ClMusicVolume;
		AndroidMusicVolume(m_Volume);
	}
	// the next track in the list starts when one ends
	if(m_Current >= 0 && !m_Paused && AndroidMusicFinished())
		Skip(1);
#endif
}

bool CMusicPlayer::Visible() const
{
	return g_Config.m_ClMusicPlayer && !g_Config.m_ClHorror && !m_vTracks.empty() &&
	       (Client()->State() == IClient::STATE_ONLINE || Client()->State() == IClient::STATE_DEMOPLAYBACK) &&
	       !GameClient()->m_Menus.IsActive();
}

// in a screen which is 300 units high: previous, play, next, name of the track, stop
void CMusicPlayer::Layout(float &Left, float &Width) const
{
	Width = 4.0f * BUTTON_WIDTH + 110.0f;
	Left = (300.0f * Graphics()->ScreenAspect() - Width) / 2.0f;
}

void CMusicPlayer::Press(int Button)
{
	if(Button == 0)
		Skip(-1);
	else if(Button == 1)
		TogglePause();
	else if(Button == 2)
		Skip(1);
	else if(Button == 3)
		Stop();
}

bool CMusicPlayer::OnTouchState(std::vector<IInput::CTouchFingerState> &vTouchFingerStates)
{
	const auto &&Contains = [](const std::vector<IInput::CTouchFinger> &vFingers, const IInput::CTouchFinger &Finger) {
		return std::find(vFingers.begin(), vFingers.end(), Finger) != vFingers.end();
	};
	const bool Active = Visible() && !GameClient()->m_Chat.IsActive();
	std::vector<IInput::CTouchFinger> vHeld, vSeen;
	float Left, Width;
	Layout(Left, Width);
	for(auto It = vTouchFingerStates.begin(); It != vTouchFingerStates.end();)
	{
		const IInput::CTouchFinger Finger = It->m_Finger;
		vSeen.push_back(Finger);
		const float x = It->m_Position.x * 300.0f * Graphics()->ScreenAspect() - Left;
		const float y = It->m_Position.y * 300.0f;
		const bool WasHeld = Contains(m_vHeldFingers, Finger);
		const bool Inside = x >= 0.0f && x < Width && y >= BAR_TOP - 3.0f && y < BAR_TOP + BAR_HEIGHT + 3.0f;
		// only fingers which start on the player belong to it
		const bool Tap = !WasHeld && Inside && !Contains(m_vSeenFingers, Finger);
		if(!Active || (!WasHeld && !Tap))
		{
			++It;
			continue;
		}
		if(Tap)
		{
			if(x < 3.0f * BUTTON_WIDTH)
				Press((int)(x / BUTTON_WIDTH));
			else if(x >= Width - BUTTON_WIDTH)
				Press(3);
		}
		vHeld.push_back(Finger);
		It = vTouchFingerStates.erase(It);
	}
	m_vHeldFingers = vHeld;
	m_vSeenFingers = vSeen;
	return !vHeld.empty();
}

// in the scary mode the player shows up on a server, cracks into two halves after 2 seconds and falls apart
void CMusicPlayer::RenderBreaking()
{
	if(Client()->State() != IClient::STATE_ONLINE || !g_Config.m_ClHorror)
	{
		m_JoinTime = -1.0f;
		return;
	}
	if(GameClient()->m_Menus.IsActive() || GameClient()->m_Horror.Blackout())
		return;
	const float Now = Client()->GlobalTime();
	if(m_JoinTime < 0.0f)
	{
		m_JoinTime = Now;
		m_Cracked = false;
	}
	const float Age = Now - m_JoinTime;
	if(Age > 3.8f)
		return;
	const float Fall = std::max(Age - 2.0f, 0.0f);
	if(Fall > 0.0f && !m_Cracked)
	{
		m_Cracked = true;
		GameClient()->m_Horror.PlayCrack(1.0f);
	}

	float Left, Width;
	Layout(Left, Width);
	Graphics()->MapScreenToSize(300.0f * Graphics()->ScreenAspect(), 300.0f);
	const float Alpha = std::clamp(1.0f - (Fall - 0.9f) / 0.9f, 0.0f, 1.0f);
	const float Middle = Width / 2.0f;
	// a point of a half which is falling and turning around its middle
	const auto &&Moved = [&](int Side, float x, float y) {
		const vec2 Center(Side * Width / 4.0f, 0.0f);
		const vec2 Point = vec2(x - Middle, y - BAR_HEIGHT / 2.0f) - Center;
		const float Angle = Side * Fall * Fall * 0.9f;
		const vec2 Turned(Point.x * std::cos(Angle) - Point.y * std::sin(Angle), Point.x * std::sin(Angle) + Point.y * std::cos(Angle));
		return vec2(Left + Middle, BAR_TOP + BAR_HEIGHT / 2.0f) + Center + Turned + vec2(Side * Fall * 25.0f, Fall * Fall * 90.0f);
	};

	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	for(int Side = -1; Side <= 1; Side += 2)
	{
		const float Outer = Side < 0 ? 0.0f : Width;
		const vec2 A = Moved(Side, Outer, 0.0f), B = Moved(Side, Middle + 6.0f, 0.0f);
		const vec2 D = Moved(Side, Outer, BAR_HEIGHT), E = Moved(Side, Middle - 6.0f, BAR_HEIGHT);
		Graphics()->SetColor(0.12f, 0.12f, 0.12f, 0.85f * Alpha);
		const IGraphics::CFreeformItem Half(A.x, A.y, B.x, B.y, D.x, D.y, E.x, E.y);
		Graphics()->QuadsDrawFreeform(&Half, 1);
		// the crack appears shortly before it breaks
		if(Age > 1.5f)
		{
			const vec2 F = Moved(Side, Middle + 6.0f + Side * 1.2f, 0.0f), H = Moved(Side, Middle - 6.0f + Side * 1.2f, BAR_HEIGHT);
			Graphics()->SetColor(0.6f, 0.0f, 0.0f, Alpha);
			const IGraphics::CFreeformItem Crack(B.x, B.y, F.x, F.y, E.x, E.y, H.x, H.y);
			Graphics()->QuadsDrawFreeform(&Crack, 1);
		}
	}
	Graphics()->QuadsEnd();

	const char *apIcons[4] = {FontIcon::BACKWARD_STEP, FontIcon::PLAY, FontIcon::FORWARD_STEP, FontIcon::XMARK};
	TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, Alpha);
	for(int i = 0; i < 4; i++)
	{
		const float x = i < 3 ? i * BUTTON_WIDTH + BUTTON_WIDTH / 2.0f : Width - BUTTON_WIDTH / 2.0f;
		const vec2 Pos = Moved(i < 3 ? -1 : 1, x, BAR_HEIGHT / 2.0f);
		TextRender()->Text(Pos.x - 4.0f, Pos.y - 5.5f, 9.0f, apIcons[i]);
	}
	TextRender()->TextColor(TextRender()->DefaultTextColor());
	TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
}

void CMusicPlayer::OnRender()
{
	RenderBreaking();
	if(!Visible())
		return;
	float Left, Width;
	Layout(Left, Width);
	Graphics()->MapScreenToSize(300.0f * Graphics()->ScreenAspect(), 300.0f);
	Graphics()->DrawRect(Left, BAR_TOP, Width, BAR_HEIGHT, ColorRGBA(0.0f, 0.0f, 0.0f, 0.5f), IGraphics::CORNER_ALL, BAR_HEIGHT / 2.0f);

	const char *apIcons[4] = {FontIcon::BACKWARD_STEP, m_Current >= 0 && !m_Paused ? FontIcon::PAUSE : FontIcon::PLAY, FontIcon::FORWARD_STEP, FontIcon::XMARK};
	TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
	for(int i = 0; i < 4; i++)
	{
		const float x = i < 3 ? Left + i * BUTTON_WIDTH : Left + Width - BUTTON_WIDTH;
		TextRender()->Text(x + (BUTTON_WIDTH - TextRender()->TextWidth(9.0f, apIcons[i])) / 2.0f, BAR_TOP + 3.5f, 9.0f, apIcons[i]);
	}
	TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);

	CTextCursor Cursor;
	Cursor.SetPosition(vec2(Left + 3.0f * BUTTON_WIDTH + 4.0f, BAR_TOP + 4.0f));
	Cursor.m_FontSize = 8.0f;
	Cursor.m_LineWidth = Width - 4.0f * BUTTON_WIDTH - 8.0f;
	Cursor.m_Flags |= TEXTFLAG_ELLIPSIS_AT_END | TEXTFLAG_STOP_AT_END;
	TextRender()->TextEx(&Cursor, m_Current >= 0 ? m_vTracks[m_Current].c_str() : "Музыка");
}
