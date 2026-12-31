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
static int s_ClientExtraPage = 0;
static int s_ClientWeatherPage = 0;

void CMenus::RenderSettingsClientMenu(CUIRect MainView)
{
	int &s_Page = s_ClientPage;
	static CButtonContainer s_aPageButtons[9];
	const char *apPages[9] = {"Визуалы", "Настройки", "Оптимизация", "Рофлы", "Прочее", "Автоответы", "Музыка", "Магазин", "Помощник"};

	CUIRect Bar, Button, Option;
	MainView.HSplitTop(28.0f, &Bar, &MainView);
	const float Width = Bar.w / 9.0f;
	// weather and music do not work in this mode: they scream, turn red and fall down
	CHorror &Horror = GameClient()->m_Horror;
	struct SFalling
	{
		CButtonContainer *m_pButton;
		const char *m_pName;
		CUIRect m_Rect;
		float m_Time;
	};
	std::vector<SFalling> vFalling;
	const auto &&Cursed = [&](CButtonContainer *pButton, int Index, const char *pName, const CUIRect &Rect) {
		float &Since = Horror.m_aCursedSince[Index];
		if(Since > 0.0f)
			vFalling.push_back({pButton, pName, Rect, Client()->GlobalTime() - Since});
		else if(DoButton_Menu(pButton, pName, 0, &Rect) && !Horror.Blackout())
		{
			Since = Client()->GlobalTime();
			Horror.PlayScare();
		}
	};

	if(g_Config.m_ClHorror && s_Page == 6)
		s_Page = 4;
	for(int i = 0; i < 9; i++)
	{
		Bar.VSplitLeft(Width, &Button, &Bar);
		Button.VMargin(3.0f, &Button);
		if(g_Config.m_ClHorror && i == 6)
			Cursed(&s_aPageButtons[i], 0, apPages[i], Button);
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
		{
			NextRow();
			CUIRect Left, Right;
			Option.VSplitMid(&Left, &Right, 6.0f);
			if(DoButton_CheckBox(&g_Config.m_ClHitbox, "Хитбоксы Тии", g_Config.m_ClHitbox, &Left))
				g_Config.m_ClHitbox ^= 1;
			if(DoButton_CheckBox(&g_Config.m_ClHitboxOwn, "Только свой хитбокс", g_Config.m_ClHitboxOwn, &Right))
				g_Config.m_ClHitboxOwn ^= 1;
		}

		if(g_Config.m_ClHorror)
		{
			static CButtonContainer s_WeatherCursed;
			NextRow();
			Cursed(&s_WeatherCursed, 1, "Погода", Option);
		}
		else
		{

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

		NextRow();
		if(DoButton_CheckBox(&g_Config.m_ClMenuRainbow, "Радужные кнопки в главном меню", g_Config.m_ClMenuRainbow, &Option))
			g_Config.m_ClMenuRainbow ^= 1;
		if(!g_Config.m_ClMenuRainbow)
		{
			static CButtonContainer s_MenuColorReset;
			DoLine_ColorPicker(&s_MenuColorReset, 25.0f, 13.0f, 5.0f, &MainView, "Цвет кнопок", &g_Config.m_ClMenuColor, color_cast<ColorRGBA>(ColorHSLA(11206528)), false);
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
	else if(s_Page == 4)
	{
		// the button of the scary mode and its warning are at the bottom
		CUIRect Bottom, Caption;
		MainView.HSplitBottom(36.0f, &MainView, &Bottom);
		MainView.HSplitBottom(34.0f, &MainView, &Caption);
		int &s_SubPage = s_ClientExtraPage;
		static CButtonContainer s_MainTab, s_ColorsTab, s_VoiceTab;
		NextRow();
		CUIRect Left, Right;
		CUIRect Middle;
		Option.VSplitLeft(Option.w / 3.0f, &Left, &Middle);
		Middle.VSplitMid(&Middle, &Right, 6.0f);
		Left.VSplitRight(6.0f, &Left, nullptr);
		if(DoButton_Menu(&s_MainTab, "Основное", s_SubPage == 0, &Left))
			s_SubPage = 0;
		if(DoButton_Menu(&s_ColorsTab, "Рандом цвета", s_SubPage == 1, &Middle))
			s_SubPage = 1;
		if(DoButton_Menu(&s_VoiceTab, "Голосовой чат", s_SubPage == 2, &Right))
			s_SubPage = 2;
		if(s_SubPage == 2)
		{
			NextRow();
			CVoiceChat &Voice = GameClient()->m_VoiceChat;
			if(DoButton_CheckBox(&g_Config.m_ClVoice, "Голосовой чат", g_Config.m_ClVoice, &Option))
			{
				g_Config.m_ClVoice ^= 1;
				if(g_Config.m_ClVoice)
					Voice.RequestPermission();
			}
			NextRow();
			Ui()->DoScrollbarOption(&g_Config.m_ClVoiceX, &g_Config.m_ClVoiceX, &Option, "Кнопка: влево-вправо", 0, 100);
			NextRow();
			Ui()->DoScrollbarOption(&g_Config.m_ClVoiceY, &g_Config.m_ClVoiceY, &Option, "Кнопка: вверх-вниз", 0, 100);
			NextRow();
			Ui()->DoScrollbarOption(&g_Config.m_ClVoiceVolume, &g_Config.m_ClVoiceVolume, &Option, "Громкость голосов, %", 0, 300);
			NextRow();
			CUIRect Name, Box;
			Option.VSplitLeft(140.0f, &Name, &Box);
			Ui()->DoLabel(&Name, "Пароль комнаты", 14.0f, TEXTALIGN_ML);
			static CLineInput s_RoomInput(g_Config.m_ClVoiceRoom, sizeof(g_Config.m_ClVoiceRoom));
			Ui()->DoClearableEditBox(&s_RoomInput, &Box, 14.0f);
			NextRow();
			{
				CUIRect Left, Right;
				Option.VSplitMid(&Left, &Right, 6.0f);
				static CButtonContainer s_MicTest;
				if(DoButton_Menu(&s_MicTest, Voice.MicOn() ? "Выключить микрофон" : "Включить микрофон", Voice.MicOn(), &Left) && g_Config.m_ClVoice && Client()->State() == IClient::STATE_ONLINE)
					Voice.ToggleMicrophone();
				if(DoButton_CheckBox(&Voice.m_HearSelf, "Слышать себя (проверка)", Voice.m_HearSelf, &Right))
					Voice.m_HearSelf = !Voice.m_HearSelf;
			}
			char aStatus[160];
			if(!g_Config.m_ClVoice)
				str_copy(aStatus, "Выключен");
			else if(Client()->State() != IClient::STATE_ONLINE)
				str_copy(aStatus, "Заработает на сервере");
			else
				str_format(aStatus, sizeof(aStatus), "Серверы связи: %d из %d%s", Voice.Connected(), CVoiceChat::NUM_SERVERS, Voice.MicFailed() ? ". Нет доступа к микрофону" : "");
			NextRow();
			Ui()->DoLabel(&Option, aStatus, 14.0f, TEXTALIGN_ML);
			str_format(aStatus, sizeof(aStatus), "Микрофон: %d%%   отправлено: %d   получено: %d", (int)(Voice.Level() * 100.0f), Voice.Sent(), Voice.Received());
			NextRow();
			Ui()->DoLabel(&Option, aStatus, 14.0f, TEXTALIGN_ML);
			NextRow();
			Ui()->DoLabel(&Option, "Слышат те, у кого HikClient, на том же сервере и с тем же паролем", 12.0f, TEXTALIGN_ML);
			// shows where the button is
			GameClient()->m_VoiceChat.RenderButton();
		}
		else if(s_SubPage == 1)
		{
			NextRow();
			if(DoButton_CheckBox(&g_Config.m_ClColorCycle, "Менять цвета Тии", g_Config.m_ClColorCycle, &Option))
				g_Config.m_ClColorCycle ^= 1;
			NextRow();
			Ui()->DoScrollbarOption(&g_Config.m_ClColorCycleSpeed, &g_Config.m_ClColorCycleSpeed, &Option, "Скорость", 1, 100);
			NextRow();
			static CButtonContainer s_aReset[3];
			DoLine_ColorPicker(&s_aReset[0], 25.0f, 13.0f, 5.0f, &MainView, "Цвет 1", &g_Config.m_ClColorCycle1, color_cast<ColorRGBA>(ColorHSLA(65408)), false);
			DoLine_ColorPicker(&s_aReset[1], 25.0f, 13.0f, 5.0f, &MainView, "Цвет 2", &g_Config.m_ClColorCycle2, color_cast<ColorRGBA>(ColorHSLA(5635968)), false);
			DoLine_ColorPicker(&s_aReset[2], 25.0f, 13.0f, 5.0f, &MainView, "Цвет 3", &g_Config.m_ClColorCycle3, color_cast<ColorRGBA>(ColorHSLA(11206528)), false);
			NextRow();
			Ui()->DoLabel(&Option, "У тебя цвета переливаются плавно, другие видят смену раз в 6 секунд", 12.0f, TEXTALIGN_ML);
		}
		else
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
		}

		// bloody warning
		const float WarningWidth = TextRender()->TextWidth(19.0f, "НЕ ВКЛЮЧАЙ");
		CUIRect Warning = {Caption.x + (Caption.w - WarningWidth) / 2.0f, Caption.y, WarningWidth, 24.0f};
		TextRender()->TextColor(0.72f, 0.02f, 0.02f, 1.0f);
		Ui()->DoLabel(&Warning, "НЕ ВКЛЮЧАЙ", 19.0f, TEXTALIGN_MC);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
		const CUIRect Drips = {Warning.x - 4.0f, Warning.y + 19.0f, Warning.w + 8.0f, 16.0f};
		static char s_WarningId;
		Horror.DrawBlood(Drips, &s_WarningId);

		static CButtonContainer s_HorrorButton, s_BrokenButton;
		if(!g_Config.m_ClHorror)
		{
			if(DoButton_Menu(&s_HorrorButton, "Страшная атмосфера", 0, &Bottom) && !Horror.Blackout())
				Horror.Enable();
		}
		else if(!g_Config.m_ClHorrorBroken)
		{
			if(DoButton_Menu(&s_HorrorButton, "Страшная атмосфера", 0, &Bottom) && !Horror.Blackout())
				Horror.PressAgain();
		}
		else
		{
			if(Horror.m_FallStart < 0.0f)
				Horror.m_FallStart = Client()->GlobalTime();
			const float Time = Client()->GlobalTime() - Horror.m_FallStart;
			const float Screen = Ui()->Screen()->h;
			const float Fall = std::max(Time - 0.7f, 0.0f);
			const float Offset = Fall * Fall * 450.0f;
			if(Offset < Screen)
			{
				// cracked in two, then both halves turn and fall out of the screen
				Graphics()->TextureClear();
				for(int Side = -1; Side <= 1; Side += 2)
				{
					const vec2 Center(Bottom.x + Bottom.w * (0.5f + Side * 0.25f) + Side * (3.0f + Fall * 50.0f), Bottom.y + Bottom.h / 2.0f + Offset * (Side < 0 ? 1.0f : 0.85f));
					const float Angle = Side * Fall * Fall * 1.5f;
					const auto &&Point = [&](float x, float y) {
						return Center + vec2(x * std::cos(Angle) - y * std::sin(Angle), x * std::sin(Angle) + y * std::cos(Angle));
					};
					const float Half = Bottom.w / 4.0f;
					const float Inner = -Side * Half;
					const float Outer = Side * Half;
					const vec2 A = Point(Outer, -Bottom.h / 2.0f), B = Point(Inner - Side * 7.0f, -Bottom.h / 2.0f);
					const vec2 C = Point(Outer, Bottom.h / 2.0f), D = Point(Inner + Side * 7.0f, Bottom.h / 2.0f);
					Graphics()->QuadsBegin();
					Graphics()->SetColor(0.22f, 0.22f, 0.22f, 0.95f);
					const IGraphics::CFreeformItem Piece(A.x, A.y, B.x, B.y, C.x, C.y, D.x, D.y);
					Graphics()->QuadsDrawFreeform(&Piece, 1);
					Graphics()->SetColor(0.55f, 0.0f, 0.0f, 1.0f);
					const vec2 E = Point(Inner - Side * 10.0f, -Bottom.h / 2.0f), F = Point(Inner + Side * 4.0f, Bottom.h / 2.0f);
					const IGraphics::CFreeformItem Edge(B.x, B.y, E.x, E.y, D.x, D.y, F.x, F.y);
					Graphics()->QuadsDrawFreeform(&Edge, 1);
					Graphics()->QuadsEnd();
					const CUIRect Label = {Center.x - Half, Center.y - 8.0f, 2.0f * Half, 16.0f};
					Ui()->DoLabel(&Label, Side < 0 ? "Страшная" : "атмосфера", 14.0f, Side < 0 ? TEXTALIGN_MR : TEXTALIGN_ML);
				}
			}
			else if(g_Config.m_ClHorrorShards != 15)
			{
				int Found = 0;
				for(int i = 0; i < 4; i++)
					Found += (g_Config.m_ClHorrorShards >> i) & 1;
				char aBuf[128];
				str_format(aBuf, sizeof(aBuf), "Кнопка разбилась. Найди куски на карте: %d из 4", Found);
				Ui()->DoLabel(&Bottom, aBuf, 14.0f, TEXTALIGN_MC);
			}
			else if(DoButton_Menu(&s_BrokenButton, "Выключить страшную атмосферу", 0, &Bottom) && !Horror.Blackout())
			{
				Horror.Disable();
			}
		}
	}

	if(s_Page == 7)
		RenderShop(MainView);

	// the helper finds a function by the words of a question
	if(s_Page == 8)
	{
		struct STopic
		{
			const char *m_pTitle;
			const char *m_pWords; // beginnings of words, separated by spaces
			const char *m_pAnswer;
			int m_Page;
			int m_Sub; // sub page of the visuals weather or of the fifth tab
		};
		static const STopic s_aTopics[] = {
			{"Растяг", "растя растян 4:3 5:4 широк экран", "Настройки: ползунок «Растяг» или кнопки 4:3 и 5:4", 1, -1},
			{"Цвет кнопок меню", "меню радуг кнопк перелив", "Настройки: выключи радугу и выбери цвет", 1, -1},
			{"Тени за блоками", "тен затемн видимост блок", "Визуалы: ползунок «Тени за блоками»", 0, -1},
			{"Хитбоксы", "хитбокс hitbox колли границ", "Визуалы: галочка «Хитбоксы Тии»", 0, -1},
			{"Дождь и лужи", "дожд ливень луж капл погод", "Визуалы, раздел «Дождь»", 0, 0},
			{"Снег", "снег метел зим", "Визуалы, раздел «Снег»", 0, 1},
			{"Солнце", "солнц луч свет", "Визуалы, раздел «Солнце»", 0, 2},
			{"Молния", "молни гроз гром", "Визуалы, раздел «Молния»", 0, 3},
			{"Туман", "туман дымк", "Визуалы, раздел «Туман»", 0, 4},
			{"Частицы и лаги", "частиц лаг фпс fps тормоз оптим", "Оптимизация: «Убрать частицы»", 2, -1},
			{"Колонизация", "колониз рофл прикол", "Вкладка «Рофлы»", 3, -1},
			{"Автострельба", "стрельб стрел пистол автомат", "Прочее: «Автострельба пистолетом»", 4, 0},
			{"Сообщения над игроками", "сообщен чат над голов пузыр", "Прочее: «Сообщения над игроками»", 4, 0},
			{"Страшная атмосфера", "страш хоррор ужас атмосфер", "Прочее: кнопка внизу", 4, 0},
			{"Рандом цвета", "цвет скин перекрас радуг мигат", "Прочее, «Рандом цвета»", 4, 1},
			{"Голосовой чат", "голос войс voice микроф говор звонок", "Прочее, «Голосовой чат»", 4, 2},
			{"Автоответы", "автоответ ответ отмет ник", "Вкладка «Автоответы»", 5, -1},
			{"Музыка", "музык плеер песн трек", "Вкладка «Музыка», файлы в папке HIKclient", 6, -1},
			{"Монеты и магазин", "монет магаз текстур череп купить оруж эмоц", "Вкладка «Магазин»", 7, -1},
		};
		constexpr int NUM_TOPICS = std::size(s_aTopics);
		static CLineInputBuffered<128> s_Question;
		static CButtonContainer s_aOpenButtons[NUM_TOPICS];
		static CScrollRegion s_Scroll;
		s_Question.SetEmptyText("Напиши, что нужно: например «как сделать растяг»");
		CUIRect Box;
		MainView.HSplitTop(28.0f, &Box, &MainView);
		Ui()->DoClearableEditBox(&s_Question, &Box, 14.0f);
		MainView.HSplitTop(8.0f, nullptr, &MainView);

		// the more words of a topic are in the question, the higher it is
		std::vector<std::pair<int, int>> vFound; // score, topic
		const char *pQuestion = s_Question.GetString();
		for(int i = 0; i < NUM_TOPICS; i++)
		{
			int Score = str_utf8_find_nocase(s_aTopics[i].m_pTitle, pQuestion) ? 1 : 0;
			char aWord[64];
			const char *pWords = s_aTopics[i].m_pWords;
			while((pWords = str_next_token(pWords, " ", aWord, sizeof(aWord))))
				Score += str_utf8_find_nocase(pQuestion, aWord) ? 2 : 0;
			if(Score > 0 || pQuestion[0] == '\0')
				vFound.emplace_back(Score, i);
		}
		std::stable_sort(vFound.begin(), vFound.end(), [](const auto &A, const auto &B) { return A.first > B.first; });
		if(vFound.empty())
		{
			NextRow();
			Ui()->DoLabel(&Option, "Не понял. Напиши одно слово: растяг, тени, дождь, голос, музыка...", 14.0f, TEXTALIGN_MC);
		}

		CScrollRegionParams ScrollParams;
		ScrollParams.m_ScrollUnit = 80.0f;
		s_Scroll.Begin(&MainView, &ScrollParams);
		for(const auto &[Score, i] : vFound)
		{
			const STopic &Topic = s_aTopics[i];
			MainView.HSplitTop(30.0f, &Option, &MainView);
			if(!s_Scroll.AddRect(Option))
				continue;
			Option.HSplitTop(26.0f, &Option, nullptr);
			CUIRect Open;
			Option.VSplitRight(100.0f, &Option, &Open);
			char aBuf[256];
			str_format(aBuf, sizeof(aBuf), "%s — %s", Topic.m_pTitle, Topic.m_pAnswer);
			SLabelProperties Props;
			Props.m_MaxWidth = Option.w;
			Ui()->DoLabel(&Option, aBuf, 13.0f, TEXTALIGN_ML, Props);
			if(DoButton_Menu(&s_aOpenButtons[i], "Открыть", 0, &Open))
			{
				s_Page = Topic.m_Page;
				if(Topic.m_Page == 0 && Topic.m_Sub >= 0)
					s_ClientWeatherPage = Topic.m_Sub;
				if(Topic.m_Page == 4 && Topic.m_Sub >= 0)
					s_ClientExtraPage = Topic.m_Sub;
			}
		}
		s_Scroll.End();
	}

	// over everything else
	for(const SFalling &Falling : vFalling)
	{
		const float Fall = std::max(Falling.m_Time - 0.4f, 0.0f);
		CUIRect Rect = Falling.m_Rect;
		Rect.y += Fall * Fall * 600.0f;
		Rect.x += std::sin(Falling.m_Time * 40.0f) * (Fall > 0.0f ? 0.0f : 3.0f) + Fall * 20.0f;
		if(Rect.y > Ui()->Screen()->h)
			continue;
		DoButton_Menu(Falling.m_pButton, Falling.m_pName, 0, &Rect);
		Rect.Draw(ColorRGBA(0.9f, 0.0f, 0.0f, 0.6f), IGraphics::CORNER_ALL, 5.0f);
	}
}

// texture packs for coins
void CMenus::RenderShop(CUIRect MainView)
{
	CShop &Shop = GameClient()->m_Shop;
	static int s_Category = CShop::CATEGORY_GAME;
	static CButtonContainer s_aCategoryButtons[CShop::NUM_CATEGORIES];
	static CButtonContainer s_aPackButtons[CShop::NUM_PACKS];
	static CButtonContainer s_DefaultButton;
	const char *apCategories[CShop::NUM_CATEGORIES] = {"Оружие", "Эмоции", "Частицы", "Интерфейс"};

	CUIRect Row, Button, Label;
	MainView.HSplitTop(24.0f, &Row, &MainView);
	Row.VSplitRight(170.0f, &Row, &Label);
	char aBuf[128];
	str_format(aBuf, sizeof(aBuf), "Монеты: %d", g_Config.m_ClCoins);
	TextRender()->TextColor(1.0f, 0.85f, 0.3f, 1.0f);
	Ui()->DoLabel(&Label, aBuf, 16.0f, TEXTALIGN_MR);
	TextRender()->TextColor(TextRender()->DefaultTextColor());
	const float CategoryWidth = Row.w / CShop::NUM_CATEGORIES;
	for(int i = 0; i < CShop::NUM_CATEGORIES; i++)
	{
		Row.VSplitLeft(CategoryWidth, &Button, &Row);
		Button.VMargin(3.0f, &Button);
		if(DoButton_Menu(&s_aCategoryButtons[i], apCategories[i], s_Category == i, &Button))
			s_Category = i;
	}
	MainView.HSplitTop(8.0f, nullptr, &MainView);
	MainView.HSplitBottom(24.0f, &MainView, &Row);
	Row.VSplitLeft(220.0f, &Button, &Label);
	if(DoButton_Menu(&s_DefaultButton, "Вернуть стандартные", 0, &Button))
		Shop.ApplyDefault(s_Category);
	str_format(aBuf, sizeof(aBuf), "  Удар/хук: +%d, убийство: +%d, череп: +%d", CShop::HIT_REWARD, CShop::KILL_REWARD, CShop::SKULL_REWARD);
	Ui()->DoLabel(&Label, aBuf, 12.0f, TEXTALIGN_ML);

	const int Columns = 3;
	const float CellWidth = MainView.w / Columns;
	const float CellHeight = std::min(MainView.h / 4.0f, 130.0f);
	int Number = 0;
	for(int i = 0; i < CShop::NUM_PACKS; i++)
	{
		const CShop::CPack &Pack = CShop::ms_aPacks[i];
		if(Pack.m_Category != s_Category)
			continue;
		CUIRect Cell = {MainView.x + (Number % Columns) * CellWidth, MainView.y + (Number / Columns) * CellHeight, CellWidth, CellHeight};
		Number++;
		Cell.Margin(4.0f, &Cell);
		Cell.Draw(ColorRGBA(1.0f, 1.0f, 1.0f, 0.1f), IGraphics::CORNER_ALL, 5.0f);
		CUIRect Picture;
		Cell.HSplitBottom(22.0f, &Picture, &Button);
		Picture.Margin(3.0f, &Picture);

		const CShop::EPreview Preview = Shop.Preview(i);
		if(Preview == CShop::EPreview::READY)
		{
			const float Aspect = Pack.m_Category == CShop::CATEGORY_GAME ? 2.0f : 1.0f;
			const float Height = std::min(Picture.h, Picture.w / Aspect);
			Graphics()->TextureSet(Shop.Texture(i));
			Graphics()->WrapClamp();
			Graphics()->QuadsBegin();
			Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
			const IGraphics::CQuadItem Quad(Picture.x + (Picture.w - Height * Aspect) / 2.0f, Picture.y + (Picture.h - Height) / 2.0f, Height * Aspect, Height);
			Graphics()->QuadsDrawTL(&Quad, 1);
			Graphics()->QuadsEnd();
			Graphics()->WrapNormal();
			Graphics()->TextureClear();
		}
		else
		{
			Ui()->DoLabel(&Picture, Preview == CShop::EPreview::LOADING ? "Загрузка..." : "Нет сети", 12.0f, TEXTALIGN_MC);
		}

		if(Preview == CShop::EPreview::FAILED)
			str_copy(aBuf, "Повторить");
		else if(Shop.Applied(i))
			str_format(aBuf, sizeof(aBuf), "%s: стоит", Pack.m_pName);
		else if(Shop.Owned(i))
			str_format(aBuf, sizeof(aBuf), "%s: поставить", Pack.m_pName);
		else
			str_format(aBuf, sizeof(aBuf), "%s: %d монет", Pack.m_pName, Pack.m_Price);
		if(DoButton_Menu(&s_aPackButtons[i], aBuf, Shop.Applied(i), &Button))
		{
			// nothing is bought before the picture has arrived
			if(Preview == CShop::EPreview::FAILED)
				Shop.Retry(i);
			else if(Preview == CShop::EPreview::READY && (Shop.Owned(i) || Shop.Buy(i)))
				Shop.Apply(i);
		}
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
