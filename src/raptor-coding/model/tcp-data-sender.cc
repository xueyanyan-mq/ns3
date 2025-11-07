#include "tcp-data-sender.h"
#include "ns3/log.h"
#include "ns3/ipv4-address.h"
#include "ns3/nstime.h"
#include "ns3/socket.h"
#include "ns3/simulator.h"
#include "ns3/socket-factory.h"
#include "ns3/packet.h"
#include "ns3/uinteger.h"

namespace ns3 {

NS_LOG_COMPONENT_DEFINE("TcpDataSender");
NS_OBJECT_ENSURE_REGISTERED(TcpDataSender);

TypeId TcpDataSender::GetTypeId(void) {
    static TypeId tid = TypeId("ns3::TcpDataSender")
        .SetParent<Application>()
        .SetGroupName("Applications")
        .AddConstructor<TcpDataSender>()
        // 可以添加Attributes，如此处未做，直接用Setup方法配置
    ;
    return tid;
}

TcpDataSender::TcpDataSender()
    : m_socket(nullptr),
      m_peerPort(0),
      m_packetSize(0),
      m_totalTxBytes(0),
      m_currentTxBytes(0),
      m_connected(false) {
    NS_LOG_FUNCTION(this);
}

TcpDataSender::~TcpDataSender() {
    NS_LOG_FUNCTION(this);
    m_socket = nullptr;
}

void TcpDataSender::Setup(Address address, uint32_t packetSize, uint32_t totalTxBytes) {
    NS_LOG_FUNCTION(this << address << packetSize << totalTxBytes);
    m_peerAddress = address;
    m_peerPort = InetSocketAddress::ConvertFrom(address).GetPort();
    m_packetSize = packetSize;
    m_totalTxBytes = totalTxBytes;
}

void TcpDataSender::StartApplication(void) {
    NS_LOG_FUNCTION(this);
    m_socket = Socket::CreateSocket(GetNode(), TcpSocketFactory::GetTypeId());
    m_socket->SetConnectCallback(
        MakeCallback(&TcpDataSender::ConnectionSucceeded, this),
        MakeCallback(&TcpDataSender::ConnectionFailed, this));
    m_socket->SetSendCallback(
        MakeCallback(&TcpDataSender::HandleSend, this));
    m_socket->SetCloseCallbacks(
        MakeCallback(&TcpDataSender::SocketClosed, this),
        MakeCallback(&TcpDataSender::SocketError, this));

    Connect();
}

void TcpDataSender::Connect(void) {
    NS_LOG_FUNCTION(this);
    m_socket->Connect(m_peerAddress);
}

void TcpDataSender::StopApplication(void) {
    NS_LOG_FUNCTION(this);
    if (m_socket) {
        m_socket->Close();
        m_connected = false;
    }
    if (m_sendEvent.IsRunning()) {
        Simulator::Cancel(m_sendEvent);
    }
}

void TcpDataSender::ConnectionSucceeded(Ptr<Socket> socket) {
    NS_LOG_FUNCTION(this << socket);
    m_connected = true;
    m_startTime = Simulator::Now(); // 记录会话（发送）开始时间
    NS_LOG_INFO(Simulator::Now() << "Sender: TCP Connection Succeeded to " << InetSocketAddress::ConvertFrom(m_peerAddress) << ". Starting to send " << m_totalTxBytes << " bytes. Start Time: " << m_startTime);
    SendData();
}

void TcpDataSender::ConnectionFailed(Ptr<Socket> socket) {
    NS_LOG_FUNCTION(this << socket);
    NS_LOG_ERROR(Simulator::Now() << "Sender: TCP Connection Failed.");
}

void TcpDataSender::SocketClosed(Ptr<Socket> socket) {
    NS_LOG_FUNCTION(this << socket);
    NS_LOG_INFO(Simulator::Now() << "Sender: TCP Socket Closed.");
    m_connected = false;
}

void TcpDataSender::SocketError(Ptr<Socket> socket) {
    NS_LOG_FUNCTION(this << socket);
    NS_LOG_ERROR(Simulator::Now() << "Sender: TCP Socket Error.");
    m_connected = false;
}


void TcpDataSender::HandleSend(Ptr<Socket> socket, uint32_t txSpace) {
    NS_LOG_FUNCTION(this << socket << txSpace);
    // This callback indicates that transport layer has more buffer space.
    // We can schedule SendData again if not already scheduled or if we stopped due to full buffer.
    // For simplicity, our SendData loop will handle continuous sending.
    // If SendData was waiting for buffer space, it can be called here.
    // However, TCP usually handles this by returning non-zero from Send if space is available.
    // We'll mainly rely on the SendData loop.
    // If SendData() did not send anything because of no space (socket->Send() returned -1 with errno EAGAIN or EWOULDBLOCK),
    // this callback means we can try again.
    if (m_connected && m_currentTxBytes < m_totalTxBytes && !m_sendEvent.IsRunning()){
         SendData(); // Try sending more if we were blocked
    }
}


void TcpDataSender::SendData(void) {
    NS_LOG_FUNCTION(this);
    if (!m_connected) {
        NS_LOG_WARN(Simulator::Now() << "Sender: Not connected, cannot send data.");
        return;
    }

    while (m_currentTxBytes < m_totalTxBytes) {
        uint32_t toSend = std::min(m_packetSize, static_cast<uint32_t>(m_totalTxBytes - m_currentTxBytes));
        Ptr<Packet> packet = Create<Packet>(toSend); // Dummy data
        // You can fill packet with actual data if needed, e.g., sequence numbers
        // For this test, sending zero-filled packets is fine to measure throughput.
        int actualSent = m_socket->Send(packet);

        if (actualSent > 0) {
            m_currentTxBytes += actualSent;
            NS_LOG_INFO(Simulator::Now() << "Sender: Sent " << actualSent << " bytes. Total sent: " << m_currentTxBytes << "/" << m_totalTxBytes);
        } else if (actualSent == 0) {
            // This typically means the peer's receive window is full, or other TCP reasons.
            // TCP will handle this; we don't need to do much at app layer other than wait for SendCallback or try again.
            NS_LOG_INFO(Simulator::Now() << "Sender: Send returned 0 (TCP window full or other reason). Will retry if HandleSend is called.");
            break; // Stop trying to send in this event, wait for HandleSend or next scheduled event
        }
        else { // actualSent < 0, error
            NS_LOG_ERROR(Simulator::Now() << "Sender: Error sending data: " << m_socket->GetErrno());
            // We might want to stop or retry after a delay
            StopApplication(); // Simple error handling: stop
            return;
        }

        // If an application data rate is desired, schedule next SendData with delay.
        // For now, send as fast as TCP allows (limited by congestion window, receive window, send buffer).
        // If Send() indicated it couldn't send more (e.g. actualSent < toSend or actualSent == 0),
        // TCP's send buffer is likely full, HandleSend will be called when space is available.
        // We break here and rely on HandleSend or subsequent calls if not all data sent.
        if (m_socket->GetTxAvailable() < m_packetSize && m_currentTxBytes < m_totalTxBytes) {
             NS_LOG_DEBUG(Simulator::Now() << "Sender: TCP Send buffer has little space (" << m_socket->GetTxAvailable() << "). Breaking SendData loop for now.");
             break; // Let HandleSend trigger next send
        }
    }

    if (m_currentTxBytes >= m_totalTxBytes) {
        NS_LOG_INFO(Simulator::Now() << "Sender: All " << m_totalTxBytes << " bytes have been passed to TCP send buffer.");
        // Optionally, close the send side or wait for a signal from receiver that all data arrived.
        // For this baseline, we assume TCP will do its job to deliver.
        // The receiver will measure session completion time.
        // m_socket->CloseSend(); // Indicate no more data from us
    } else if (m_connected && !m_sendEvent.IsRunning()) {
        // If not all data is sent, but we broke the loop (e.g. buffer full),
        // ensure we try again. HandleSend will likely call SendData.
        // For aggressive sending, we can schedule it:
        // Simulator::ScheduleNow(&TcpDataSender::SendData, this); // Or with a small delay
    }
}

} // namespace ns3