#include "shop.h"

#include <base/io.h>
#include <base/math.h>
#include <base/str.h>

#include <engine/client.h>
#include <engine/engine.h>
#include <engine/graphics.h>
#include <engine/http.h>
#include <engine/shared/config.h>
#include <engine/storage.h>
#include <engine/textrender.h>

#include <generated/protocol.h>

#include <game/client/gameclient.h>
#include <game/collision.h>

#include <algorithm>

// community made textures, https://github.com/Zytsen/ddnet-assets
static const char *const SHOP_URL = "https://raw.githubusercontent.com/Zytsen/ddnet-assets/94ad8b457b150c80e62a7028ac5b5194f605ec3d";
static const char *const CATEGORY_NAMES[CShop::NUM_CATEGORIES] = {"game", "emoticons", "particles", "hud"};

const CShop::CPack CShop::ms_aPacks[CShop::NUM_PACKS] = {
	{CShop::CATEGORY_GAME, "1000043010", "Зелёный неон", 600},
	{CShop::CATEGORY_GAME, "0uamneb", "Голубой Mad", 500},
	{CShop::CATEGORY_GAME, "ahl_akglowpinky", "Розовое сияние", 700},
	{CShop::CATEGORY_GAME, "aoe", "Огненный", 400},
	{CShop::CATEGORY_GAME, "c_noesisblue_edit", "Синий Noesis", 650},
	{CShop::CATEGORY_GAME, "gplden", "Золотой", 1000},
	{CShop::CATEGORY_GAME, "purple_haze", "Фиолетовый туман", 800},
	{CShop::CATEGORY_GAME, "krutoi_random_pack_by_leo_4_0", "Набор Leo", 900},
	{CShop::CATEGORY_GAME, "star_skin", "Сладкий", 550},
	{CShop::CATEGORY_GAME, "special4rainmiku", "Дождливый", 850},
	{CShop::CATEGORY_GAME, "bao", "Тактический", 450},
	{CShop::CATEGORY_GAME, "white_by_cn4ik", "Белый", 300},
	{CShop::CATEGORY_EMOTICONS, "bubbles", "Пузыри", 150},
	{CShop::CATEGORY_EMOTICONS, "meme", "Мемы", 200},
	{CShop::CATEGORY_EMOTICONS, "neon_ver2", "Неон", 350},
	{CShop::CATEGORY_EMOTICONS, "animaljam", "Зверята", 250},
	{CShop::CATEGORY_EMOTICONS, "blackmarta", "Чёрные коты", 300},
	{CShop::CATEGORY_EMOTICONS, "aihei", "Колобки", 100},
	{CShop::CATEGORY_PARTICLES, "goldparticles", "Золото", 400},
	{CShop::CATEGORY_PARTICLES, "mainecraft_particle", "Кубики", 200},
	{CShop::CATEGORY_PARTICLES, "purple_bunny_particle", "Зайка", 250},
	{CShop::CATEGORY_PARTICLES, "violetmed", "Фиолетовые", 150},
	{CShop::CATEGORY_PARTICLES, "white_particles", "Белые", 50},
	{CShop::CATEGORY_PARTICLES, "pixel_particles", "Пиксели", 300},
	{CShop::CATEGORY_HUD, "greeney22", "Зелёный", 100},
	{CShop::CATEGORY_HUD, "gbluee", "Голубой", 150},
	{CShop::CATEGORY_HUD, "hud_mono_2025", "Монохром", 50},
};

void CShop::OnInit()
{
	m_SkullTexture = Graphics()->LoadTexture("hik_skull.png", IStorage::TYPE_ALL);
}

void CShop::OnMapLoad()
{
	m_vSkulls.clear();
	m_NextSkull = 0.0f;
}

void CShop::OnReset()
{
	m_LastAttackTick = -1;
	m_LastHooked = -1;
	m_RewardTime = -10.0f;
}

void CShop::AddCoins(int Coins)
{
	g_Config.m_ClCoins = std::min(g_Config.m_ClCoins + Coins, 1000000000);
	m_Reward = Coins;
	m_RewardTime = Client()->GlobalTime();
}

void CShop::OnKill(int Killer, int Victim, int Weapon)
{
	if(Client()->State() != IClient::STATE_ONLINE || Weapon == WEAPON_GAME || Weapon == WEAPON_SELF)
		return;
	const int Local = GameClient()->m_Snap.m_LocalClientId;
	// killing the own dummy does not count
	if(Local < 0 || Killer != Local || Victim < 0 || Own(Victim))
		return;
	AddCoins(KILL_REWARD);
}

bool CShop::Own(int ClientId) const
{
	return ClientId == GameClient()->m_Snap.m_LocalClientId || ClientId == GameClient()->m_aLocalIds[0] || (Client()->DummyConnected() && ClientId == GameClient()->m_aLocalIds[1]);
}

bool CShop::Owned(int Pack) const
{
	return (g_Config.m_ClShopOwned >> Pack) & 1;
}

bool CShop::Applied(int Pack) const
{
	const char *apCurrent[NUM_CATEGORIES] = {g_Config.m_ClAssetGame, g_Config.m_ClAssetEmoticons, g_Config.m_ClAssetParticles, g_Config.m_ClAssetHud};
	char aName[64];
	str_format(aName, sizeof(aName), "hik_%s", ms_aPacks[Pack].m_pFile);
	return str_comp(apCurrent[ms_aPacks[Pack].m_Category], aName) == 0;
}

void CShop::CachePath(int Pack, char *pBuffer, int BufferSize)
{
	str_format(pBuffer, BufferSize, "hik_shop/%s_%s.png", CATEGORY_NAMES[ms_aPacks[Pack].m_Category], ms_aPacks[Pack].m_pFile);
}

CShop::EPreview CShop::Preview(int Pack)
{
	if(m_aTextures[Pack].IsValid() && !m_aTextures[Pack].IsNullTexture())
		return EPreview::READY;
	if(m_aFailed[Pack])
		return EPreview::FAILED;

	char aPath[IO_MAX_PATH_LENGTH];
	CachePath(Pack, aPath, sizeof(aPath));
	if(m_apRequests[Pack])
	{
		if(!m_apRequests[Pack]->Done())
			return EPreview::LOADING;
		const bool Success = m_apRequests[Pack]->State() == EHttpState::DONE;
		m_apRequests[Pack] = nullptr;
		if(!Success)
		{
			m_aFailed[Pack] = true;
			return EPreview::FAILED;
		}
	}
	else if(!Storage()->FileExists(aPath, IStorage::TYPE_SAVE))
	{
		char aUrl[256];
		str_format(aUrl, sizeof(aUrl), "%s/%s/%s.png", SHOP_URL, CATEGORY_NAMES[ms_aPacks[Pack].m_Category], ms_aPacks[Pack].m_pFile);
		Storage()->CreateFolder("hik_shop", IStorage::TYPE_SAVE);
		m_apRequests[Pack] = HttpGetFile(aUrl, Storage(), aPath, IStorage::TYPE_SAVE);
		Http()->Run(m_apRequests[Pack]);
		return EPreview::LOADING;
	}

	m_aTextures[Pack] = Graphics()->LoadTexture(aPath, IStorage::TYPE_SAVE);
	if(!m_aTextures[Pack].IsValid() || m_aTextures[Pack].IsNullTexture())
	{
		Storage()->RemoveFile(aPath, IStorage::TYPE_SAVE);
		m_aFailed[Pack] = true;
		return EPreview::FAILED;
	}
	return EPreview::READY;
}

void CShop::Retry(int Pack)
{
	m_aFailed[Pack] = false;
	m_aTextures[Pack] = IGraphics::CTextureHandle();
}

bool CShop::Buy(int Pack)
{
	if(Owned(Pack) || g_Config.m_ClCoins < ms_aPacks[Pack].m_Price)
		return false;
	g_Config.m_ClCoins -= ms_aPacks[Pack].m_Price;
	g_Config.m_ClShopOwned |= 1 << Pack;
	return true;
}

void CShop::LoadCategory(int Category, const char *pName)
{
	if(Category == CATEGORY_GAME)
	{
		str_copy(g_Config.m_ClAssetGame, pName);
		GameClient()->LoadGameSkin(pName);
	}
	else if(Category == CATEGORY_EMOTICONS)
	{
		str_copy(g_Config.m_ClAssetEmoticons, pName);
		GameClient()->LoadEmoticonsSkin(pName);
	}
	else if(Category == CATEGORY_PARTICLES)
	{
		str_copy(g_Config.m_ClAssetParticles, pName);
		GameClient()->LoadParticlesSkin(pName);
	}
	else
	{
		str_copy(g_Config.m_ClAssetHud, pName);
		GameClient()->LoadHudSkin(pName);
	}
}

// copies the downloaded picture to the assets of the game and uses it
void CShop::Apply(int Pack)
{
	if(!Owned(Pack))
		return;
	const CPack &Info = ms_aPacks[Pack];
	char aSource[IO_MAX_PATH_LENGTH];
	CachePath(Pack, aSource, sizeof(aSource));
	void *pData = nullptr;
	unsigned Size = 0;
	if(!Storage()->ReadFile(aSource, IStorage::TYPE_SAVE, &pData, &Size))
		return;
	char aFolder[64], aPath[IO_MAX_PATH_LENGTH], aName[64];
	str_format(aFolder, sizeof(aFolder), "assets/%s", CATEGORY_NAMES[Info.m_Category]);
	str_format(aName, sizeof(aName), "hik_%s", Info.m_pFile);
	str_format(aPath, sizeof(aPath), "%s/%s.png", aFolder, aName);
	Storage()->CreateFolder("assets", IStorage::TYPE_SAVE);
	Storage()->CreateFolder(aFolder, IStorage::TYPE_SAVE);
	IOHANDLE File = Storage()->OpenFile(aPath, IOFLAG_WRITE, IStorage::TYPE_SAVE);
	if(File)
	{
		io_write(File, pData, Size);
		io_close(File);
		LoadCategory(Info.m_Category, aName);
	}
	free(pData);
}

void CShop::ApplyDefault(int Category)
{
	LoadCategory(Category, "default");
}

// skulls in random places of the map, a hammer hit breaks them
void CShop::OnRender()
{
	if(Client()->State() != IClient::STATE_ONLINE)
		return;
	const float Now = Client()->GlobalTime();
	const CNetObj_Character *pCharacter = GameClient()->m_Snap.m_pLocalCharacter;
	if(pCharacter)
	{
		const vec2 Tee = GameClient()->m_LocalCharacterPos;
		if(m_NextSkull <= 0.0f)
			m_NextSkull = Now + 15.0f + random_float() * 30.0f;
		const int Whole = std::count_if(m_vSkulls.begin(), m_vSkulls.end(), [](const CSkull &Skull) { return Skull.m_Broken <= 0.0f; });
		if(Now >= m_NextSkull && Whole < 3)
		{
			std::vector<vec2> vSpots;
			GameClient()->m_Horror.FindSpots(vSpots, 10, 60);
			if(!vSpots.empty())
				m_vSkulls.push_back({vSpots[std::min((size_t)(random_float() * vSpots.size()), vSpots.size() - 1)], 0.0f});
			m_NextSkull = Now + 45.0f + random_float() * 75.0f;
		}

		// the values of the other tee must not count after switching to the dummy
		if(m_LastDummy != g_Config.m_ClDummy)
		{
			m_LastDummy = g_Config.m_ClDummy;
			m_LastAttackTick = -1;
			m_LastHooked = pCharacter->m_HookedPlayer;
		}

		// hooking another tee
		if(pCharacter->m_HookedPlayer >= 0 && pCharacter->m_HookedPlayer != m_LastHooked && !Own(pCharacter->m_HookedPlayer))
			AddCoins(HIT_REWARD);
		m_LastHooked = pCharacter->m_HookedPlayer;

		// a new hit with the hammer
		if(pCharacter->m_Weapon == WEAPON_HAMMER && pCharacter->m_AttackTick != m_LastAttackTick && m_LastAttackTick >= 0)
		{
			const vec2 Aim = GameClient()->m_Controls.m_aMousePos[g_Config.m_ClDummy];
			const vec2 Hit = Tee + (length(Aim) > 0.1f ? normalize(Aim) : vec2(1.0f, 0.0f)) * 21.0f;
			for(CSkull &Skull : m_vSkulls)
			{
				if(Skull.m_Broken <= 0.0f && distance(Hit, Skull.m_Pos) < 48.0f)
				{
					Skull.m_Broken = Now;
					AddCoins(SKULL_REWARD);
					GameClient()->m_Horror.PlayCrack(0.8f);
				}
			}
			for(int i = 0; i < MAX_CLIENTS; i++)
			{
				const auto &Other = GameClient()->m_Snap.m_aCharacters[i];
				if(Other.m_Active && !Own(i) && distance(Hit, vec2(Other.m_Cur.m_X, Other.m_Cur.m_Y)) < 46.0f)
				{
					AddCoins(HIT_REWARD);
					break;
				}
			}
		}
		m_LastAttackTick = pCharacter->m_AttackTick;
	}
	m_vSkulls.erase(std::remove_if(m_vSkulls.begin(), m_vSkulls.end(), [&](const CSkull &Skull) { return Skull.m_Broken > 0.0f && Now - Skull.m_Broken > 0.8f; }), m_vSkulls.end());
	if(m_vSkulls.empty())
		return;

	const CScreenRect Previous = Graphics()->GetScreen();
	const vec2 Center = GameClient()->m_Camera.m_Center;
	Graphics()->MapScreen(Graphics()->MapScreenToWorld(Center.x, Center.y, 100.0f, 100.0f, 100.0f, 0, 0, Graphics()->ScreenAspect(), GameClient()->m_Camera.m_Zoom));
	Graphics()->TextureSet(m_SkullTexture);
	Graphics()->WrapClamp();
	Graphics()->QuadsBegin();
	for(const CSkull &Skull : m_vSkulls)
	{
		if(Skull.m_Broken <= 0.0f)
		{
			Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
			Graphics()->QuadsSetSubset(0.0f, 0.0f, 1.0f, 1.0f);
			const IGraphics::CQuadItem Quad(Skull.m_Pos.x - 24.0f, Skull.m_Pos.y - 28.0f, 48.0f, 48.0f);
			Graphics()->QuadsDrawTL(&Quad, 1);
			continue;
		}
		// four pieces fly apart
		const float Age = Now - Skull.m_Broken;
		Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f - Age / 0.8f);
		for(int i = 0; i < 4; i++)
		{
			const float x = i % 2, y = i / 2;
			Graphics()->QuadsSetSubset(x * 0.5f, y * 0.5f, x * 0.5f + 0.5f, y * 0.5f + 0.5f);
			const IGraphics::CQuadItem Quad(Skull.m_Pos.x - 24.0f + x * 24.0f + (x * 2.0f - 1.0f) * Age * 90.0f, Skull.m_Pos.y - 28.0f + y * 24.0f + (y * 2.0f - 1.5f) * Age * 80.0f + Age * Age * 260.0f, 24.0f, 24.0f);
			Graphics()->QuadsDrawTL(&Quad, 1);
		}
	}
	Graphics()->QuadsEnd();
	Graphics()->WrapNormal();
	Graphics()->MapScreen(Previous);
}

void CShop::RenderHud(float Width, float Height)
{
	// a coin and the number of them, below the upper edge on the left
	const float x = 5.0f;
	const float y = Height * 0.17f;
	Graphics()->DrawRect(x, y, 9.0f, 9.0f, ColorRGBA(0.75f, 0.5f, 0.05f, 1.0f), IGraphics::CORNER_ALL, 4.5f);
	Graphics()->DrawRect(x + 1.5f, y + 1.5f, 6.0f, 6.0f, ColorRGBA(1.0f, 0.82f, 0.2f, 1.0f), IGraphics::CORNER_ALL, 3.0f);
	char aBuf[32];
	str_format(aBuf, sizeof(aBuf), "%d", g_Config.m_ClCoins);
	TextRender()->TextColor(1.0f, 0.85f, 0.3f, 1.0f);
	TextRender()->Text(x + 12.0f, y + 0.5f, 8.0f, aBuf);
	const float Age = Client()->GlobalTime() - m_RewardTime;
	if(Age < 1.5f)
	{
		str_format(aBuf, sizeof(aBuf), "+%d", m_Reward);
		TextRender()->TextColor(0.4f, 1.0f, 0.4f, std::min(1.5f - Age, 1.0f));
		TextRender()->Text(x + 12.0f, y + 10.0f + Age * 6.0f, 8.0f, aBuf);
	}
	TextRender()->TextColor(TextRender()->DefaultTextColor());
}
