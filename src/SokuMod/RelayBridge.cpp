//
// Local loopback <-> single-port UDP relay bridge for SokuLobbiesMod.
//

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef FD_SETSIZE
#define FD_SETSIZE 256
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <mswsock.h>

#include <atomic>
#include <chrono>
#include <cstring>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

#include "RelayBridge.hpp"

namespace {

constexpr size_t MAX_UDP_PACKET_SIZE = 2048;
constexpr size_t RELAY_UPSTREAM_HEADER_SIZE = 6;   // [4B netToken][1B senderRole][1B targetRole]
constexpr size_t RELAY_DOWNSTREAM_HEADER_SIZE = 1; // [1B senderRole]
constexpr size_t MAX_RELAY_PAYLOAD_SIZE = MAX_UDP_PACKET_SIZE - RELAY_UPSTREAM_HEADER_SIZE;
constexpr int UDP_SOCKET_BUFFER_SIZE = 1048576;
constexpr auto SPECTATOR_SOCKET_IDLE_EVICT = std::chrono::seconds(30);

void disableUdpConnReset(SOCKET sock)
{
	BOOL newBehavior = FALSE;
	DWORD bytesReturned = 0;

	WSAIoctl(
		sock,
		SIO_UDP_CONNRESET,
		&newBehavior,
		sizeof(newBehavior),
		nullptr,
		0,
		&bytesReturned,
		nullptr,
		nullptr
	);
}

void enlargeSocketBuffers(SOCKET sock)
{
	int bufSize = UDP_SOCKET_BUFFER_SIZE;

	setsockopt(sock, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char *>(&bufSize), sizeof(bufSize));
	setsockopt(sock, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const char *>(&bufSize), sizeof(bufSize));
}

bool setNonBlocking(SOCKET sock)
{
	u_long mode = 1;

	return ioctlsocket(sock, FIONBIO, &mode) == 0;
}

SOCKET createBoundUdpSocket(uint32_t bindAddrHostOrder, uint16_t bindPortHostOrder, uint16_t *outLocalPort = nullptr)
{
	SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);

	if (sock == INVALID_SOCKET)
		return INVALID_SOCKET;

	disableUdpConnReset(sock);
	enlargeSocketBuffers(sock);

	sockaddr_in addr{};

	addr.sin_family = AF_INET;
	addr.sin_addr.s_addr = htonl(bindAddrHostOrder);
	addr.sin_port = htons(bindPortHostOrder);

	if (bind(sock, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) == SOCKET_ERROR) {
		closesocket(sock);
		return INVALID_SOCKET;
	}

	if (outLocalPort) {
		sockaddr_in actual{};
		int actualLen = sizeof(actual);

		if (getsockname(sock, reinterpret_cast<sockaddr *>(&actual), &actualLen) == SOCKET_ERROR) {
			closesocket(sock);
			return INVALID_SOCKET;
		}
		*outLocalPort = ntohs(actual.sin_port);
	}

	if (!setNonBlocking(sock)) {
		closesocket(sock);
		return INVALID_SOCKET;
	}

	return sock;
}

struct HostPeerEntry {
	SOCKET sock = INVALID_SOCKET;
	std::chrono::steady_clock::time_point lastActivity;
};

} // namespace

struct RelayBridge::Impl {
	// lifecycleMutex serializes start() and stop() across _netLoop and the UI
	// thread. runLoop() never takes it, eliminating shutdown deadlocks.
	std::mutex lifecycleMutex;
	std::atomic<bool> running{false};
	bool wsaInitialized = false;

	sockaddr_in relayAddr{};
	sockaddr_in hostGameAddr{};
	sockaddr_in clientGameAddr{};
	sockaddr_in wakeAddr{};
	bool clientGameAddrBound = false;

	std::atomic<uint32_t> sessionToken{0};
	uint32_t netSessionToken = 0;
	std::atomic<uint8_t> myRole{0};
	std::atomic<bool> isHost{false};
	std::atomic<uint16_t> localPort{0};

	SOCKET relaySock = INVALID_SOCKET;
	SOCKET clientLocalSock = INVALID_SOCKET;
	SOCKET wakeSock = INVALID_SOCKET;
	std::map<uint8_t, HostPeerEntry> hostPeerSockets;

	std::thread workerThread;

	void sendRelayDatagram(uint8_t targetRole, const char *payload, size_t payloadLen)
	{
		if (this->relaySock == INVALID_SOCKET || payloadLen > MAX_RELAY_PAYLOAD_SIZE)
			return;

		char packet[MAX_UDP_PACKET_SIZE];

		std::memcpy(packet, &this->netSessionToken, sizeof(uint32_t));
		packet[4] = static_cast<char>(this->myRole.load(std::memory_order_relaxed));
		packet[5] = static_cast<char>(targetRole);
		if (payload && payloadLen > 0)
			std::memcpy(packet + RELAY_UPSTREAM_HEADER_SIZE, payload, payloadLen);

		(void)sendto(
			this->relaySock,
			packet,
			static_cast<int>(RELAY_UPSTREAM_HEADER_SIZE + payloadLen),
			0,
			reinterpret_cast<const sockaddr *>(&this->relayAddr),
			sizeof(this->relayAddr)
		);
	}

	void sendRegistrationPing()
	{
		this->sendRelayDatagram(0, nullptr, 0);
	}

	void evictIdleHostPeerSockets(std::chrono::steady_clock::time_point now)
	{
		for (auto it = this->hostPeerSockets.begin(); it != this->hostPeerSockets.end(); ) {
			// Keep the primary opponent (role 1) pinned; evict idle spectator sockets.
			if (it->first >= 2 && now - it->second.lastActivity >= SPECTATOR_SOCKET_IDLE_EVICT) {
				if (it->second.sock != INVALID_SOCKET)
					closesocket(it->second.sock);
				it = this->hostPeerSockets.erase(it);
			} else {
				++it;
			}
		}
	}

	SOCKET getOrCreateHostPeerSocket(uint8_t remoteRole)
	{
		auto now = std::chrono::steady_clock::now();
		auto it = this->hostPeerSockets.find(remoteRole);

		if (it != this->hostPeerSockets.end()) {
			it->second.lastActivity = now;
			return it->second.sock;
		}

		// Leave headroom below FD_SETSIZE for relaySock + wakeSock.
		if (this->hostPeerSockets.size() >= static_cast<size_t>(FD_SETSIZE - 3)) {
			this->evictIdleHostPeerSockets(now);
			if (this->hostPeerSockets.size() >= static_cast<size_t>(FD_SETSIZE - 3))
				return INVALID_SOCKET;
		}

		SOCKET peerSock = createBoundUdpSocket(INADDR_LOOPBACK, 0, nullptr);

		if (peerSock == INVALID_SOCKET)
			return INVALID_SOCKET;

		this->hostPeerSockets.emplace(remoteRole, HostPeerEntry{peerSock, now});
		return peerSock;
	}

	void closeAllSockets()
	{
		if (this->relaySock != INVALID_SOCKET) {
			closesocket(this->relaySock);
			this->relaySock = INVALID_SOCKET;
		}
		if (this->clientLocalSock != INVALID_SOCKET) {
			closesocket(this->clientLocalSock);
			this->clientLocalSock = INVALID_SOCKET;
		}
		if (this->wakeSock != INVALID_SOCKET) {
			closesocket(this->wakeSock);
			this->wakeSock = INVALID_SOCKET;
		}
		for (auto &[role, entry] : this->hostPeerSockets) {
			(void)role;
			if (entry.sock != INVALID_SOCKET)
				closesocket(entry.sock);
		}
		this->hostPeerSockets.clear();
		this->clientGameAddrBound = false;
		this->localPort.store(0, std::memory_order_release);
	}

	void signalWakeup()
	{
		if (this->wakeSock == INVALID_SOCKET)
			return;

		// 1-byte loopback datagram from a temporary socket so worker-owned
		// sockets are never touched concurrently with select().
		SOCKET kicker = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);

		if (kicker != INVALID_SOCKET) {
			char byte = 1;

			(void)sendto(
				kicker,
				&byte,
				1,
				0,
				reinterpret_cast<const sockaddr *>(&this->wakeAddr),
				sizeof(this->wakeAddr)
			);
			closesocket(kicker);
		}
	}

	void drainWakeSocket()
	{
		char discard[64];

		while (recvfrom(this->wakeSock, discard, sizeof(discard), 0, nullptr, nullptr) > 0) {
		}
	}

	void pumpRelaySocket()
	{
		char buf[MAX_UDP_PACKET_SIZE];
		const uint8_t selfRole = this->myRole.load(std::memory_order_relaxed);
		const bool hostMode = this->isHost.load(std::memory_order_relaxed);

		while (this->running.load(std::memory_order_acquire)) {
			sockaddr_in from{};
			int fromLen = sizeof(from);
			int n = recvfrom(
				this->relaySock,
				buf,
				static_cast<int>(sizeof(buf)),
				0,
				reinterpret_cast<sockaddr *>(&from),
				&fromLen
			);

			if (n == SOCKET_ERROR)
				break;
			if (from.sin_addr.s_addr != this->relayAddr.sin_addr.s_addr || from.sin_port != this->relayAddr.sin_port)
				continue;
			if (n <= static_cast<int>(RELAY_DOWNSTREAM_HEADER_SIZE))
				continue;

			uint8_t senderRole = static_cast<uint8_t>(buf[0]);

			if (senderRole == selfRole)
				continue;

			const char *payload = buf + RELAY_DOWNSTREAM_HEADER_SIZE;
			int payloadLen = n - static_cast<int>(RELAY_DOWNSTREAM_HEADER_SIZE);

			if (hostMode) {
				SOCKET peerSock = this->getOrCreateHostPeerSocket(senderRole);

				if (peerSock != INVALID_SOCKET) {
					(void)sendto(
						peerSock,
						payload,
						payloadLen,
						0,
						reinterpret_cast<const sockaddr *>(&this->hostGameAddr),
						sizeof(this->hostGameAddr)
					);
				}
			} else if (this->clientGameAddrBound && this->clientLocalSock != INVALID_SOCKET) {
				(void)sendto(
					this->clientLocalSock,
					payload,
					payloadLen,
					0,
					reinterpret_cast<const sockaddr *>(&this->clientGameAddr),
					sizeof(this->clientGameAddr)
				);
			}
		}
	}

	void pumpClientLocalSocket()
	{
		char buf[MAX_UDP_PACKET_SIZE];

		while (this->running.load(std::memory_order_acquire)) {
			sockaddr_in from{};
			int fromLen = sizeof(from);
			int n = recvfrom(
				this->clientLocalSock,
				buf,
				static_cast<int>(sizeof(buf)),
				0,
				reinterpret_cast<sockaddr *>(&from),
				&fromLen
			);

			if (n == SOCKET_ERROR)
				break;
			if (n <= 0 || static_cast<size_t>(n) > MAX_RELAY_PAYLOAD_SIZE)
				continue;
			if (from.sin_addr.s_addr != htonl(INADDR_LOOPBACK))
				continue;

			this->clientGameAddr = from;
			this->clientGameAddrBound = true;
			this->sendRelayDatagram(0, buf, static_cast<size_t>(n));
		}
	}

	void pumpHostPeerSocket(uint8_t remoteRole, SOCKET peerSock)
	{
		char buf[MAX_UDP_PACKET_SIZE];

		while (this->running.load(std::memory_order_acquire)) {
			sockaddr_in from{};
			int fromLen = sizeof(from);
			int n = recvfrom(
				peerSock,
				buf,
				static_cast<int>(sizeof(buf)),
				0,
				reinterpret_cast<sockaddr *>(&from),
				&fromLen
			);

			if (n == SOCKET_ERROR)
				break;
			if (n <= 0 || static_cast<size_t>(n) > MAX_RELAY_PAYLOAD_SIZE)
				continue;
			if (from.sin_addr.s_addr != htonl(INADDR_LOOPBACK) || from.sin_port != this->hostGameAddr.sin_port)
				continue;

			auto it = this->hostPeerSockets.find(remoteRole);

			if (it != this->hostPeerSockets.end())
				it->second.lastActivity = std::chrono::steady_clock::now();

			this->sendRelayDatagram(remoteRole, buf, static_cast<size_t>(n));
		}
	}

	void runLoop()
	{
		const bool hostMode = this->isHost.load(std::memory_order_relaxed);

		this->sendRegistrationPing();

		auto lastKeepalive = std::chrono::steady_clock::now();
		auto lastEvict = lastKeepalive;
		int startupPingsSent = 1;

		while (this->running.load(std::memory_order_acquire)) {
			fd_set readSet;

			FD_ZERO(&readSet);

			if (this->wakeSock != INVALID_SOCKET)
				FD_SET(this->wakeSock, &readSet);
			if (this->relaySock != INVALID_SOCKET)
				FD_SET(this->relaySock, &readSet);

			if (!hostMode) {
				if (this->clientLocalSock != INVALID_SOCKET)
					FD_SET(this->clientLocalSock, &readSet);
			} else {
				for (const auto &[role, entry] : this->hostPeerSockets) {
					(void)role;
					if (entry.sock != INVALID_SOCKET && readSet.fd_count < FD_SETSIZE)
						FD_SET(entry.sock, &readSet);
				}
			}

			timeval tv{};

			tv.tv_sec = 0;
			tv.tv_usec = 25000;

			int ready = select(0, &readSet, nullptr, nullptr, &tv);

			if (!this->running.load(std::memory_order_acquire))
				break;

			if (ready > 0) {
				if (this->wakeSock != INVALID_SOCKET && FD_ISSET(this->wakeSock, &readSet))
					this->drainWakeSocket();
				if (this->relaySock != INVALID_SOCKET && FD_ISSET(this->relaySock, &readSet))
					this->pumpRelaySocket();

				if (!hostMode) {
					if (this->clientLocalSock != INVALID_SOCKET && FD_ISSET(this->clientLocalSock, &readSet))
						this->pumpClientLocalSocket();
				} else {
					std::vector<std::pair<uint8_t, SOCKET>> readyPeers;

					readyPeers.reserve(this->hostPeerSockets.size());
					for (const auto &[role, entry] : this->hostPeerSockets) {
						if (entry.sock != INVALID_SOCKET && FD_ISSET(entry.sock, &readSet))
							readyPeers.emplace_back(role, entry.sock);
					}
					for (const auto &[role, sock] : readyPeers)
						this->pumpHostPeerSocket(role, sock);
				}
			} else if (ready == SOCKET_ERROR) {
				break;
			}

			auto now = std::chrono::steady_clock::now();

			if (startupPingsSent < 3 && now - lastKeepalive >= std::chrono::milliseconds(100)) {
				this->sendRegistrationPing();
				lastKeepalive = now;
				++startupPingsSent;
			} else if (now - lastKeepalive >= std::chrono::seconds(5)) {
				this->sendRegistrationPing();
				lastKeepalive = now;
			}

			if (hostMode && now - lastEvict >= std::chrono::seconds(10)) {
				lastEvict = now;
				this->evictIdleHostPeerSockets(now);
			}
		}
	}

	void stopLocked()
	{
		this->running.store(false, std::memory_order_release);

		// Wake select() cleanly without closing worker-owned sockets concurrently.
		this->signalWakeup();

		if (this->workerThread.joinable())
			this->workerThread.join();

		// Safe to close all sockets and tear down Winsock strictly after the
		// worker thread has exited.
		this->closeAllSockets();

		this->sessionToken.store(0, std::memory_order_release);
		this->netSessionToken = 0;
		this->myRole.store(0, std::memory_order_release);
		this->isHost.store(false, std::memory_order_release);

		if (this->wsaInitialized) {
			WSACleanup();
			this->wsaInitialized = false;
		}
	}
};

RelayBridge::RelayBridge() :
	_impl(std::make_unique<Impl>())
{
}

RelayBridge::~RelayBridge()
{
	this->stop();
}

bool RelayBridge::start(
	const std::string &relayIp,
	uint16_t relayUdpPort,
	uint32_t sessionToken,
	uint8_t peerRole,
	bool isHost,
	uint16_t hostLocalPort
)
{
	if (!this->_impl)
		return false;

	std::lock_guard<std::mutex> lock(this->_impl->lifecycleMutex);

	this->_impl->stopLocked();

	if (relayIp.empty() || relayUdpPort == 0 || sessionToken == 0)
		return false;
	if (isHost && (hostLocalPort == 0 || peerRole != 0))
		return false;
	if (!isHost && (peerRole == 0 || peerRole == 255))
		return false;

	WSADATA wsaData{};

	if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
		return false;
	this->_impl->wsaInitialized = true;

	std::memset(&this->_impl->relayAddr, 0, sizeof(this->_impl->relayAddr));
	this->_impl->relayAddr.sin_family = AF_INET;
	this->_impl->relayAddr.sin_port = htons(relayUdpPort);

	if (inet_pton(AF_INET, relayIp.c_str(), &this->_impl->relayAddr.sin_addr) != 1) {
		this->_impl->stopLocked();
		return false;
	}

	std::memset(&this->_impl->hostGameAddr, 0, sizeof(this->_impl->hostGameAddr));
	this->_impl->hostGameAddr.sin_family = AF_INET;
	this->_impl->hostGameAddr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	this->_impl->hostGameAddr.sin_port = htons(hostLocalPort);

	uint16_t wakePort = 0;

	this->_impl->wakeSock = createBoundUdpSocket(INADDR_LOOPBACK, 0, &wakePort);
	if (this->_impl->wakeSock == INVALID_SOCKET || wakePort == 0) {
		this->_impl->stopLocked();
		return false;
	}

	std::memset(&this->_impl->wakeAddr, 0, sizeof(this->_impl->wakeAddr));
	this->_impl->wakeAddr.sin_family = AF_INET;
	this->_impl->wakeAddr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	this->_impl->wakeAddr.sin_port = htons(wakePort);

	this->_impl->relaySock = createBoundUdpSocket(INADDR_ANY, 0, nullptr);
	if (this->_impl->relaySock == INVALID_SOCKET) {
		this->_impl->stopLocked();
		return false;
	}

	if (!isHost) {
		uint16_t ephemeralPort = 0;

		this->_impl->clientLocalSock = createBoundUdpSocket(INADDR_LOOPBACK, 0, &ephemeralPort);
		if (this->_impl->clientLocalSock == INVALID_SOCKET || ephemeralPort == 0) {
			this->_impl->stopLocked();
			return false;
		}
		this->_impl->localPort.store(ephemeralPort, std::memory_order_release);
	} else {
		this->_impl->localPort.store(hostLocalPort, std::memory_order_release);
	}

	this->_impl->sessionToken.store(sessionToken, std::memory_order_release);
	this->_impl->netSessionToken = htonl(sessionToken);
	this->_impl->myRole.store(peerRole, std::memory_order_release);
	this->_impl->isHost.store(isHost, std::memory_order_release);
	this->_impl->clientGameAddrBound = false;
	this->_impl->running.store(true, std::memory_order_release);
	this->_impl->workerThread = std::thread(&Impl::runLoop, this->_impl.get());
	return true;
}

void RelayBridge::stop()
{
	if (!this->_impl)
		return;

	std::lock_guard<std::mutex> lock(this->_impl->lifecycleMutex);

	this->_impl->stopLocked();
}

bool RelayBridge::isActive() const
{
	return this->_impl && this->_impl->running.load(std::memory_order_acquire);
}

uint16_t RelayBridge::localPort() const
{
	return this->_impl ? this->_impl->localPort.load(std::memory_order_acquire) : 0;
}

uint32_t RelayBridge::sessionToken() const
{
	return this->_impl ? this->_impl->sessionToken.load(std::memory_order_acquire) : 0;
}

uint8_t RelayBridge::peerRole() const
{
	return this->_impl ? this->_impl->myRole.load(std::memory_order_acquire) : 0;
}

bool RelayBridge::isHost() const
{
	return this->_impl && this->_impl->isHost.load(std::memory_order_acquire);
}
