#pragma once

#include "User.h"

class MessageReceiver {
	public:
	virtual void OnReceivePrivateMessage(User::PrivateMessage) = 0;
	virtual void OnReceivePublicMessage(User::PublicMessage) = 0;
	virtual void OnReceiveFriendRequest(User::FriendRequest) = 0;
	virtual void OnReceiveFriendRequestResponse(User::Friend) = 0;
	virtual void OnReceiveAccountCreationResponse(bool) = 0;
	virtual void OnReceiveUsernameCheckResponse(std::string username, bool exists, User::UserData data) = 0;
};