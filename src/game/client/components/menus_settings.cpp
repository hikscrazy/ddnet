/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include "menus.h"

#include <base/dbg.h>
#include <base/math.h>
#include <base/str.h>

#include <array>
#include <deque>

#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <game/client/components/menu_background.h>
#include <game/client/gameclient.h>
#include <game/client/ui_scrollregion.h>
#include <game/client/ui.h>
#include <game/localization.h>

void CMenus::SetNeedSendInfo()
{
	if(m_Dummy)
		m_NeedSendDummyinfo = true;
	else
		m_NeedSendinfo = true;
}

void CMenus::PopupConfirmColonization()
{
	g_Config.m_ClColonization = 1;
}

static int s_ClientPage = 0;
static int s_ClientWeatherPage = 0;

void CMenus::RenderSettingsClientMenu(CUIRect MainView)
{
	int &s_Page = s_ClientPage;
	static CButtonContainer s_aPageButtons[7];
	const char *apPages[7] = {"Визуалы", "Настройки", "Оптимизация", "Рофлы", "Прочее", "Автоответы", "Музыка"};

	CUIRect Bar, Button, Option;
	MainView.HSplitTop(28.0f, &Bar, &MainView);
	const float Width = Bar.w / 7.0f;
	// a setting which does not work in the scary mode: screams, turns red and is gone
	CHorror &Horror = GameClient()->m_Horror;
	const auto &&Cursed = [&](CButtonContainer *pButton, int Index, const char *pName, const CUIRect &Rect) {
		const float Now = Client()->GlobalTime();
		float &Since = Horror.m_aCursedSince[Index];
		if(Since > 0.0f && Now - Since > 0.9f)
			return;
		const bool Pressed = DoButton_Menu(pButton, pName, 0, &Rect);
		if(Pressed && Since <= 0.0f && !Horror.Blackout())
		{
			Since = Now;
			Horror.PlayScare();
		}
		if(Since > 0.0f)
			Rect.Draw(ColorRGBA(0.9f, 0.0f, 0.0f, 0.75f), IGraphics::CORNER_ALL, 5.0f);
	};

	if(g_Config.m_ClHorror)
		s_Page = 4;
	for(int i = 0; i < 7; i++)
	{
		Bar.VSplitLeft(Width, &Button, &Bar);
		Button.VMargin(3.0f, &Button);
		if(g_Config.m_ClHorror && i != 4)
			Cursed(&s_aPageButtons[i], i, apPages[i], Button);
		else if(DoButton_Menu(&s_aPageButtons[i], apPages[i], s_Page == i, &Button))
			s_Page = i;
	}
	MainView.HSplitTop(20.0f, nullptr, &MainView);

	const auto &&NextRow = [&]() {
		MainView.HSplitTop(24.0f, &Option, &MainView);
		MainView.HSplitTop(8.0f, nullptr, &MainView);
	};

	if(s_Page == 0)
	{
		NextRow();
		Ui()->DoScrollbarOption(&g_Config.m_ClSightShadow, &g_Config.m_ClSightShadow, &Option, "Тени за блоками", 0, 100);

		// weather
		const auto &&Row = [&]() {
			MainView.HSplitTop(22.0f, &Option, &MainView);
			MainView.HSplitTop(5.0f, nullptr, &MainView);
		};
		const auto &&Slider = [&](int *pValue, const char *pName, int Min, int Max) {
			Row();
			Ui()->DoScrollbarOption(pValue, pValue, &Option, pName, Min, Max);
		};
		const auto &&CheckBox = [&](int *pValue, const char *pName) {
			Row();
			if(DoButton_CheckBox(pValue, pName, *pValue, &Option))
				*pValue ^= 1;
		};

		int &s_Weather = s_ClientWeatherPage;
		static CButtonContainer s_aWeatherButtons[5];
		const char *apWeather[5] = {"Дождь", "Снег", "Солнце", "Молния", "Туман"};
		const auto &&Choice = [&](CButtonContainer *pButtons, const char **ppNames, int *pValue, int Num = 4) {
			Row();
			int Chosen = -1;
			CUIRect Rest = Option;
			for(int i = 0; i < Num; i++)
			{
				Rest.VSplitLeft(Option.w / Num, &Button, &Rest);
				Button.VMargin(3.0f, &Button);
				if(DoButton_Menu(&pButtons[i], ppNames[i], *pValue == i, &Button))
					Chosen = *pValue = i;
			}
			return Chosen;
		};
		Choice(s_aWeatherButtons, apWeather, &s_Weather, 5);
		MainView.HSplitTop(8.0f, nullptr, &MainView);

		if(s_Weather == 0)
		{
			static CButtonContainer s_aRainButtons[4];
			const char *apModes[4] = {"Без дождя", "Тихий", "Обычный", "Ливень"};
			if(Choice(s_aRainButtons, apModes, &g_Config.m_ClRainMode) >= 0)
				g_Config.m_ClRainAuto = 0;
			CheckBox(&g_Config.m_ClRainAuto, "Дождь сам включается и выключается");
			Slider(&g_Config.m_ClRainAngle, "Наклон дождя и снега", -45, 45);
			Slider(&g_Config.m_ClRainVolume, "Громкость дождя", 0, 100);
			CheckBox(&g_Config.m_ClPuddles, "Лужи");
			CheckBox(&g_Config.m_ClRainLightning, "Случайные молнии во время дождя");
		}
		else if(s_Weather == 1)
		{
			static CButtonContainer s_aSnowButtons[4];
			const char *apModes[4] = {"Без снега", "Тихий", "Обычный", "Метель"};
			Choice(s_aSnowButtons, apModes, &g_Config.m_ClSnowMode);
			Slider(&g_Config.m_ClRainAngle, "Наклон дождя и снега", -45, 45);
		}
		else if(s_Weather == 2)
		{
			Slider(&g_Config.m_ClSunBrightness, "Яркость солнца (0 = выкл)", 0, 100);
			Slider(&g_Config.m_ClSunAngle, "Направление лучей", -60, 60);
			Slider(&g_Config.m_ClSunRays, "Количество лучей", 1, 10);
			Slider(&g_Config.m_ClSunHue, "Цвет", 0, 360);
			Slider(&g_Config.m_ClSunReflect, "Отсветы", 0, 100);
		}
		else if(s_Weather == 4)
		{
			Slider(&g_Config.m_ClFogOpacity, "Густота тумана (0 = выкл)", 0, 100);
			Slider(&g_Config.m_ClFogDistance, "Дальность видимости", 0, 30);
			Slider(&g_Config.m_ClFogSoftness, "Плавность края", 1, 30);
			CheckBox(&g_Config.m_ClFogRainOnly, "Только во время дождя");
		}
		else
		{
			Slider(&g_Config.m_ClLightningStrength, "Сила молнии", 1, 10);
			Slider(&g_Config.m_ClLightningHue, "Цвет молнии", 0, 360);
			Slider(&g_Config.m_ClLightningBrightness, "Яркость", 0, 100);
			Slider(&g_Config.m_ClLightningFlash, "Вспышка", 0, 100);
		}
	}
	else if(s_Page == 1)
	{
		NextRow();
		Ui()->DoScrollbarOption(&g_Config.m_ClStretchAmount, &g_Config.m_ClStretchAmount, &Option, "Растяг", 0, 100, &CUi::ms_LinearScrollbarScale, CUi::SCROLLBAR_OPTION_DELAYUPDATE);

		// presets
		NextRow();
		static CButtonContainer s_aPresetButtons[3];
		const char *apPresets[3] = {"Выкл", "4:3", "5:4"};
		const float aAspects[3] = {0.0f, 4.0f / 3.0f, 5.0f / 4.0f};
		const float NativeAspect = (float)Graphics()->ScreenWidth() / (float)Graphics()->ScreenHeight();
		CUIRect Presets = Option;
		for(int i = 0; i < 3; i++)
		{
			Presets.VSplitLeft(Option.w / 3.0f, &Button, &Presets);
			Button.VMargin(3.0f, &Button);
			if(DoButton_Menu(&s_aPresetButtons[i], apPresets[i], 0, &Button))
			{
				int Amount = 0;
				if(i > 0 && NativeAspect > aAspects[i])
					Amount = round_to_int((NativeAspect - aAspects[i]) / (NativeAspect - 1.0f) * 100.0f);
				g_Config.m_ClStretchAmount = Amount;
			}
		}

	}
	else if(s_Page == 2)
	{
		NextRow();
		if(DoButton_CheckBox(&g_Config.m_ClNoParticles, "Убрать частицы", g_Config.m_ClNoParticles, &Option))
			g_Config.m_ClNoParticles ^= 1;
	}
	else if(s_Page == 3)
	{
		NextRow();
		static CButtonContainer s_ColonizationButton;
		if(DoButton_Menu(&s_ColonizationButton, g_Config.m_ClColonization ? "Выключить колонизацию" : "КОЛОНИЗАЦИЯ", 0, &Option))
		{
			if(g_Config.m_ClColonization)
				g_Config.m_ClColonization = 0;
			else
				PopupConfirm("Предупреждение", "ВЫ УВЕРЕНЫ?", "КОЛОНИЗАЦИЯ", "отмена", &CMenus::PopupConfirmColonization);
		}
	}
	else if(s_Page == 5)
	{
		NextRow();
		if(DoButton_CheckBox(&g_Config.m_ClAutoReply, "Отвечать, когда меня отметили", g_Config.m_ClAutoReply, &Option))
			g_Config.m_ClAutoReply ^= 1;

		static CLineInputBuffered<64> s_WordInput;
		static CLineInputBuffered<160> s_AnswerInput;
		static CButtonContainer s_AddButton;
		s_WordInput.SetEmptyText("Вопрос (слово)");
		s_AnswerInput.SetEmptyText("Ответ");
		NextRow();
		CUIRect Word, Answer;
		Option.VSplitRight(100.0f, &Option, &Button);
		Option.VSplitRight(8.0f, &Option, nullptr);
		Option.VSplitLeft(Option.w * 0.35f, &Word, &Answer);
		Answer.VSplitLeft(8.0f, nullptr, &Answer);
		Ui()->DoClearableEditBox(&s_WordInput, &Word, 14.0f);
		Ui()->DoClearableEditBox(&s_AnswerInput, &Answer, 14.0f);
		if(DoButton_Menu(&s_AddButton, "Добавить", 0, &Button) && GameClient()->m_Chat.AddAutoReply(s_WordInput.GetString(), s_AnswerInput.GetString()))
		{
			s_WordInput.Clear();
			s_AnswerInput.Clear();
		}

		// scrollable, there can be any number of answers
		static CScrollRegion s_ReplyScroll;
		static std::deque<CButtonContainer> s_vRemoveButtons; // addresses of a deque stay the same
		CScrollRegionParams ScrollParams;
		ScrollParams.m_ScrollUnit = 80.0f;
		s_ReplyScroll.Begin(&MainView, &ScrollParams);
		int Remove = -1;
		for(int i = 0; i < (int)GameClient()->m_Chat.AutoReplies().size(); i++)
		{
			if((int)s_vRemoveButtons.size() <= i)
				s_vRemoveButtons.emplace_back();
			const auto &Reply = GameClient()->m_Chat.AutoReplies()[i];
			MainView.HSplitTop(26.0f, &Option, &MainView);
			if(!s_ReplyScroll.AddRect(Option))
				continue;
			Option.HSplitTop(22.0f, &Option, nullptr);
			Option.VSplitRight(100.0f, &Option, &Button);
			char aBuf[256];
			str_format(aBuf, sizeof(aBuf), "%s - %s", Reply.m_Word.c_str(), Reply.m_Answer.c_str());
			SLabelProperties Props;
			Props.m_MaxWidth = Option.w;
			Props.m_EllipsisAtEnd = true;
			Ui()->DoLabel(&Option, aBuf, 14.0f, TEXTALIGN_ML, Props);
			if(DoButton_Menu(&s_vRemoveButtons[i], "Удалить", 0, &Button))
				Remove = i;
		}
		s_ReplyScroll.End();
		GameClient()->m_Chat.RemoveAutoReply(Remove);
	}
	else if(s_Page == 6)
	{
		CMusicPlayer &Music = GameClient()->m_MusicPlayer;
		static bool s_Loaded = false;
		static CButtonContainer s_AccessButton, s_RefreshButton, s_ShuffleButton, s_StopButton;
		if(!s_Loaded)
		{
			Music.Refresh();
			s_Loaded = true;
		}
		if(!Music.HasAccess())
		{
			NextRow();
			if(DoButton_Menu(&s_AccessButton, "Разрешить доступ к папке HIKclient", 0, &Option))
				Music.RequestAccess();
		}
		NextRow();
		CUIRect Rest = Option;
		const float Third = Option.w / 3.0f;
		Rest.VSplitLeft(Third, &Button, &Rest);
		Button.VMargin(3.0f, &Button);
		if(DoButton_Menu(&s_RefreshButton, "Обновить", 0, &Button))
			Music.Refresh();
		Rest.VSplitLeft(Third, &Button, &Rest);
		Button.VMargin(3.0f, &Button);
		if(DoButton_Menu(&s_ShuffleButton, "Перемешать", 0, &Button))
			Music.Shuffle();
		Rest.VMargin(3.0f, &Button);
		if(DoButton_Menu(&s_StopButton, "Стоп", 0, &Button))
			Music.Stop();
		NextRow();
		Ui()->DoScrollbarOption(&g_Config.m_ClMusicVolume, &g_Config.m_ClMusicVolume, &Option, "Громкость музыки", 0, 100);
		NextRow();
		if(DoButton_CheckBox(&g_Config.m_ClMusicPlayer, "Плеер сверху экрана в игре", g_Config.m_ClMusicPlayer, &Option))
			g_Config.m_ClMusicPlayer ^= 1;
		if(Music.Tracks().empty())
		{
			NextRow();
			Ui()->DoLabel(&Option, "Положи музыку в папку HIKclient и нажми «Обновить»", 14.0f, TEXTALIGN_MC);
		}

		static CScrollRegion s_TrackScroll;
		static std::deque<std::array<CButtonContainer, 3>> s_vTrackButtons;
		CScrollRegionParams ScrollParams;
		ScrollParams.m_ScrollUnit = 80.0f;
		s_TrackScroll.Begin(&MainView, &ScrollParams);
		int Play = -1, Move = -1, Direction = 0;
		for(int i = 0; i < (int)Music.Tracks().size(); i++)
		{
			if((int)s_vTrackButtons.size() <= i)
				s_vTrackButtons.emplace_back();
			MainView.HSplitTop(28.0f, &Option, &MainView);
			if(!s_TrackScroll.AddRect(Option))
				continue;
			Option.HSplitTop(24.0f, &Option, nullptr);
			CUIRect Up, Down;
			Option.VSplitRight(44.0f, &Option, &Down);
			Option.VSplitRight(44.0f, &Option, &Up);
			Up.VMargin(2.0f, &Up);
			Down.VMargin(2.0f, &Down);
			char aBuf[300];
			str_format(aBuf, sizeof(aBuf), "%d. %s", i + 1, Music.Tracks()[i].c_str());
			if(DoButton_Menu(&s_vTrackButtons[i][0], aBuf, Music.Current() == i, &Option))
				Play = i;
			if(DoButton_Menu(&s_vTrackButtons[i][1], "↑", 0, &Up))
			{
				Move = i;
				Direction = -1;
			}
			if(DoButton_Menu(&s_vTrackButtons[i][2], "↓", 0, &Down))
			{
				Move = i;
				Direction = 1;
			}
		}
		s_TrackScroll.End();
		if(Play >= 0)
			Music.Play(Play);
		if(Move >= 0)
			Music.Move(Move, Direction);
	}
	else if(s_Page == 4 && g_Config.m_ClHorror)
	{
		static CButtonContainer s_aCursedButtons[3], s_HorrorButton, s_BrokenButton;
		const char *apCursed[3] = {"Погода", "Молния", "Чат над игроком"};
		for(int i = 0; i < 3; i++)
		{
			NextRow();
			Cursed(&s_aCursedButtons[i], 7 + i, apCursed[i], Option);
		}
		MainView.HSplitTop(16.0f, nullptr, &MainView);
		MainView.HSplitTop(34.0f, &Option, &MainView);
		if(!g_Config.m_ClHorrorBroken)
		{
			if(DoButton_Menu(&s_HorrorButton, "Страшная атмосфера", 0, &Option) && !Horror.Blackout())
				Horror.PressAgain();
		}
		else if(g_Config.m_ClHorrorShards != 15)
		{
			// two halves with a jagged crack between them
			CUIRect Left, Right;
			Option.VSplitMid(&Left, &Right, 8.0f);
			Left.Draw(ColorRGBA(0.2f, 0.2f, 0.2f, 0.9f), IGraphics::CORNER_L, 8.0f);
			Right.y += 5.0f;
			Right.Draw(ColorRGBA(0.2f, 0.2f, 0.2f, 0.9f), IGraphics::CORNER_R, 8.0f);
			const float x = Left.x + Left.w;
			Graphics()->TextureClear();
			Graphics()->QuadsBegin();
			Graphics()->SetColor(0.5f, 0.0f, 0.0f, 1.0f);
			for(int i = 0; i < 4; i++)
			{
				const float y = Option.y + i * Option.h / 4.0f;
				const float Out = i % 2 ? -5.0f : 7.0f;
				const IGraphics::CFreeformItem Tooth(x, y, x + Out, y + Option.h / 8.0f, x - 1.5f, y + Option.h / 4.0f, x + 1.5f, y + Option.h / 4.0f);
				Graphics()->QuadsDrawFreeform(&Tooth, 1);
			}
			Graphics()->QuadsEnd();
			int Found = 0;
			for(int i = 0; i < 4; i++)
				Found += (g_Config.m_ClHorrorShards >> i) & 1;
			char aBuf[128];
			str_format(aBuf, sizeof(aBuf), "Кнопка треснула. Найди куски в настройках игры: %d из 4", Found);
			MainView.HSplitTop(10.0f, nullptr, &MainView);
			NextRow();
			Ui()->DoLabel(&Option, aBuf, 14.0f, TEXTALIGN_MC);
		}
		else if(DoButton_Menu(&s_BrokenButton, "Выключить страшную атмосферу", 0, &Option) && !Horror.Blackout())
		{
			Horror.Disable();
		}
	}
	else if(s_Page == 4)
	{
		NextRow();
		if(DoButton_CheckBox(&g_Config.m_ClLocalAutoFire, "Автострельба пистолетом (DDRace)", g_Config.m_ClLocalAutoFire, &Option))
			g_Config.m_ClLocalAutoFire ^= 1;
		NextRow();
		if(DoButton_CheckBox(&g_Config.m_ClChatBubbles, "Сообщения над игроками", g_Config.m_ClChatBubbles, &Option))
			g_Config.m_ClChatBubbles ^= 1;
		NextRow();
		Ui()->DoScrollbarOption(&g_Config.m_ClLightningKillChance, &g_Config.m_ClLightningKillChance, &Option, "Шанс, что молния убьёт, %", 0, 100);
		NextRow();
		Ui()->DoScrollbarOption(&g_Config.m_ClBubbleSize, &g_Config.m_ClBubbleSize, &Option, "Чат: размер текста", 10, 36);
		NextRow();
		Ui()->DoScrollbarOption(&g_Config.m_ClBubbleTime, &g_Config.m_ClBubbleTime, &Option, "Чат: время показа, сек", 2, 30);
		NextRow();
		Ui()->DoScrollbarOption(&g_Config.m_ClBubbleWidth, &g_Config.m_ClBubbleWidth, &Option, "Чат: ширина", 120, 500);
		NextRow();
		Ui()->DoScrollbarOption(&g_Config.m_ClBubbleHeight, &g_Config.m_ClBubbleHeight, &Option, "Чат: высота над игроком", 40, 200);
		NextRow();
		Ui()->DoScrollbarOption(&g_Config.m_ClBubbleOpacity, &g_Config.m_ClBubbleOpacity, &Option, "Чат: непрозрачность", 10, 100);
		NextRow();
		Ui()->DoScrollbarOption(&g_Config.m_ClBubbleBackground, &g_Config.m_ClBubbleBackground, &Option, "Чат: темнота фона", 0, 100);
		NextRow();
		if(DoButton_CheckBox(&g_Config.m_ClBubbleOwn, "Чат: показывать мои сообщения", g_Config.m_ClBubbleOwn, &Option))
			g_Config.m_ClBubbleOwn ^= 1;
		NextRow();
		static CButtonContainer s_HorrorButton;
		if(DoButton_Menu(&s_HorrorButton, "Страшная атмосфера", 0, &Option) && !Horror.Blackout())
			Horror.Enable();
	}
}

// the 4 pieces of the broken button, each one on another page of the settings
void CMenus::RenderHorrorShards(CUIRect MainView)
{
	if(!g_Config.m_ClHorror || !g_Config.m_ClHorrorBroken)
		return;
	int aPages[8] = {SETTINGS_GENERAL, SETTINGS_PLAYER, SETTINGS_TEE, SETTINGS_APPEARANCE, SETTINGS_CONTROLS, SETTINGS_GRAPHICS, SETTINGS_SOUND, SETTINGS_DDNET};
	unsigned Random = g_Config.m_ClHorrorSeed;
	const auto &&Next = [&]() {
		Random = Random * 1103515245u + 12345u;
		return (Random >> 16) & 32767;
	};
	for(int i = 7; i > 0; i--)
		std::swap(aPages[i], aPages[Next() % (i + 1)]);

	static char s_aShardIds[4];
	for(int i = 0; i < 4; i++)
	{
		const float x = MainView.x + (0.1f + 0.75f * Next() / 32767.0f) * MainView.w;
		const float y = MainView.y + (0.15f + 0.7f * Next() / 32767.0f) * MainView.h;
		if(aPages[i] != g_Config.m_UiSettingsPage || (g_Config.m_ClHorrorShards >> i) & 1)
			continue;
		const CUIRect Shard = {x, y, 34.0f, 30.0f};
		Graphics()->TextureClear();
		Graphics()->QuadsBegin();
		Graphics()->SetColor(0.55f, 0.0f, 0.0f, 1.0f);
		const IGraphics::CFreeformItem Edge(x - 3.0f, y + 4.0f, x + 24.0f, y - 4.0f, x + 6.0f, y + 35.0f, x + 38.0f, y + 23.0f);
		Graphics()->QuadsDrawFreeform(&Edge, 1);
		Graphics()->SetColor(0.45f, 0.45f, 0.45f, 1.0f);
		const IGraphics::CFreeformItem Piece(x + 1.0f, y + 6.0f, x + 23.0f, y, x + 8.0f, y + 30.0f, x + 33.0f, y + 22.0f);
		Graphics()->QuadsDrawFreeform(&Piece, 1);
		Graphics()->QuadsEnd();
		// drawn last, so it gets the press before the settings below it
		if(Ui()->DoButtonLogic(&s_aShardIds[i], 0, &Shard, BUTTONFLAG_LEFT))
			GameClient()->m_Horror.CollectShard(i);
	}
}

void CMenus::RenderSettings(CUIRect MainView)
{
	// sound when switching tabs
	static int s_LastTab = -1;
	const int Tab = g_Config.m_UiSettingsPage * 100 + s_ClientPage * 10 + s_ClientWeatherPage;
	if(s_LastTab >= 0 && Tab != s_LastTab)
		GameClient()->m_Weather.PlayTabSound();
	s_LastTab = Tab;

	// render background
	CUIRect Button, TabBar, RestartBar;
	MainView.VSplitLeft(120.0f, &TabBar, &MainView);
	MainView.Draw(ms_ColorTabbarActive, IGraphics::CORNER_B, 10.0f);
	MainView.Margin(20.0f, &MainView);

	const bool NeedRestart = m_NeedRestartGraphics || m_NeedRestartSound || m_NeedRestartUpdate;
	if(NeedRestart)
	{
		MainView.HSplitBottom(20.0f, &MainView, &RestartBar);
		MainView.HSplitBottom(10.0f, &MainView, nullptr);
	}

	TabBar.HSplitTop(50.0f, &Button, &TabBar);
	Button.Draw(ms_ColorTabbarActive, IGraphics::CORNER_BL, 10.0f);

	const char *apTabs[SETTINGS_LENGTH] = {
		Localize("Language"),
		Localize("General"),
		Localize("Player"),
		Client()->IsSixup() ? "Tee 0.7" : Localize("Tee"),
		Localize("Appearance"),
		Localize("Controls"),
		Localize("Graphics"),
		Localize("Sound"),
		Localize("DDNet"),
		Localize("Assets"),
		Localize("Credits"),
 "hik"};
	static CButtonContainer s_aTabButtons[SETTINGS_LENGTH];

	for(int i = 0; i < SETTINGS_LENGTH; i++)
	{
		TabBar.HSplitTop(10.0f, nullptr, &TabBar);
		TabBar.HSplitTop(26.0f, &Button, &TabBar);
		if(DoButton_MenuTab(&s_aTabButtons[i], apTabs[i], g_Config.m_UiSettingsPage == i, &Button, IGraphics::CORNER_L, &m_aAnimatorsSettingsTab[i]))
			g_Config.m_UiSettingsPage = i;
	}

	if(g_Config.m_UiSettingsPage == SETTINGS_LANGUAGE)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_LANGUAGE);
		RenderLanguageSettings(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_GENERAL)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_GENERAL);
		RenderSettingsGeneral(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_PLAYER)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_PLAYER);
		RenderSettingsPlayer(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_TEE)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_TEE);
		if(Client()->IsSixup())
			RenderSettingsTee7(MainView);
		else
			RenderSettingsTee(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_APPEARANCE)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_APPEARANCE);
		RenderSettingsAppearance(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_CONTROLS)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_CONTROLS);
		m_MenusSettingsControls.Render(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_GRAPHICS)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_GRAPHICS);
		RenderSettingsGraphics(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_SOUND)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_SOUND);
		RenderSettingsSound(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_DDNET)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_DDNET);
		RenderSettingsDDNet(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_ASSETS)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_ASSETS);
		RenderSettingsAssets(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_CREDITS)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_CREDITS);
		RenderSettingsCredits(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_HIKSCRAZY)
	{
		RenderSettingsClientMenu(MainView);
	}
	else
	{
		dbg_assert_failed("ui_settings_page invalid");
	}

	RenderHorrorShards(MainView);

	if(NeedRestart)
	{
		CUIRect RestartWarning, RestartButton;
		RestartBar.VSplitRight(125.0f, &RestartWarning, &RestartButton);
		RestartWarning.VSplitRight(10.0f, &RestartWarning, nullptr);
		if(m_NeedRestartUpdate)
		{
			TextRender()->TextColor(1.0f, 0.4f, 0.4f, 1.0f);
			Ui()->DoLabel(&RestartWarning, Localize("DDNet Client needs to be restarted to complete update!"), 14.0f, TEXTALIGN_ML);
			TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
		}
		else
		{
			Ui()->DoLabel(&RestartWarning, Localize("You must restart the game for all settings to take effect."), 14.0f, TEXTALIGN_ML);
		}

		static CButtonContainer s_RestartButton;
		if(DoButton_Menu(&s_RestartButton, Localize("Restart"), 0, &RestartButton))
		{
			if(Client()->State() == IClient::STATE_ONLINE || GameClient()->Editor()->HasUnsavedData())
			{
				m_Popup = POPUP_RESTART;
			}
			else
			{
				Client()->Restart();
			}
		}
	}
}

bool CMenus::RenderHslaScrollbars(CUIRect *pRect, unsigned int *pColor, bool Alpha, float DarkestLight)
{
	const unsigned PrevPackedColor = *pColor;
	ColorHSLA Color(*pColor, Alpha);
	const ColorHSLA OriginalColor = Color;
	const char *apLabels[] = {Localize("Hue"), Localize("Sat."), Localize("Lht."), Localize("Alpha")};
	const float SizePerEntry = 20.0f;
	const float MarginPerEntry = 5.0f;
	const float PreviewMargin = 2.5f;
	const float PreviewHeight = 40.0f + 2 * PreviewMargin;
	const float OffY = (SizePerEntry + MarginPerEntry) * (3 + (Alpha ? 1 : 0)) - PreviewHeight;

	CUIRect Preview;
	pRect->VSplitLeft(PreviewHeight, &Preview, pRect);
	Preview.HSplitTop(OffY / 2.0f, nullptr, &Preview);
	Preview.HSplitTop(PreviewHeight, &Preview, nullptr);

	Preview.Draw(ColorRGBA(0.15f, 0.15f, 0.15f, 1.0f), IGraphics::CORNER_ALL, 4.0f + PreviewMargin);
	Preview.Margin(PreviewMargin, &Preview);
	Preview.Draw(color_cast<ColorRGBA>(Color.UnclampLighting(DarkestLight)), IGraphics::CORNER_ALL, 4.0f + PreviewMargin);

	auto &&RenderHueRect = [&](CUIRect *pColorRect) {
		float CurXOff = pColorRect->x;
		const float SizeColor = pColorRect->w / 6;

		// red to yellow
		{
			Graphics()->SetColor4(
				ColorRGBA(1, 0, 0, 1),
				ColorRGBA(1, 1, 0, 1),
				ColorRGBA(1, 1, 0, 1),
				ColorRGBA(1, 0, 0, 1));

			IGraphics::CFreeformItem Freeform(
				CurXOff, pColorRect->y,
				CurXOff + SizeColor, pColorRect->y,
				CurXOff, pColorRect->y + pColorRect->h,
				CurXOff + SizeColor, pColorRect->y + pColorRect->h);
			Graphics()->QuadsDrawFreeform(&Freeform, 1);
		}

		// yellow to green
		CurXOff += SizeColor;
		{
			Graphics()->SetColor4(
				ColorRGBA(1, 1, 0, 1),
				ColorRGBA(0, 1, 0, 1),
				ColorRGBA(0, 1, 0, 1),
				ColorRGBA(1, 1, 0, 1));

			IGraphics::CFreeformItem Freeform(
				CurXOff, pColorRect->y,
				CurXOff + SizeColor, pColorRect->y,
				CurXOff, pColorRect->y + pColorRect->h,
				CurXOff + SizeColor, pColorRect->y + pColorRect->h);
			Graphics()->QuadsDrawFreeform(&Freeform, 1);
		}

		CurXOff += SizeColor;
		// green to turquoise
		{
			Graphics()->SetColor4(
				ColorRGBA(0, 1, 0, 1),
				ColorRGBA(0, 1, 1, 1),
				ColorRGBA(0, 1, 1, 1),
				ColorRGBA(0, 1, 0, 1));

			IGraphics::CFreeformItem Freeform(
				CurXOff, pColorRect->y,
				CurXOff + SizeColor, pColorRect->y,
				CurXOff, pColorRect->y + pColorRect->h,
				CurXOff + SizeColor, pColorRect->y + pColorRect->h);
			Graphics()->QuadsDrawFreeform(&Freeform, 1);
		}

		CurXOff += SizeColor;
		// turquoise to blue
		{
			Graphics()->SetColor4(
				ColorRGBA(0, 1, 1, 1),
				ColorRGBA(0, 0, 1, 1),
				ColorRGBA(0, 0, 1, 1),
				ColorRGBA(0, 1, 1, 1));

			IGraphics::CFreeformItem Freeform(
				CurXOff, pColorRect->y,
				CurXOff + SizeColor, pColorRect->y,
				CurXOff, pColorRect->y + pColorRect->h,
				CurXOff + SizeColor, pColorRect->y + pColorRect->h);
			Graphics()->QuadsDrawFreeform(&Freeform, 1);
		}

		CurXOff += SizeColor;
		// blue to purple
		{
			Graphics()->SetColor4(
				ColorRGBA(0, 0, 1, 1),
				ColorRGBA(1, 0, 1, 1),
				ColorRGBA(1, 0, 1, 1),
				ColorRGBA(0, 0, 1, 1));

			IGraphics::CFreeformItem Freeform(
				CurXOff, pColorRect->y,
				CurXOff + SizeColor, pColorRect->y,
				CurXOff, pColorRect->y + pColorRect->h,
				CurXOff + SizeColor, pColorRect->y + pColorRect->h);
			Graphics()->QuadsDrawFreeform(&Freeform, 1);
		}

		CurXOff += SizeColor;
		// purple to red
		{
			Graphics()->SetColor4(
				ColorRGBA(1, 0, 1, 1),
				ColorRGBA(1, 0, 0, 1),
				ColorRGBA(1, 0, 0, 1),
				ColorRGBA(1, 0, 1, 1));

			IGraphics::CFreeformItem Freeform(
				CurXOff, pColorRect->y,
				CurXOff + SizeColor, pColorRect->y,
				CurXOff, pColorRect->y + pColorRect->h,
				CurXOff + SizeColor, pColorRect->y + pColorRect->h);
			Graphics()->QuadsDrawFreeform(&Freeform, 1);
		}
	};

	auto &&RenderSaturationRect = [&](CUIRect *pColorRect, const ColorRGBA &CurColor) {
		ColorHSLA LeftColor = color_cast<ColorHSLA>(CurColor);
		ColorHSLA RightColor = color_cast<ColorHSLA>(CurColor);

		LeftColor.s = 0.0f;
		RightColor.s = 1.0f;

		const ColorRGBA LeftColorRGBA = color_cast<ColorRGBA>(LeftColor);
		const ColorRGBA RightColorRGBA = color_cast<ColorRGBA>(RightColor);

		Graphics()->SetColor4(LeftColorRGBA, RightColorRGBA, RightColorRGBA, LeftColorRGBA);

		IGraphics::CFreeformItem Freeform(
			pColorRect->x, pColorRect->y,
			pColorRect->x + pColorRect->w, pColorRect->y,
			pColorRect->x, pColorRect->y + pColorRect->h,
			pColorRect->x + pColorRect->w, pColorRect->y + pColorRect->h);
		Graphics()->QuadsDrawFreeform(&Freeform, 1);
	};

	auto &&RenderLightingRect = [&](CUIRect *pColorRect, const ColorRGBA &CurColor) {
		ColorHSLA LeftColor = color_cast<ColorHSLA>(CurColor);
		ColorHSLA RightColor = color_cast<ColorHSLA>(CurColor);

		LeftColor.l = DarkestLight;
		RightColor.l = 1.0f;

		const ColorRGBA LeftColorRGBA = color_cast<ColorRGBA>(LeftColor);
		const ColorRGBA RightColorRGBA = color_cast<ColorRGBA>(RightColor);

		Graphics()->SetColor4(LeftColorRGBA, RightColorRGBA, RightColorRGBA, LeftColorRGBA);

		IGraphics::CFreeformItem Freeform(
			pColorRect->x, pColorRect->y,
			pColorRect->x + pColorRect->w, pColorRect->y,
			pColorRect->x, pColorRect->y + pColorRect->h,
			pColorRect->x + pColorRect->w, pColorRect->y + pColorRect->h);
		Graphics()->QuadsDrawFreeform(&Freeform, 1);
	};

	auto &&RenderAlphaRect = [&](CUIRect *pColorRect, const ColorRGBA &CurColorFull) {
		const ColorRGBA LeftColorRGBA = color_cast<ColorRGBA>(color_cast<ColorHSLA>(CurColorFull).WithAlpha(0.0f));
		const ColorRGBA RightColorRGBA = color_cast<ColorRGBA>(color_cast<ColorHSLA>(CurColorFull).WithAlpha(1.0f));

		Graphics()->SetColor4(LeftColorRGBA, RightColorRGBA, RightColorRGBA, LeftColorRGBA);

		IGraphics::CFreeformItem Freeform(
			pColorRect->x, pColorRect->y,
			pColorRect->x + pColorRect->w, pColorRect->y,
			pColorRect->x, pColorRect->y + pColorRect->h,
			pColorRect->x + pColorRect->w, pColorRect->y + pColorRect->h);
		Graphics()->QuadsDrawFreeform(&Freeform, 1);
	};

	for(int i = 0; i < 3 + Alpha; i++)
	{
		CUIRect Button, Label;
		pRect->HSplitTop(SizePerEntry, &Button, pRect);
		pRect->HSplitTop(MarginPerEntry, nullptr, pRect);
		Button.VSplitLeft(140.0f, &Label, &Button);
		Label.VMargin(10.0f, &Label);

		Button.Draw(ColorRGBA(0.15f, 0.15f, 0.15f, 1.0f), IGraphics::CORNER_ALL, 1.0f);

		CUIRect Rail;
		Button.Margin(2.0f, &Rail);

		char aBuf[32];

		// Hue
		if(i == 0)
			str_format(aBuf, sizeof(aBuf), "%s: %.1f° (%03d)", apLabels[i], Color[i] * 360.0f, round_to_int(Color[i] * 255.0f));
		// Lht
		else if(i == 2)
		{
			// handle internal light clamping, see `UnclampLighting`
			float Lht = DarkestLight + Color[i] * (1.0f - DarkestLight);
			str_format(aBuf, sizeof(aBuf), "%s: %.1f%% (%03d)", apLabels[i], Lht * 100.0f, round_to_int(Color[i] * 255.0f));
		}
		// Sat and Alpha
		else
			str_format(aBuf, sizeof(aBuf), "%s: %.1f%% (%03d)", apLabels[i], Color[i] * 100.0f, round_to_int(Color[i] * 255.0f));
		Ui()->DoLabel(&Label, aBuf, 12.0f, TEXTALIGN_ML);

		ColorRGBA HandleColor;
		Graphics()->TextureClear();
		Graphics()->TrianglesBegin();
		if(i == 0)
		{
			RenderHueRect(&Rail);
			HandleColor = color_cast<ColorRGBA>(ColorHSLA(Color.h, 1.0f, 0.5f, 1.0f));
		}
		else if(i == 1)
		{
			RenderSaturationRect(&Rail, color_cast<ColorRGBA>(ColorHSLA(Color.h, 1.0f, 0.5f, 1.0f)));
			HandleColor = color_cast<ColorRGBA>(ColorHSLA(Color.h, Color.s, 0.5f, 1.0f));
		}
		else if(i == 2)
		{
			RenderLightingRect(&Rail, color_cast<ColorRGBA>(ColorHSLA(Color.h, Color.s, 0.5f, 1.0f)));
			HandleColor = color_cast<ColorRGBA>(ColorHSLA(Color.h, Color.s, Color.l, 1.0f).UnclampLighting(DarkestLight));
		}
		else if(i == 3)
		{
			RenderAlphaRect(&Rail, color_cast<ColorRGBA>(ColorHSLA(Color.h, Color.s, Color.l, 1.0f).UnclampLighting(DarkestLight)));
			HandleColor = color_cast<ColorRGBA>(Color.UnclampLighting(DarkestLight));
		}
		Graphics()->TrianglesEnd();

		Color[i] = Ui()->DoScrollbarH(&((char *)pColor)[i], &Button, Color[i], &HandleColor);
	}

	if(OriginalColor != Color)
	{
		*pColor = Color.Pack(Alpha);
	}
	return PrevPackedColor != *pColor;
}
