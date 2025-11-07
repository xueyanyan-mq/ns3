#ifndef RAPTOR_HEADER_H
#define RAPTOR_HEADER_H

#include "ns3/header.h"
#include "ns3/nstime.h" // 如果需要时间戳等

namespace ns3 {

class RaptorHeader : public Header {
public:
    RaptorHeader();
    virtual ~RaptorHeader();

    static TypeId GetTypeId(void);
    virtual TypeId GetInstanceTypeId(void) const;
    virtual uint32_t GetSerializedSize(void) const;
    virtual void Serialize(Buffer::Iterator start) const;
    virtual uint32_t Deserialize(Buffer::Iterator start);
    virtual void Print(std::ostream &os) const;

    // --- 我们需要携带的自定义字段 ---
    void SetSourceBlockId(uint32_t id);
    uint32_t GetSourceBlockId(void) const;

    void SetEncodingSymbolId(uint32_t id);
    uint32_t GetEncodingSymbolId(void) const;

    void SetSourceSymbolsK(uint16_t k); // 源符号数量
    uint16_t GetSourceSymbolsK(void) const;

    // 可以根据需要添加更多字段，例如 L (中间符号数), 符号大小等
    // 但为了简化，我们先从这几个开始

private:
    uint32_t m_sourceBlockId;    // 标识原始数据块的ID
    uint32_t m_encodingSymbolId; // 编码符号的ID
    uint16_t m_sourceSymbolsK;   // 这个块有多少个源符号
    // uint16_t m_payloadActualLength; // (可选) 编码符号的实际长度，如果不是固定大小
};

} // namespace ns3

#endif // RAPTOR_HEADER_H