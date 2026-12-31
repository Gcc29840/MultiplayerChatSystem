#include "AppConfig.h"

#ifdef _WIN32 
#include <Windows.h>
#else
#include <unistd.h>
#include <limits.h>
#endif

std::string AppConfig::GetDeviceName() {
	//if on windows
#ifdef _WIN32

	char buffer[MAX_COMPUTERNAME_LENGTH + 1];
	DWORD size = sizeof(buffer);
	GetComputerNameA(buffer, &size);

	return std::string(buffer, size);

	//mac/linux
#else

	char buffer[HOST_NAME_MAX + 1];
	gethostname(buffer, sizeof(buffer));
	return std::string(buffer);

#endif // _WIN32

	//ruh roh
	return "n/a";
}

bool AppConfig::DeviceNamesMatch(const char* first, const char* second) {
	
	for (int i = 0; i < MAX_COMPUTERNAME_LENGTH; i++) {
		if (first[i] != second[i]) {
			return false;
		}
	}
	return true;
}
