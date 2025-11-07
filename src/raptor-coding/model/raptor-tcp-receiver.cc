#include "raptor-tcp-receiver.h"
#include "ns3/log.h"
#include "ns3/ipv4-address.h"
#include "ns3/socket-factory.h"
#include "ns3/uinteger.h"
#include "ns3/simulator.h"
#include "ns3/raptor-header.h"
#include "ns3/raptor-decoder.h"
#include <algorithm>
#include <sstream>
#include <iomanip>

namespace ns3 {

NS_LOG_COMPONENT_DEFINE("RaptorTcpReceiverApp");
NS_OBJECT_ENSURE_REGISTERED(RaptorTcpReceiverApp);

TypeId RaptorTcpReceiverApp::GetTypeId(void) {
    static TypeId tid = TypeId("ns3::RaptorTcpReceiverApp")
        .SetParent<Application>()
        .SetGroupName("Applications")
        .AddConstructor<RaptorTcpReceiverApp>();
    return tid;
}

RaptorTcpReceiverApp::RaptorTcpReceiverApp()
    : m_socket(nullptr),
      m_acceptedSocket(nullptr),
      m_port(0),
      m_totalOriginalDataToExpect(0),
      m_totalOriginalDataRecovered(0),
      m_decoder(nullptr),
      m_raptorK(0),
      m_raptorSymbolSize(0), 
      m_currentDecodingBlockId(0),
      m_expectedSymbolPacketSize(0),
      m_allDataReceivedSuccessfully(false) 
{
    m_decoder = CreateObject<RaptorDecoder>();
}

RaptorTcpReceiverApp::~RaptorTcpReceiverApp() {}

void RaptorTcpReceiverApp::Setup(uint16_t port, uint32_t totalOriginalDataToExpect, uint16_t raptorK, uint16_t raptorSymbolSize) {
    m_port = port;
    m_totalOriginalDataToExpect = totalOriginalDataToExpect;
    m_raptorK = raptorK;
    m_raptorSymbolSize = raptorSymbolSize; 
}

void RaptorTcpReceiverApp::StartApplication(void) {
    if (m_socket == nullptr) {
        m_socket = Socket::CreateSocket(GetNode(), TcpSocketFactory::GetTypeId());
        InetSocketAddress local = InetSocketAddress(Ipv4Address::GetAny(), m_port);
        m_socket->Bind(local);
        m_socket->Listen();
    }
    m_socket->SetAcceptCallback(
        MakeNullCallback<bool, Ptr<Socket>, const Address&>(),
        MakeCallback(&RaptorTcpReceiverApp::HandleAccept, this));
    
    m_totalOriginalDataRecovered = 0;
    m_currentDecodingBlockId = 0; 
    m_receiveBuffer = Buffer(); 
    m_allDataReceivedSuccessfully = false;
    m_acceptedSocket = nullptr;

    NS_LOG_INFO(Simulator::Now() << " RaptorTcpReceiverApp (" << GetNode()->GetId() << ") started, listening on port " << m_port);
}

void RaptorTcpReceiverApp::StopApplication(void) {
    if (m_acceptedSocket) m_acceptedSocket->Close();
    if (m_socket) m_socket->Close();
    if (!m_allDataReceivedSuccessfully) {
        NS_LOG_WARN("Stopped before all expected data was recovered. Recovered: "
                    << m_totalOriginalDataRecovered << "/" << m_totalOriginalDataToExpect);
    }
}

void RaptorTcpReceiverApp::HandleAccept(Ptr<Socket> s, const Address& from) {
    m_acceptedSocket = s;
    m_acceptedSocket->SetRecvCallback(MakeCallback(&RaptorTcpReceiverApp::HandleRead, this));
    m_overallSessionStartTime = Simulator::Now(); 
    NS_LOG_INFO(Simulator::Now() << " Receiver: Accepted Connection from " << InetSocketAddress::ConvertFrom(from));
}

void RaptorTcpReceiverApp::HandlePeerClose(Ptr<Socket> socket) { }
void RaptorTcpReceiverApp::HandlePeerError(Ptr<Socket> socket) { }

void RaptorTcpReceiverApp::HandleRead(Ptr<Socket> socket)
{
    NS_LOG_FUNCTION(this);
    Ptr<Packet> packet;
    while (socket->GetRxAvailable() > 0)
    {
        packet = socket->Recv();
        if (packet && packet->GetSize() > 0)
        {
            // 【最终语法修正】回归最原始、但保证正确的拷贝方式
            uint32_t packetSize = packet->GetSize();
            
            // 1. 创建一个临时的 C-style 数组
            uint8_t* packetBytes = new uint8_t[packetSize];
            
            // 2. 将收到的packet的数据完整地拷贝到这个临时数组中
            packet->CopyData(packetBytes, packetSize);
            
            // 3. 创建一个临时的Buffer对象
            Buffer tempBuf;

            // 4. 在临时Buffer中分配同样大小的空间
            tempBuf.AddAtEnd(packetSize);

            // 5. 使用迭代器将C-style数组中的数据写入临时Buffer
            tempBuf.Begin().Write(packetBytes, packetSize);
            
            // 6. 将填充好的临时Buffer追加到我们的主接收缓冲区末尾
            m_receiveBuffer.AddAtEnd(tempBuf);
            
            // 7. 清理临时的数组
            delete[] packetBytes;
        }
    }

    // 只要缓冲区中有数据，就尝试处理
    if (m_receiveBuffer.GetSize() > 0)
    {
        ProcessReceivedBytes();
    }
}

void RaptorTcpReceiverApp::ProcessReceivedBytes()
{
    if (m_currentDecodingBlockId == 0) {
        m_currentDecodingBlockId = 1;
        m_decoder->Configure(m_raptorK, m_raptorSymbolSize);
        m_expectedSymbolPacketSize = RaptorHeader().GetSerializedSize() + m_raptorSymbolSize;
    }

    while (m_receiveBuffer.GetSize() >= m_expectedSymbolPacketSize)
    {
        uint8_t peekHeaderBytes[RaptorHeader().GetSerializedSize()];
        m_receiveBuffer.CopyData(peekHeaderBytes, RaptorHeader().GetSerializedSize());
        Ptr<Packet> peekPacket = Create<Packet>(peekHeaderBytes, RaptorHeader().GetSerializedSize());
        RaptorHeader h_check;
        peekPacket->PeekHeader(h_check);

        if (h_check.GetSourceBlockId() < m_currentDecodingBlockId)
        {
            m_receiveBuffer.RemoveAtStart(m_expectedSymbolPacketSize);
            continue;
        }

        if (h_check.GetSourceBlockId() > m_currentDecodingBlockId)
        {
            NS_LOG_WARN("Receiver: Received symbol for future BlockID " << h_check.GetSourceBlockId() 
                        << ", but still expecting " << m_currentDecodingBlockId 
                        << ". Current block seems lost. GIVING UP and advancing.");
            
            m_currentDecodingBlockId++;
            m_decoder->Configure(m_raptorK, m_raptorSymbolSize);
            NS_LOG_INFO(Simulator::Now() << " Receiver: Now advancing to decode next BlockID " << m_currentDecodingBlockId);
            continue; 
        }
        
        uint8_t* symbolPacketBytes = new uint8_t[m_expectedSymbolPacketSize];
        m_receiveBuffer.CopyData(symbolPacketBytes, m_expectedSymbolPacketSize);
        Ptr<Packet> symbolPacket = Create<Packet>(symbolPacketBytes, m_expectedSymbolPacketSize);
        delete[] symbolPacketBytes;
        m_receiveBuffer.RemoveAtStart(m_expectedSymbolPacketSize);
        
        bool decodingJustCompleted = m_decoder->AddEncodingSymbol(symbolPacket);

        if (decodingJustCompleted)
        {
            Ptr<Packet> decodedBlock = m_decoder->GetDecodedDataBlock();
            if(decodedBlock)
            {
                uint32_t dataToAdd = decodedBlock->GetSize();
                if ((m_totalOriginalDataRecovered + dataToAdd) > m_totalOriginalDataToExpect) {
                   if (m_totalOriginalDataToExpect > m_totalOriginalDataRecovered) {
                       dataToAdd = m_totalOriginalDataToExpect - m_totalOriginalDataRecovered;
                   } else {
                       dataToAdd = 0;
                   }
                }
                if (dataToAdd > 0) {
                    m_totalOriginalDataRecovered += dataToAdd;
                }

                NS_LOG_INFO(Simulator::Now() << " Receiver: BlockID " << m_currentDecodingBlockId << " SUCCESSFULLY DECODED!");
                NS_LOG_INFO("  Total Original Data Recovered so far: " << m_totalOriginalDataRecovered << "/" << m_totalOriginalDataToExpect);

                if (m_totalOriginalDataRecovered >= m_totalOriginalDataToExpect && !m_allDataReceivedSuccessfully)
                {
                    m_allDataReceivedSuccessfully = true;
                    Time endTime = Simulator::Now();
                    Time sessionDuration = endTime - m_overallSessionStartTime;

                    double durationMs = sessionDuration.GetMilliSeconds();
                    std::stringstream ss;
                    ss << std::fixed << std::setprecision(2) << durationMs;

                    NS_LOG_UNCOND("----------------------------------------------------");
                    NS_LOG_UNCOND("RAPTOR Session Completed!");
                    NS_LOG_UNCOND("  Total original data recovered: " << m_totalOriginalDataToExpect << " bytes.");
                    NS_LOG_UNCOND("  Session Completion Time: " << ss.str() << " ms");
                    NS_LOG_UNCOND("----------------------------------------------------");
                }
                
                if(m_allDataReceivedSuccessfully)
                {
                    break; 
                }

                m_currentDecodingBlockId++;
                m_decoder->Configure(m_raptorK, m_raptorSymbolSize); 
            }
        }
    } 
}

}