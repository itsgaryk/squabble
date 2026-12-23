#pragma once
// IConnection: messages to and from a room server. CWebSocket: the real one.
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace online {

class IConnection {
public:
    enum class EState { Connecting, Open, Closed };

    virtual ~IConnection() = default;
    virtual EState RetState() const = 0;
    // Why the server turned the connection down, as an HTTP status. 0 if it did not.
    virtual int RetRefusal() const = 0;
    virtual void Send(std::vector<uint8_t> message) = 0;
    // The next message, if one is there. Those that came before the end are still given after it.
    virtual std::optional<std::vector<uint8_t>> Receive() = 0;
};

// Connects, sends and receives on a thread of its own, so that the game never waits for the network. A
// connection that has gone quiet is noticed by its unanswered pings.
class CWebSocket : public IConnection {
public:
    // sUrl: ws:// or wss://. Where the game is built without online matches it is closed from the start.
    explicit CWebSocket(const std::string& sUrl);
    ~CWebSocket() override;

    EState RetState() const override;
    int RetRefusal() const override;
    void Send(std::vector<uint8_t> message) override;
    std::optional<std::vector<uint8_t>> Receive() override;

    struct SShared;

private:
    std::shared_ptr<SShared> m_shared;
};

}  // namespace online
