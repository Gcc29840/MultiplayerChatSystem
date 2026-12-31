#include "Server.h"
#include <fstream>
#include <iostream>

Server::Server() {

    m_userListFilePath = "./UserData/_UserList.txt";
    m_userDataFolderPath = "./UserData/";

    std::fstream stream;

    stream.open(m_userListFilePath, std::ios::in);

    if (stream.is_open()) {
        while (!stream.eof() && stream.peek() != EOF) {
            char username[16];
            stream.get(username, 16);

            std::string string(username, 16);
            m_users.push_back(string);

            stream.seekg(1, std::ios::cur);
        }
        stream.close();
    }

    m_maxClients = 32;

    Initialise();
}


Server::~Server() {
    ShutDown();
}


bool Server::Initialise() {

    ENetAddress address;
    
    address.host = ENET_HOST_ANY;
    address.port = 1234;

    m_enetServer = enet_host_create(&address, m_maxClients, 2, 0, 0);

    if (m_enetServer == NULL) {
        std::cout << "Unable to initialise server" << std::endl;
        return false;
    }

    std::cout << m_enetServer->address.host << ", " << m_enetServer->address.port << std::endl;

    return true;
}


void Server::HandleNetworkMessages() {

    ENetEvent event;

    while (enet_host_service(m_enetServer, &event, 0.1) != 0) {
        switch (event.type) {
        case ENET_EVENT_TYPE_CONNECT:
            std::cout << "New client connected from " << event.peer->address.host << std::endl;
            break;

        case ENET_EVENT_TYPE_RECEIVE:

            HandlePacket(event.packet, event.peer);
            break;

        case ENET_EVENT_TYPE_DISCONNECT:
            std::cout << "Client Disconnected from " << event.peer->address.host << std::endl;
            for (int i = 0; i < m_currentlyActiveUsers.size(); i++) {
                if (event.peer->address.host == m_currentlyActiveUsers[i]->currentAddress.host && event.peer->address.port == m_currentlyActiveUsers[i]->currentAddress.port) {
                    m_currentlyActiveUsers.erase(m_currentlyActiveUsers.begin() + i);
                }
            }
            break;

        default:
            std::cout << "Unrecognised event occurred on server." << std::endl;
            break;
        }
    }
}


void Server::HandlePacket(ENetPacket* packet, ENetPeer* peer) {
    PacketType packetType;

    //check that packet id is recognised
    if (packet->data[0] < (int)PacketType::MAX_SIZE) {
        packetType = static_cast<PacketType>(packet->data[0]);
    }
    else {
        return;
    }

    switch (packetType) {
    case PacketType::FRIEND_REQUEST:

        DeliverFriendRequest(packet);
        
        break;
    case PacketType::PUBLIC_MESSAGE:

        DeliverPublicMessage(packet);

        break;
    case PacketType::PRIVATE_MESSAGE:

        DeliverPrivateMessage(packet);

        break;
    case PacketType::FRIEND_REQUEST_RESPONSE:

        DeliverFriendRequestResponse(packet, peer);

        break;
    case PacketType::USERNAME_CHECK:

        CheckUsername(packet->data, packet->dataLength, peer);

        break;
    case PacketType::ACCOUNT_CREATION:

        AddUser(packet->data, peer, packet->dataLength);

        break;
    case PacketType::NEW_DEVICE:

        AddUserDevice(packet->data, packet->dataLength);

        break;
     case PacketType::LOGIN:

        HandleLogin(packet->data, packet->dataLength, peer);

        break;
    default:
        std::cout << "Unrecognised packet received by server." << std::endl;
        break;
    }

    enet_packet_destroy(packet);
}

void Server::ShutDown() {
    
    enet_host_destroy(m_enetServer);

    for (int i = 0; i < m_currentlyActiveUsers.size(); i++) {
        if (m_currentlyActiveUsers[i] != nullptr) {
            delete m_currentlyActiveUsers[i];
            m_currentlyActiveUsers[i] = nullptr;
        }
    }

}


void Server::AddUser(enet_uint8* data, ENetPeer* peer, size_t length) {

    //read packet
    const char* contents = reinterpret_cast<char*>(data);

    size_t flagSize = 1;
    size_t usernameSize = 16;
    size_t saltSize = 64;
    size_t passwordSize = length - (flagSize + usernameSize + saltSize);

    size_t startPos = flagSize;

    std::string username(&contents[startPos], usernameSize);
    startPos += usernameSize;

    std::string salt(&contents[startPos], saltSize);
    startPos += saltSize;

    std::string passwordHash(&contents[startPos], passwordSize);

    char userCstr[16];
    std::memcpy(userCstr, username.c_str(), username.size());

    char packetType = static_cast<char>(PacketType::ACCOUNT_CREATION_RESPONSE);

    //check username length
    if (username.length() > 16) {
        std::cout << "Server cannot generate account with username greater than 15 characters." << std::endl;


        //send response
        std::string outPacketContents;
        outPacketContents.push_back(packetType);
        outPacketContents.append(username);
        outPacketContents.push_back(false);

        ENetPacket* packet = enet_packet_create(outPacketContents.c_str(), outPacketContents.length(), ENET_PACKET_FLAG_RELIABLE);

        enet_peer_send(peer, 0, packet);

        enet_host_flush(m_enetServer);

        return;
    }

    //check username available
    for (int i = 0; i < m_users.size(); i++) {
        if (User::UsernamesMatch(m_users[i].c_str(), userCstr)) {
            std::cout << "Server cannot generate multiple accounts with same username" << std::endl;
            

            //send response
            std::string outPacketContents;
            outPacketContents.push_back(packetType);
            outPacketContents.append(username);
            outPacketContents.push_back(false);

            ENetPacket* packet = enet_packet_create(outPacketContents.c_str(), outPacketContents.length(), ENET_PACKET_FLAG_RELIABLE);

            enet_peer_send(peer, 0, packet);

            enet_host_flush(m_enetServer);

            return;
        }
    }

    //generate user data struct
    User::UserData newUser;

    std::memcpy(newUser.username, userCstr, 16);
    newUser.isAdmin = false;
    newUser.hashedPassword = passwordHash;
    newUser.salt = salt;
    
    std::string userData = User::WriteUserData(newUser);

    //write user data to file
    std::string userFilePath = m_userDataFolderPath;
    userFilePath.append(userCstr); 
    userFilePath.append(".txt");

    std::fstream stream;

    stream.open(userFilePath.c_str(), std::ios::out | std::ios::trunc);


    if (stream.is_open()) {
        stream.write(userData.c_str(), userData.length());
        stream.close();
    }


    //write username to list of users
    std::string fileEntry = username;
    m_users.push_back(username);

    std::fstream userstream;

    userstream.open(m_userListFilePath.c_str(), std::ios::out | std::ios::app);


    if (userstream.is_open()) {
        userstream.write(username.c_str(), 16);
        userstream.close();
    }


    //send response to peer
    std::string outPacketContents;
    outPacketContents.push_back(packetType);
    outPacketContents.append(username);
    outPacketContents.push_back(true);
    outPacketContents.append(userData);

    ENetPacket* packet = enet_packet_create(outPacketContents.c_str(), outPacketContents.length(), ENET_PACKET_FLAG_RELIABLE);

    enet_peer_send(peer, 0, packet);

    enet_host_flush(m_enetServer);

}


void Server::AddUserDevice(enet_uint8* data, size_t length) {
    //pull contents out of enet packet
    char* contents = reinterpret_cast<char*>(data);

    size_t flagSize = 1;
    size_t terminatorSize = 1;
    size_t usernameSize = 16;
    size_t deviceNameSize = 16;
    size_t keySize = length - (flagSize + usernameSize + deviceNameSize + terminatorSize);

    size_t startPos = flagSize;

    char username[16];
    std::memcpy(username, &contents[startPos], usernameSize);

    startPos+= usernameSize;

    std::string deviceName(&contents[startPos], deviceNameSize);
    startPos+= deviceNameSize;

    std::string publicKey(&contents[startPos], keySize);


    //create device key object from data
    User::DeviceKey deviceKey;

    deviceKey.deviceName = deviceName;
    deviceKey.publicKey = publicKey;


    //pull user info from file
    std::string userFilePath = m_userDataFolderPath;
    userFilePath.append(username);
    userFilePath.append(".txt");

    std::fstream istream;

    istream.open(userFilePath.c_str(), std::ios::in);

    std::string userData;

    if (istream.is_open()) {

        std::string line;

        while (std::getline(istream, line)) {
            userData.append(line);
            userData.push_back('\n');
        }
        istream.close();
    }


    //add new device to user record
    User::UserData* userRecord = new User::UserData(User::ReadUserData(userData));

    userRecord->deviceKeys.push_back(deviceKey);


    //write modified user record to file
    std::string modifiedData = User::WriteUserData(*userRecord);

    std::fstream ostream;

    ostream.open(userFilePath.c_str(), std::ios::out | std::ios::trunc);

    if (ostream.is_open()) {

        ostream.write(modifiedData.c_str(), modifiedData.length());
        ostream.close();
    }

    delete userRecord;
}


void Server::CheckUsername(enet_uint8* data, size_t length, ENetPeer* peer) {

    char* dataOutput = reinterpret_cast<char*>(data);

    size_t flagLength = 1;
    size_t usernameLength = 16;
    
    char username[16];

    std::memcpy(username, &dataOutput[flagLength], usernameLength);


    char packetType = static_cast<char>(PacketType::USERNAME_CHECK_RESPONSE);

    bool userExists = false;
    for (int i = 0; i < m_users.size(); i++) {
        if (User::UsernamesMatch(username, m_users[i].c_str())) {
            userExists = true;
            break;
        }
   }


    if (!userExists) {

        std::string outPacketContents;
        outPacketContents.push_back(packetType);
        outPacketContents.append(username, usernameLength);
        outPacketContents.push_back(false);

        ENetPacket* packet = enet_packet_create(outPacketContents.c_str(), outPacketContents.length(), ENET_PACKET_FLAG_RELIABLE);

        enet_peer_send(peer, 0, packet);

        enet_host_flush(m_enetServer);

        return;
    }

    std::string userFilePath = m_userDataFolderPath;
    userFilePath.append(username);
    userFilePath.append(".txt");

    std::fstream stream;

    stream.open(userFilePath.c_str(), std::ios::in);

    std::string userData;

    if (stream.is_open()) {

        std::string line;

        while (std::getline(stream, line)) {
            userData.append(line);
            userData.push_back('\n');
        }
        stream.close();
    }

    User::UserData outData = User::ReadUserData(userData);

    outData.messageQueue.clear();

    std::string dataText = User::WriteUserData(outData);
   
    std::string outPacketContents;
    outPacketContents.push_back(packetType);
    outPacketContents.append(username, usernameLength);
    outPacketContents.push_back(true);
    outPacketContents.append(dataText);

    ENetPacket* packet = enet_packet_create(outPacketContents.c_str(), outPacketContents.length(), ENET_PACKET_FLAG_RELIABLE);

    enet_peer_send(peer, 0, packet);

    enet_host_flush(m_enetServer);
}


int Server::DeliverPrivateMessage(ENetPacket* packet) {

    char* contents = reinterpret_cast<char*>(packet->data);

    char recipient[16];

    size_t flagSize = 1;
    size_t usernameSize = 16;
    size_t deviceNameSize = 16;

    std::memcpy(&recipient, &contents[flagSize], usernameSize);

    std::string currentDevice(&contents[flagSize + usernameSize], deviceNameSize);

    // check if user exists
        bool userExists = false;

    for (int i = 0; i < m_users.size(); i++) {
        if (User::UsernamesMatch(recipient, m_users[i].c_str())) {
            userExists = true;
        }
    }

    if (!userExists) {
        return -1;
    }

    //send if user online
    ENetPeer* outPeer = GetPeerFromUsername(recipient);

    if (outPeer != nullptr) {
        ENetPacket* outPacket = enet_packet_create(packet->data, packet->dataLength, ENET_PACKET_FLAG_RELIABLE);
        enet_peer_send(outPeer, 0, outPacket);
        enet_host_flush(m_enetServer);
    }
    else {
        std::string saveString = User::ToHexadecimal(packet->data, packet->dataLength - 1);
        saveString.push_back(',');

        std::string userFilePath = m_userDataFolderPath;
        userFilePath.append(recipient);
        userFilePath.append(".txt");

        std::fstream ostream;

        ostream.open(userFilePath.c_str(), std::ios::out | std::ios::app);

        if (ostream.is_open()) {

            ostream.write(saveString.c_str(), saveString.length());
            ostream.close();
        }
    }

    return 0;
}


int Server::DeliverPublicMessage(ENetPacket* packet) {
   
    int returnValue = -1;

    for (int i = 0; i < m_currentlyActiveUsers.size(); i++) {
        for (int i = 0; i < m_enetServer->peerCount; i++) {
            if (m_enetServer->peers[i].address.host == m_currentlyActiveUsers[i]->currentAddress.host && m_enetServer->peers[i].address.port == m_currentlyActiveUsers[i]->currentAddress.port) {
                ENetPacket* outPacket = enet_packet_create(packet->data, packet->dataLength, ENET_PACKET_FLAG_RELIABLE);
    
                ENetPeer* outPeer = &m_enetServer->peers[i];
                
    
                enet_peer_send(outPeer, 0, outPacket);
                enet_host_flush(m_enetServer);
                returnValue++;
                break;
            }
        }
    }


    
    return returnValue;
}


int Server::DeliverFriendRequest(ENetPacket* packet) {

    char* content = reinterpret_cast<char*>(packet->data);

    char recipient[16];
    char sender[16];

    size_t flagSize = 1;
    size_t usernameSize = 16;

    std::memcpy(&recipient, &content[flagSize], usernameSize);
    std::memcpy(&sender, &content[flagSize + usernameSize], usernameSize);

    //check user exists
    bool userExists = false;

    for (int i = 0; i < m_users.size(); i++) {
        if (User::UsernamesMatch(recipient, m_users[i].c_str())) {
            userExists = true;
        }
    }

    if (!userExists) {
        return -1;
    }

    //send if user online
    ENetPeer* outPeer = GetPeerFromUsername(recipient);

    if (outPeer != nullptr) {
        ENetPacket* outPacket = enet_packet_create(packet->data, packet->dataLength, ENET_PACKET_FLAG_RELIABLE);
        enet_peer_send(outPeer, 0, outPacket);
        enet_host_flush(m_enetServer);
    }


    //pull user info from file
    std::string userFilePath = m_userDataFolderPath;
    userFilePath.append(recipient);
    userFilePath.append(".txt");

    std::fstream istream;

    istream.open(userFilePath.c_str(), std::ios::in);

    std::string userData;

    if (istream.is_open()) {

        std::string line;

        while (std::getline(istream, line)) {
            userData.append(line);
            userData.push_back('\n');
        }
        istream.close();
    }


    //add request to user record

    User::UserData* data = new User::UserData(User::ReadUserData(userData));


    data->friendRequests.push_back(std::string(sender, 16));


    //write modified user record to file
    std::string modifiedData = User::WriteUserData(*data);

    std::fstream ostream;

    ostream.open(userFilePath.c_str(), std::ios::out | std::ios::trunc);

    if (ostream.is_open()) {

        ostream.write(modifiedData.c_str(), modifiedData.length());
        ostream.close();
    }
    delete data;

    return 0;
}


int Server::DeliverFriendRequestResponse(ENetPacket* packet, ENetPeer* peer) {

    char* contents = reinterpret_cast<char*>(packet->data);

    char recipient[16];
    char sender[16];
    bool accepted;

    size_t flagSize = 1;
    size_t usernameSize = 16;
    size_t boolSize = false;

    std::memcpy(&recipient, &contents[flagSize], usernameSize);
    std::memcpy(&sender, &contents[flagSize + usernameSize], usernameSize);
    accepted = contents[flagSize + (usernameSize * 2)];

    //check if user exists
    bool userExists = false;

    for (int i = 0; i < m_users.size(); i++) {
        if (User::UsernamesMatch(recipient, m_users[i].c_str())) {
            userExists = true;
        }
    }

    if (!userExists) {
        return -1;
    }


    //pull sender's user info from file
    std::string userFilePath = m_userDataFolderPath;
    userFilePath.append(sender);
    userFilePath.append(".txt");

    std::fstream istream;

    istream.open(userFilePath.c_str(), std::ios::in);

    std::string userData;

    if (istream.is_open()) {

        std::string line;

        while (std::getline(istream, line)) {
            userData.append(line);
            userData.push_back('\n');
        }
        istream.close();
    }

    

    //remove request from sender's user record
    User::UserData* data = new User::UserData(User::ReadUserData(userData));

    for (int i = 0; i < data->friendRequests.size(); i++) {
        if (User::UsernamesMatch(data->friendRequests[i].c_str(), recipient)) {
            data->friendRequests.erase(data->friendRequests.begin() + i);
            break;
        }
    }

    data->friends.push_back(std::string(recipient, 16));

    //write sender's modified user record to file
    std::string modifiedData = User::WriteUserData(*data);

    std::fstream ostream;

    ostream.open(userFilePath.c_str(), std::ios::out | std::ios::trunc);

    if (ostream.is_open()) {

        ostream.write(modifiedData.c_str(), modifiedData.length());
        ostream.close();
    }


    //check if request was accepted and modify user friend lists
    if (accepted == true) {

        
        //pull recipient's user info from file
        std::string receiverFilePath = m_userDataFolderPath;
        receiverFilePath.append(recipient);
        receiverFilePath.append(".txt");

        std::fstream receiveristream;

        receiveristream.open(receiverFilePath.c_str(), std::ios::in);

        std::string receiverUserData;

        if (receiveristream.is_open()) {

            std::string line;

            while (std::getline(receiveristream, line)) {
                receiverUserData.append(line);
                receiverUserData.push_back('\n');
            }          
            receiveristream.close();
        }

        User::UserData* receiverData = new User::UserData(User::ReadUserData(receiverUserData));

        receiverData->friends.push_back(std::string(sender, 16));

        //write recipient's modified user record to file
        std::string modifiedReceiverData = User::WriteUserData(*receiverData);

        std::fstream receiverostream;

        receiverostream.open(receiverFilePath.c_str(), std::ios::out | std::ios::trunc);

        if (receiverostream.is_open()) {

            receiverostream.write(modifiedReceiverData.c_str(), modifiedReceiverData.length());
            receiverostream.close();
        }


        //if request was accepted, send packet to each user with other user's info

        char flag = static_cast<char>(PacketType::FRIEND_REQUEST_RESPONSE);

        std::string outSenderContents;
        outSenderContents.push_back(flag);
        outSenderContents.append(receiverUserData);

        std::string outReceiverContents;
        outReceiverContents.push_back(flag);
        outReceiverContents.append(userData);


        //send recipient's data to sender
        ENetPacket* outPacketforSender = enet_packet_create(outSenderContents.c_str(), outSenderContents.size(), ENET_PACKET_FLAG_RELIABLE);

        enet_peer_send(peer, 0, outPacketforSender);


        //send if user is online
       
        ENetPeer* outPeer = GetPeerFromUsername(recipient);

        if (outPeer != nullptr) {
            ENetPacket* outPacketforReceiver = enet_packet_create(outReceiverContents.c_str(), outReceiverContents.size(), ENET_PACKET_FLAG_RELIABLE);

            enet_peer_send(outPeer, 0, outPacketforReceiver);
        }

        delete receiverData;
    }
    delete data;
    enet_host_flush(m_enetServer);
}

void Server::HandleLogin(enet_uint8* data, size_t length, ENetPeer* peer) {
    //read packet
    char* packetContents = reinterpret_cast<char*>(data);

    size_t flagSize = 1;
    size_t usernameSize = 16;
    size_t deviceNameSize = 16;

    char username[16];

    std::memcpy(username, &packetContents[flagSize], usernameSize);

    std::string deviceName(&packetContents[flagSize + usernameSize], deviceNameSize);


    //generate session data
    User::Session* newSession = new User::Session;

    std::memcpy(newSession->username, username, usernameSize);
    newSession->currentAddress = peer->address;
    newSession->currentDevice = deviceName;

    m_currentlyActiveUsers.push_back(newSession);


    //pull user info from file
    std::string userFilePath = m_userDataFolderPath;
    userFilePath.append(username);
    userFilePath.append(".txt");

    std::fstream istream;

    istream.open(userFilePath.c_str(), std::ios::in);

    std::string userData;

    if (istream.is_open()) {

        std::string line;

        while (std::getline(istream, line)) {
            userData.append(line);
            userData.push_back('\n');
        }
        istream.close();
    }

    //copy out data, and then clear message queue
    User::UserData userRecord = User::ReadUserData(userData);
    User::UserData modifiedRecord = userRecord;
    modifiedRecord.messageQueue.clear();

    //save cleared version to file
    std::string newData = User::WriteUserData(modifiedRecord);

    std::fstream ostream;

    ostream.open(userFilePath.c_str(), std::ios::out | std::ios::trunc);

    if (ostream.is_open()) {

        ostream.write(newData.c_str(),newData.length());
        ostream.close();
    }

    for (int i = 0; i < userRecord.messageQueue.size(); i++) {

        int bufferSize = (userRecord.messageQueue[i].length() / 4) + 1;

        unsigned char* buffer = new unsigned char[bufferSize];

        User::FromHexadecimal(userRecord.messageQueue[i], buffer, bufferSize);


        ENetPacket* messagePacket = enet_packet_create(buffer, bufferSize, ENET_PACKET_FLAG_RELIABLE);
        DeliverPrivateMessage(messagePacket);

        delete[] buffer;
    } 
}


ENetPeer* Server::GetPeerFromUsername(char username[16]) {
    for (int i = 0; i < m_currentlyActiveUsers.size(); i++) {
        if (User::UsernamesMatch(m_currentlyActiveUsers[i]->username, username)) {
            ENetAddress currentAddress = m_currentlyActiveUsers[i]->currentAddress;

            for (int i = 0; i < m_enetServer->peerCount; i++) {
                if (m_enetServer->peers[i].address.host == currentAddress.host && m_enetServer->peers[i].address.port == currentAddress.port) {
                    return &m_enetServer->peers[i];
                }
            }
        }
    }
    return nullptr;
}