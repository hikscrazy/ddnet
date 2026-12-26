#ifndef GAME_CLIENT_COMPONENTS_SIGHT_SHADOW_H
#define GAME_CLIENT_COMPONENTS_SIGHT_SHADOW_H

#include <base/vmath.h>

#include <game/client/component.h>

#include <vector>

// Darkens the tiles which the own tee cannot see because solid blocks are in the way.
class CSightShadow : public CComponent
{
	std::vector<unsigned char> m_vSolid;
	std::vector<unsigned char> m_vVisible;

	bool RayClear(vec2 Eye, int TargetX, int TargetY) const;

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnRender() override;
};

#endif
