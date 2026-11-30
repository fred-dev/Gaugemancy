#pragma once

// -----------------------------------------------------------------------------
// SystemInfo: small facts about the machine for the panel's Status page.
// Each call reads a file or two; call it about once a second, not per frame.
// Values that a platform does not have come back empty / negative.
// -----------------------------------------------------------------------------

#include <string>

namespace gm {

struct SystemInfo {
	std::string hostname;
	std::string ipAddress;      ///< first non-loopback IPv4 address
	float cpuTemperatureC = -1.0f;
	float loadAverage = -1.0f;  ///< 1-minute load average
	bool underVoltageNow = false;
	bool underVoltageSinceBoot = false;
	bool throttledKnown = false;
	long uptimeSeconds = -1;

	static SystemInfo read();
};

} // namespace gm
