/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include "menus.h"

#include <base/dbg.h>
#include <base/math.h>
#include <base/str.h>

#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <game/client/components/menu_background.h>
#include <game/client/gameclient.h>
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
	static CButtonContainer s_aPageButtons[8];
	const char *apPages[8] = {"Визуалы", "Настройки", "Оптимизация", "Рофлы", "Авторы", "Прочее", "Погода", "Автоответы"};

	CUIRect Bar, Button, Option;
	MainView.HSplitTop(28.0f, &Bar, &MainView);
	const float Width = Bar.w / 8.0f;
	for(int i = 0; i < 8; i++)
	{
		Bar.VSplitLeft(Width, &Button, &Bar);
		Button.VMargin(3.0f, &Button);
		if(DoButton_Menu(&s_aPageButtons[i], apPages[i], s_Page == i, &Button))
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
	else if(s_Page == 6)
	{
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
		static CButtonContainer s_aWeatherButtons[4];
		const char *apWeather[4] = {"Дождь", "Снег", "Солнце", "Молния"};
		const auto &&Choice = [&](CButtonContainer *pButtons, const char **ppNames, int *pValue) {
			Row();
			int Chosen = -1;
			CUIRect Rest = Option;
			for(int i = 0; i < 4; i++)
			{
				Rest.VSplitLeft(Option.w / 4.0f, &Button, &Rest);
				Button.VMargin(3.0f, &Button);
				if(DoButton_Menu(&pButtons[i], ppNames[i], *pValue == i, &Button))
					Chosen = *pValue = i;
			}
			return Chosen;
		};
		Choice(s_aWeatherButtons, apWeather, &s_Weather);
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
		else
		{
			CheckBox(&g_Config.m_ClFreezeLightning, "Молния при заморозке");
			Slider(&g_Config.m_ClLightningStrength, "Сила молнии", 1, 10);
			Slider(&g_Config.m_ClLightningHue, "Цвет молнии", 0, 360);
			Slider(&g_Config.m_ClLightningBrightness, "Яркость", 0, 100);
			Slider(&g_Config.m_ClLightningFlash, "Вспышка", 0, 100);
		}
	}
	else if(s_Page == 7)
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

		static CButtonContainer s_aRemoveButtons[CChat::MAX_AUTO_REPLIES];
		int Remove = -1;
		for(int i = 0; i < (int)GameClient()->m_Chat.AutoReplies().size(); i++)
		{
			const auto &Reply = GameClient()->m_Chat.AutoReplies()[i];
			MainView.HSplitTop(22.0f, &Option, &MainView);
			MainView.HSplitTop(4.0f, nullptr, &MainView);
			Option.VSplitRight(100.0f, &Option, &Button);
			char aBuf[256];
			str_format(aBuf, sizeof(aBuf), "%s - %s", Reply.m_Word.c_str(), Reply.m_Answer.c_str());
			SLabelProperties Props;
			Props.m_MaxWidth = Option.w;
			Props.m_EllipsisAtEnd = true;
			Ui()->DoLabel(&Option, aBuf, 14.0f, TEXTALIGN_ML, Props);
			if(DoButton_Menu(&s_aRemoveButtons[i], "Удалить", 0, &Button))
				Remove = i;
		}
		GameClient()->m_Chat.RemoveAutoReply(Remove);
	}
	else if(s_Page == 5)
	{
		NextRow();
		if(DoButton_CheckBox(&g_Config.m_ClLocalAutoFire, "Автострельба пистолетом (DDRace)", g_Config.m_ClLocalAutoFire, &Option))
			g_Config.m_ClLocalAutoFire ^= 1;
		NextRow();
		if(DoButton_CheckBox(&g_Config.m_ClChatBubbles, "Сообщения над игроками", g_Config.m_ClChatBubbles, &Option))
			g_Config.m_ClChatBubbles ^= 1;
		NextRow();
		if(DoButton_CheckBox(&g_Config.m_ClLightningKill, "Молния может убить (1% в дождь)", g_Config.m_ClLightningKill, &Option))
			g_Config.m_ClLightningKill ^= 1;
	}
	else
	{
		NextRow();
		Ui()->DoLabel(&Option, "клиент от: enterly1209-tg (enterSON1209-ddnet)", 16.0f, TEXTALIGN_MC);
		NextRow();
		Ui()->DoLabel(&Option, "FAT: добавил колонизацию.", 16.0f, TEXTALIGN_MC);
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
	MainView.VSplitRight(120.0f, &MainView, &TabBar);
	MainView.Draw(ms_ColorTabbarActive, IGraphics::CORNER_B, 10.0f);
	MainView.Margin(20.0f, &MainView);

	const bool NeedRestart = m_NeedRestartGraphics || m_NeedRestartSound || m_NeedRestartUpdate;
	if(NeedRestart)
	{
		MainView.HSplitBottom(20.0f, &MainView, &RestartBar);
		MainView.HSplitBottom(10.0f, &MainView, nullptr);
	}

	TabBar.HSplitTop(50.0f, &Button, &TabBar);
	Button.Draw(ms_ColorTabbarActive, IGraphics::CORNER_BR, 10.0f);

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
 "MENU"};
	static CButtonContainer s_aTabButtons[SETTINGS_LENGTH];

	for(int i = 0; i < SETTINGS_LENGTH; i++)
	{
		TabBar.HSplitTop(10.0f, nullptr, &TabBar);
		TabBar.HSplitTop(26.0f, &Button, &TabBar);
		if(DoButton_MenuTab(&s_aTabButtons[i], apTabs[i], g_Config.m_UiSettingsPage == i, &Button, IGraphics::CORNER_R, &m_aAnimatorsSettingsTab[i]))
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
