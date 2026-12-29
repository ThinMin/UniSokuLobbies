#ifndef SOKULOBBIES_RELAYBRIDGE_HPP
#define SOKULOBBIES_RELAYBRIDGE_HPP

#include <cstdint>
#include <memory>
#include <string>

class RelayBridge {
public:
	RelayBridge();
	~RelayBridge();

	RelayBridge(const RelayBridge &) = delete;
	RelayBridge &operator=(const RelayBridge &) = delete;

	bool start(
		const std::string &relayIp,
		uint16_t relayUdpPort,
		uint32_t sessionToken,
		uint8_t peerRole,
		bool isHost,
		uint16_t hostLocalPort = 0
	);
	void stop();

	bool isActive() const;
	uint16_t localPort() const;
	uint32_t sessionToken() const;
	uint8_t peerRole() const;
	bool isHost() const;

private:
	struct Impl;
	std::unique_ptr<Impl> _impl;
};

#endif // SOKULOBBIES_RELAYBRIDGE_HPP
