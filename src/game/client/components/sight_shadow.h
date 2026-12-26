#ifndef GAME_CLIENT_COMPONENTS_SIGHT_SHADOW_H
#define GAME_CLIENT_COMPONENTS_SIGHT_SHADOW_H

#include <base/vmath.h>

#include <game/client/component.h>

// Darkens everything which the own tee cannot see because solid blocks are in the way.
class CSightShadow : public CComponent
{
	bool IsActive() const;
	// distance from the eye along Dir to the first solid tile, or MaxDistance.
	// With BehindWall it returns where the ray leaves that wall again.
	float CastRay(vec2 Eye, vec2 Dir, float MaxDistance, bool BehindWall) const;

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnRender() override;
	// true if the shadow is enabled and solid blocks are between the own tee and Pos
	bool IsHidden(vec2 Pos) const;
};

#endif
