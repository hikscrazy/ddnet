#ifndef GAME_CLIENT_COMPONENTS_COLONIZATION_H
#define GAME_CLIENT_COMPONENTS_COLONIZATION_H

#include <engine/graphics.h>

#include <game/client/component.h>

// Joke mode: draws a cat over all tiles and tees.
class CColonization : public CComponent
{
	IGraphics::CTextureHandle m_Cat;
	IGraphics::CTextureHandle m_Badge;

public:
	IGraphics::CTextureHandle CatTexture() const { return m_Cat; }
	IGraphics::CTextureHandle BadgeTexture() const { return m_Badge; }
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnRender() override;
};

#endif
