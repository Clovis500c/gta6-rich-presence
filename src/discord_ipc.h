// GTA6RichPresence - Discord Rich Presence for GTA VI story mode.
// Copyright (C) 2026 Clovis500c. Licensed under the GNU GPL v3 or later: see LICENSE.
//
// A minimal Discord Rich Presence client over Discord's local IPC pipe (\\.\pipe\discord-ipc-N).
// No thread and no blocking read: call poll() regularly from one thread (the plugin's script loop).
#pragma once
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

class DiscordIpc {
public:
    enum class State { Disconnected, Handshaking, Ready };

    explicit DiscordIpc(std::string clientId) : clientId_(std::move(clientId)) {}
    ~DiscordIpc() { close(); }

    State state() const { return state_; }
    const std::string& lastError() const { return lastError_; }

    // Opens the pipe and sends the handshake. False when Discord isn't running.
    bool connect() {
        close();
        for (int i = 0; i < 10; i++) {
            wchar_t name[64];
            swprintf(name, 64, L"\\\\.\\pipe\\discord-ipc-%d", i);
            HANDLE h = CreateFileW(name, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (h == INVALID_HANDLE_VALUE) continue;
            pipe_ = h;
            if (!send(0, "{\"v\":1,\"client_id\":\"" + clientId_ + "\"}")) return false;
            state_ = State::Handshaking;
            return true;
        }
        lastError_ = "Discord is not running";
        return false;
    }

    // Reads what Discord sent, without waiting. Returns false once the connection is gone.
    bool poll() {
        while (pipe_ != INVALID_HANDLE_VALUE) {
            uint32_t header[2] = {0, 0};
            DWORD peeked = 0, avail = 0;
            if (!PeekNamedPipe(pipe_, header, 8, &peeked, &avail, nullptr)) return fail("the pipe closed");
            if (peeked < 8 || avail < 8ull + header[1]) break;  // only read a frame that is all there
            if (!readAll(header, 8)) return fail("read failed");
            std::string body(header[1], '\0');
            if (header[1] && !readAll(body.data(), header[1])) return fail("read failed");
            switch (header[0]) {
            case 1:  // FRAME
                if (state_ == State::Handshaking && body.find("\"READY\"") != std::string::npos) state_ = State::Ready;
                else if (body.find("\"ERROR\"") != std::string::npos) lastError_ = body;
                break;
            case 2:  // CLOSE: a wrong client id ends here
                return fail(body.empty() ? "Discord closed the connection" : body);
            case 3:  // PING
                send(4, body);
                break;
            default:
                break;
            }
        }
        return pipe_ != INVALID_HANDLE_VALUE;
    }

    // activityJson: an activity object, or "null" to clear it.
    bool setActivity(const std::string& activityJson) {
        if (state_ != State::Ready) return false;
        char head[96];
        snprintf(head, sizeof(head), "{\"cmd\":\"SET_ACTIVITY\",\"nonce\":\"%u\",\"args\":{\"pid\":%lu,\"activity\":",
                 ++nonce_, GetCurrentProcessId());
        return send(1, head + activityJson + "}}");
    }

    void close() {
        if (pipe_ != INVALID_HANDLE_VALUE) {
            send(2, "{}");
            CloseHandle(pipe_);
        }
        pipe_ = INVALID_HANDLE_VALUE;
        state_ = State::Disconnected;
    }

private:
    bool send(uint32_t op, const std::string& json) {
        if (pipe_ == INVALID_HANDLE_VALUE) return false;
        std::vector<char> frame(8 + json.size());
        uint32_t header[2] = {op, static_cast<uint32_t>(json.size())};
        memcpy(frame.data(), header, 8);
        memcpy(frame.data() + 8, json.data(), json.size());
        DWORD written = 0;
        if (!WriteFile(pipe_, frame.data(), static_cast<DWORD>(frame.size()), &written, nullptr) ||
            written != frame.size()) {
            CloseHandle(pipe_);
            pipe_ = INVALID_HANDLE_VALUE;
            state_ = State::Disconnected;
            lastError_ = "write failed";
            return false;
        }
        return true;
    }

    bool readAll(void* out, DWORD size) {
        char* p = static_cast<char*>(out);
        while (size) {
            DWORD got = 0;
            if (!ReadFile(pipe_, p, size, &got, nullptr) || !got) return false;
            p += got;
            size -= got;
        }
        return true;
    }

    bool fail(const std::string& why) {
        lastError_ = why;
        if (pipe_ != INVALID_HANDLE_VALUE) CloseHandle(pipe_);
        pipe_ = INVALID_HANDLE_VALUE;
        state_ = State::Disconnected;
        return false;
    }

    std::string clientId_;
    HANDLE pipe_ = INVALID_HANDLE_VALUE;
    State state_ = State::Disconnected;
    std::string lastError_;
    unsigned nonce_ = 0;
};
