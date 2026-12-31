#pragma once
#include <unordered_map>
#include <string>
#include "enet/enet.h"



enum class PacketType
{
	FRIEND_REQUEST, PUBLIC_MESSAGE, PRIVATE_MESSAGE, FRIEND_REQUEST_RESPONSE, USERNAME_CHECK, USERNAME_CHECK_RESPONSE, ACCOUNT_CREATION, ACCOUNT_CREATION_RESPONSE, NEW_DEVICE, LOGIN, MAX_SIZE
};

class User {
public:

	struct DeviceKey {
		std::string deviceName;
		std::string publicKey;
	};
	struct Friend {
		char username[16];
		std::vector<DeviceKey> keys;
	};
	struct Session {
		char username[16];
		ENetAddress currentAddress;
		std::string currentDevice;
	};

	struct UserData {
		char username[16];
		bool isAdmin;
		std::string hashedPassword;
		std::string salt;
		std::vector<DeviceKey> deviceKeys;
		std::vector<std::string> friends;
		std::vector<std::string> friendRequests;
		std::vector<std::string> messageQueue;
	};

	struct FriendRequest {
		std::string timeReceived;
		std::string intendedRecipient;
		std::string sender;
	};
	struct PrivateMessage {
		std::string timeSent;
		std::string intendedRecipient;
		std::string sender;
		std::string content;
	};
	struct PublicMessage {
		std::string timeSent;
		std::string sender;
		std::string content;
	};

	char username[16];


	User(char name[16], bool isAdmin);
	~User();

	ENetPacket* AddDevice(const char* fileName);
	void AddFriend(Friend* newFriend);
	void AddActiveRequest(std::string name);

	ENetPacket* GenerateFriendRequest(const char* otherUser);
	ENetPacket* GenerateFriendRequestResponse(const char* otherUser, bool accepted);
	ENetPacket* GeneratePrivateMessage(std::string recipientKey, char* recipient, std::string deviceName, std::string message);
	ENetPacket* GeneratePublicMessage(std::string message);

	FriendRequest ReceiveFriendRequest(enet_uint8* data, size_t length);
	Friend ReceiveFriendRequestResponse(enet_uint8* data, size_t length);
	PublicMessage ReceivePublicMessage(enet_uint8* data, size_t length);									
	PrivateMessage ReceivePrivateMessage(enet_uint8* data, const char* readFile, size_t length);
	bool ReceiveUsernameCheckResponse(enet_uint8* data, size_t length);

	static bool UsernamesMatch(const char* first, const char* second);

	static std::string HashPassword(std::string password, std::string salt);
	static std::string GenerateSalt(size_t saltLen);

	static std::string ToHexadecimal(unsigned char* bytes, size_t length);
	static bool FromHexadecimal(std::string hexString, unsigned char* buffer, size_t bufferLength);

	static UserData ReadUserData(std::string userData);
	static std::string WriteUserData(UserData userData);

	std::vector<Friend*> GetFriends() { return m_friends; }
	std::vector<std::string> GetRequests() { return m_activeRequests; }

	static void FormatUsername(std::string username, char* buffer);

private:

	size_t m_nameLength;
	bool m_isAdmin;

	std::vector<Friend*> m_friends;
	std::vector<std::string> m_activeRequests;
};