#include "ns3/core-module.h"
#include "ns3/network-module.h" // For Ptr<Packet>
// #include "ns3/applications-module.h" // 如果你的类最终属于这里
// 确保包含你的 raptor-coding 模块的头文件，路径可能需要调整
// 通常，如果模块正确配置，可以直接 #include "ns3/raptor-coding-module.h"
// 或者直接包含具体类的头文件:
#include "ns3/raptor-encoder.h" // 假设在 ns-3 include 路径下能找到
                                 // 如果 ns3 configure 后，它应该在 ns3/raptor-encoder.h
                                 // (实际物理路径是 src/raptor-coding/model/raptor-encoder.h)
#include "ns3/raptor-header.h"  // 同上

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("MyRaptorEncoderTest");

int main(int argc, char *argv[]) {
    // 启用日志
    LogComponentEnable("MyRaptorEncoderTest", LOG_LEVEL_INFO);
    LogComponentEnable("RaptorEncoder", LOG_LEVEL_DEBUG); // 看详细输出
    LogComponentEnable("RaptorHeader", LOG_LEVEL_INFO);

    NS_LOG_INFO("Starting Raptor Encoder Test");

    // 1. 创建 RaptorEncoder 实例
    Ptr<RaptorEncoder> encoder = CreateObject<RaptorEncoder>();

    // 2. 配置编码器
    uint16_t k_symbols = 10;
    uint16_t symbol_payload_size = 8; // 假设每个符号8字节，方便观察
    encoder->Configure(k_symbols, symbol_payload_size);

    // 3. 准备源数据
    uint32_t total_data_size = k_symbols * symbol_payload_size;
    uint8_t *source_buffer = new uint8_t[total_data_size];
    for (uint32_t i = 0; i < total_data_size; ++i) {
        source_buffer[i] = static_cast<uint8_t>(i % 256); // 填充一些示例数据
    }
    Ptr<Packet> sourceDataPacket = Create<Packet>(source_buffer, total_data_size);
    delete[] source_buffer; // Packet会复制数据，所以可以释放buffer

    NS_LOG_INFO("Original Data Packet Size: " << sourceDataPacket->GetSize());
    // 打印原始数据 (前几个字节)
    uint8_t temp_buf[16];
    sourceDataPacket->CopyData(temp_buf, std::min((uint32_t)16, sourceDataPacket->GetSize()));
    std::cout << "Original Data (first 16 bytes): ";
    uint32_t loop_bound = std::min((uint32_t)16, sourceDataPacket->GetSize());
    for(uint32_t i=0; i < loop_bound; ++i) {
        printf("%02x ", temp_buf[i]);
    }
    std::cout << std::endl;


    // 4. 设置源数据到编码器
    encoder->SetSourceData(sourceDataPacket);

    // 5. 设置当前处理的数据块ID
    uint32_t currentBlockId = 1; // 示例块ID
    encoder->SetCurrentSourceBlockId(currentBlockId);

    // 6. 获取一些编码符号并检查
    NS_LOG_INFO("Generating Encoding Symbols...");
    int num_symbols_to_generate = 15; // 尝试生成比K多一些的符号
    for (int i = 0; i < num_symbols_to_generate; ++i) {
        uint32_t encoding_symbol_id = i; // 符号ID从0开始
        NS_LOG_INFO("Requesting EncodingSymbolID: " << encoding_symbol_id);
        Ptr<Packet> encodedPacket = encoder->GetEncodingSymbol(encoding_symbol_id);

        if (encodedPacket) {
            NS_LOG_INFO(" -> Got Encoded Packet, Size: " << encodedPacket->GetSize());

            // 提取并打印 RaptorHeader
            RaptorHeader receivedHeader;
            encodedPacket->PeekHeader(receivedHeader); // Peek不会移除头部
            std::cout << "   Header: ";
            receivedHeader.Print(std::cout);
            std::cout << std::endl;

            // 简单验证头部字段
            NS_ASSERT_MSG(receivedHeader.GetSourceBlockId() == currentBlockId, "Block ID mismatch!");
            NS_ASSERT_MSG(receivedHeader.GetEncodingSymbolId() == encoding_symbol_id, "Symbol ID mismatch!");
            NS_ASSERT_MSG(receivedHeader.GetSourceSymbolsK() == k_symbols, "K value mismatch!");
            NS_ASSERT_MSG(encodedPacket->GetSize() == symbol_payload_size + receivedHeader.GetSerializedSize(), "Packet size mismatch!");

            // 打印编码符号的内容 (前几个字节)
            uint8_t symbol_data_buf[symbol_payload_size];
            Ptr<Packet> payloadOnly = encodedPacket->Copy(); // 复制一份来操作
            payloadOnly->RemoveHeader(receivedHeader); // 移除头部以获取纯载荷
            payloadOnly->CopyData(symbol_data_buf, symbol_payload_size);

            std::cout << "   Symbol Data (first " << symbol_payload_size << " bytes): ";
            for(uint16_t j=0; j < symbol_payload_size; ++j) {
                printf("%02x ", symbol_data_buf[j]);
            }
            std::cout << std::endl;

        } else {
            NS_LOG_WARN(" -> Failed to get EncodingSymbolID: " << encoding_symbol_id);
        }
    }

    NS_LOG_INFO("Raptor Encoder Test Finished.");
    return 0;
}