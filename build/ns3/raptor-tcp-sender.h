#ifndef RAPTOR_TCP_SENDER_H
#define RAPTOR_TCP_SENDER_H

#include "ns3/application.h"
#include "ns3/socket.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/raptor-encoder.h" 
#include "ns3/raptor-header.h" 

#include <deque> 
#include "ns3/nstime.h" // 确保 Time 类型可用

namespace ns3 {

class RaptorTcpSenderApp : public Application {
public:
    static TypeId GetTypeId(void);
    RaptorTcpSenderApp();
    virtual ~RaptorTcpSenderApp();

    void Setup(Address address,
               uint32_t totalDataSize, 
               uint16_t raptorK, 
               uint16_t raptorSymbolSize, 
               double redundancyFactor); 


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
    void HandleSend(Ptr<Socket> socket, uint32_t txSpace); 
    void SocketClosed(Ptr<Socket> socket);
    void SocketError(Ptr<Socket> socket);
    
    // 新增的定期检查方法
    void CheckSendingStatus();


    Ptr<Socket>     m_socket;
    Address         m_peerAddress;
    uint16_t        m_peerPort;

    uint32_t        m_totalOriginalDataSize; 
    uint64_t        m_totalOriginalDataSent; 
    uint32_t        m_currentBlockId;

    uint16_t        m_raptorK;
    uint16_t        m_raptorSymbolSize;
    uint32_t        m_raptorBlockSize;  
    double          m_redundancyFactor; 
    uint32_t        m_numSymbolsToSendPerBlock;

    Ptr<RaptorEncoder> m_encoder;
    std::deque<Ptr<Packet>> m_sendQueue; 

    bool            m_connected;
    bool            m_sendingBlock;     
    EventId         m_sendEvent;        
    Time            m_overallSessionStartTime; 
    
    // 新增的成员变量
    Time m_checkInterval; // 用于定期检查发送状态的时间间隔
    EventId m_checkEvent; // 定期检查事件ID
};

} // namespace ns3
#endif // RAPTOR_TCP_SENDER_H