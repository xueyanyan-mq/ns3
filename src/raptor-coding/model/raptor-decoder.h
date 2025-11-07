#ifndef RAPTOR_DECODER_H
#define RAPTOR_DECODER_H

#include "ns3/object.h"
#include "ns3/packet.h"
#include "ns3/random-variable-stream.h"
#include <vector>
#include <map>
#include <set>

namespace ns3 {

// 用于存储解码过程中的中间符号信息
struct BufferedSymbol {
    uint32_t esid;
    uint32_t originalDegree;
    uint32_t currentDegree;
    std::set<uint32_t> neighborIndices;
    std::vector<uint8_t> symbolData;
};

class RaptorDecoder : public Object {
public:
    static TypeId GetTypeId(void);
    RaptorDecoder();
    virtual ~RaptorDecoder();

    void Configure(uint16_t k, uint16_t symbolSize);
    bool AddEncodingSymbol(Ptr<Packet> symbolPacket);
    Ptr<Packet> GetDecodedDataBlock();
    bool IsDecodingComplete() const;

private:
    void ResetForNewBlock();
    void AttemptDecodeCycle();
    void Substitute(uint32_t decodedSrcSymbolIndex);
    
    // --- 核心修正：与编码器完全相同的辅助函数 ---
    uint32_t SampleDegree(uint32_t esid);
    void SelectNeighborIndices(uint32_t d, uint32_t esid, std::set<uint32_t>& indices);

    uint16_t m_K;
    uint16_t m_symbolSize;
    
    std::vector<bool> m_isDecoded;
    uint16_t m_decodedCount;
    std::vector<std::vector<uint8_t>> m_sourceSymbols;

    std::map<uint32_t, BufferedSymbol> m_symbolBuffer; // ESID -> BufferedSymbol
    std::vector<std::set<uint32_t>> m_adjacencies; // source symbol index -> set of ESIDs that contain it

    // --- 核心修正：与编码器使用相同的随机变量生成器 ---
    Ptr<UniformRandomVariable> m_rand;
};

} // namespace ns3

#endif // RAPTOR_DECODER_H