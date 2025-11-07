#include "raptor-decoder.h"
#include "ns3/log.h"
#include "ns3/raptor-header.h"

namespace ns3 {

NS_LOG_COMPONENT_DEFINE("RaptorDecoder");
NS_OBJECT_ENSURE_REGISTERED(RaptorDecoder);

TypeId RaptorDecoder::GetTypeId(void) {
    static TypeId tid = TypeId("ns3::RaptorDecoder")
        .SetParent<Object>()
        .SetGroupName("Applications")
        .AddConstructor<RaptorDecoder>();
    return tid;
}

RaptorDecoder::RaptorDecoder() {
    NS_LOG_FUNCTION(this);
    // --- 核心修正：创建并初始化一个高质量的随机数生成器 ---
    m_rand = CreateObject<UniformRandomVariable>();
}

RaptorDecoder::~RaptorDecoder() {
    NS_LOG_FUNCTION(this);
}

void RaptorDecoder::Configure(uint16_t k, uint16_t symbolSize) {
    NS_LOG_FUNCTION(this << k << symbolSize);
    if (m_K == k && m_symbolSize == symbolSize && !m_sourceSymbols.empty()) {
        // 配置未变，可能不需要重置
        return;
    }
    m_K = k;
    m_symbolSize = symbolSize;
    ResetForNewBlock();
    NS_LOG_INFO("Decoder configured: K=" << m_K << ", SymbolSize=" << m_symbolSize);
}

void RaptorDecoder::ResetForNewBlock() {
    m_decodedCount = 0;
    m_isDecoded.assign(m_K, false);
    m_sourceSymbols.assign(m_K, std::vector<uint8_t>(m_symbolSize, 0));
    m_symbolBuffer.clear();
    m_adjacencies.assign(m_K, std::set<uint32_t>());
}

// --- 核心修正：与编码器完全相同的随机选择逻辑 ---
void RaptorDecoder::SelectNeighborIndices(uint32_t d, uint32_t esid, std::set<uint32_t>& indices) {
    indices.clear();
    // 关键：为同一个esid设置相同的流，以保证结果一致
    m_rand->SetStream(esid); 
    if (d >= m_K) {
        for (uint32_t i = 0; i < m_K; ++i) {
            indices.insert(i);
        }
        return;
    }
    while (indices.size() < d) {
        uint32_t neighbor_index = m_rand->GetInteger(0, m_K - 1);
        indices.insert(neighbor_index);
    }
}

// --- 核心修正：与编码器完全相同的度数采样逻辑 ---
uint32_t RaptorDecoder::SampleDegree(uint32_t esid) {
    // 关键：为同一个esid设置相同的流，以保证结果一致
    m_rand->SetStream(esid);
    uint32_t d = m_rand->GetInteger(1, m_K);
    if (esid < m_K / 2 && d > 2) {
        d = (esid % 2) + 1;
    }
    return d;
}

bool RaptorDecoder::AddEncodingSymbol(Ptr<Packet> symbolPacket)
{
    RaptorHeader header;
    symbolPacket->RemoveHeader(header);
    uint32_t esid = header.GetEncodingSymbolId();

    // 【修正】如果这个块已经解完了，收到任何新包都直接忽略，并返回 false
    if (IsDecodingComplete())
    {
        NS_LOG_INFO("Block is already decoded. Ignoring new ESID " << esid);
        return false;
    }

    // 【修正】如果这是一个重复的符号包，也直接忽略，并返回 false
    if (m_symbolBuffer.count(esid))
    {
        NS_LOG_INFO("Already received ESID " << esid << ". Ignoring.");
        return false;
    }
    
    // 1. 根据ESID，用与编码器相同的算法重新计算出这个符号的元数据
    uint32_t d = SampleDegree(esid);
    std::set<uint32_t> neighbor_indices;
    SelectNeighborIndices(d, esid, neighbor_indices);

    BufferedSymbol bs;
    bs.esid = esid;
    bs.originalDegree = d;
    bs.neighborIndices = neighbor_indices;
    bs.symbolData.resize(m_symbolSize);
    symbolPacket->CopyData(bs.symbolData.data(), m_symbolSize);

    // 2. 预处理：用已解出的源符号去简化这个新收到的符号
    bs.currentDegree = bs.originalDegree;
    for (uint32_t idx : bs.neighborIndices)
    {
        if (m_isDecoded[idx])
        {
            // XOR with already decoded source symbol
            for (uint16_t i = 0; i < m_symbolSize; ++i)
            {
                bs.symbolData[i] ^= m_sourceSymbols[idx][i];
            }
            bs.currentDegree--;
        }
    }
    
    m_symbolBuffer[esid] = bs;

    // 3. 更新邻接关系表
    for (uint32_t idx : bs.neighborIndices)
    {
        if (!m_isDecoded[idx])
        {
            m_adjacencies[idx].insert(esid);
        }
    }

    NS_LOG_INFO("Added SymbolID " << esid << " (original degree " << bs.originalDegree 
                << ", current degree " << bs.currentDegree << ") to buffer. Total buffered: " << m_symbolBuffer.size());

    // 4. 尝试解码
    AttemptDecodeCycle();

    // 只有在这次调用真正完成了整个块的解码时，才返回 true
    return IsDecodingComplete();
}

void RaptorDecoder::AttemptDecodeCycle() {
    NS_LOG_FUNCTION(this);
    bool changed_in_iteration;
    do {
        changed_in_iteration = false;
        // 查找一个度为1的符号
        auto it = m_symbolBuffer.begin();
        while (it != m_symbolBuffer.end()) {
            if (it->second.currentDegree == 1) {
                BufferedSymbol pivot = it->second;
                it = m_symbolBuffer.erase(it); // 从缓冲区移除

                // 找到那个唯一的未解码的源符号
                uint32_t decodedSrcIndex = -1;
                for (uint32_t idx : pivot.neighborIndices) {
                    if (!m_isDecoded[idx]) {
                        decodedSrcIndex = idx;
                        break;
                    }
                }

                if (decodedSrcIndex != (uint32_t)-1) {
                    NS_LOG_INFO("Ripple: Decoding source symbol " << decodedSrcIndex << " using ESID " << pivot.esid);
                    m_sourceSymbols[decodedSrcIndex] = pivot.symbolData;
                    m_isDecoded[decodedSrcIndex] = true;
                    m_decodedCount++;
                    changed_in_iteration = true;

                    // 进行回代替换
                    Substitute(decodedSrcIndex);
                }
            } else {
                ++it;
            }
        }
    } while (changed_in_iteration && !IsDecodingComplete());
    
    NS_LOG_INFO("Ripple: Stopped. Decoded " << m_decodedCount << "/" << m_K << " symbols. Buffered: " << m_symbolBuffer.size());
}

void RaptorDecoder::Substitute(uint32_t decodedSrcSymbolIndex) {
    NS_LOG_FUNCTION(this << decodedSrcSymbolIndex);
    // 遍历所有依赖于这个刚解出符号的、仍在缓冲区中的其他符号
    std::set<uint32_t> affected_esids = m_adjacencies[decodedSrcSymbolIndex];
    for (uint32_t esid : affected_esids) {
        if (m_symbolBuffer.count(esid)) {
            auto& symbol_to_update = m_symbolBuffer[esid];
            // 异或操作
            for (uint16_t i = 0; i < m_symbolSize; ++i) {
                symbol_to_update.symbolData[i] ^= m_sourceSymbols[decodedSrcSymbolIndex][i];
            }
            symbol_to_update.currentDegree--;
             NS_LOG_INFO("Substitute: Symbol ESID=" << esid << " was simplified. New currentDegree: " << symbol_to_update.currentDegree);
        }
    }
    // 清空邻接表，因为这个源符号已经解码
    m_adjacencies[decodedSrcSymbolIndex].clear();
}

bool RaptorDecoder::IsDecodingComplete() const {
    return m_decodedCount == m_K;
}

Ptr<Packet> RaptorDecoder::GetDecodedDataBlock() {
    if (!IsDecodingComplete()) {
        return nullptr;
    }
    uint32_t totalSize = m_K * m_symbolSize;
    uint8_t* buffer = new uint8_t[totalSize];
    for (uint16_t i = 0; i < m_K; ++i) {
        memcpy(buffer + i * m_symbolSize, m_sourceSymbols[i].data(), m_symbolSize);
    }
    Ptr<Packet> packet = Create<Packet>(buffer, totalSize);
    delete[] buffer;
    return packet;
}

} // namespace ns3