/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include "menus.h"

#include <engine/shared/config.h>
#include <engine/sound.h>

#include <game/client/gameclient.h>
#include <game/client/lineinput.h>
#include <game/localization.h>

void CMenus::RenderSettingsSound(CUIRect MainView)
{
	CUIRect Button;

	static bool s_DevPage = false;
	static bool s_Unlocked = false;
	static CLineInputBuffered<32> s_PasswordInput;
	static float s_LastRender = 0.0f;
	// closed and locked again after leaving this page
	if(Client()->GlobalTime() - s_LastRender > 0.5f)
	{
		s_DevPage = s_Unlocked = false;
		s_PasswordInput.Clear();
	}
	s_LastRender = Client()->GlobalTime();
	static CButtonContainer s_DevPageButton, s_BackButton, s_LoginButton, s_DeveloperButton;
	const CUIRect Page = MainView;
	const auto &&DevPageButton = [&]() {
		// small, in the bottom right corner
		CUIRect Corner = Page;
		Corner.HSplitBottom(14.0f, nullptr, &Corner);
		Corner.VSplitRight(120.0f, nullptr, &Corner);
		Button = Corner;
		if(DoButton_Menu(&s_DevPageButton, "ДЛЯ РАЗРАБОТЧИКОВ", 0, &Button))
			s_DevPage = true;
	};
	if(s_DevPage)
	{
		MainView.HSplitTop(24.0f, &Button, &MainView);
		if(DoButton_Menu(&s_BackButton, "Назад", 0, &Button))
		{
			s_DevPage = s_Unlocked = false;
			s_PasswordInput.Clear();
		}
		MainView.HSplitTop(16.0f, nullptr, &MainView);

		if(!s_Unlocked)
		{
			static bool s_Wrong = false;
			s_PasswordInput.SetHidden(true);
			s_PasswordInput.SetEmptyText("Пароль");
			MainView.HSplitTop(24.0f, &Button, &MainView);
			Ui()->DoClearableEditBox(&s_PasswordInput, &Button, 14.0f);
			MainView.HSplitTop(8.0f, nullptr, &MainView);
			MainView.HSplitTop(24.0f, &Button, &MainView);
			if(DoButton_Menu(&s_LoginButton, "Войти", 0, &Button))
			{
				s_Wrong = !CGameClient::DevPasswordOk(s_PasswordInput.GetString());
				if(!s_Wrong)
				{
					// kept so that the label stays after a restart
					str_copy(g_Config.m_ClDevPassword, s_PasswordInput.GetString());
					s_Unlocked = true;
					s_PasswordInput.Clear();
				}
			}
			if(s_Wrong)
			{
				MainView.HSplitTop(24.0f, &Button, &MainView);
				Ui()->DoLabel(&Button, "Неверный пароль", 14.0f, TEXTALIGN_MC);
			}
		}
		else
		{
			MainView.HSplitTop(18.0f, &Button, &MainView);
			Button.VSplitLeft(130.0f, &Button, nullptr);
			if(DoButton_Menu(&s_DeveloperButton, g_Config.m_ClDeveloper ? "РАЗРАБОТЧИК: вкл" : "РАЗРАБОТЧИК: выкл", g_Config.m_ClDeveloper, &Button))
			{
				g_Config.m_ClDeveloper ^= 1;
				// tell the others right away
				if(Client()->State() == IClient::STATE_ONLINE)
				{
					GameClient()->SendInfo(false);
					if(Client()->DummyConnected())
						GameClient()->SendDummyInfo(false);
				}
			}
		}
		return;
	}

	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_SndEnable, Localize("Use sounds"), g_Config.m_SndEnable, &Button))
	{
		g_Config.m_SndEnable ^= 1;
		UpdateMusicState();
	}

	m_NeedRestartSound = g_Config.m_SndEnable && !Sound()->IsSoundEnabled();

	if(!g_Config.m_SndEnable)
	{
		DevPageButton();
		return;
	}

	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_SndMusic, Localize("Play background music"), g_Config.m_SndMusic, &Button))
	{
		g_Config.m_SndMusic ^= 1;
		UpdateMusicState();
	}

	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_SndNonactiveMute, Localize("Mute when not active"), g_Config.m_SndNonactiveMute, &Button))
		g_Config.m_SndNonactiveMute ^= 1;

	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_SndGame, Localize("Enable game sounds"), g_Config.m_SndGame, &Button))
		g_Config.m_SndGame ^= 1;

	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_SndGun, Localize("Enable gun sound"), g_Config.m_SndGun, &Button))
		g_Config.m_SndGun ^= 1;

	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_SndLongPain, Localize("Enable long pain sound (used when shooting in freeze)"), g_Config.m_SndLongPain, &Button))
		g_Config.m_SndLongPain ^= 1;

	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_SndServerMessage, Localize("Enable server message sound"), g_Config.m_SndServerMessage, &Button))
		g_Config.m_SndServerMessage ^= 1;

	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_SndChat, Localize("Enable regular chat sound"), g_Config.m_SndChat, &Button))
		g_Config.m_SndChat ^= 1;

	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_SndTeamChat, Localize("Enable team chat sound"), g_Config.m_SndTeamChat, &Button))
		g_Config.m_SndTeamChat ^= 1;

	MainView.HSplitTop(20.0f, &Button, &MainView);
	if(DoButton_CheckBox(&g_Config.m_SndHighlight, Localize("Enable highlighted chat sound"), g_Config.m_SndHighlight, &Button))
		g_Config.m_SndHighlight ^= 1;

	// volume slider
	{
		MainView.HSplitTop(5.0f, nullptr, &MainView);
		MainView.HSplitTop(20.0f, &Button, &MainView);
		Ui()->DoScrollbarOption(&g_Config.m_SndVolume, &g_Config.m_SndVolume, &Button, Localize("Sound volume"), 0, 100, &CUi::ms_LogarithmicScrollbarScale, 0u, "%");
	}

	// volume slider game sounds
	{
		MainView.HSplitTop(5.0f, nullptr, &MainView);
		MainView.HSplitTop(20.0f, &Button, &MainView);
		Ui()->DoScrollbarOption(&g_Config.m_SndGameVolume, &g_Config.m_SndGameVolume, &Button, Localize("Game sound volume"), 0, 100, &CUi::ms_LogarithmicScrollbarScale, 0u, "%");
	}

	// volume slider gui sounds
	{
		MainView.HSplitTop(5.0f, nullptr, &MainView);
		MainView.HSplitTop(20.0f, &Button, &MainView);
		Ui()->DoScrollbarOption(&g_Config.m_SndChatVolume, &g_Config.m_SndChatVolume, &Button, Localize("Chat sound volume"), 0, 100, &CUi::ms_LogarithmicScrollbarScale, 0u, "%");
	}

	// volume slider map sounds
	{
		MainView.HSplitTop(5.0f, nullptr, &MainView);
		MainView.HSplitTop(20.0f, &Button, &MainView);
		Ui()->DoScrollbarOption(&g_Config.m_SndMapVolume, &g_Config.m_SndMapVolume, &Button, Localize("Map sound volume"), 0, 100, &CUi::ms_LogarithmicScrollbarScale, 0u, "%");
	}

	// volume slider background music
	{
		MainView.HSplitTop(5.0f, nullptr, &MainView);
		MainView.HSplitTop(20.0f, &Button, &MainView);
		Ui()->DoScrollbarOption(&g_Config.m_SndBackgroundMusicVolume, &g_Config.m_SndBackgroundMusicVolume, &Button, Localize("Background music volume"), 0, 100, &CUi::ms_LogarithmicScrollbarScale, 0u, "%");
	}
	DevPageButton();
}
