#ifndef RAPTOR_ENCODER_H
#define RAPTOR_ENCODER_H

#include "ns3/object.h"
#include "ns3/packet.h"
#include "ns3/random-variable-stream.h"
#include <vector>
#include <set>

namespace ns3 {

class RaptorEncoder : public Object {
public:
    static TypeId GetTypeId(void);
    RaptorEncoder();
    virtual ~RaptorEncoder();

    void Configure(uint16_t k, uint16_t symbolSize);
    void SetSourceData(Ptr<Packet> originalData);
    void SetCurrentSourceBlockId(uint32_t blockId);
    Ptr<Packet> GetEncodingSymbol(uint32_t esid);

private:
    uint32_t SampleDegree();
    void SelectNeighborIndices(uint32_t d, std::set<uint32_t>& indices);

    uint16_t m_K;
    uint16_t m_symbolSize;
    uint32_t m_currentBlockId;
    std::vector<uint8_t> m_sourceDataPadded;

    // --- 核心修正：使用ns-3的随机变量来保证随机性 ---
    Ptr<UniformRandomVariable> m_rand; 
};

} // namespace ns3

#endif // RAPTOR_ENCODER_H