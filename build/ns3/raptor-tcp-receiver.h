#ifndef RAPTOR_TCP_RECEIVER_H
#define RAPTOR_TCP_RECEIVER_H

#include "ns3/application.h"
#include "ns3/socket.h"
#include "ns3/network-module.h" // For InetSocketAddress & Address
#include "ns3/internet-module.h"// For Ipv4Address
#include "ns3/buffer.h"         // For Buffer
#include "ns3/nstime.h"         // For Time
#include "raptor-header.h"      // 你的自定义头部
#include "raptor-decoder.h"     // 你的解码器

#include <map> // [修改] 包含 map
#include <set>
#include <vector>

namespace ns3 {

class RaptorTcpReceiverApp : public Application
{
public:
  static TypeId GetTypeId(void);

  RaptorTcpReceiverApp();
  virtual ~RaptorTcpReceiverApp();

  /**
   * \brief 初始化接收器参数
   * \param port 监听端口
   * \param totalOriginalDataToExpect 预期接收的原始数据总量 (字节)
   * \param raptorSymbolSize Raptor编码中每个符号的大小 (字节)
   */
  void Setup(uint16_t port, 
             uint32_t totalOriginalDataToExpect,
             uint16_t raptorK,
             uint16_t raptorSymbolSize);

protected:
  virtual void StartApplication(void);
  virtual void StopApplication(void);

private:
  // 套接字事件处理函数
  void HandleAccept(Ptr<Socket> socket, const Address& from);
  void HandlePeerClose(Ptr<Socket> socket);
  void HandlePeerError(Ptr<Socket> socket);
  void HandleRead(Ptr<Socket> socket);
  
  // 内部辅助函数
  void ProcessReceivedBytes(void); 

  // 成员变量
  Ptr<Socket> m_socket;               //!< 监听套接字
  Ptr<Socket> m_acceptedSocket;       //!< 已接受的连接套接字
  uint16_t m_port;                    //!< 监听端口

  uint32_t m_totalOriginalDataToExpect;   //!< 预期接收的原始数据总量
  uint64_t m_totalOriginalDataRecovered;  //!< 已恢复的原始数据量 (使用 uint64_t 以防大数据量溢出)
  
  // --- [修改] ---
  // Ptr<RaptorDecoder> m_decoder;      // [移除]
  // uint32_t m_currentDecodingBlockId; // [移除]
  // bool m_decoderConfiguredForBlock;  // [移除]

  std::map<uint32_t, Ptr<RaptorDecoder>> m_decoders; //!< [添加] 按BlockID存储解码器
  uint32_t m_nextExpectedBlockIdToDeliver;           //!< [添加] 下一个期望 *交付* 的块ID
  // --- [修改结束] ---
  
  uint16_t m_raptorK;                   //!< Raptor编码的K值
  uint16_t m_raptorSymbolSize;          //!< Raptor符号大小（字节）
  uint32_t m_expectedSymbolPacketSize;  //!< 预期的完整编码符号包大小 (头部 + 符号数据)
  
  Buffer m_receiveBuffer;               //!< TCP接收字节流的累积缓冲区
  
  Time m_overallSessionStartTime;       //!< 整体会话开始时间
  Time m_currentBlockStartTime;         //!< (这个变量在代码中没用到，可以保留或移除)
  
  bool m_allDataReceivedSuccessfully;   //!< 标志位，指示是否所有数据已成功接收
};

} // namespace ns3

#endif // RAPTOR_TCP_RECEIVER_H