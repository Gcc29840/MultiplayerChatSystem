#include "User.h"
#include <memory>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>


#include "AppConfig.h"
#include "evp.h"
#include "err.h"
#include "rand.h"
#include "pem.h"


User::User(char name[16], bool isAdmin) {
	std::memcpy(username, name, 16);

	m_isAdmin = isAdmin;

	for (int i = 0; i < 16; i++) {
		if (name[i] == '\0') {
			m_nameLength = i;
			break;
		}
	}
}

User::~User() {
	for (int i = 0; i < m_friends.size(); i++) {
		if (m_friends[i] != nullptr) {
			delete m_friends[i];
			m_friends[i] = nullptr;
		}
	}
}

ENetPacket* User::AddDevice(const char* fileName) {

	EVP_PKEY* key = EVP_RSA_gen(2048);
	
	BIO* fileBio = BIO_new_file(fileName, "wt");
	PEM_write_bio_PrivateKey(fileBio, key, NULL, NULL, 0, NULL, NULL);
	PEM_write_bio_PUBKEY(fileBio, key);
	
	BIO_free(fileBio);
	
	BIO* memoryBio(BIO_new(BIO_s_mem()));
	PEM_write_bio_PUBKEY(memoryBio, key);
	
	char* pubKey;
	long keyLen = BIO_get_mem_data(memoryBio, &pubKey);

	unsigned char* outKey = reinterpret_cast<unsigned char*>(pubKey);
	
	std::string publicKey = ToHexadecimal(outKey, keyLen);
	
	std::string deviceName = AppConfig::GetDeviceName();
	
	
	EVP_PKEY_free(key);
	BIO_free(memoryBio);

	char deviceCstr[16];

	for (int i = 0; i < 16; i++) {
		if (i < deviceName.length()) {
			deviceCstr[i] = deviceName[i];
		}
		else {
			deviceCstr[i] = '\0';
		}
	}


	//convert enum flag to char
	char packetType = static_cast<char>(PacketType::NEW_DEVICE);



	//write packet
	std::string packetContents;

	packetContents.push_back(packetType);
	packetContents.append(username, 16);
	packetContents.append(deviceCstr, 16);
	packetContents.append(publicKey);

	//convert std::string into enet packet
	ENetPacket* packet = enet_packet_create(packetContents.c_str(), packetContents.length() + 1, ENET_PACKET_FLAG_RELIABLE);

	return packet;
}

void User::AddFriend(Friend* newFriend) {

	for (int i = 0; i < m_friends.size(); i++) {
		if (m_friends[i]->username == newFriend->username) {
			return;
		}
	}
	
	m_friends.push_back(newFriend);
}

void User::AddActiveRequest(std::string name) {
	for (int i = 0; i < m_activeRequests.size(); i++) {
		if (m_activeRequests[i] == name) {
			return;
		}
	}

	m_activeRequests.push_back(name);
}

User::FriendRequest User::ReceiveFriendRequest(enet_uint8* data, size_t length) {
	char* dataOutput = reinterpret_cast<char*>(data);

	size_t usernameLength = 16;
	size_t flagLength = 1;

	std::string intendedRecipient(&dataOutput[flagLength], usernameLength);
	std::string sender(&dataOutput[flagLength + usernameLength], usernameLength);

	time_t currentTime = time(NULL);

	char* time = ctime(&currentTime);

	m_activeRequests.push_back(sender);

	FriendRequest request;
	request.timeReceived = time;
	request.sender = sender;
	request.intendedRecipient = intendedRecipient;

	return request;
}

User::Friend User::ReceiveFriendRequestResponse(enet_uint8* data, size_t length) {
	

	char* dataOutput = reinterpret_cast<char*>(data);

	std::string content(&dataOutput[1], length - 1);

	UserData outData = ReadUserData(content);

	Friend* newFriend = new Friend();

	newFriend->keys = outData.deviceKeys;
	std::memcpy(newFriend->username, outData.username, 16);

	for (int i = 0; i < m_activeRequests.size(); i++) {

		char request[16];
		FormatUsername(m_activeRequests[i], request);

		if (UsernamesMatch(newFriend->username, request)) {
			m_activeRequests.erase(m_activeRequests.begin() + i);
		}
	}

	m_friends.push_back(newFriend);

	return *newFriend;
}

User::PublicMessage User::ReceivePublicMessage(enet_uint8* data, size_t length) {
	char* dataOutput = reinterpret_cast<char*>(data);

	//define lengths of objects in file to avoid confusing numbers
	size_t flagSize = 1;
	size_t usernameLength = 16;
	size_t timeSize = 26;
	size_t contentLength = length - (flagSize + usernameLength + timeSize);

	//define starting pos so we start reading the first username after the 1 byte enum flag
	size_t startPos = flagSize;

	std::string sender(&dataOutput[startPos], usernameLength);
	startPos += usernameLength;

	std::string timeSent(&dataOutput[startPos], timeSize);
	startPos += timeSize;

	std::string messageContent(&dataOutput[startPos], contentLength);

	PublicMessage message;
	message.timeSent = timeSent;
	message.sender = sender;
	message.content = messageContent;

	return message;
}

User::PrivateMessage User::ReceivePrivateMessage(enet_uint8* data, const char* readFile, size_t length) {
	char* dataOutput = reinterpret_cast<char*>(data);
	
	//define lengths of objects in file to avoid confusing numbers
	size_t flagSize = 1;
	size_t usernameLength = 16;
	size_t deviceNameLength = 16;
	size_t timeSize = 26;
	size_t contentLength = length - (flagSize + (usernameLength * 2) + deviceNameLength + timeSize + 1);

	//define starting pos so we start reading the first username after the 1 byte enum flag
	size_t startPos = flagSize;

	//read data from packet into separate strings
	std::string intendedRecipient(&dataOutput[startPos], usernameLength);
	startPos += usernameLength;

	std::string intendedDevice(&dataOutput[startPos], deviceNameLength);
	startPos += deviceNameLength;

	std::string sender(&dataOutput[startPos], usernameLength);
	startPos += usernameLength;

	std::string timeSent(&dataOutput[startPos], timeSize);
	startPos += timeSize;

	std::string messageContent(&dataOutput[startPos], contentLength);


	//set up decription of message
	BIO* fileBIO = BIO_new_file(readFile, "r");

	EVP_PKEY* key = PEM_read_bio_PrivateKey(fileBIO, NULL, NULL, NULL);

	EVP_PKEY_CTX* ctx;
	ctx = EVP_PKEY_CTX_new(key, NULL);

	//begin decrypting
	EVP_PKEY_decrypt_init(ctx);

	size_t decryptedLength;

	//turn encrypted message into raw bytes
	const unsigned char* messageCstr = reinterpret_cast<const unsigned char*>(messageContent.c_str());

	//determine memory to allocate for unencrypted string
	EVP_PKEY_decrypt(ctx, NULL, &decryptedLength, messageCstr, contentLength);

	unsigned char* decryptedMessage = static_cast<unsigned char*>(OPENSSL_malloc(decryptedLength));
	std::memset(decryptedMessage, 0, decryptedLength);

	//decrypt
	int returnCode = EVP_PKEY_decrypt(ctx, decryptedMessage, &decryptedLength, messageCstr, contentLength);

	if (returnCode <= 0) {
		ERR_print_errors_fp(stderr);
	}

	char* decryptedContent = reinterpret_cast<char*>(decryptedMessage);

	//release memory
	EVP_PKEY_CTX_free(ctx);
	EVP_PKEY_free(key);
	BIO_free(fileBIO);

	PrivateMessage fullMessage;
	fullMessage.timeSent = timeSent;
	fullMessage.sender = sender;
	fullMessage.intendedRecipient = intendedRecipient;
	fullMessage.content = std::string(decryptedContent);

	return fullMessage;
}

bool User::ReceiveUsernameCheckResponse(enet_uint8* data, size_t length) {
	char* dataOutput = reinterpret_cast<char*>(data);

	size_t flagLength = 1;
	size_t usernameLength = 16;
	size_t boolLength = 1;
	size_t dataSize = length - (boolLength + flagLength + usernameLength);

	size_t startPos = flagLength;

	std::string username(&dataOutput[startPos], usernameLength);
	startPos += usernameLength;

	bool exists = data[startPos];
	startPos++;


	if (!exists) {
	
		return false;
	}

	std::string dataString(&dataOutput[startPos], dataSize);

	User::UserData userData = User::ReadUserData(dataString);

	for (int i = 0; i < m_friends.size(); i++) {
		if (UsernamesMatch(m_friends[i]->username, username.c_str())) {
			m_friends[i]->keys = userData.deviceKeys;
		}
	}
}


ENetPacket* User::GenerateFriendRequest(const char* otherUser) {
	//convert enum flag to char
	char packetType = static_cast<char>(PacketType::FRIEND_REQUEST);

	std::string userString(otherUser, 16);


	//write packet
	std::string packetContents;

	packetContents.push_back(packetType);
	packetContents.append(userString.c_str(), 16);
	packetContents.append(username, 16);

	//convert std::string into enet packet
	ENetPacket* packet = enet_packet_create(packetContents.c_str(), packetContents.length() + 1, ENET_PACKET_FLAG_RELIABLE);

	return packet;
}

ENetPacket* User::GenerateFriendRequestResponse(const char* otherUser, bool accepted) {
	//convert enum flag to char
	char packetType = static_cast<char>(PacketType::FRIEND_REQUEST_RESPONSE);


	//write packet
	std::string packetContents;

	packetContents.push_back(packetType);
	packetContents.append(otherUser, 16);
	packetContents.append(username, 16);
	packetContents.push_back(accepted);

	//convert std::string into enet packet
	ENetPacket* packet = enet_packet_create(packetContents.c_str(), packetContents.length() + 1, ENET_PACKET_FLAG_RELIABLE);

	return packet;
}

ENetPacket* User::GeneratePrivateMessage(std::string recipientKey, char* recipient, std::string deviceName, std::string message) {
	
	size_t bufferLength = (recipientKey.length() / 4) + 1;

	unsigned char* outKey = new unsigned char[bufferLength];

	FromHexadecimal(recipientKey, outKey, bufferLength);

	//feed key into openssl i/o system
	BIO* memBio = BIO_new_mem_buf(outKey, bufferLength);
	EVP_PKEY* passKey = PEM_read_bio_PUBKEY(memBio, NULL, NULL, NULL);

	//generate encryption doodad
	EVP_PKEY_CTX* ctx;
	ctx = EVP_PKEY_CTX_new(passKey, NULL);

	//start encryption
	EVP_PKEY_encrypt_init(ctx);

	size_t finalLength;

	unsigned char* messageData = new unsigned char[message.length() + 1];
	std::memcpy(messageData, message.c_str(), message.length());
	messageData[message.length()] = '\0';

	

	EVP_PKEY_encrypt(ctx, NULL, &finalLength, messageData, message.length());

	unsigned char* encryptedMessage = static_cast<unsigned char*>(OPENSSL_malloc(finalLength));
	std::memset(encryptedMessage, 0, finalLength);

	EVP_PKEY_encrypt(ctx, encryptedMessage, &finalLength, messageData, message.length());

	//release memory
	EVP_PKEY_CTX_free(ctx);
	EVP_PKEY_free(passKey);
	BIO_free(memBio);
	delete[] outKey;

	//convert packet enum into char
	char packetType = static_cast<char>(PacketType::PRIVATE_MESSAGE);

	//get timestamp cstring
	time_t currentTime = time(NULL);

	char* time = ctime(&currentTime);

	//write packet
	std::string packetContents;

	packetContents.push_back(packetType);
	packetContents.append(recipient, 16);
	packetContents.append(deviceName.c_str(), 16);
	packetContents.append(username, 16);
	packetContents.append(time, 26);
	packetContents.append((char*)encryptedMessage, finalLength);


	//convert std::string into enet packet
	ENetPacket* packet = enet_packet_create(packetContents.c_str(), packetContents.length() + 1, ENET_PACKET_FLAG_RELIABLE);

	delete[] messageData;
	return packet;
}

ENetPacket* User::GeneratePublicMessage(std::string message) {
	//convert packet enum into char
	char packetType = static_cast<char>(PacketType::PUBLIC_MESSAGE);

	//get timestamp cstring
	time_t currentTime = time(NULL);

	char* time = ctime(&currentTime);

	//write packet
	std::string packetContents;

	packetContents.push_back(packetType);
	packetContents.append(username, 16);
	packetContents.append(time, 26);
	packetContents.append(message.c_str(), message.length());
	packetContents.push_back('\0');


	//convert std::string into enet packet
	ENetPacket* packet = enet_packet_create(packetContents.c_str(), packetContents.length() + 1, ENET_PACKET_FLAG_RELIABLE);
	

	return packet;
}

bool User::UsernamesMatch(const char* firstUser, const char* secondUser) {
	for (int i = 0; i < 16; i++) {
		if (firstUser[i] != secondUser[i]) {
			return false;
		}
	}
	return true;
}

std::string User::HashPassword(std::string password, std::string salt) {

	const unsigned char* rawSalt = reinterpret_cast<const unsigned char*>(salt.c_str());

	const size_t keySize = 64;
	unsigned char out[keySize];

	PKCS5_PBKDF2_HMAC(password.c_str(), password.length(), rawSalt, salt.length(), 10000, EVP_sha256(), 64, out);

	std::string hashedPassword = ToHexadecimal(out, 64);

	return hashedPassword;
}

std::string User::GenerateSalt(size_t saltLen) {

	RAND_poll();
	
	unsigned char* buf = new unsigned char[saltLen];

	RAND_bytes(buf, saltLen);

	std::string outString = ToHexadecimal(buf, saltLen);

	delete[] buf;

	return outString;
}

std::string User::ToHexadecimal(unsigned char* bytes, size_t length) {

	std::stringstream outHexStream;

	for (int i = 0; i < length; i++) {
		int decimal = bytes[i];

		outHexStream << "0x";

		if (decimal < 16) {
			outHexStream << 0;
		}

		outHexStream << std::hex << decimal;
	}

	return std::string(outHexStream.str());
}

bool User::FromHexadecimal(std::string hexString, unsigned char* buffer, size_t bufferLength) {

	//if string length is not divisible by 4, it does not contain hexadecimal encoded bytes; 8 binary digits is 2 hexadecimal digits, plus the leading "0x" makes for 4
	if (hexString.length() % 4 != 0) {
		return false;
	}
	
	//if buffer is not long enough to hold the contents of the string in binary form, we return false to avoid overrunning the allocated memory
	if (bufferLength < hexString.length() / 4) {
		return false;
	}

	size_t bufferIndex = 0;

	for (int i = 0; i < hexString.length(); i+= 4) {

		//pull individual encoded byte of data from string
		std::string hexCode = hexString.substr(i, 4);

		//std::stoi reads numbers out of a string using a given base, in this case we want base 16. It will ignore the leading "0x".
		unsigned char byte = std::stoi(hexCode, nullptr, 16);

		//add byte to end of buffer
		buffer[bufferIndex] = byte;
		bufferIndex++;
	}

	return true;
}

User::UserData User::ReadUserData(std::string userData) {
	//create return struct
	UserData outData;

	//delineates current char in string
	size_t filePos = 0;
	
	//read username

	int userPos = 0;

	while (userData[filePos] != '\n') {
		outData.username[userPos] = userData[filePos];
		filePos++;
		userPos++;
	}

	outData.username[15] = '\0';

	filePos ++;
	if (filePos > userData.size()) {
		return outData;
	}

	//read admin flag
	outData.isAdmin = userData[filePos];

	filePos+= 2;
	if (filePos >= userData.size()) {
		return outData;
	}

	//read hashed password
	while (userData[filePos] != '\n') {
		outData.hashedPassword.push_back(userData[filePos]);
		filePos++;
	}

	filePos++;
	if (filePos >= userData.size()) {
		return outData;
	}

	//read salt
	while (userData[filePos] != '\n') {
		outData.salt.push_back(userData[filePos]);
		filePos++;
	}

	filePos++;
	if (filePos > userData.size()) {
		return outData;
	}
	//read device keys
	while (userData[filePos] != '\n') {

		DeviceKey key;

		int devicenamePos = 0;

		while (userData[filePos] != ':') {
			key.deviceName.push_back(userData[filePos]);
			filePos++;
			devicenamePos++;
			if (filePos >= userData.size()) {
				return outData;
			}
		}

		filePos++;

		if (filePos >= userData.size()) {
			return outData;
		}

		while (userData[filePos] != ',') {
			key.publicKey.push_back(userData[filePos]);
			filePos++;
			if (filePos >= userData.size()) {
				return outData;
			}
		}

		outData.deviceKeys.push_back(key);

		filePos++;
		if (filePos >= userData.size()) {
			return outData;
		}
	}

	filePos++;
	if (filePos >= userData.size()) {
		return outData;
	}

	//read friends
	while (userData[filePos] != '\n') {
		char currentFriend[16];

		std::memcpy(currentFriend, &userData[filePos], 16);

		outData.friends.push_back(std::string(currentFriend, 16));

		filePos += 17;

		if (filePos >= userData.size()) {
			return outData;
		}
	}

	filePos++;
	if (filePos >= userData.size()) {
		return outData;
	}

	//read friend requests
	while (userData[filePos] != '\n') {

		char currentFriend[16];

		std::memcpy(currentFriend, &userData[filePos], 16);

		outData.friendRequests.push_back(std::string(currentFriend, 16));

		filePos+= 17;

		if (filePos >= userData.size()) {
			return outData;
		}
	}

	filePos ++;
	if (filePos >= userData.size()) {
		return outData;
	}

	//read friend requests
	while (userData[filePos] != '\n' && filePos != userData.size()) {

		std::string currentMessage;

		while (userData[filePos] != ',') {
			currentMessage.push_back(userData[filePos]);
			filePos++;
		}

		outData.messageQueue.push_back(currentMessage);

		filePos++;
	}

	return outData;
}

std::string User::WriteUserData(UserData userData) {

	//  --------------------------------the user data struct saves out to a text file in this format------------------------------------
	//	char[16] username\n
	//	bool isAdmin\n
	//	string hashedPassword\n
	//	string salt\n
	//	char[16] deviceName:string publickey,char[16] deviceName:string publicKey,char[16] deviceName:string publicKey,\n
	//	char[16] friend,char[16] friend,char[16] friend,char[16] friend,char[16] friend,\n
	//	char[16] request,char[16] request,char[16] request,char[16] request\n
	//	string queuedMessage,string queuedMessage,string queuedMessage,string queuedMessage,string queuedMessage,string queuedMessage,\n 
	//	--------------------------------------------------------------------------------------------------------------------------------
	

	//prepare output string
	std::string outData;

	//write username
	outData.append(userData.username, 16);
	outData.push_back('\n');

	//write admin flag
	outData.push_back(userData.isAdmin);
	outData.push_back('\n');

	//write hashed password
	outData.append(userData.hashedPassword);
	outData.push_back('\n');

	//write salt
	outData.append(userData.salt);
	outData.push_back('\n');

	//write device keys
	for (int i = 0; i < userData.deviceKeys.size(); i++) {
		outData.append(userData.deviceKeys[i].deviceName);
		outData.push_back(':');
		outData.append(userData.deviceKeys[i].publicKey);
		outData.push_back(',');
	}
	outData.push_back('\n');

	//write friends
	for (int i = 0; i < userData.friends.size(); i++) {
		outData.append(userData.friends[i]);
		outData.push_back(',');
	}
	outData.push_back('\n');

	//write friend requests
	for (int i = 0; i < userData.friendRequests.size(); i++) {
		outData.append(userData.friendRequests[i]);
		outData.push_back(',');
	}
	outData.push_back('\n');

	//write message queue
	for (int i = 0; i < userData.messageQueue.size(); i++) {
		outData.append(userData.messageQueue[i]);
		outData.push_back(',');
	}

	//return string
	return outData;
}


void User::FormatUsername(std::string username, char* buffer) {
	if (username.length() > 16) {
		return;
	}

	for (int i = 0; i < 16; i++) {
		if (i < username.size()) {
			buffer[i] = username[i];
		}
		else {
			buffer[i] = '\0';
		}
	}
}


