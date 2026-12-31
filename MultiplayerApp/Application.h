#pragma once
#include "Client.h"
#include "MessageReceiver.h"


class Application : public MessageReceiver {
public:
	enum ApplicationState {
		ENTRY, LOGIN_USERNAME, LOGIN_PASSWORD, CREATE_ACCOUNT_USERNAME, CREATE_ACCOUNT_PASSWORD, MAIN, SELECT_FRIEND, SEND_PRIVATE_MESSAGE, SEND_PUBLIC_MESSAGE, SEND_FRIEND_REQUEST, SELECT_FRIEND_REQUEST, MANAGE_FRIEND_REQUEST, MAX_SIZE
	};

	Application();
	~Application();

	void Initialise(std::string hostName);
	void Update();
	void HandleInput();

	void SelectAction(std::string command);
	void ShowState(ApplicationState state);

	void PrintMessageHistory(char recipient[16]);
	void PrintFriendsList();
	void PrintFriendRequests();

	virtual void OnReceivePrivateMessage(User::PrivateMessage message);
	virtual void OnReceivePublicMessage(User::PublicMessage message);
	virtual void OnReceiveFriendRequest(User::FriendRequest request);
	virtual void OnReceiveFriendRequestResponse(User::Friend newFriend);
	virtual void OnReceiveAccountCreationResponse(bool successful);
	virtual void OnReceiveUsernameCheckResponse(std::string username, bool exists, User::UserData data);

private:
	Client* m_webClient = nullptr;

	User::UserData cachedUser;
	std::string cachedUsername;
	User::Friend* cachedFriend = nullptr;


	bool signedIn = false;

	ApplicationState m_appState;

	std::string m_consoleInput;
};