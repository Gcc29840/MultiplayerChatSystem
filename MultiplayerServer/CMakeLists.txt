# Server cmake file


cmake_minimum_required(VERSION 3.8)

project(MultiplayerServer)

add_executable(MultiplayerServer "MultiplayerServer.cpp")

target_link_libraries(MultiplayerServer PRIVATE MultiplayerChatLibrary)