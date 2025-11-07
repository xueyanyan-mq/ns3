#include "raptor-header.h"
#include "ns3/log.h" // 用于日志输出

namespace ns3 {

NS_LOG_COMPONENT_DEFINE("RaptorHeader"); // 定义日志组件
NS_OBJECT_ENSURE_REGISTERED(RaptorHeader); // 注册类

RaptorHeader::RaptorHeader()
    : m_sourceBlockId(0),
      m_encodingSymbolId(0),
      m_sourceSymbolsK(0) {
    NS_LOG_FUNCTION(this);
}

RaptorHeader::~RaptorHeader() {
    NS_LOG_FUNCTION(this);
}

TypeId RaptorHeader::GetTypeId(void) {
    static TypeId tid = TypeId("ns3::RaptorHeader")
        .SetParent<Header>()
        .SetGroupName("Applications") // 或者 "Network"
        .AddConstructor<RaptorHeader>()
    ;
    return tid;
}

TypeId RaptorHeader::GetInstanceTypeId(void) const {
    return GetTypeId();
}

// 返回头部序列化后的大小 (字节)
uint32_t RaptorHeader::GetSerializedSize(void) const {
    NS_LOG_FUNCTION(this);
    // sourceBlockId (4 bytes) + encodingSymbolId (4 bytes) + sourceSymbolsK (2 bytes)
    return sizeof(uint32_t) + sizeof(uint32_t) + sizeof(uint16_t);
}

// 将头部字段序列化 (写入) 到缓冲区
void RaptorHeader::Serialize(Buffer::Iterator start) const {
    NS_LOG_FUNCTION(this << &start);
    start.WriteHtonU32(m_sourceBlockId);    // HtonU32: Host to Network byte order for Uinteger32
    start.WriteHtonU32(m_encodingSymbolId);
    start.WriteHtonU16(m_sourceSymbolsK);   // HtonU16: Host to Network byte order for Uinteger16
}

// 从缓冲区反序列化 (读取) 头部字段
uint32_t RaptorHeader::Deserialize(Buffer::Iterator start) {
    NS_LOG_FUNCTION(this << &start);
    m_sourceBlockId = start.ReadNtohU32();    // NtohU32: Network to Host byte order for Uinteger32
    m_encodingSymbolId = start.ReadNtohU32();
    m_sourceSymbolsK = start.ReadNtohU16();   // NtohU16: Network to Host byte order for Uinteger16
    return GetSerializedSize(); // 返回读取的字节数
}

void RaptorHeader::Print(std::ostream &os) const {
    NS_LOG_FUNCTION(this << &os);
    os << "RaptorHeader(SourceBlockID=" << m_sourceBlockId
       << ", EncodingSymbolID=" << m_encodingSymbolId
       << ", K=" << m_sourceSymbolsK
       << ")";
}

// --- Setter 和 Getter 方法实现 ---
void RaptorHeader::SetSourceBlockId(uint32_t id) {
    m_sourceBlockId = id;
}
uint32_t RaptorHeader::GetSourceBlockId(void) const {
    return m_sourceBlockId;
}

void RaptorHeader::SetEncodingSymbolId(uint32_t id) {
    m_encodingSymbolId = id;
}
uint32_t RaptorHeader::GetEncodingSymbolId(void) const {
    return m_encodingSymbolId;
}

void RaptorHeader::SetSourceSymbolsK(uint16_t k) {
    m_sourceSymbolsK = k;
}
uint16_t RaptorHeader::GetSourceSymbolsK(void) const {
    return m_sourceSymbolsK;
}

} // namespace ns3