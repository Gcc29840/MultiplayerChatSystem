#pragma once
#include "User.h"
#include "enet/enet.h"

class Server {
public:

	Server();
	~Server();

	bool Initialise();
	void HandleNetworkMessages();
	void ShutDown();

	void AddUser(enet_uint8* data, ENetPeer* peer, size_t length);
	void AddUserDevice(enet_uint8* data, size_t length);
	void CheckUsername(enet_uint8* data, size_t length, ENetPeer* peer);

	int DeliverPrivateMessage(ENetPacket* packet);
	int DeliverPublicMessage(ENetPacket* packet);
	int DeliverFriendRequest(ENetPacket* packet);
	int DeliverFriendRequestResponse(ENetPacket* packet, ENetPeer* peer);

	void HandleLogin(enet_uint8* data, size_t length, ENetPeer* peer);
	void HandlePacket(ENetPacket* packet, ENetPeer* peer);

	ENetPeer* GetPeerFromUsername(char username[16]);

private:

	std::vector<std::string> m_users;
	std::vector<User::Session*> m_currentlyActiveUsers;

	ENetHost* m_enetServer;

	int m_maxClients;

	std::string m_userListFilePath;
	std::string m_userDataFolderPath;
};