#pragma once
#include <string>


class AppConfig {
public:

	static std::string GetDeviceName();
	static bool DeviceNamesMatch(const char* first, const char* second);
};