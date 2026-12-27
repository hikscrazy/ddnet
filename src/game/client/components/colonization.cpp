#include "colonization.h"

#include <engine/client.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/storage.h>

#include <game/client/gameclient.h>
#include <game/collision.h>

#include <cmath>

void CColonization::OnInit()
{
	m_Cat = Graphics()->LoadTexture("colonization.png", IStorage::TYPE_ALL);
	m_Badge = Graphics()->LoadTexture("cat_badge.png", IStorage::TYPE_ALL);
}

void CColonization::OnRender()
{
	if(!g_Config.m_ClColonization)
		return;
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;

	const CScreenRect Previous = Graphics()->GetScreen();
	const vec2 Center = GameClient()->m_Camera.m_Center;
	const CScreenRect World = Graphics()->MapScreenToWorld(Center.x, Center.y, 100.0f, 100.0f, 100.0f, 0, 0, Graphics()->ScreenAspect(), GameClient()->m_Camera.m_Zoom);
	Graphics()->MapScreen(World);

	Graphics()->TextureSet(m_Cat);
	Graphics()->QuadsBegin();
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);

	// all tiles of the game layer
	for(int y = (int)std::floor(World.m_TopLeft.y / 32.0f); y * 32.0f < World.m_BottomRight.y; y++)
	{
		for(int x = (int)std::floor(World.m_TopLeft.x / 32.0f); x * 32.0f < World.m_BottomRight.x; x++)
		{
			const int Index = Collision()->GetPureMapIndex((x + 0.5f) * 32.0f, (y + 0.5f) * 32.0f);
			if(Collision()->GetTileIndex(Index) == 0)
				continue;
			const IGraphics::CQuadItem Quad(x * 32.0f, y * 32.0f, 32.0f, 32.0f);
			Graphics()->QuadsDrawTL(&Quad, 1);
		}
	}

	// all tees
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		if(!GameClient()->m_Snap.m_aCharacters[i].m_Active)
			continue;
		const vec2 Pos = GameClient()->m_aClients[i].m_RenderPos;
		const IGraphics::CQuadItem Quad(Pos.x - 32.0f, Pos.y - 32.0f, 64.0f, 64.0f);
		Graphics()->QuadsDrawTL(&Quad, 1);
	}

	Graphics()->QuadsEnd();
	Graphics()->MapScreen(Previous);
}
