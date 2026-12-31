#include "voice_chat.h"

#include <base/math.h>
#include <base/net.h>
#include <base/secure.h>
#include <base/str.h>
#include <base/mem.h>

#include <engine/client.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/sound.h>
#include <engine/textrender.h>

#include <game/client/gameclient.h>

#include <SDL.h>
#include <opus.h>
#if defined(CONF_PLATFORM_ANDROID)
#include <SDL_system.h>
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <deque>
#include <mutex>
#include <string>
#include <thread>

static constexpr int SAMPLE_RATE = 48000;
static constexpr int FRAME_SIZE = SAMPLE_RATE / 25; // 40 ms
static constexpr int HEADER_SIZE = 10; // version, sender, sequence, client id
static constexpr int MAX_PACKET = 600;
static constexpr float BUTTON_RADIUS = 15.0f;

// shared with the network thread, which lives until Stop is set
struct SVoiceNet
{
	std::mutex m_Mutex;
	std::deque<std::vector<unsigned char>> m_Out;
	std::deque<std::vector<unsigned char>> m_In;
	std::atomic<bool> m_Stop{false};
	std::atomic<bool> m_Connected{false};
	std::string m_Host;
	int m_Port = 1883;
	std::string m_Topic;
};

// MQTT 3.1.1: one byte type, variable length, body
static bool SendPacket(NETSOCKET Socket, unsigned char Type, const std::vector<unsigned char> &vBody)
{
	std::vector<unsigned char> vPacket = {Type};
	size_t Length = vBody.size();
	do
	{
		unsigned char Byte = Length % 128;
		Length /= 128;
		vPacket.push_back(Byte | (Length ? 128 : 0));
	} while(Length);
	vPacket.insert(vPacket.end(), vBody.begin(), vBody.end());
	size_t Sent = 0;
	while(Sent < vPacket.size())
	{
		const int Result = net_tcp_send(Socket, vPacket.data() + Sent, vPacket.size() - Sent);
		if(Result <= 0)
			return false;
		Sent += Result;
	}
	return true;
}

static void AppendString(std::vector<unsigned char> &vBody, const std::string &String)
{
	vBody.push_back(String.size() >> 8);
	vBody.push_back(String.size() & 255);
	vBody.insert(vBody.end(), String.begin(), String.end());
}

// reads all complete packets, false = the connection is broken
static bool ReadPackets(SVoiceNet &Net, std::vector<unsigned char> &vBuffer)
{
	while(vBuffer.size() >= 2)
	{
		size_t Length = 0, Header = 1;
		for(int Shift = 0;; Shift += 7)
		{
			if(Header >= vBuffer.size())
				return true;
			if(Shift > 21)
				return false;
			const unsigned char Byte = vBuffer[Header++];
			Length |= (size_t)(Byte & 127) << Shift;
			if(!(Byte & 128))
				break;
		}
		if(Length > 65536)
			return false;
		if(vBuffer.size() < Header + Length)
			return true;
		const unsigned char *pBody = vBuffer.data() + Header;
		const int Type = vBuffer[0] >> 4;
		if(Type == 2) // CONNACK
		{
			if(Length < 2 || pBody[1] != 0)
				return false;
			Net.m_Connected = true;
		}
		else if(Type == 3 && Length >= 2) // PUBLISH
		{
			const size_t Start = 2 + ((pBody[0] << 8) | pBody[1]);
			if(Start <= Length && Length - Start <= MAX_PACKET)
			{
				std::lock_guard<std::mutex> Lock(Net.m_Mutex);
				if(Net.m_In.size() < 200)
					Net.m_In.emplace_back(pBody + Start, pBody + Length);
			}
		}
		vBuffer.erase(vBuffer.begin(), vBuffer.begin() + Header + Length);
	}
	return true;
}

static void RunConnection(SVoiceNet &Net, uint32_t Id)
{
	using namespace std::chrono;
	NETADDR Address;
	if(net_host_lookup(Net.m_Host.c_str(), &Address, NETTYPE_IPV4 | NETTYPE_IPV6) != 0)
		return;
	Address.port = Net.m_Port;
	NETADDR Bind = {};
	Bind.type = Address.type;
	NETSOCKET Socket = net_tcp_create(Bind);
	if(!Socket)
		return;
	if(net_tcp_connect(Socket, &Address) != 0)
	{
		net_tcp_close(Socket);
		return;
	}

	char aClientId[32];
	str_format(aClientId, sizeof(aClientId), "hik%08x", Id);
	std::vector<unsigned char> vConnect;
	AppendString(vConnect, "MQTT");
	vConnect.insert(vConnect.end(), {4, 2, 0, 60}); // version, clean session, keep alive
	AppendString(vConnect, aClientId);
	std::vector<unsigned char> vSubscribe = {0, 1};
	AppendString(vSubscribe, Net.m_Topic);
	vSubscribe.push_back(0);
	bool Good = SendPacket(Socket, 0x10, vConnect) && SendPacket(Socket, 0x82, vSubscribe);

	std::vector<unsigned char> vBuffer;
	steady_clock::time_point LastPing = steady_clock::now(), LastReceived = LastPing;
	while(Good && !Net.m_Stop)
	{
		if(net_socket_read_wait(Socket, milliseconds(10)) > 0)
		{
			unsigned char aData[4096];
			const int Size = net_tcp_recv(Socket, aData, sizeof(aData));
			if(Size <= 0)
				break;
			vBuffer.insert(vBuffer.end(), aData, aData + Size);
			LastReceived = steady_clock::now();
			Good = ReadPackets(Net, vBuffer);
		}
		std::deque<std::vector<unsigned char>> Out;
		{
			std::lock_guard<std::mutex> Lock(Net.m_Mutex);
			Out.swap(Net.m_Out);
		}
		for(const auto &vSound : Out)
		{
			std::vector<unsigned char> vPublish;
			AppendString(vPublish, Net.m_Topic);
			vPublish.insert(vPublish.end(), vSound.begin(), vSound.end());
			Good = Good && SendPacket(Socket, 0x30, vPublish);
		}
		const steady_clock::time_point Now = steady_clock::now();
		if(Now - LastPing > seconds(20))
		{
			LastPing = Now;
			Good = Good && SendPacket(Socket, 0xC0, {});
		}
		if(Now - LastReceived > seconds(70))
			break;
	}
	net_tcp_close(Socket);
}

static void NetworkThread(std::shared_ptr<SVoiceNet> pNet, uint32_t Id)
{
	while(!pNet->m_Stop)
	{
		RunConnection(*pNet, Id);
		pNet->m_Connected = false;
		for(int i = 0; i < 30 && !pNet->m_Stop; i++)
			std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}
}

bool CVoiceChat::Active() const
{
	return g_Config.m_ClVoice && Client()->State() == IClient::STATE_ONLINE;
}

int CVoiceChat::Connected() const
{
	int Count = 0;
	for(const auto &pNet : m_apNets)
		Count += pNet && pNet->m_Connected;
	return Count;
}

void CVoiceChat::Connect(const char *pRoomKey)
{
	const bool WasOn = MicOn();
	Disconnect();
	str_copy(m_aRoomKey, pRoomKey);
	m_Key = sha256(m_aRoomKey, str_length(m_aRoomKey));
	secure_random_fill(&m_Id, sizeof(m_Id));
	m_Sequence = 0;
	m_Sent = m_Received = 0;

	// the topic does not tell the server address or the password
	char aTopicSource[300];
	str_format(aTopicSource, sizeof(aTopicSource), "topic|%s", m_aRoomKey);
	const SHA256_DIGEST Topic = sha256(aTopicSource, str_length(aTopicSource));
	char aHex[SHA256_MAXSTRSIZE];
	sha256_str(Topic, aHex, sizeof(aHex));
	aHex[24] = '\0';

	// "host:port,host:port,..."
	std::string Servers = g_Config.m_ClVoiceServers;
	size_t Start = 0;
	for(int i = 0; i < NUM_SERVERS && Start < Servers.size(); i++)
	{
		size_t End = Servers.find(',', Start);
		if(End == std::string::npos)
			End = Servers.size();
		auto pNet = std::make_shared<SVoiceNet>();
		pNet->m_Host = Servers.substr(Start, End - Start);
		Start = End + 1;
		const size_t Colon = pNet->m_Host.rfind(':');
		if(Colon != std::string::npos)
		{
			pNet->m_Port = str_toint(pNet->m_Host.c_str() + Colon + 1);
			pNet->m_Host.resize(Colon);
		}
		pNet->m_Topic = std::string("hikclient/voice1/") + aHex;
		m_apNets[i] = pNet;
		std::thread(NetworkThread, pNet, m_Id).detach();
	}
	if(WasOn)
		StartMicrophone();
}

void CVoiceChat::Disconnect()
{
	StopMicrophone();
	for(auto &pNet : m_apNets)
	{
		if(pNet)
			pNet->m_Stop = true;
		pNet = nullptr;
	}
	for(auto &[Id, Peer] : m_Peers)
		opus_decoder_destroy(Peer.m_pDecoder);
	m_Peers.clear();
}

void CVoiceChat::ToggleMicrophone()
{
	if(m_Microphone)
		StopMicrophone();
	else
		StartMicrophone();
}

void CVoiceChat::RequestPermission()
{
#if defined(CONF_PLATFORM_ANDROID)
	SDL_AndroidRequestPermission("android.permission.RECORD_AUDIO");
#endif
}

void CVoiceChat::OnShutdown()
{
	Disconnect();
}

void CVoiceChat::OnStateChange(int NewState, int OldState)
{
	// never keep the microphone open after leaving a server
	if(NewState != IClient::STATE_ONLINE)
		Disconnect();
}

void CVoiceChat::StartMicrophone()
{
	m_MicFailed = true;
#if defined(CONF_PLATFORM_ANDROID)
	if(!SDL_AndroidRequestPermission("android.permission.RECORD_AUDIO"))
		return;
#endif
	if(SDL_InitSubSystem(SDL_INIT_AUDIO) != 0)
		return;
	SDL_AudioSpec Wanted, Got;
	SDL_zero(Wanted);
	Wanted.freq = SAMPLE_RATE;
	Wanted.format = AUDIO_S16SYS;
	Wanted.channels = 1;
	Wanted.samples = 1024;
	m_Microphone = SDL_OpenAudioDevice(nullptr, 1, &Wanted, &Got, 0);
	if(!m_Microphone)
		return;
	int Error = 0;
	m_pEncoder = opus_encoder_create(SAMPLE_RATE, 1, OPUS_APPLICATION_VOIP, &Error);
	if(Error != OPUS_OK)
	{
		StopMicrophone();
		return;
	}
	opus_encoder_ctl(m_pEncoder, OPUS_SET_BITRATE(20000));
	m_vCaptured.clear();
	m_MicFailed = false;
	SDL_PauseAudioDevice(m_Microphone, 0);
}

void CVoiceChat::StopMicrophone()
{
	if(m_Microphone)
		SDL_CloseAudioDevice(m_Microphone);
	m_Microphone = 0;
	m_Level = 0.0f;
	if(m_pEncoder)
		opus_encoder_destroy(m_pEncoder);
	m_pEncoder = nullptr;
}

// xor with a key stream made from the password, the same both ways
void CVoiceChat::Crypt(uint32_t Sender, uint32_t Sequence, unsigned char *pData, int Size) const
{
	SHA256_DIGEST Block = {};
	for(int i = 0; i < Size; i++)
	{
		if(i % (int)sizeof(Block.data) == 0)
		{
			unsigned char aInput[sizeof(m_Key.data) + 12];
			const uint32_t aNumbers[3] = {Sender, Sequence, (uint32_t)i};
			mem_copy(aInput, m_Key.data, sizeof(m_Key.data));
			mem_copy(aInput + sizeof(m_Key.data), aNumbers, sizeof(aNumbers));
			Block = sha256(aInput, sizeof(aInput));
		}
		pData[i] ^= Block.data[i % (int)sizeof(Block.data)];
	}
}

void CVoiceChat::SendSound()
{
	if(!m_Microphone)
		return;
	short aData[4096];
	unsigned Bytes;
	while((Bytes = SDL_DequeueAudio(m_Microphone, aData, sizeof(aData))) > 0)
		m_vCaptured.insert(m_vCaptured.end(), aData, aData + Bytes / sizeof(short));
	// old sound is useless after a stall
	if(m_vCaptured.size() > FRAME_SIZE * 8)
		m_vCaptured.erase(m_vCaptured.begin(), m_vCaptured.end() - FRAME_SIZE);
	while((int)m_vCaptured.size() >= FRAME_SIZE)
	{
		unsigned char aPacket[HEADER_SIZE + 400];
		int Peak = 0;
		for(int i = 0; i < FRAME_SIZE; i++)
			Peak = std::max(Peak, std::abs((int)m_vCaptured[i]));
		m_Level = Peak / 32768.0f;
		const int Size = opus_encode(m_pEncoder, m_vCaptured.data(), FRAME_SIZE, aPacket + HEADER_SIZE, sizeof(aPacket) - HEADER_SIZE);
		m_vCaptured.erase(m_vCaptured.begin(), m_vCaptured.begin() + FRAME_SIZE);
		if(Size <= 0 || !Connected())
			continue;
		m_Sequence++;
		aPacket[0] = 1;
		mem_copy(aPacket + 1, &m_Id, 4);
		mem_copy(aPacket + 5, &m_Sequence, 4);
		aPacket[9] = std::max(GameClient()->m_Snap.m_LocalClientId, 0);
		Crypt(m_Id, m_Sequence, aPacket + HEADER_SIZE, Size);
		for(const auto &pNet : m_apNets)
		{
			if(!pNet || !pNet->m_Connected)
				continue;
			std::lock_guard<std::mutex> Lock(pNet->m_Mutex);
			if(pNet->m_Out.size() < 25)
				pNet->m_Out.emplace_back(aPacket, aPacket + HEADER_SIZE + Size);
		}
		m_Sent++;
	}
}

void CVoiceChat::ReceiveSound()
{
	std::deque<std::vector<unsigned char>> In;
	for(const auto &pNet : m_apNets)
	{
		if(!pNet)
			continue;
		std::lock_guard<std::mutex> Lock(pNet->m_Mutex);
		for(auto &vPacket : pNet->m_In)
			In.push_back(std::move(vPacket));
		pNet->m_In.clear();
	}
	for(auto &vPacket : In)
	{
		if((int)vPacket.size() <= HEADER_SIZE || vPacket[0] != 1)
			continue;
		uint32_t Sender, Sequence;
		mem_copy(&Sender, vPacket.data() + 1, 4);
		mem_copy(&Sequence, vPacket.data() + 5, 4);
		if((Sender == m_Id && !m_HearSelf) || (m_Peers.size() >= 16 && !m_Peers.count(Sender)))
			continue;
		CPeer &Peer = m_Peers[Sender];
		if(!Peer.m_pDecoder)
		{
			int Error = 0;
			Peer.m_pDecoder = opus_decoder_create(SAMPLE_RATE, 1, &Error);
			if(Error != OPUS_OK)
			{
				m_Peers.erase(Sender);
				continue;
			}
		}
		// already played from another relay
		if(Sequence <= Peer.m_LastSequence)
			continue;
		Peer.m_LastSequence = Sequence;
		m_Received++;
		const int Size = vPacket.size() - HEADER_SIZE;
		Crypt(Sender, Sequence, vPacket.data() + HEADER_SIZE, Size);
		short aSound[FRAME_SIZE * 3];
		const int Samples = opus_decode(Peer.m_pDecoder, vPacket.data() + HEADER_SIZE, Size, aSound, std::size(aSound), 0);
		if(Samples <= 0)
			continue;
		Peer.m_ClientId = vPacket[9] < MAX_CLIENTS ? vPacket[9] : -1;
		Peer.m_LastTime = Client()->GlobalTime();
		Sound()->AddVoiceChat(aSound, Samples, g_Config.m_ClVoiceVolume / 100.0f, Peer.m_Position);
	}
	// forget who is silent for a minute
	for(auto It = m_Peers.begin(); It != m_Peers.end();)
	{
		if(Client()->GlobalTime() - It->second.m_LastTime > 60.0f)
		{
			opus_decoder_destroy(It->second.m_pDecoder);
			It = m_Peers.erase(It);
		}
		else
			++It;
	}
}

void CVoiceChat::ButtonCenter(float &x, float &y) const
{
	const float Width = 300.0f * Graphics()->ScreenAspect();
	x = BUTTON_RADIUS + g_Config.m_ClVoiceX / 100.0f * (Width - 2.0f * BUTTON_RADIUS);
	y = BUTTON_RADIUS + g_Config.m_ClVoiceY / 100.0f * (300.0f - 2.0f * BUTTON_RADIUS);
}

void CVoiceChat::RenderButton()
{
	const CScreenRect Previous = Graphics()->GetScreen();
	Graphics()->MapScreen(CScreenRect(0.0f, 0.0f, 300.0f * Graphics()->ScreenAspect(), 300.0f));
	float x, y;
	ButtonCenter(x, y);
	const bool On = m_Microphone != 0;
	Graphics()->DrawRect(x - BUTTON_RADIUS, y - BUTTON_RADIUS, 2.0f * BUTTON_RADIUS, 2.0f * BUTTON_RADIUS, On ? ColorRGBA(0.85f, 0.1f, 0.1f, 0.85f) : ColorRGBA(0.0f, 0.0f, 0.0f, 0.5f), IGraphics::CORNER_ALL, BUTTON_RADIUS);
	// a microphone
	const ColorRGBA White(1.0f, 1.0f, 1.0f, 0.95f);
	Graphics()->DrawRect(x - 3.5f, y - 9.0f, 7.0f, 12.0f, White, IGraphics::CORNER_ALL, 3.5f);
	Graphics()->DrawRect(x - 6.0f, y - 1.0f, 1.3f, 5.0f, White, IGraphics::CORNER_NONE, 0.0f);
	Graphics()->DrawRect(x + 4.7f, y - 1.0f, 1.3f, 5.0f, White, IGraphics::CORNER_NONE, 0.0f);
	Graphics()->DrawRect(x - 6.0f, y + 4.0f, 12.0f, 1.3f, White, IGraphics::CORNER_NONE, 0.0f);
	Graphics()->DrawRect(x - 0.7f, y + 4.0f, 1.4f, 5.0f, White, IGraphics::CORNER_NONE, 0.0f);
	// crossed out while off
	if(!On)
	{
		Graphics()->TextureClear();
		Graphics()->QuadsBegin();
		Graphics()->SetColor(1.0f, 0.3f, 0.3f, 1.0f);
		const IGraphics::CFreeformItem Line(x - 9.0f, y - 10.0f, x - 7.5f, y - 11.0f, x + 7.5f, y + 10.0f, x + 9.0f, y + 9.0f);
		Graphics()->QuadsDrawFreeform(&Line, 1);
		Graphics()->QuadsEnd();
	}
	Graphics()->MapScreen(Previous);
}

void CVoiceChat::OnRender()
{
	if(!Active())
	{
		if(m_apNets[0])
			Disconnect();
		return;
	}
	// one room for everybody on this server with the same password
	char aAddress[NETADDR_MAXSTRSIZE], aRoomKey[256];
	net_addr_str(&Client()->ServerAddress(), aAddress, sizeof(aAddress), true);
	str_format(aRoomKey, sizeof(aRoomKey), "%s|%s", aAddress, g_Config.m_ClVoiceRoom);
	if(!m_apNets[0] || str_comp(aRoomKey, m_aRoomKey) != 0)
		Connect(aRoomKey);

	SendSound();
	ReceiveSound();

	if(GameClient()->m_Menus.IsActive())
		return;
	RenderButton();

	// who is talking
	const CScreenRect Previous = Graphics()->GetScreen();
	const float Width = 300.0f * Graphics()->ScreenAspect();
	Graphics()->MapScreen(CScreenRect(0.0f, 0.0f, Width, 300.0f));
	float y = 300.0f * 0.24f;
	for(const auto &[Id, Peer] : m_Peers)
	{
		if(Client()->GlobalTime() - Peer.m_LastTime > 0.5f)
			continue;
		char aBuf[64];
		const bool Known = Peer.m_ClientId >= 0 && GameClient()->m_aClients[Peer.m_ClientId].m_Active;
		str_format(aBuf, sizeof(aBuf), "Говорит: %s", Known ? GameClient()->m_aClients[Peer.m_ClientId].m_aName : "игрок");
		TextRender()->TextColor(0.5f, 1.0f, 0.5f, 1.0f);
		TextRender()->Text(5.0f, y, 8.0f, aBuf);
		y += 10.0f;
	}
	TextRender()->TextColor(TextRender()->DefaultTextColor());
	Graphics()->MapScreen(Previous);
}

bool CVoiceChat::OnTouchState(std::vector<IInput::CTouchFingerState> &vTouchFingerStates)
{
	const auto &&Contains = [](const std::vector<IInput::CTouchFinger> &vFingers, const IInput::CTouchFinger &Finger) {
		return std::find(vFingers.begin(), vFingers.end(), Finger) != vFingers.end();
	};
	const bool Usable = Active() && !GameClient()->m_Menus.IsActive() && !GameClient()->m_Chat.IsActive();
	float x, y;
	ButtonCenter(x, y);
	std::vector<IInput::CTouchFinger> vHeld, vSeen;
	for(auto It = vTouchFingerStates.begin(); It != vTouchFingerStates.end();)
	{
		const IInput::CTouchFinger Finger = It->m_Finger;
		vSeen.push_back(Finger);
		const vec2 Pos(It->m_Position.x * 300.0f * Graphics()->ScreenAspect(), It->m_Position.y * 300.0f);
		const bool WasHeld = Contains(m_vHeldFingers, Finger);
		// only fingers which start on the button belong to it
		const bool Tap = !WasHeld && !Contains(m_vSeenFingers, Finger) && distance(Pos, vec2(x, y)) < BUTTON_RADIUS + 3.0f;
		if(!Usable || (!WasHeld && !Tap))
		{
			++It;
			continue;
		}
		if(Tap)
		{
			ToggleMicrophone();
		}
		vHeld.push_back(Finger);
		It = vTouchFingerStates.erase(It);
	}
	m_vHeldFingers = vHeld;
	m_vSeenFingers = vSeen;
	return !vHeld.empty();
}
