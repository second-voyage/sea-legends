// The channel to the achievements of RecompLauncher: lines of JSON in both directions, through a named pipe on Windows and a socket elsewhere, which RL_SESSION names. Written
// from its description (docs/SPEC.md in https://github.com/elripalda/RecompAchievements). What the lines say is up to game/src/achievements.gd.
// Nothing here waits, except close(). When the connection ends it is made again, and what was not sent goes then, a line that was cut off from its beginning.
#pragma once
#include <algorithm>
#include <chrono>
#include <deque>
#include <string>
#include <thread>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#undef near
#undef far
#else
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

class Launcher {
	using Clock = std::chrono::steady_clock;
	static constexpr size_t MOST = 4096, LONGEST = 1 << 20; // lines that wait, bytes of one that comes in
	std::string name_, hello_, in_; std::deque<std::string> lines_; size_t sent_ = 0; bool greeting_ = true; Clock::time_point again_;
#ifdef _WIN32
	HANDLE at_ = INVALID_HANDLE_VALUE;
	bool open() const { return at_ != INVALID_HANDLE_VALUE; }
	void drop() { if (open()) CloseHandle(at_); at_ = INVALID_HANDLE_VALUE; }
	bool connect() {
		at_ = CreateFileA(name_.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr); if (!open()) return false;
		DWORD mode = PIPE_READMODE_BYTE | PIPE_NOWAIT; if (!SetNamedPipeHandleState(at_, &mode, nullptr, nullptr)) drop(); return open();
	}
	// How many bytes went or came; -1 when the connection has ended.
	int write(const char *p, size_t n) { DWORD done = 0; return WriteFile(at_, p, (DWORD)n, &done, nullptr) ? (int)done : -1; }
	int read(char *p, size_t n) { DWORD there = 0, done = 0; if (!PeekNamedPipe(at_, nullptr, 0, nullptr, &there, nullptr)) return -1; return !there ? 0 : ReadFile(at_, p, (DWORD)std::min<size_t>(n, there), &done, nullptr) ? (int)done : -1; }
	static std::string full(const std::string &session) { return session.compare(0, 2, "\\\\") ? "\\\\.\\pipe\\" + session : session; }
#else
	int at_ = -1;
	bool open() const { return at_ >= 0; }
	void drop() { if (open()) ::close(at_); at_ = -1; }
	bool connect() {
		sockaddr_un to = {}; to.sun_family = AF_UNIX; if (name_.size() >= sizeof to.sun_path) return false; memcpy(to.sun_path, name_.c_str(), name_.size());
		at_ = socket(AF_UNIX, SOCK_STREAM, 0); if (!open()) return false; fcntl(at_, F_SETFD, FD_CLOEXEC); fcntl(at_, F_SETFL, O_NONBLOCK);
#ifdef SO_NOSIGPIPE
		int on = 1; setsockopt(at_, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on);
#endif
		if (::connect(at_, (sockaddr *)&to, sizeof to)) drop(); return open();
	}
	static int moved(ssize_t n) { return n >= 0 ? (int)n : errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR ? 0 : -1; }
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
	int write(const char *p, size_t n) { return moved(::send(at_, p, n, MSG_NOSIGNAL)); }
	int read(char *p, size_t n) { const ssize_t k = recv(at_, p, n, 0); return k ? moved(k) : -1; }
	static std::string full(const std::string &session) { return session; }
#endif
	bool send_some() { // whether everything has gone
		while (greeting_ || !lines_.empty()) {
			const std::string &line = greeting_ ? hello_ : lines_.front(); const int n = write(line.data() + sent_, line.size() - sent_); if (n < 0) drop(); if (n <= 0) return false;
			if ((sent_ += n) < line.size()) continue; sent_ = 0; if (greeting_) greeting_ = false; else lines_.pop_front();
		}
		return true;
	}

public:
	~Launcher() { close(); }
	// session: what RL_SESSION says. hello: the first line of each connection.
	void start(const std::string &session, const std::string &hello) { name_ = session.empty() ? "" : full(session); hello_ = hello + "\n"; again_ = Clock::now(); }
	bool connected() const { return open(); }
	void send(const std::string &line) { if (!name_.empty() && lines_.size() < MOST) lines_.push_back(line + "\n"); }
	// Call often. Sends what waits and returns the whole lines that have come.
	std::string update() {
		if (name_.empty()) return "";
		if (!open()) { if (Clock::now() < again_) return ""; again_ = Clock::now() + std::chrono::seconds(2); if (!connect()) return ""; greeting_ = true; sent_ = 0; in_.clear(); }
		send_some(); char part[4096]; for (int n; open() && (n = read(part, sizeof part));) if (n < 0) drop(); else if (in_.size() < LONGEST) in_.append(part, n); else in_.clear();
		const size_t end = in_.rfind('\n') + 1; std::string whole = in_.substr(0, end); in_.erase(0, end); return whole;
	}
	void close() { // what still waits gets a quarter of a second
		const auto end = Clock::now() + std::chrono::milliseconds(250); while (open() && !send_some() && Clock::now() < end) std::this_thread::sleep_for(std::chrono::milliseconds(5));
		drop(); name_.clear(); lines_.clear();
	}
};
