#ifndef GAME_CLIENT_COMPONENTS_MUSIC_PLAYER_H
#define GAME_CLIENT_COMPONENTS_MUSIC_PLAYER_H

#include <engine/input.h>

#include <game/client/component.h>

#include <string>
#include <vector>

// Plays the music from the folder HIKclient, with a small player on top of the screen.
// The playing itself is done by the Android MediaPlayer, see ClientActivity.java.
class CMusicPlayer : public CComponent
{
	std::vector<std::string> m_vTracks; // in the order of playing
	int m_Current = -1;
	int m_Volume = -1; // last one which was set
	bool m_Paused = false;
	std::vector<IInput::CTouchFinger> m_vHeldFingers; // started on the player
	std::vector<IInput::CTouchFinger> m_vSeenFingers; // down in the last frame

	float m_JoinTime = -1.0f; // for the breaking player of the scary mode
	bool m_Cracked = false;
	void RenderBreaking();
	void LoadOrder(std::vector<std::string> &vOrder);
	void SaveOrder();
	bool Visible() const;
	void Layout(float &Left, float &Width) const;
	void Press(int Button);

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnUpdate() override;
	void OnRender() override;
	bool OnTouchState(std::vector<IInput::CTouchFingerState> &vTouchFingerStates) override;

	const std::vector<std::string> &Tracks() const { return m_vTracks; }
	int Current() const { return m_Current; }
	bool HasAccess() const;
	void RequestAccess();
	void Refresh();
	void Play(int Index);
	void TogglePause();
	void Stop();
	void Skip(int Direction);
	void Shuffle();
	void Move(int Index, int Direction);
};

#endif
