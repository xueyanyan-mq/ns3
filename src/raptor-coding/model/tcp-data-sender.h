#ifndef TCP_DATA_SENDER_H
#define TCP_DATA_SENDER_H

#include "ns3/application.h"
#include "ns3/socket.h"
#include "ns3/network-module.h" // For InetSocketAddress
#include "ns3/internet-module.h"

namespace ns3 {

class TcpDataSender : public Application {
public:
    static TypeId GetTypeId(void);
    TcpDataSender();
    virtual ~TcpDataSender();

    void Setup(Address address, uint32_t packetSize, uint32_t totalTxBytes);

protected:
    virtual void StartApplication(void);
    virtual void StopApplication(void);

private:
    void Connect(void);
    void ConnectionSucceeded(Ptr<Socket> socket);
    void ConnectionFailed(Ptr<Socket> socket);
    void SendData(void);
    void HandleSend(Ptr<Socket> socket, uint32_t txSpace);
    void SocketClosed(Ptr<Socket> socket);
    void SocketError(Ptr<Socket> socket);


    Ptr<Socket>     m_socket;
    Address         m_peerAddress;
    uint16_t        m_peerPort;
    uint32_t        m_packetSize;
    uint64_t        m_totalTxBytes;
    uint64_t        m_currentTxBytes;
    bool            m_connected;
    EventId         m_sendEvent;
    Time            m_startTime;
};

} // namespace ns3
#endif // TCP_DATA_SENDER_H