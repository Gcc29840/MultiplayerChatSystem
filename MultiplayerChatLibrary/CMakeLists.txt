# Library Cmake Lists

cmake_minimum_required(VERSION 3.8)

project(MultiplayerChatLibrary)

include_directories(${PROJECT_SOURCE_DIR}/include)

set(INCLUDE_FILES
	include/framework.h
	include/pch.h
	include/User.h
	include/Server.h
	include/Client.h
	include/AppConfig.h
	include/MessageReceiver.h
)

set(SOURCE_FILES
	MultiplayerChatLibrary.cpp
	pch.cpp
	User.cpp
	Server.cpp
	Client.cpp
	AppConfig.cpp
	MessageReceiver.cpp
)

set(OPENSSL_ROOT_DIR
	"external/openssl-3.5.9/x64-Release"
)

source_group(include FILES ${INCLUDE_FILES})
source_group(source FILES ${SOURCE_FILES})

add_library(MultiplayerChatLibrary STATIC 
	${INCLUDE_FILES}
	${SOURCE_FILES}
)

find_package(OpenSSL REQUIRED)

add_subdirectory("external/enet-1.3.18" EXCLUDE_FROM_ALL)


target_precompile_headers(MultiplayerChatLibrary PRIVATE
	${INCLUDE_FILES}
)

target_include_directories(MultiplayerChatLibrary 
	PUBLIC "external/enet-1.3.18/include"
	PUBLIC "external/openssl-3.5.9/x64-Release/include/openssl"
	PUBLIC "include"
)

target_link_libraries(MultiplayerChatLibrary 
	PRIVATE enet
	PRIVATE OpenSSL::Crypto
)


if (CMAKE_VERSION VERSION_GREATER 3.12)
  set_property(TARGET MultiplayerChatLibrary PROPERTY CXX_STANDARD 20)
endif()

if(WIN32)
    target_link_libraries(MultiplayerChatLibrary PRIVATE ws2_32 winmm)
endif()


