#pragma once
#include "User.h"
#include "enet/enet.h"


class MessageReceiver;

class Client {
public:
	Client(MessageReceiver* messageReceiver);
	~Client();

	void Update();

	bool InitialiseConnection(ENetAddress serverAddress);
	void HandleNetworkMessages();
	void TerminateConnection();

	bool AttemptLogin(User::UserData* user, std::string password);
	bool CreateAccount(std::string username, std::string password);
	
	bool ReceiveLoginResponse(enet_uint8* data, size_t dataLength);
	void ReceiveUsernameCheckResponse(enet_uint8* data, size_t dataLength);

	bool CheckUsername(std::string username);

	void HandlePacket(ENetPacket* packet);

	void SendPrivateMessage(User::Friend recipient, std::string messageContents);
	void SendPublicMessage(std::string messageContents);
	void SendFriendRequest(std::string recipient);
	void SendFriendRequestResponse(std::string recipient, bool accepted);

	void SaveMessage(User::PrivateMessage message);

	std::vector<std::string> ReadMessageLog(char user[16]);
	std::vector<User::Friend*> GetFriends() { return m_user->GetFriends(); }
	std::vector<std::string> GetFriendRequests() { return m_user->GetRequests(); }

	char* GetUsername() { return m_user->username; }

private:

	char* IP;
	unsigned short PORT;
	ENetHost* m_enetClient = nullptr;
	ENetPeer* m_enetServer = nullptr;

	User* m_user = nullptr;
	std::string m_deviceID;

	std::string m_keySaveFile;
	std::string m_messageSaveFolder;

	MessageReceiver* m_messageReceiver;
};