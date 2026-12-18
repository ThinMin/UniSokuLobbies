#pragma once

#include "Socket.hpp"
#include <atomic>
#include <chrono>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#ifndef _WIN32
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#endif

// Only the listing protocol uses this connection. Room sockets, players,
// relay state and menu callbacks are never retained between menu visits.
class LobbyDirectory {
	using Clock = std::chrono::steady_clock;
	using Rooms = std::vector<std::pair<unsigned short, std::string>>;

	struct Link final : Socket {
		std::string host;
		unsigned short port;
		Clock::time_point expires{};

		Link(const std::string &host, unsigned short port) : host(host), port(port) {}

		static bool wouldBlock()
		{
#ifdef _WIN32
			return WSAGetLastError() == WSAEWOULDBLOCK;
#else
			return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS;
#endif
		}

		// Only the directory worker touches the live socket. Poll briefly so
		// Escape can stop an in-flight query without closing a handle in use.
		void waitFor(bool write, Clock::time_point deadline, const std::atomic_bool &open)
		{
			while (open && Clock::now() < deadline) {
				fd_set ready, failed;
				FD_ZERO(&ready);
				FD_ZERO(&failed);
				FD_SET(_sockfd, &ready);
				FD_SET(_sockfd, &failed);
				timeval slice{0, 50000};
				int result = ::select(static_cast<int>(_sockfd + 1), write ? nullptr : &ready,
					write ? &ready : nullptr, &failed, &slice);
				if (result < 0 || FD_ISSET(_sockfd, &failed))
					throw std::runtime_error("Directory socket error");
				if (result > 0)
					return;
			}
			throw std::runtime_error(open ? "Directory timed out" : "Directory closed");
		}

		void dial(const std::atomic_bool &open, unsigned seconds)
		{
			sockaddr_in addr{};
			addr.sin_family = AF_INET;
			addr.sin_port = htons(port);
			addr.sin_addr.s_addr = inet_addr(host.c_str());
			if (addr.sin_addr.s_addr == INADDR_NONE) {
				const auto *entry = gethostbyname(host.c_str());
				if (!entry || entry->h_addrtype != AF_INET || entry->h_length != 4 || !entry->h_addr_list || !entry->h_addr_list[0])
					throw std::runtime_error("Cannot resolve directory host");
				std::memcpy(&addr.sin_addr, entry->h_addr_list[0], 4);
			}
			if (!open)
				throw std::runtime_error("Directory closed");
			_sockfd = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
			if (_sockfd == INVALID_SOCKET)
				throw std::runtime_error("Cannot create directory socket");
#ifdef _WIN32
			u_long mode = 1;
			if (ioctlsocket(_sockfd, FIONBIO, &mode) != 0)
#else
			if (_sockfd >= FD_SETSIZE || fcntl(_sockfd, F_SETFL, O_NONBLOCK) < 0)
#endif
				throw std::runtime_error("Cannot configure directory socket");

			if (::connect(_sockfd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) != 0) {
				if (!wouldBlock())
					throw std::runtime_error("Directory connection failed");
				waitFor(true, Clock::now() + std::chrono::seconds(seconds), open);
				int error = 0;
#ifdef _WIN32
				int length = sizeof(error);
#else
				socklen_t length = sizeof(error);
#endif
				if (getsockopt(_sockfd, SOL_SOCKET, SO_ERROR, reinterpret_cast<char *>(&error), &length) != 0 || error)
					throw std::runtime_error("Directory connection failed");
			}
			_remote = addr;
			_opened = true;
		}

		Rooms list(const std::atomic_bool &open, bool reused)
		{
			// A list ends with six zero bytes. Never keep a partial reply.
			const auto deadline = Clock::now() + std::chrono::seconds(reused ? 3 : 6);
			const char query[] = {1, 0, 0};
			if (this->send(query, sizeof(query)) != sizeof(query))
				throw std::runtime_error("Incomplete directory request");
			Rooms rooms;
			for (;;) {
				unsigned char record[6];
				for (int offset = 0; offset < 6;) {
					waitFor(false, deadline, open);
					int n = ::recv(_sockfd, reinterpret_cast<char *>(record) + offset, 6 - offset, 0);
					if (n < 0 && wouldBlock()) continue;
					if (n <= 0) throw std::runtime_error("Directory closed during listing");
					offset += n;
				}
				const unsigned short roomPort = record[0] | (record[1] << 8);
				if (!roomPort) {
					// The Pi directory drops idle clients after 30 seconds.
					expires = Clock::now() + std::chrono::seconds(20);
					return rooms;
				}
				in_addr ip{};
				std::memcpy(&ip, record + 2, 4);
				rooms.emplace_back(roomPort, inet_ntoa(ip));
			}
		}
	};

	// Only the title thread transfers ownership, before the worker starts
	// and after it joins. An idle link sends no traffic.
	inline static std::unique_ptr<Link> _idle;
	std::unique_ptr<Link> _link = std::move(_idle);
	std::atomic_bool _ready{false};

public:
	~LobbyDirectory()
	{
		if (_link && _link->expires > Clock::now())
			_idle = std::move(_link);
	}

	static void expire(bool leavingTitle)
	{
		if (_idle && (leavingTitle || _idle->expires <= Clock::now()))
			_idle.reset();
	}

	bool isDisconnected() const { return !_ready; }

	Rooms refresh(const std::string &host, unsigned short port, const std::atomic_bool &open)
	{
		// An idle directory never pushes messages. Readable data here
		// indicates EOF or an unexpected response, so start fresh.
		if (!open)
			throw std::runtime_error("Directory closed");
		if (_link && (_link->host != host || _link->port != port ||
		    _link->expires <= Clock::now() || _link->hasData()))
			_link.reset();
		for (unsigned attempt = 0; ; ++attempt) {
			try {
				const bool reused = static_cast<bool>(_link);
				if (!_link) {
					_link = std::make_unique<Link>(host, port);
					_link->dial(open, attempt ? 8 : 4);
				}
				_ready = true;
				return _link->list(open, reused);
			} catch (const std::exception &) {
				_ready = false;
				_link.reset();
				if (!open || attempt != 0)
					throw;
			}
		}
	}
};
