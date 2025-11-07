#include "ns3/raptor-tcp-sender.h"
#include "ns3/log.h"
#include "ns3/ipv4-address.h"
#include "ns3/nstime.h"
#include "ns3/socket.h"
#include "ns3/simulator.h"
#include "ns3/socket-factory.h"
#include "ns3/packet.h"
#include "ns3/uinteger.h"
#include "ns3/raptor-encoder.h" // È·±£°üº¬
#include <algorithm>

namespace ns3 {

NS_LOG_COMPONENT_DEFINE("RaptorTcpSenderApp");
NS_OBJECT_ENSURE_REGISTERED(RaptorTcpSenderApp);

TypeId RaptorTcpSenderApp::GetTypeId(void) {
    static TypeId tid = TypeId("ns3::RaptorTcpSenderApp")
        .SetParent<Application>()
        .SetGroupName("Applications")
        .AddConstructor<RaptorTcpSenderApp>();
    return tid;
}

RaptorTcpSenderApp::RaptorTcpSenderApp()
    : m_socket(nullptr),
      m_peerPort(0),
      m_totalOriginalDataSize(0),
      m_totalOriginalDataSent(0),
      m_currentBlockId(0),
      m_raptorK(0),
      m_raptorSymbolSize(0),
      m_raptorBlockSize(0),
      m_redundancyFactor(1.0),
      m_numSymbolsToSendPerBlock(0),
      m_encoder(nullptr),
      m_connected(false),
      m_sendingBlock(false) {
    m_encoder = CreateObject<RaptorEncoder>();
}

RaptorTcpSenderApp::~RaptorTcpSenderApp() {
    m_socket = nullptr;
    m_encoder = nullptr;
}

void RaptorTcpSenderApp::Setup(Address address,
                               uint32_t totalDataSize,
                               uint16_t raptorK,
                               uint16_t raptorSymbolSize,
                               double redundancyFactor) {
    m_peerAddress = address;
    m_peerPort = InetSocketAddress::ConvertFrom(address).GetPort();
    m_totalOriginalDataSize = totalDataSize;
    m_raptorK = raptorK;
    m_raptorSymbolSize = raptorSymbolSize;
    m_redundancyFactor = redundancyFactor;

    m_raptorBlockSize = m_raptorK * m_raptorSymbolSize;
    m_numSymbolsToSendPerBlock = static_cast<uint32_t>(m_raptorK * m_redundancyFactor);
    if (m_numSymbolsToSendPerBlock < m_raptorK) {
        m_numSymbolsToSendPerBlock = m_raptorK;
    }

    m_encoder->Configure(m_raptorK, m_raptorSymbolSize);
    NS_LOG_INFO("RaptorTcpSender configured: TotalData=" << m_totalOriginalDataSize
              << "B, K=" << m_raptorK << ", SymbolSize=" << m_raptorSymbolSize
              << "B, BlockSize=" << m_raptorBlockSize << "B, Redundancy=" << m_redundancyFactor
              << ", SymbolsPerBlock=" << m_numSymbolsToSendPerBlock);
}

void RaptorTcpSenderApp::StartApplication(void) {
    m_socket = Socket::CreateSocket(GetNode(), TcpSocketFactory::GetTypeId());
    m_socket->SetConnectCallback(
        MakeCallback(&RaptorTcpSenderApp::ConnectionSucceeded, this),
        MakeCallback(&RaptorTcpSenderApp::ConnectionFailed, this));
    m_socket->SetSendCallback(
        MakeCallback(&RaptorTcpSenderApp::HandleSend, this));
    m_socket->SetCloseCallbacks(
        MakeCallback(&RaptorTcpSenderApp::SocketClosed, this),
        MakeCallback(&RaptorTcpSenderApp::SocketError, this));
    
    m_totalOriginalDataSent = 0;
    m_currentBlockId = 0;
    m_sendQueue.clear();
    m_sendingBlock = false;
    m_socket->Connect(m_peerAddress);
}

void RaptorTcpSenderApp::StopApplication(void) {
    NS_LOG_INFO(Simulator::Now().GetSeconds() << "s: RaptorTcpSenderApp stopped.");
    if (m_socket) {
        m_socket->Close();
        m_connected = false;
    }
    if (m_sendEvent.IsRunning()) {
        Simulator::Cancel(m_sendEvent);
    }
}

void RaptorTcpSenderApp::ConnectionSucceeded(Ptr<Socket> socket) {
    m_connected = true;
    NS_LOG_INFO(Simulator::Now() << " Sender: TCP Connection Succeeded to " << InetSocketAddress::ConvertFrom(m_peerAddress) << ". Overall Session Start.");
    PrepareNextBlock();
}

void RaptorTcpSenderApp::ConnectionFailed(Ptr<Socket> socket) {
    NS_LOG_ERROR(Simulator::Now() << " Sender: TCP Connection Failed.");
}

void RaptorTcpSenderApp::SocketClosed(Ptr<Socket> socket) {
    NS_LOG_INFO(Simulator::Now() << " Sender: TCP Socket Closed by peer or locally.");
    m_connected = false;
}

void RaptorTcpSenderApp::SocketError(Ptr<Socket> socket) {
    NS_LOG_ERROR(Simulator::Now() << " Sender: TCP Socket Error.");
    m_connected = false;
}

void RaptorTcpSenderApp::PrepareNextBlock() {
    if (m_totalOriginalDataSent >= m_totalOriginalDataSize) {
        NS_LOG_INFO(Simulator::Now() << " Sender: All original data (" << m_totalOriginalDataSize << "B) has been processed and sent.");
        return;
    }

    if (m_sendingBlock || !m_sendQueue.empty()) {
        return;
    }
    
    m_sendingBlock = true;
    m_currentBlockId++;

    uint32_t bytesRemaining = m_totalOriginalDataSize - m_totalOriginalDataSent;
    uint32_t currentBlockSize = std::min(bytesRemaining, m_raptorBlockSize);

    uint8_t *buffer = new uint8_t[currentBlockSize](); // Initialize with zeros
    Ptr<Packet> originalBlockPacket = Create<Packet>(buffer, currentBlockSize);
    delete[] buffer;

    NS_LOG_INFO(Simulator::Now() << " Sender: Preparing BlockID " << m_currentBlockId 
              << ", Original Size " << currentBlockSize << "B (Total sent so far: " << m_totalOriginalDataSent << "B)");

    EncodeAndQueueBlock(originalBlockPacket, m_currentBlockId);
    m_totalOriginalDataSent += currentBlockSize;
    if (!m_sendEvent.IsRunning() && m_connected) {
        m_sendEvent = Simulator::ScheduleNow(&RaptorTcpSenderApp::SendNextPacket, this);
    }
}

void RaptorTcpSenderApp::EncodeAndQueueBlock(Ptr<Packet> originalBlockData, uint32_t blockId) {
    m_encoder->SetSourceData(originalBlockData);
    m_encoder->SetCurrentSourceBlockId(blockId);

    NS_LOG_INFO(Simulator::Now() << " Sender: Encoding BlockID " << blockId << ". Generating " << m_numSymbolsToSendPerBlock << " symbols.");
    for (uint32_t i = 0; i < m_numSymbolsToSendPerBlock; ++i) {
        Ptr<Packet> encodedSymbolPacket = m_encoder->GetEncodingSymbol(i);
        if (encodedSymbolPacket) {
            m_sendQueue.push_back(encodedSymbolPacket);
        }
    }
}

void RaptorTcpSenderApp::HandleSend(Ptr<Socket> socket, uint32_t txSpace) {
    if (!m_sendQueue.empty() && !m_sendEvent.IsRunning() && m_connected) {
        m_sendEvent = Simulator::ScheduleNow(&RaptorTcpSenderApp::SendNextPacket, this);
    }
}

void RaptorTcpSenderApp::SendNextPacket() {
    if (!m_connected || m_sendQueue.empty()) {
        if (m_sendQueue.empty()) {
             m_sendingBlock = false;
             PrepareNextBlock();
        }
        return;
    }

    Ptr<Packet> packetToSend = m_sendQueue.front();
    m_sendQueue.pop_front();
    
    int actualSent = m_socket->Send(packetToSend);

    if (actualSent < 0) {
        NS_LOG_ERROR("Sender: Error sending packet from queue: " << m_socket->GetErrno());
        m_sendQueue.clear(); // Stop sending on error
        return;
    }

    if (!m_sendQueue.empty()) {
        if (m_socket->GetTxAvailable() > 0) {
             m_sendEvent = Simulator::ScheduleNow(&RaptorTcpSenderApp::SendNextPacket, this);
        }
    } else {
        NS_LOG_INFO(Simulator::Now() << " Sender: All symbols for current block (ID " << m_currentBlockId << ") passed to TCP. Queue empty.");
        m_sendingBlock = false;
        PrepareNextBlock();
    }
}

}