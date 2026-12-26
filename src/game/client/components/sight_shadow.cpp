#include "sight_shadow.h"

#include <base/math.h>

#include <engine/client.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <game/client/gameclient.h>
#include <game/collision.h>

#include <algorithm>
#include <cmath>

static constexpr float TILE = 32.0f;
static constexpr int NUM_RAYS = 1440;
static constexpr float SOFT_EDGE = 6.0f;

bool CSightShadow::IsActive() const
{
	if(g_Config.m_ClSightShadow <= 0)
		return false;
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return false;
	return GameClient()->m_Snap.m_pLocalCharacter != nullptr;
}

float CSightShadow::CastRay(vec2 Eye, vec2 Dir, float MaxDistance, bool BehindWall) const
{
	bool InWall = false;
	// walk over all tiles which the ray crosses
	int x = (int)std::floor(Eye.x / TILE), y = (int)std::floor(Eye.y / TILE);
	const int StepX = Dir.x > 0 ? 1 : -1, StepY = Dir.y > 0 ? 1 : -1;
	const float DeltaX = Dir.x != 0.0f ? std::abs(TILE / Dir.x) : 1e9f;
	const float DeltaY = Dir.y != 0.0f ? std::abs(TILE / Dir.y) : 1e9f;
	float NextX = (Dir.x > 0 ? (x + 1) - Eye.x / TILE : Eye.x / TILE - x) * DeltaX;
	float NextY = (Dir.y > 0 ? (y + 1) - Eye.y / TILE : Eye.y / TILE - y) * DeltaY;
	while(true)
	{
		float Distance;
		if(NextX < NextY)
		{
			Distance = NextX;
			NextX += DeltaX;
			x += StepX;
		}
		else
		{
			Distance = NextY;
			NextY += DeltaY;
			y += StepY;
		}
		if(Distance >= MaxDistance)
			return MaxDistance;
		const bool Solid = Collision()->CheckPoint((x + 0.5f) * TILE, (y + 0.5f) * TILE);
		if(Solid && !BehindWall)
			return Distance;
		if(InWall && !Solid)
			return Distance;
		InWall = InWall || Solid;
	}
}

bool CSightShadow::IsHidden(vec2 Pos) const
{
	if(!IsActive())
		return false;
	const vec2 Eye = GameClient()->m_LocalCharacterPos;
	const float Length = distance(Eye, Pos);
	if(Length < TILE)
		return false;
	return CastRay(Eye, (Pos - Eye) / Length, Length, false) < Length;
}

void CSightShadow::OnRender()
{
	if(!IsActive())
		return;

	const CScreenRect Previous = Graphics()->GetScreen();
	const vec2 Center = GameClient()->m_Camera.m_Center;
	const CScreenRect World = Graphics()->MapScreenToWorld(Center.x, Center.y, 100.0f, 100.0f, 100.0f, 0, 0, Graphics()->ScreenAspect(), GameClient()->m_Camera.m_Zoom);
	Graphics()->MapScreen(World);

	const vec2 Eye = GameClient()->m_LocalCharacterPos;
	// long enough to reach behind every corner of the screen
	const float FarX = std::max(std::abs(Eye.x - World.m_TopLeft.x), std::abs(Eye.x - World.m_BottomRight.x));
	const float FarY = std::max(std::abs(Eye.y - World.m_TopLeft.y), std::abs(Eye.y - World.m_BottomRight.y));
	const float Far = length(vec2(FarX, FarY)) + 2.0f * TILE;

	const ColorRGBA Dark(0.0f, 0.0f, 0.0f, g_Config.m_ClSightShadow / 100.0f);
	const ColorRGBA Clear(0.0f, 0.0f, 0.0f, 0.0f);

	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	vec2 PrevDir(1.0f, 0.0f);
	float PrevStart = CastRay(Eye, PrevDir, Far, true);
	for(int i = 1; i <= NUM_RAYS; i++)
	{
		const float Angle = 2.0f * pi * i / NUM_RAYS;
		const vec2 Dir(std::cos(Angle), std::sin(Angle));
		const float Start = CastRay(Eye, Dir, Far, true);
		if(PrevStart < Far || Start < Far)
		{
			const vec2 A = Eye + PrevDir * PrevStart;
			const vec2 B = Eye + Dir * Start;
			const vec2 SoftA = A + PrevDir * SOFT_EDGE;
			const vec2 SoftB = B + Dir * SOFT_EDGE;

			Graphics()->SetColor4(Clear, Clear, Dark, Dark);
			const IGraphics::CFreeformItem Edge(A, B, SoftA, SoftB);
			Graphics()->QuadsDrawFreeform(&Edge, 1);

			Graphics()->SetColor4(Dark, Dark, Dark, Dark);
			const IGraphics::CFreeformItem Shadow(SoftA, SoftB, Eye + PrevDir * (Far + 2.0f * TILE), Eye + Dir * (Far + 2.0f * TILE));
			Graphics()->QuadsDrawFreeform(&Shadow, 1);
		}
		PrevDir = Dir;
		PrevStart = Start;
	}
	Graphics()->QuadsEnd();
	Graphics()->MapScreen(Previous);
}
