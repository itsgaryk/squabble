#include "online/WebSocket.h"

#ifdef SQUABBLE_ONLINE
#include <curl/curl.h>
#ifndef _WIN32
#include <poll.h>
#endif

#include <atomic>
#include <chrono>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>
#include <utility>
#endif

namespace online {

#ifdef SQUABBLE_ONLINE

namespace {

using Clock = std::chrono::steady_clock;

constexpr long kConnectTime = 15;  // seconds
constexpr auto kPingEvery = std::chrono::seconds(10);
constexpr auto kLongestQuiet = std::chrono::seconds(25);
constexpr int kWaitMs = 5;  // for something to arrive, before looking for something to send
constexpr size_t kMaxMessage = 256 * 1024;
constexpr char kPing[] = "ping";  // the server answers it without waking the room (server/src/room.ts)

struct SMessage {
    std::vector<uint8_t> bytes;
    unsigned int uType = CURLWS_BINARY;
};

}  // namespace

// Outlives the CWebSocket when its thread is still busy connecting.
struct CWebSocket::SShared {
    std::mutex mutex;
    std::deque<std::vector<uint8_t>> out, in;
    std::atomic<EState> eState = EState::Connecting;
    std::atomic<int> iRefusal = 0;
    std::atomic<bool> bLeave = false;

    void Run(const std::string& sUrl);
    void Talk(CURL* curl);
    // Sends what it can of `message` from uSent on. False when the connection is gone.
    static bool Write(CURL* curl, const SMessage& message, size_t& uSent);
};

void CWebSocket::SShared::Run(const std::string& sUrl) {
    static const CURLcode kInit = curl_global_init(CURL_GLOBAL_ALL);
    CURL* curl = kInit == CURLE_OK ? curl_easy_init() : nullptr;
    if (curl) {
        curl_easy_setopt(curl, CURLOPT_URL, sUrl.c_str());
        curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "ws,wss");
        curl_easy_setopt(curl, CURLOPT_CONNECT_ONLY, 2L);  // up to and with the WebSocket handshake
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, kConnectTime);
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "squabble");
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, this);
        curl_xferinfo_callback stop = [](void* self, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
            return static_cast<SShared*>(self)->bLeave ? 1 : 0;
        };
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, stop);
        curl_write_callback ignore = [](char*, size_t uSize, size_t uCount, void*) { return uSize * uCount; };
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, ignore);

        const CURLcode result = curl_easy_perform(curl);
        long status = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
        if (result == CURLE_OK && status == 101) {
            eState = EState::Open;
            Talk(curl);
        } else if (status >= 400) {
            iRefusal = static_cast<int>(status);
        }
        curl_easy_cleanup(curl);
    }
    eState = EState::Closed;
}

bool CWebSocket::SShared::Write(CURL* curl, const SMessage& message, size_t& uSent) {
    size_t n = 0;
    const CURLcode result = curl_ws_send(curl, message.bytes.data() + uSent, message.bytes.size() - uSent, &n, 0,
                                         message.uType);
    uSent += n;
    return result == CURLE_OK || result == CURLE_AGAIN;
}

void CWebSocket::SShared::Talk(CURL* curl) {
    curl_socket_t socket = CURL_SOCKET_BAD;
    curl_easy_getinfo(curl, CURLINFO_ACTIVESOCKET, &socket);
    if (socket == CURL_SOCKET_BAD) return;

    Clock::time_point heard = Clock::now(), pinged = heard;
    SMessage sending;
    size_t uSent = 0;
    std::vector<uint8_t> arriving;
    std::vector<uint8_t> buffer(16 * 1024);
    for (;;) {
        // Everything that has come.
        for (;;) {
            size_t n = 0;
            const curl_ws_frame* frame = nullptr;
            const CURLcode result = curl_ws_recv(curl, buffer.data(), buffer.size(), &n, &frame);
            if (result == CURLE_AGAIN) break;
            if (result != CURLE_OK || !frame || (frame->flags & CURLWS_CLOSE)) return;
            heard = Clock::now();
            if (!(frame->flags & CURLWS_BINARY)) continue;  // the answer to a ping
            if (arriving.size() + n > kMaxMessage) return;
            arriving.insert(arriving.end(), buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(n));
            if (frame->bytesleft > 0 || (frame->flags & CURLWS_CONT)) continue;
            const std::lock_guard lock(mutex);
            in.push_back(std::exchange(arriving, {}));
        }
        const Clock::time_point now = Clock::now();
        if (now - heard > kLongestQuiet) return;
        // Everything that has to go.
        for (;;) {
            if (uSent == sending.bytes.size()) {
                sending.bytes.clear();
                uSent = 0;
                const std::lock_guard lock(mutex);
                if (!out.empty()) {
                    sending = {std::move(out.front()), CURLWS_BINARY};
                    out.pop_front();
                } else if (now - pinged > kPingEvery) {
                    pinged = now;
                    sending = {{kPing, kPing + std::strlen(kPing)}, CURLWS_TEXT};
                }
            }
            if (sending.bytes.empty()) break;
            if (!Write(curl, sending, uSent)) return;
            if (uSent < sending.bytes.size()) break;
        }
        if (bLeave && sending.bytes.empty()) {
            size_t n = 0;
            curl_ws_send(curl, "", 0, &n, 0, CURLWS_CLOSE);
            return;
        }
#ifdef _WIN32
        WSAPOLLFD fd{socket, POLLIN, 0};
        WSAPoll(&fd, 1, kWaitMs);
#else
        pollfd fd{socket, POLLIN, 0};
        poll(&fd, 1, kWaitMs);
#endif
    }
}

CWebSocket::CWebSocket(const std::string& sUrl) : m_shared(std::make_shared<SShared>()) {
    std::thread([shared = m_shared, sUrl] { shared->Run(sUrl); }).detach();
}

CWebSocket::~CWebSocket() { m_shared->bLeave = true; }

IConnection::EState CWebSocket::RetState() const { return m_shared->eState; }
int CWebSocket::RetRefusal() const { return m_shared->iRefusal; }

void CWebSocket::Send(std::vector<uint8_t> message) {
    if (message.empty()) return;
    const std::lock_guard lock(m_shared->mutex);
    m_shared->out.push_back(std::move(message));
}

std::optional<std::vector<uint8_t>> CWebSocket::Receive() {
    const std::lock_guard lock(m_shared->mutex);
    if (m_shared->in.empty()) return std::nullopt;
    std::vector<uint8_t> message = std::move(m_shared->in.front());
    m_shared->in.pop_front();
    return message;
}

#else

struct CWebSocket::SShared {};
CWebSocket::CWebSocket(const std::string&) {}
CWebSocket::~CWebSocket() = default;
IConnection::EState CWebSocket::RetState() const { return EState::Closed; }
int CWebSocket::RetRefusal() const { return 0; }
void CWebSocket::Send(std::vector<uint8_t>) {}
std::optional<std::vector<uint8_t>> CWebSocket::Receive() { return std::nullopt; }

#endif

}  // namespace online
