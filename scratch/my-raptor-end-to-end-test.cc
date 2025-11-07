#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/raptor-encoder.h" // 你的头文件
#include "ns3/raptor-decoder.h" // 你的头文件
#include "ns3/raptor-header.h"
#include <vector>
#include <iostream> // 用于结果比较和打印
#include <cstring>  // for memcmp

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("MyRaptorEndToEndTest");

// 辅助函数：比较两个 Packet 的内容
bool ComparePackets(Ptr<Packet> p1, Ptr<Packet> p2) {
    if (!p1 && !p2) return true; // 两个都空也算相等
    if (!p1 || !p2) return false; // 一个空一个不空
    if (p1->GetSize() != p2->GetSize()) return false;

    uint8_t* buf1 = new uint8_t[p1->GetSize()];
    uint8_t* buf2 = new uint8_t[p2->GetSize()];
    p1->CopyData(buf1, p1->GetSize());
    p2->CopyData(buf2, p2->GetSize());

    bool result = (memcmp(buf1, buf2, p1->GetSize()) == 0);

    delete[] buf1;
    delete[] buf2;
    return result;
}

int main(int argc, char *argv[]) {
    LogComponentEnable("MyRaptorEndToEndTest", LOG_LEVEL_INFO);
    LogComponentEnable("RaptorEncoder", LOG_LEVEL_INFO); // 或 DEBUG 看更多细节
    LogComponentEnable("RaptorDecoder", LOG_LEVEL_INFO); // 或 DEBUG 看更多细节

    NS_LOG_INFO("Starting Raptor End-to-End Test");

    uint16_t k_symbols = 4;// 这是一个示例K值，你可以根据需要修改
    uint16_t symbol_payload_size = 8;// 每个符号的负载大小 (字节)
    uint32_t source_block_id = 32;// 这是一个示例块ID，你可以根据需要修改

    // 1. 创建编码器和解码器
    Ptr<RaptorEncoder> encoder = CreateObject<RaptorEncoder>();
    Ptr<RaptorDecoder> decoder = CreateObject<RaptorDecoder>();

    // 2. 配置
    encoder->Configure(k_symbols, symbol_payload_size);
    // 解码器通常在收到第一个包时根据头部信息配置K，或者也可以预先配置
    // 为了简单，我们可以先配置一个匹配的K和symbolSize
    decoder->Configure(k_symbols, symbol_payload_size); 

    // 3. 准备原始数据
    uint32_t total_data_size = k_symbols * symbol_payload_size;
    uint8_t *source_buffer = new uint8_t[total_data_size];
    for (uint32_t i = 0; i < total_data_size; ++i) {
        source_buffer[i] = static_cast<uint8_t>(i % 250 + i/10); // 稍微复杂点的数据
    }
    Ptr<Packet> originalDataPacket = Create<Packet>(source_buffer, total_data_size);
    delete[] source_buffer;

    encoder->SetSourceData(originalDataPacket);
    encoder->SetCurrentSourceBlockId(source_block_id);

    // 4. 编码并传递给解码器
    std::vector<Ptr<Packet>> encodedSymbols;
    int num_symbols_to_generate = k_symbols + 3; // 生成 K + 3个冗余符号
    NS_LOG_INFO("Generating " << num_symbols_to_generate << " encoding symbols...");
    for (int i = 0; i < num_symbols_to_generate; ++i) {
        Ptr<Packet> es = encoder->GetEncodingSymbol(i);
        if (es) {
            encodedSymbols.push_back(es);
        }
    }
    NS_LOG_INFO("Generated " << encodedSymbols.size() << " symbols.");

    // 模拟传输：将符号传递给解码器
    // 可以打乱顺序、或者只传递部分符号来测试
    // std::random_shuffle(encodedSymbols.begin(), encodedSymbols.end()); // 如果想测试乱序

    //int symbols_sent_to_decoder = 0;
    size_t symbols_sent_to_decoder = 0; // 新的声明

    //for (int i = 0; i < k_symbols; ++i) { // 先只发送K个符号，理论上应该能解 (如果它们线性无关)
    for (size_t i = 0; i < (size_t)k_symbols; ++i) { // 新的循环，同时确保 k_symbols 的类型兼容或进行转换
        if (i < encodedSymbols.size()) {
            //NS_LOG_INFO("Decoder adding symbol with ESID: " << encodedSymbols[i]->PeekHeader(RaptorHeader()).GetEncodingSymbolId());
            // 修改后的第 86 行（以及第 101 行做类似修改）
            RaptorHeader tempHeader; // 1. 创建一个 RaptorHeader 局部变量
            uint32_t bytesPeeked = encodedSymbols[i]->PeekHeader(tempHeader); // 2. 将它传递给 PeekHeader
            if (bytesPeeked > 0) { // 3. 检查是否成功探查到头部
            NS_LOG_INFO("Decoder adding symbol with ESID: " << tempHeader.GetEncodingSymbolId()); // 4. 从这个局部变量获取信息
        } else {
            NS_LOG_WARN("无法从 Packet (UID: " << encodedSymbols[i]->GetUid() << ") 中探查到 RaptorHeader");
        }
            
            decoder->AddEncodingSymbol(encodedSymbols[i]->Copy()); // 传递副本
            symbols_sent_to_decoder++;
            if (decoder->IsDecodingComplete()) {
                NS_LOG_INFO("Decoder can decode after " << symbols_sent_to_decoder << " symbols!");
                break;
            }
        }
    }
    
    // 如果只用K个还不能解，尝试多给一些 (处理线性相关的情况)
    if (!decoder->IsDecodingComplete() && (size_t)symbols_sent_to_decoder < encodedSymbols.size()) { 
        NS_LOG_INFO("K symbols not enough, trying to add more up to " << encodedSymbols.size() << " symbols.");

        for (size_t i = symbols_sent_to_decoder; i < encodedSymbols.size(); ++i) { 
            //NS_LOG_INFO("Decoder adding symbol with ESID: " << encodedSymbols[i]->PeekHeader(RaptorHeader()).GetEncodingSymbolId());
            RaptorHeader tempHeader; // 1. 创建一个 RaptorHeader 局部变量
            uint32_t bytesPeeked = encodedSymbols[i]->PeekHeader(tempHeader); // 2. 将它传递给 PeekHeader
            if (bytesPeeked > 0) { // 3. 检查是否成功探查到头部
                NS_LOG_INFO("Decoder adding symbol with ESID: " << tempHeader.GetEncodingSymbolId()); // 4. 从这个局部变量获取信息
            } else {
                NS_LOG_WARN("在第 110 行附近：无法从 Packet (UID: " << encodedSymbols[i]->GetUid() << ") 中探查到 RaptorHeader");
            }
            decoder->AddEncodingSymbol(encodedSymbols[i]->Copy());
            symbols_sent_to_decoder++;
            if (decoder->IsDecodingComplete()) {
                NS_LOG_INFO("Decoder can decode after " << symbols_sent_to_decoder << " symbols!");
                break;
            }
        }
    }


    // 5. 检查解码结果
    if (decoder->IsDecodingComplete()) {
        Ptr<Packet> decodedPacket = decoder->GetDecodedDataBlock();
        if (decodedPacket) {
            if (ComparePackets(originalDataPacket, decodedPacket)) {
                NS_LOG_INFO("SUCCESS: Decoded data matches original data!");
            } else {
                NS_LOG_ERROR("FAILURE: Decoded data DOES NOT match original data!");
                // 你可以在这里打印两个包的内容进行详细对比
            }
        } else {
            NS_LOG_ERROR("FAILURE: Decoder reported IsDecodingComplete() but GetDecodedDataBlock() returned null.");
        }
    } else {
        NS_LOG_ERROR("FAILURE: Decoder could not decode with " << symbols_sent_to_decoder << " symbols.");
    }

    NS_LOG_INFO("Raptor End-to-End Test Finished.");
    return 0;
}