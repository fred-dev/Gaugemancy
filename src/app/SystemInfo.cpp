#include "SystemInfo.h"

#include <cstdlib>
#include <fstream>
#include <sstream>

#if !defined(_WIN32)
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <unistd.h>
#endif

namespace gm {

namespace {
bool readFirstLine(const char * path, std::string & line) {
	std::ifstream in(path);
	return static_cast<bool>(in && std::getline(in, line));
}

std::string firstIpv4() {
#if defined(_WIN32)
	return "";
#else
	struct ifaddrs * list = nullptr;
	if (getifaddrs(&list) != 0) return "";
	std::string found;
	for (struct ifaddrs * a = list; a != nullptr && found.empty(); a = a->ifa_next) {
		if (a->ifa_addr == nullptr || a->ifa_addr->sa_family != AF_INET) continue;
		char text[INET_ADDRSTRLEN] = {};
		const auto * address = reinterpret_cast<const struct sockaddr_in *>(a->ifa_addr);
		if (inet_ntop(AF_INET, &address->sin_addr, text, sizeof(text)) == nullptr) continue;
		std::string ip = text;
		if (ip.rfind("127.", 0) != 0) found = ip;
	}
	freeifaddrs(list);
	return found;
#endif
}
} // namespace

SystemInfo SystemInfo::read() {
	SystemInfo info;
#if !defined(_WIN32)
	char host[256] = {};
	if (gethostname(host, sizeof(host) - 1) == 0) info.hostname = host;
#endif
	info.ipAddress = firstIpv4();

	std::string line;
	if (readFirstLine("/sys/class/thermal/thermal_zone0/temp", line)) {
		info.cpuTemperatureC = static_cast<float>(std::atof(line.c_str())) / 1000.0f;
	}
	if (readFirstLine("/proc/loadavg", line)) {
		info.loadAverage = static_cast<float>(std::atof(line.c_str()));
	}
	if (readFirstLine("/proc/uptime", line)) {
		info.uptimeSeconds = std::atol(line.c_str());
	}
	// Raspberry Pi firmware flags (same bits as `vcgencmd get_throttled`).
	if (readFirstLine("/sys/devices/platform/soc/soc:firmware/get_throttled", line)) {
		unsigned long flags = std::strtoul(line.c_str(), nullptr, 16);
		info.throttledKnown = true;
		info.underVoltageNow = (flags & 0x1) != 0;
		info.underVoltageSinceBoot = (flags & 0x10000) != 0;
	}
	return info;
}

} // namespace gm
