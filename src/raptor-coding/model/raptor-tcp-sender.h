#ifndef RAPTOR_TCP_SENDER_H
#define RAPTOR_TCP_SENDER_H

#include "ns3/application.h"
#include "ns3/socket.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/raptor-encoder.h" // 你的编码器头文件
#include "ns3/raptor-header.h"  // 你的头部定义

#include <deque> // 用于存储待发送的编码包

namespace ns3 {

class RaptorTcpSenderApp : public Application {
public:
    static TypeId GetTypeId(void);
    RaptorTcpSenderApp();
    virtual ~RaptorTcpSenderApp();

    void Setup(Address address,
               uint32_t totalDataSize,  // 总共要发送的原始数据大小
               uint16_t raptorK,        // Raptor编码的K值 (每个块的源符号数)
               uint16_t raptorSymbolSize, // Raptor编码的符号大小
               double redundancyFactor); // 冗余因子 (例如1.2表示发送1.2*K个编码符号)


protected:
    virtual void StartApplication(void);
    virtual void StopApplication(void);

private:
    void Connect(void);
    void ConnectionSucceeded(Ptr<Socket> socket);
    void ConnectionFailed(Ptr<Socket> socket);

    void PrepareNextBlock(void);
    void EncodeAndQueueBlock(Ptr<Packet> originalBlockData, uint32_t blockId);
    void SendNextPacket(void);
    void HandleSend(Ptr<Socket> socket, uint32_t txSpace); // 当TCP发送缓冲区有空间时回调
    void SocketClosed(Ptr<Socket> socket);
    void SocketError(Ptr<Socket> socket);


    Ptr<Socket>     m_socket;
    Address         m_peerAddress;
    uint16_t        m_peerPort;

    uint32_t        m_totalOriginalDataSize; // 总的原始数据大小
    uint64_t        m_totalOriginalDataSent; // 已处理的原始数据量
    uint32_t        m_currentBlockId;

    uint16_t        m_raptorK;
    uint16_t        m_raptorSymbolSize;
    uint32_t        m_raptorBlockSize;  // K * SymbolSize
    double          m_redundancyFactor; // 发送编码符号数量 = K * redundancyFactor
    uint32_t        m_numSymbolsToSendPerBlock;

    Ptr<RaptorEncoder> m_encoder;
    std::deque<Ptr<Packet>> m_sendQueue; // 存储待发送的Raptor编码包

    bool            m_connected;
    bool            m_sendingBlock;     // 是否正在发送一个块的符号
    EventId         m_sendEvent;        // 用于调度发送事件
    Time            m_overallSessionStartTime; // 整个数据传输开始时间
};

} // namespace ns3
#endif // RAPTOR_TCP_SENDER_H