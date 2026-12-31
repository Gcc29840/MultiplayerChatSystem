#include "Client.h"
#include "AppConfig.h"
#include "MessageReceiver.h"
#include <iostream>
#include <fstream>
#include <chrono>

Client::Client(MessageReceiver* messageReceiver) {

    m_keySaveFile = "./AppData/Key.txt";
    m_messageSaveFolder = "./AppData/MessageLogs/";

    m_deviceID = AppConfig::GetDeviceName();
    m_messageReceiver = messageReceiver;
}

Client::~Client() {

    TerminateConnection();

    if (m_user != nullptr) {
        delete m_user;
        m_user = nullptr;
    }
}

void Client::Update() {
    HandleNetworkMessages();
}

bool Client::InitialiseConnection(ENetAddress serverAddress) {

    m_enetClient = enet_host_create(NULL, 1, 2, 0, 0);

    if (m_enetClient == NULL) {
        std::cout << "Unable to initialise client" << std::endl;
        return false;
    }

    m_enetServer = enet_host_connect(m_enetClient, &serverAddress, 2, 0);

    if (m_enetServer == NULL) {
        std::cout << "Unable to locate server" << std::endl;
        return false;
    }

    ENetEvent event;

    if (enet_host_service(m_enetClient, &event, 5000) > 0 && event.type == ENET_EVENT_TYPE_CONNECT) {
        std::cout << "Connection successful" << std::endl;
        return true;
    }
    else {
        std::cout << "Unable to connect to server" << std::endl;
        return false;
    }

}

void Client::HandleNetworkMessages() {

    ENetEvent event;

    while (enet_host_service(m_enetClient, &event, 0.1) != 0) {
        switch (event.type) {
        case ENET_EVENT_TYPE_CONNECT:
            std::cout << "Connected to " << event.peer->address.host << std::endl;
            break;

        case ENET_EVENT_TYPE_RECEIVE:

            HandlePacket(event.packet);
            break;

        case ENET_EVENT_TYPE_DISCONNECT:
            std::cout << "Disconnected from " << event.peer->address.host << std::endl;
            break;

        default:
            break;
        }
    }
}


void Client::TerminateConnection() {
    enet_host_destroy(m_enetClient);
}


bool Client::AttemptLogin(User::UserData* user, std::string password) {

    std::string passwordHash = User::HashPassword(password, user->salt);


    if (passwordHash == user->hashedPassword) {


        m_user = new User(user->username, false);

        m_keySaveFile = "./AppData/";
        m_keySaveFile.append(user->username);
        m_keySaveFile.append("_key.txt");


        for (int i = 0; i < user->friendRequests.size(); i++) {

            m_user->AddActiveRequest(user->friendRequests[i].c_str());
        }


        for (int i = 0; i < user->friends.size(); i++) {

            User::Friend* newFriend = new User::Friend;

            std::memcpy(newFriend->username, user->friends[i].c_str(), 16);
            m_user->AddFriend(newFriend);

            CheckUsername(user->friends[i]);
        }

        char deviceCstr[16];
        std::string deviceName = AppConfig::GetDeviceName();

        for (int i = 0; i < 16; i++) {
            if (i < deviceName.length()) {
                deviceCstr[i] = deviceName[i];
            }
            else {
                deviceCstr[i] = '\0';
            }
        }

        bool newDevice = true;
        for (int i = 0; i < user->deviceKeys.size(); i++) {
            if (AppConfig::DeviceNamesMatch(user->deviceKeys[i].deviceName.c_str(), deviceCstr)) {
                newDevice = false;
            }
        }

        if (newDevice) {

            enet_peer_send(m_enetServer, 0, m_user->AddDevice(m_keySaveFile.c_str()));

            enet_host_flush(m_enetClient);
        }

        char packetType = static_cast<char>(PacketType::LOGIN);

        std::string packetContents;

        packetContents.push_back(packetType);
        packetContents.append(user->username, 16);
        packetContents.append(AppConfig::GetDeviceName());

        ENetPacket* packet = enet_packet_create(packetContents.c_str(), packetContents.length(), ENET_PACKET_FLAG_RELIABLE);

        enet_peer_send(m_enetServer, 0, packet);


        enet_host_flush(m_enetClient);

        return true;
    }

    return false;
}


bool Client::CreateAccount(std::string username, std::string password) {

    char usernameCstr[16];

    for (int i = 0; i < 16; i++) {
        if (i < username.length()) {
            usernameCstr[i] = username[i];
        }
        else {
            usernameCstr[i] = '\0';
        }
    }
    

    std::string salt = User::GenerateSalt(16);

    char packetType = static_cast<char>(PacketType::ACCOUNT_CREATION);
    std::string passwordHash = User::HashPassword(password, salt);

    std::string packetContents;

    packetContents.push_back(packetType);
    packetContents.append(usernameCstr, 16);
    packetContents.append(salt);
    packetContents.append(passwordHash);

    ENetPacket* packet = enet_packet_create(packetContents.c_str(), packetContents.length(), ENET_PACKET_FLAG_RELIABLE);

    enet_peer_send(m_enetServer, 0, packet);

    enet_host_flush(m_enetClient);

    return true;
}


bool Client::ReceiveLoginResponse(enet_uint8* data, size_t dataLength) {

    char* dataOutput = reinterpret_cast<char*>(data);

    size_t flagLength = 1;
    size_t boolLength = 1;
    size_t usernameSize = 16;
    size_t dataSize = dataLength - (boolLength + flagLength + usernameSize);

    size_t startPos = flagLength;

    char username[16];
    std::memcpy(username, &dataOutput[startPos], usernameSize);

    startPos++;

    bool succeeded = data[startPos];
    startPos++;

    if (!succeeded) {
        return false;
    }

    m_user = new User(username, false);

    startPos+= usernameSize;

    m_keySaveFile = "./AppData/";
    m_keySaveFile.append(m_user->username);
    m_keySaveFile.append("_key.txt");

    enet_peer_send(m_enetServer, 0, m_user->AddDevice(m_keySaveFile.c_str()));

    enet_host_flush(m_enetClient);

    delete m_user;
    m_user = nullptr;

    return true;
}


void Client::ReceiveUsernameCheckResponse(enet_uint8* data, size_t dataLength) {
    char* dataOutput = reinterpret_cast<char*>(data);

    size_t flagLength = 1;
    size_t usernameLength = 16;
    size_t boolLength = 1;
    size_t dataSize = dataLength - (boolLength + flagLength + usernameLength);

    size_t startPos = flagLength;

    std::string username(&dataOutput[startPos], usernameLength);
    startPos += usernameLength;

    bool exists = data[startPos];
    startPos++;


    if (!exists) {
        m_messageReceiver->OnReceiveUsernameCheckResponse(username, false, User::UserData());
        return;
    }
    
    std::string dataString(&dataOutput[startPos], dataSize);

    User::UserData userData = User::ReadUserData(dataString);


    
    m_messageReceiver->OnReceiveUsernameCheckResponse(username, true, userData);
    
}

bool Client::CheckUsername(std::string username) {
    if (username.length() > 16) {
        return false;
    }

    char usernameCstr[16];

    for (int i = 0; i < 16; i++) {
        if (i < username.length()) {
            usernameCstr[i] = username[i];
        }
        else if (i >= username.length()) {
            usernameCstr[i] = '\0';
        }
    }
    usernameCstr[15] = '\0';

    char packetType = static_cast<char>(PacketType::USERNAME_CHECK);

    std::string packetContents;

    packetContents.push_back(packetType);
    packetContents.append(usernameCstr, 16);

    ENetPacket* packet = enet_packet_create(packetContents.c_str(), packetContents.length(), ENET_PACKET_FLAG_RELIABLE);

    enet_peer_send(m_enetServer, 0, packet);

    enet_host_flush(m_enetClient);

    return true;
}

void Client::HandlePacket(ENetPacket* packet) {

    std::chrono::system_clock::time_point now = std::chrono::system_clock::now();
    long long milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();

    PacketType packetType;

    //check that packet id is recognised
    if (packet->data[0] < (int)PacketType::MAX_SIZE) {
        packetType = static_cast<PacketType>(packet->data[0]);
    }
    else {
        return;
    }

    //read packet id
    switch (packetType)
    {
    case PacketType::FRIEND_REQUEST:

        m_messageReceiver->OnReceiveFriendRequest(m_user->ReceiveFriendRequest(packet->data, packet->dataLength));
      
        break;
    case PacketType::PRIVATE_MESSAGE:
        
        std::cout << "Receive Time: " << milliseconds << std::endl;
        m_messageReceiver->OnReceivePrivateMessage(m_user->ReceivePrivateMessage(packet->data, m_keySaveFile.c_str(), packet->dataLength));
      
        break;
    case PacketType::PUBLIC_MESSAGE:

        m_messageReceiver->OnReceivePublicMessage(m_user->ReceivePublicMessage(packet->data, packet->dataLength));
       
        break;
    case PacketType::FRIEND_REQUEST_RESPONSE:
       
        m_messageReceiver->OnReceiveFriendRequestResponse(m_user->ReceiveFriendRequestResponse(packet->data, packet->dataLength));
       
        break;
    case PacketType::ACCOUNT_CREATION_RESPONSE:
       
        m_messageReceiver->OnReceiveAccountCreationResponse(ReceiveLoginResponse(packet->data, packet->dataLength));
       
        break;
    case PacketType::USERNAME_CHECK_RESPONSE:
        
        if (m_user != nullptr) {
            m_user->ReceiveUsernameCheckResponse(packet->data, packet->dataLength);
        }
        else {
            ReceiveUsernameCheckResponse(packet->data, packet->dataLength); 
        }
      
        break;

    default:

        break;
    }

    enet_packet_destroy(packet);
}

void Client::SendPrivateMessage(User::Friend recipient, std::string messageContents) {

    if (m_user == nullptr) {
        return;
    }

    for (int i = 0; i < recipient.keys.size(); i++) {
        ENetPacket* outPacket = m_user->GeneratePrivateMessage(recipient.keys[i].publicKey, recipient.username, recipient.keys[i].deviceName, messageContents);
        enet_peer_send(m_enetServer, 0, outPacket);
        enet_host_flush(m_enetClient);
    }


    std::chrono::system_clock::time_point now = std::chrono::system_clock::now();
    long long milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();

    std::cout << "Send Time: " << milliseconds << std::endl;

    //generate file contents
    time_t currentTime = time(NULL);

    char* time = ctime(&currentTime);

    std::string fileContents = m_user->username;
    fileContents.append(": ");
    fileContents.append(time);
    fileContents.append(messageContents);

    unsigned char* file = new unsigned char[fileContents.length()];

    std::memcpy(file, fileContents.c_str(), fileContents.length());

    std::string hexString = User::ToHexadecimal(file, fileContents.length());
    hexString.push_back('\n');


    //write to file
    std::string filePath = m_messageSaveFolder;
    filePath.append(m_user->username);
    filePath.push_back('-');
    filePath.append(recipient.username);
    filePath.append(".txt");

    std::fstream ostream;

    ostream.open(filePath, std::ios::out | std::ios::app);
    
    if (ostream.is_open()) {
        ostream.write(hexString.c_str(), hexString.length());
        ostream.close();
    }

    delete[] file;
}

void Client::SendPublicMessage(std::string messageContents) {

    if (m_user == nullptr) {
        return;
    }

    ENetPacket* outPacket = m_user->GeneratePublicMessage(messageContents);
    enet_peer_send(m_enetServer, 0, outPacket);
    enet_host_flush(m_enetClient);
}

void Client::SendFriendRequest(std::string recipient) {

    if (m_user == nullptr) {
        return;
    }

    char username[16];
    User::FormatUsername(recipient, username);

    ENetPacket* outPacket = m_user->GenerateFriendRequest(username);
    enet_peer_send(m_enetServer, 0, outPacket);
    enet_host_flush(m_enetClient);
}

void Client::SendFriendRequestResponse(std::string recipient, bool accepted) {
    if (m_user == nullptr) {
        return;
    }

    char username[16];

    for (int i = 0; i < 16; i++) {
        if (i < recipient.size()) {
            username[i] = recipient.c_str()[i];
        }
        else {
            username[i] = '\0';
        }
    }

    ENetPacket* outPacket = m_user->GenerateFriendRequestResponse(username, accepted);
    enet_peer_send(m_enetServer, 0, outPacket);

    enet_host_flush(m_enetClient);
}

void Client::SaveMessage(User::PrivateMessage message) {
    if (m_user == nullptr) {
        return;
    }

    std::string fileEntry;
    fileEntry.append(message.sender);
    fileEntry.append(": ");
    fileEntry.append(message.timeSent);
    fileEntry.append(message.content);

    unsigned char* file = new unsigned char[fileEntry.length()];

    std::memcpy(file, fileEntry.c_str(), fileEntry.length());

    std::string hexString = User::ToHexadecimal(file, fileEntry.length());
    hexString.push_back('\n');

  
    std::string filePath = m_messageSaveFolder;
    filePath.append(m_user->username);
    filePath.push_back('-');
    filePath.append(message.sender.c_str());
    filePath.append(".txt");


    std::fstream ostream;
     
    ostream.open(filePath, std::ios::out | std::ios::app);

    if (ostream.is_open()) {

        ostream.write(hexString.c_str(), hexString.length());
        ostream.close();
    }

    delete[] file;
}

std::vector<std::string> Client::ReadMessageLog(char user[16]) {

    if (m_user == nullptr) {
        return std::vector<std::string>();
    }

    std::vector<std::string> hexArray;
    std::vector<std::string> outArray;


    //read file
    std::string filePath = m_messageSaveFolder;
    filePath.append(m_user->username);
    filePath.push_back('-');
    filePath.append(user);
    filePath.append(".txt");

    std::fstream istream;

    istream.open(filePath, std::ios::in);

    if (istream.is_open()) {

        while (!istream.eof()) {
            std::string line;
            std::getline(istream, line);
            hexArray.push_back(line);
        }
        
        //decode hex
        for (int i = 0; i < hexArray.size(); i++) {
            if (hexArray[i].length() < 1) {
                continue;
            }
            size_t bufferLength = (hexArray[i].length() / 4) + 1;

            unsigned char* rawBytes = new unsigned char[bufferLength];

            User::FromHexadecimal(hexArray[i], rawBytes, bufferLength);

            char* chars = reinterpret_cast<char*>(rawBytes);

            std::string outEntry(chars, bufferLength);

            outArray.push_back(outEntry);

            delete[] rawBytes;
        }

        istream.close();
    }
   return outArray;
}
