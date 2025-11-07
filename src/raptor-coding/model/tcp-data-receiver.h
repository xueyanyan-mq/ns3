#ifndef TCP_DATA_RECEIVER_H
#define TCP_DATA_RECEIVER_H

#include "ns3/application.h"
#include "ns3/socket.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"

namespace ns3 {

class TcpDataReceiver : public Application {
public:
    static TypeId GetTypeId(void);
    TcpDataReceiver();
    virtual ~TcpDataReceiver();

    void Setup(uint16_t port, uint32_t totalRxBytes);

protected:
    virtual void StartApplication(void);
    virtual void StopApplication(void);

private:
    void HandleAccept(Ptr<Socket> s, const Address& from);
    void HandleRead(Ptr<Socket> socket);
    void HandlePeerClose(Ptr<Socket> socket);
    void HandlePeerError(Ptr<Socket> socket);

    Ptr<Socket>     m_socket; // Listening socket
    Ptr<Socket>     m_acceptedSocket;
    uint16_t        m_port;
    uint64_t        m_totalRxBytes;
    uint64_t        m_expectedRxBytes;
    bool            m_running;
    Time            m_sessionStartTime; // Time when connection accepted or first byte received
    bool            m_firstByteReceived;
    bool            m_allDataReceivedSuccessfully;
};

} // namespace ns3
#endif // TCP_DATA_RECEIVER_H