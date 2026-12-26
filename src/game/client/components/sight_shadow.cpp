#include "sight_shadow.h"

#include <engine/client.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <game/client/gameclient.h>
#include <game/collision.h>

#include <algorithm>
#include <cmath>

static constexpr float TILE = 32.0f;
static constexpr int MAX_TILES = 160;

// walks over all tiles between the eye and the center of the target tile
bool CSightShadow::RayClear(vec2 Eye, int TargetX, int TargetY) const
{
	const float StartX = Eye.x / TILE, StartY = Eye.y / TILE;
	const float DirX = TargetX + 0.5f - StartX, DirY = TargetY + 0.5f - StartY;
	int x = (int)std::floor(StartX), y = (int)std::floor(StartY);
	const int StepX = DirX > 0 ? 1 : -1, StepY = DirY > 0 ? 1 : -1;
	const float DeltaX = DirX != 0.0f ? std::abs(1.0f / DirX) : 1e9f;
	const float DeltaY = DirY != 0.0f ? std::abs(1.0f / DirY) : 1e9f;
	float NextX = DirX > 0 ? (x + 1 - StartX) * DeltaX : (StartX - x) * DeltaX;
	float NextY = DirY > 0 ? (y + 1 - StartY) * DeltaY : (StartY - y) * DeltaY;
	for(int i = 0; i < MAX_TILES * 2; i++)
	{
		if(NextX < NextY)
		{
			NextX += DeltaX;
			x += StepX;
		}
		else
		{
			NextY += DeltaY;
			y += StepY;
		}
		if(x == TargetX && y == TargetY)
			return true;
		if(Collision()->CheckPoint((x + 0.5f) * TILE, (y + 0.5f) * TILE))
			return false;
	}
	return true;
}

void CSightShadow::OnRender()
{
	if(g_Config.m_ClSightShadow <= 0)
		return;
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;
	if(!GameClient()->m_Snap.m_pLocalCharacter)
		return;

	const CScreenRect Previous = Graphics()->GetScreen();
	const vec2 Center = GameClient()->m_Camera.m_Center;
	const CScreenRect World = Graphics()->MapScreenToWorld(Center.x, Center.y, 100.0f, 100.0f, 100.0f, 0, 0, Graphics()->ScreenAspect(), GameClient()->m_Camera.m_Zoom);
	Graphics()->MapScreen(World);

	const int FirstX = (int)std::floor(World.m_TopLeft.x / TILE);
	const int FirstY = (int)std::floor(World.m_TopLeft.y / TILE);
	const int Width = std::min((int)std::floor(World.m_BottomRight.x / TILE) - FirstX + 1, MAX_TILES);
	const int Height = std::min((int)std::floor(World.m_BottomRight.y / TILE) - FirstY + 1, MAX_TILES);
	const vec2 Eye = GameClient()->m_LocalCharacterPos;

	m_vSolid.assign(Width * Height, 0);
	m_vVisible.assign(Width * Height, 0);
	for(int y = 0; y < Height; y++)
	{
		for(int x = 0; x < Width; x++)
		{
			m_vSolid[y * Width + x] = Collision()->CheckPoint((FirstX + x + 0.5f) * TILE, (FirstY + y + 0.5f) * TILE);
			m_vVisible[y * Width + x] = RayClear(Eye, FirstX + x, FirstY + y);
		}
	}

	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	Graphics()->SetColor(0.0f, 0.0f, 0.0f, g_Config.m_ClSightShadow / 100.0f);
	for(int y = 0; y < Height; y++)
	{
		for(int x = 0; x < Width; x++)
		{
			bool Visible = m_vVisible[y * Width + x];
			// a wall is lit if the air next to it is visible
			if(!Visible && m_vSolid[y * Width + x])
			{
				for(int NearY = std::max(y - 1, 0); NearY <= std::min(y + 1, Height - 1); NearY++)
					for(int NearX = std::max(x - 1, 0); NearX <= std::min(x + 1, Width - 1); NearX++)
						if(!m_vSolid[NearY * Width + NearX] && m_vVisible[NearY * Width + NearX])
							Visible = true;
			}
			if(!Visible)
			{
				const IGraphics::CQuadItem Quad((FirstX + x) * TILE, (FirstY + y) * TILE, TILE, TILE);
				Graphics()->QuadsDrawTL(&Quad, 1);
			}
		}
	}
	Graphics()->QuadsEnd();
	Graphics()->MapScreen(Previous);
}
