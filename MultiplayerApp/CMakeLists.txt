#App cmake file

cmake_minimum_required(VERSION 3.8)

project(MultiplayerApp)

add_executable(MultiplayerApp "MultiplayerApp.cpp" "Application.h" "Application.cpp")

target_link_libraries(MultiplayerApp PRIVATE MultiplayerChatLibrary)