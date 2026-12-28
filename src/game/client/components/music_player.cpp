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

void CMusicPlayer::OnRender()
{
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
