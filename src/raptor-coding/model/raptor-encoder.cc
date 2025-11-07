#include "raptor-encoder.h"
#include "ns3/log.h"
#include "ns3/raptor-header.h"
#include <numeric> // For std::accumulate

namespace ns3 {

NS_LOG_COMPONENT_DEFINE("RaptorEncoder");
NS_OBJECT_ENSURE_REGISTERED(RaptorEncoder);

TypeId RaptorEncoder::GetTypeId(void) {
    static TypeId tid = TypeId("ns3::RaptorEncoder")
        .SetParent<Object>()
        .SetGroupName("Applications")
        .AddConstructor<RaptorEncoder>();
    return tid;
}

RaptorEncoder::RaptorEncoder()
    : m_K(0),
      m_symbolSize(0),
      m_currentBlockId(0) {
    NS_LOG_FUNCTION(this);
    // --- 核心修正：创建并初始化一个高质量的随机数生成器 ---
    m_rand = CreateObject<UniformRandomVariable>();
    // 你可以设置一个固定的种子值来让每次运行的结果都一样，方便调试
    // m_rand->SetAttribute("Stream", IntegerValue(1)); 
}

RaptorEncoder::~RaptorEncoder() {
    NS_LOG_FUNCTION(this);
}

void RaptorEncoder::Configure(uint16_t k, uint16_t symbolSize) {
    NS_LOG_FUNCTION(this << k << symbolSize);
    m_K = k;
    m_symbolSize = symbolSize;
}

void RaptorEncoder::SetSourceData(Ptr<Packet> originalData) {
    NS_LOG_FUNCTION(this);
    uint32_t originalSize = originalData->GetSize();
    uint32_t paddedSize = m_K * m_symbolSize;

    m_sourceDataPadded.assign(paddedSize, 0); // 分配空间并用0填充

    // 复制原始数据
    originalData->CopyData(m_sourceDataPadded.data(), originalSize);
    NS_LOG_INFO("Source data loaded. Original Size: " << originalSize << "B, Padded Size: " << paddedSize << "B");
}

void RaptorEncoder::SetCurrentSourceBlockId(uint32_t blockId) {
    m_currentBlockId = blockId;
}

// --- 核心修正：这个函数现在使用高质量的随机数生成器 ---
void RaptorEncoder::SelectNeighborIndices(uint32_t d, std::set<uint32_t>& indices) {
    indices.clear();
    if (d >= m_K) {
        for (uint32_t i = 0; i < m_K; ++i) {
            indices.insert(i);
        }
        return;
    }
    // 循环直到选出 d 个不重复的索引
    while (indices.size() < d) {
        uint32_t neighbor_index = m_rand->GetInteger(0, m_K - 1); // 生成一个 [0, K-1] 之间的随机索引
        indices.insert(neighbor_index); // std::set 会自动处理重复问题
    }
}

// 这是一个简化的度数分布采样器，用于演示。
// 真实的Raptor码使用“健壮孤子分布”，这里为了修复问题，我们简化它。
uint32_t RaptorEncoder::SampleDegree() {
    // 生成一个 1 到 K 之间的随机度数
    return m_rand->GetInteger(1, m_K);
}

Ptr<Packet> RaptorEncoder::GetEncodingSymbol(uint32_t esid) {
    NS_LOG_FUNCTION(this << esid);

    // 1. 采样度数 (degree)
    uint32_t d = SampleDegree();
    // 特殊情况：为了保证可解性，前几个可以强制为低度数
    if (esid < m_K / 2 && d > 2) {
        d = (esid % 2) + 1;
    }
    NS_LOG_INFO("BlockID " << m_currentBlockId << ", SymbolID " << esid << ", Sampled Degree " << d);

    // 2. 选择 d 个邻居（源符号索引）
    std::set<uint32_t> neighbor_indices;
    SelectNeighborIndices(d, neighbor_indices);

    // 3. 创建编码符号（执行异或操作）
    std::vector<uint8_t> encoded_symbol_data(m_symbolSize, 0);
    for (uint32_t index : neighbor_indices) {
        uint32_t start = index * m_symbolSize;
        for (uint16_t i = 0; i < m_symbolSize; ++i) {
            encoded_symbol_data[i] ^= m_sourceDataPadded[start + i];
        }
    }

    // 4. 创建数据包并添加Raptor头部
    Ptr<Packet> packet = Create<Packet>(encoded_symbol_data.data(), m_symbolSize);

    RaptorHeader header;
    header.SetSourceBlockId(m_currentBlockId);
    header.SetEncodingSymbolId(esid);
    header.SetSourceSymbolsK(m_K);
    
    packet->AddHeader(header);

    return packet;
}

} // namespace ns3s