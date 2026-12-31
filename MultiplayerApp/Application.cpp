#include "Application.h"
#include <iostream>
#include <conio.h>
#include <vector>

Application::Application() {
    cachedUsername = "";
    m_consoleInput = "";

    m_appState = ENTRY;
}

Application::~Application() {
    if (m_webClient != nullptr) {
        delete m_webClient;
        m_webClient = nullptr;
    }
}

void Application::Initialise(std::string hostName) {
    enet_initialize();

    m_webClient = new Client(this);

    ENetAddress address;
    enet_address_set_host(&address, hostName.c_str());
    address.port = 1234;

    if (m_webClient->InitialiseConnection(address)) {
        ShowState(ENTRY);
    }
}

void Application::Update() { 
    m_webClient->Update();
    HandleInput();
}

void Application::HandleInput() {
    if (_kbhit()) {
        char inputChar = getch();
        if (inputChar == '\r') {
            std::cout << '\n';
            SelectAction(m_consoleInput);
            m_consoleInput.clear();
        }
        else if (inputChar == '\b') {
            std::cout << "\b \b";
            m_consoleInput.erase(m_consoleInput.end() - 1);
        }
        else {
            std::cout << inputChar;
            m_consoleInput.push_back(inputChar);
        }
    }
}

void Application::SelectAction(std::string command) {

    if (command == "/c") {
        ShowState(m_appState);
        return;
    }

    switch (m_appState)
    {
    case Application::ENTRY:
        if (command == "1") {
            m_appState = LOGIN_USERNAME;
            ShowState(LOGIN_USERNAME);
        }
        else if (command == "2") {
            m_appState = CREATE_ACCOUNT_USERNAME;
            ShowState(CREATE_ACCOUNT_USERNAME);
        }
        else {
            ShowState(ENTRY);
        }

        break;
    case Application::LOGIN_USERNAME:
        if (m_webClient->CheckUsername(command) == false) {
            std::cout << "Invalid username" << std::endl;
            ShowState(LOGIN_USERNAME); 
        }
        else {
            std::cout << "Please wait for server response" << std::endl;
        }

        break;
    case Application::LOGIN_PASSWORD:
        if (m_webClient->AttemptLogin(&cachedUser, command) == true) {
            m_appState = MAIN;
            ShowState(MAIN);
        }
        else {
            std::cout << "Incorrect password." << std::endl;
            m_appState = LOGIN_USERNAME;
            ShowState(LOGIN_USERNAME);
        }

        break;
    case Application::CREATE_ACCOUNT_USERNAME:
        if (m_webClient->CheckUsername(command) == false) {
            std::cout << "Invalid username" << std::endl;
            ShowState(LOGIN_USERNAME);
        }
        else {
            std::cout << "Please wait for server response" << std::endl;
        }

        break;
    case Application::CREATE_ACCOUNT_PASSWORD:
        m_webClient->CreateAccount(cachedUsername, command);

        std::cout << "Please wait for server response" << std::endl;

        break;
    case Application::MAIN:
        if (command == "1") {
            m_appState = SELECT_FRIEND;
        }
        if (command == "2") {
            m_appState = SEND_PUBLIC_MESSAGE;
        }
        if (command == "3") {
            m_appState = SELECT_FRIEND_REQUEST;
        }
        if (command == "4") {
            m_appState = SEND_FRIEND_REQUEST;
        }

        ShowState(m_appState);

        break;
    case Application::SELECT_FRIEND:
        if (command == "/b") {
            m_appState = MAIN;
        }
        else {
            for (int i = 0; i < m_webClient->GetFriends().size(); i++) {
                User::Friend* currentFriend = m_webClient->GetFriends()[i];
                char username[16];
                User::FormatUsername(command, username);

                if (User::UsernamesMatch(currentFriend->username, username)) {
                    cachedFriend = currentFriend;
                    m_appState = SEND_PRIVATE_MESSAGE;
                    break;
                }
            }
        }
        ShowState(m_appState);

        break;
    case Application::SEND_PRIVATE_MESSAGE:
        if (command == "/b") {
            m_appState = SELECT_FRIEND;
        }
        else {
            m_webClient->SendPrivateMessage(*cachedFriend, command);
            std::cout << "Message Sent." << std::endl;
        }
        ShowState(m_appState);

        break;
    case Application::SEND_PUBLIC_MESSAGE:
        if (command == "/b") {
            m_appState = MAIN;
        }
        else {
            m_webClient->SendPublicMessage(command);
            std::cout << "Message Sent." << std::endl;
        }
        ShowState(m_appState);

        break;
    case Application::SEND_FRIEND_REQUEST:
        if (command == "/b") {
            m_appState = MAIN;
        }
        else if (command.length() < 16) {
            m_webClient->SendFriendRequest(command.c_str());
            std::cout << "Message Sent." << std::endl;
        }
        else {
            std::cout << "Invalid Username" << std::endl;
        }
        ShowState(m_appState);

        break;
    case Application::SELECT_FRIEND_REQUEST:
        if (command == "/b") {
            m_appState = MAIN;
        }
        else if (command.length() < 16) {
            cachedUsername = command;
            m_appState = MANAGE_FRIEND_REQUEST;
        }
        else {
            std::cout << "Invalid username" << std::endl;
        }
        ShowState(m_appState);

        break;
    case Application::MANAGE_FRIEND_REQUEST:
        if (command == "/b") {
            m_appState = SELECT_FRIEND_REQUEST;
        }
        if (command == "ACCEPT") {
            m_webClient->SendFriendRequestResponse(cachedUsername.c_str(), true);
        }
        if (command == "DECLINE") {
            m_webClient->SendFriendRequestResponse(cachedUsername.c_str(), false);
        }
        ShowState(m_appState);

        break;
    default:
        std::cout << "Yikesies, unrecognised application state :/" << std::endl;
        break;
    }
}

void Application::ShowState(ApplicationState state) {

    switch (state)
    {
    case Application::ENTRY:
        std::cout << "Welcome to Georgia's chat program!!!" << std::endl;
        std::cout << "Type 1 to log in, or type 2 to sign up" << std::endl;
        break;
    case Application::LOGIN_USERNAME:
        std::cout << "Please enter your username." << std::endl;
        break;
    case Application::LOGIN_PASSWORD:
        std::cout << "Please enter your password." << std::endl;
        break;
    case Application::CREATE_ACCOUNT_USERNAME:
        std::cout << "Please enter a username. Usernames cannot be more than 15 characters" << std::endl;
        break;
    case Application::CREATE_ACCOUNT_PASSWORD:
        std::cout << "Username available. Please enter a password." << std::endl;
        break;
    case Application::MAIN:
        std::cout << "What would you like to do?" << std::endl;
        std::cout << "TYPE 1 to view and send private messages." << std::endl;
        std::cout << "TYPE 2 to send a public message." << std::endl;
        std::cout << "TYPE 3 to view and manage friend requests." << std::endl;
        std::cout << "TYPE 4 to send a friend request." << std::endl;

        break;
    case Application::SELECT_FRIEND:
        PrintFriendsList();
        std::cout << "Choose a friend to view and send messages." << std::endl;
        std::cout << "Enter /b at any time to go back" << std::endl;
        break;
    case Application::SEND_PRIVATE_MESSAGE:
        PrintMessageHistory(cachedFriend->username);
        std::cout << "Enter a message to send: " << std::endl;
        std::cout << "Enter /b at any time to go back" << std::endl;

        break;
    case Application::SEND_PUBLIC_MESSAGE:
        std::cout << "Enter a message to send: " << std::endl;
        std::cout << "Enter /b at any time to go back" << std::endl;

        break;
    case Application::SEND_FRIEND_REQUEST:
        std::cout << "Enter a friend's username to send a request: " << std::endl;
        std::cout << "Enter /b at any time to go back" << std::endl;
        break;
    case Application::SELECT_FRIEND_REQUEST:
        PrintFriendRequests();
        std::cout << "Enter a username to manage the request: " << std::endl;
        std::cout << "Enter /b at any time to go back" << std::endl;
        break;
    case Application::MANAGE_FRIEND_REQUEST:
        std::cout << "Type ACCEPT to accept the request, or DECLINE to decline it: " << std::endl;
        std::cout << "Enter /b at any time to go back" << std::endl;
        break;
    default:
        std::cout << "Yikesies, unrecognised application state :/" << std::endl;
        break;
    }
    std::cout << "\n";
}

void Application::PrintMessageHistory(char recipient[16]) {

    std::vector<std::string> messageLog = m_webClient->ReadMessageLog(recipient);

    for (int i = 0; i < messageLog.size(); i++) {
        std::cout << messageLog[i] << std::endl;
    }
}

void Application::PrintFriendsList() {
    std::vector<User::Friend*> friendsList = m_webClient->GetFriends();

    for (int i = 0; i < friendsList.size(); i++) {

        std::string username = friendsList[i]->username;

        std::cout << username << std::endl;
    }
}

void Application::PrintFriendRequests() {
    std::vector<std::string> requests = m_webClient->GetFriendRequests();

    for (int i = 0; i < requests.size(); i++) {
        std::cout << requests[i] << std::endl;
    }
}

void Application::OnReceivePrivateMessage(User::PrivateMessage message) {
    m_webClient->SaveMessage(message);
    std::cout << message.timeSent << " NOTIFICATION: Private message received from " << message.sender << std::endl;
    std::cout << message.content << std::endl;
    std::cout << "Type /c to close notification." << std::endl;
}

void Application::OnReceivePublicMessage(User::PublicMessage message) {
    std::cout << message.timeSent << " NOTIFICATION: Public message received from " << message.sender << std::endl;
    std::cout << message.content << std::endl;
    std::cout << "Type /c to close notification." << std::endl;
}

void Application::OnReceiveFriendRequest(User::FriendRequest request) {
    std::cout << request.timeReceived << " NOTIFICATION: Friend request received from " << request.sender << std::endl;
    std::cout << "Type /c to close notification." << std::endl;

}

void Application::OnReceiveFriendRequestResponse(User::Friend newFriend) {
    std::cout << "NOTIFICATION: " << newFriend.username << " is now your friend." << std::endl;
    std::cout << "Type /c to close notification." << std::endl;
}

void Application::OnReceiveAccountCreationResponse(bool successful) {
    if (successful) {
        std::cout << "Account creation successful." << std::endl;
        std::cout << "Please log in to your new account." << std::endl;
        m_appState = LOGIN_USERNAME;
        ShowState(LOGIN_USERNAME);
    }
    else {
        std::cout << "Account creation unsuccessful." << std::endl;
        m_appState = CREATE_ACCOUNT_USERNAME;
        ShowState(CREATE_ACCOUNT_USERNAME);
    }
}

void Application::OnReceiveUsernameCheckResponse(std::string username, bool exists, User::UserData data) {

    if (m_appState == CREATE_ACCOUNT_USERNAME) {
        if (exists) {
            std::cout << "Username already taken." << std::endl;
            ShowState(CREATE_ACCOUNT_USERNAME);
        }
        else {
            cachedUsername = username;
            m_appState = CREATE_ACCOUNT_PASSWORD;
            ShowState(CREATE_ACCOUNT_PASSWORD);
        }
    }
    else if (m_appState == LOGIN_USERNAME) {
        if (exists) {
            cachedUser = data;
            m_appState = LOGIN_PASSWORD;
            ShowState(LOGIN_PASSWORD);
        }
        else {
            std::cout << "Account does not exist." << std::endl;
            ShowState(LOGIN_USERNAME);
        }
    }
}



