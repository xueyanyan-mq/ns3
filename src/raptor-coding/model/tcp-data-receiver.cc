#include "tcp-data-receiver.h"
#include "ns3/log.h"
#include "ns3/ipv4-address.h"
#include "ns3/nstime.h"
#include "ns3/socket.h"
#include "ns3/simulator.h"
#include "ns3/socket-factory.h"
#include "ns3/packet.h"
#include "ns3/uinteger.h"

namespace ns3 {

NS_LOG_COMPONENT_DEFINE("TcpDataReceiver");
NS_OBJECT_ENSURE_REGISTERED(TcpDataReceiver);

TypeId TcpDataReceiver::GetTypeId(void) {
    static TypeId tid = TypeId("ns3::TcpDataReceiver")
        .SetParent<Application>()
        .SetGroupName("Applications")
        .AddConstructor<TcpDataReceiver>()
    ;
    return tid;
}

TcpDataReceiver::TcpDataReceiver()
    : m_socket(nullptr),
      m_acceptedSocket(nullptr),
      m_port(0),
      m_totalRxBytes(0),
      m_expectedRxBytes(0),
      m_running(false),
      m_firstByteReceived(false) ,
      m_allDataReceivedSuccessfully(false){
    NS_LOG_FUNCTION(this);
}

TcpDataReceiver::~TcpDataReceiver() {
    NS_LOG_FUNCTION(this);
}

void TcpDataReceiver::Setup(uint16_t port, uint32_t totalRxBytes) {
    NS_LOG_FUNCTION(this << port << totalRxBytes);
    m_port = port;
    m_expectedRxBytes = totalRxBytes;
}

void TcpDataReceiver::StartApplication(void) {
    NS_LOG_FUNCTION(this);
    if (m_socket == nullptr) {
        m_socket = Socket::CreateSocket(GetNode(), TcpSocketFactory::GetTypeId());
        InetSocketAddress local = InetSocketAddress(Ipv4Address::GetAny(), m_port);
        if (m_socket->Bind(local) == -1) {
            NS_FATAL_ERROR("Failed to bind socket");
        }
        m_socket->Listen();
    }
    m_socket->SetAcceptCallback(
        MakeNullCallback<bool, Ptr<Socket>, const Address&>(), // No new connections if one is active
        MakeCallback(&TcpDataReceiver::HandleAccept, this));
    m_running = true;
    m_totalRxBytes = 0; // Reset for each session if app is reused
    m_firstByteReceived = false;
    NS_LOG_INFO(Simulator::Now() << "Receiver: Listening on port " << m_port);
}

void TcpDataReceiver::StopApplication(void) {
    NS_LOG_FUNCTION(this);
    m_running = false;
    if (m_acceptedSocket) {
        m_acceptedSocket->Close();
        m_acceptedSocket = nullptr;
    }
    if (m_socket) { // Stop listening
        m_socket->Close();
        m_socket->SetAcceptCallback(
            MakeNullCallback<bool, Ptr<Socket>, const Address &>(),
            MakeNullCallback<void, Ptr<Socket>, const Address &>());
    }
}

void TcpDataReceiver::HandleAccept(Ptr<Socket> s, const Address& from) {
    NS_LOG_FUNCTION(this << s << from);
    if (m_acceptedSocket != nullptr) {
        // Already have a connection, reject new one or handle as per logic
        NS_LOG_WARN(Simulator::Now() << "Receiver: Already accepted a connection, ignoring new one from " << InetSocketAddress::ConvertFrom(from));
        s->Close(); // Close the new incoming socket
        return;
    }
    m_acceptedSocket = s;
    m_acceptedSocket->SetRecvCallback(MakeCallback(&TcpDataReceiver::HandleRead, this));
    m_acceptedSocket->SetCloseCallbacks(
        MakeCallback(&TcpDataReceiver::HandlePeerClose, this),
        MakeCallback(&TcpDataReceiver::HandlePeerError, this));

    m_sessionStartTime = Simulator::Now(); // Record session start from receiver's perspective (connection accepted)
    m_firstByteReceived = false; // Reset this flag for the new connection
    m_totalRxBytes = 0; // Reset for new connection
    m_allDataReceivedSuccessfully = false; // <--- ***** 在新连接时重置 *****
    NS_LOG_INFO(Simulator::Now() << "Receiver: Accepted Connection from " << InetSocketAddress::ConvertFrom(from) << ". Session Start Time (Receiver): " << m_sessionStartTime);
}

void TcpDataReceiver::HandleRead(Ptr<Socket> socket) {
    NS_LOG_FUNCTION(this << socket);
    Ptr<Packet> packet;
    Address from;
    while ((packet = socket->RecvFrom(from))) { // socket->Recv() also works for TCP
        if (packet->GetSize() == 0) { // Peer has closed the GtkSendSocket
            break;
        }
        if (!m_firstByteReceived) {
            // Alternative: m_sessionStartTime could be set here to measure from first byte arrival
            // For now, we use HandleAccept time as session start.
            m_firstByteReceived = true;
        }
        m_totalRxBytes += packet->GetSize();
        NS_LOG_INFO(Simulator::Now() << "Receiver: Received " << packet->GetSize() << " bytes. Total received: " << m_totalRxBytes << "/" << m_expectedRxBytes);

        if (m_totalRxBytes >= m_expectedRxBytes) {
            Time sessionEndTime = Simulator::Now();
            Time sessionDuration = sessionEndTime - m_sessionStartTime;
            NS_LOG_INFO(Simulator::Now() << "Receiver: TCP Session COMPLETED for " << m_expectedRxBytes << " bytes.");
            m_allDataReceivedSuccessfully = true; // <--- ***** 标记为成功接收所有数据 *****
            NS_LOG_INFO(Simulator::Now() << "Receiver: Session End Time (Receiver): " << sessionEndTime);
            NS_LOG_INFO(Simulator::Now() << "Receiver: Session Duration (from accept to last byte): " << sessionDuration.GetMilliSeconds() << " ms");
            
            // Optionally, stop the application or close the socket
            // StopApplication(); // Or just m_acceptedSocket->Close();
            m_totalRxBytes = 0; // Reset for a potential next session if app stays running
            m_firstByteReceived = false;
            // To prevent further HandleRead on this completed session if socket is not closed immediately
            if (m_acceptedSocket) {
                 m_acceptedSocket->SetRecvCallback(MakeNullCallback<void, Ptr<Socket>>());
                 // m_acceptedSocket->Close(); // Good practice to close after receiving all expected.
            }
            break; // Exit while loop, we've received all expected data for this session
        }
    }
}

void TcpDataReceiver::HandlePeerClose(Ptr<Socket> socket) {
    NS_LOG_FUNCTION(this << socket);
    NS_LOG_INFO(Simulator::Now() << " Receiver: Peer Closed Connection.");
    // 只有在应用仍在运行且数据未完整接收时才认为是过早关闭
    if (m_running && !m_allDataReceivedSuccessfully && m_totalRxBytes < m_expectedRxBytes) {
        NS_LOG_WARN(Simulator::Now() << " Receiver: Connection closed prematurely by peer. Received "
                    << m_totalRxBytes << "/" << m_expectedRxBytes << " bytes.");
    }
    if(m_acceptedSocket && m_acceptedSocket == socket){
        m_acceptedSocket->Close(); 
        m_acceptedSocket = nullptr; 
    }
    // m_running = false; // 可以考虑在这里也设置，或者依赖 StopApplication
}

void TcpDataReceiver::HandlePeerError(Ptr<Socket> socket) {
    NS_LOG_FUNCTION(this << socket);
    NS_LOG_ERROR(Simulator::Now() << "Receiver: Peer Connection Error.");
     if (m_totalRxBytes < m_expectedRxBytes && m_running) {
        NS_LOG_WARN(Simulator::Now() << "Receiver: Connection errored. Received " << m_totalRxBytes << "/" << m_expectedRxBytes << " bytes.");
    }
    if(m_acceptedSocket && m_acceptedSocket == socket){
        m_acceptedSocket->Close();
        m_acceptedSocket = nullptr;
    }
}

} // namespace ns3