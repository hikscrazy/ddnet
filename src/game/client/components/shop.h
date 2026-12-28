#ifndef GAME_CLIENT_COMPONENTS_SHOP_H
#define GAME_CLIENT_COMPONENTS_SHOP_H

#include <base/vmath.h>

#include <engine/graphics.h>

#include <game/client/component.h>

#include <memory>
#include <vector>

class IHttpRequest;

// Coins for kills and broken skulls, and a shop of texture packs for them.
class CShop : public CComponent
{
public:
	enum
	{
		CATEGORY_GAME = 0,
		CATEGORY_EMOTICONS,
		CATEGORY_PARTICLES,
		CATEGORY_HUD,
		NUM_CATEGORIES,
	};
	static constexpr int KILL_REWARD = 10;
	static constexpr int SKULL_REWARD = 30;
	static constexpr int HIT_REWARD = 3;
	static constexpr int FIGURE_REWARD = 5;

	struct CPack
	{
		int m_Category;
		const char *m_pFile;
		const char *m_pName;
		int m_Price;
	};
	// the position in this list is the bit in cl_shop_owned
	static constexpr int NUM_PACKS = 27;
	static const CPack ms_aPacks[NUM_PACKS];

	enum class EPreview
	{
		LOADING,
		READY,
		FAILED,
	};

	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnMapLoad() override;
	void OnReset() override;
	void OnRender() override;

	// coin counter and rewards on the screen
	void RenderHud(float Width, float Height);
	void OnKill(int Killer, int Victim, int Weapon);

	bool Owned(int Pack) const;
	bool Applied(int Pack) const;
	// downloads the picture of the pack if needed
	EPreview Preview(int Pack);
	IGraphics::CTextureHandle Texture(int Pack) const { return m_aTextures[Pack]; }
	void Retry(int Pack);
	bool Buy(int Pack);
	void Apply(int Pack);
	void ApplyDefault(int Category);
	void AddCoins(int Coins);

private:
	struct CSkull
	{
		vec2 m_Pos;
		float m_Broken; // 0 = whole, otherwise the time it was broken
	};
	std::vector<CSkull> m_vSkulls;
	float m_NextSkull = 0.0f;
	int m_LastAttackTick = -1;
	int m_LastHooked = -1;
	int m_LastDummy = 0;
	IGraphics::CTextureHandle m_SkullTexture;

	float m_RewardTime = -10.0f;
	int m_Reward = 0;

	std::shared_ptr<IHttpRequest> m_apRequests[NUM_PACKS];
	IGraphics::CTextureHandle m_aTextures[NUM_PACKS];
	bool m_aFailed[NUM_PACKS] = {false};

	bool Own(int ClientId) const;
	void LoadCategory(int Category, const char *pName);
	static void CachePath(int Pack, char *pBuffer, int BufferSize);
};

#endif
