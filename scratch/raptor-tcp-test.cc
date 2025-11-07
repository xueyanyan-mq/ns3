#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/applications-module.h"
#include "ns3/ipv4-global-routing-helper.h"

// 确保这些头文件能被正确找到！
// 假设你的模块名为 raptor-coding，并且头文件已按规范导出
#include "ns3/raptor-tcp-sender.h"
#include "ns3/raptor-tcp-receiver.h"

#include <cmath> // For std::ceil

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("RaptorTcpTest"); // 日志组件名称

int main(int argc, char *argv[]) {
    // --- 固定参数 ---
    const uint16_t raptorK = 4;            // 每个Raptor块固定包含4个源符号
    const uint16_t raptorSymbolSize = 8;   // 每个符号固定8字节
    
    // --- 可配置参数的默认值 ---
    uint32_t numBlocks = 1;          // 默认测试1个数据块
    double redundancy = 1.5;         // 默认冗余因子 (对于K=4, 发送 4 * 4= 16 个编码符号)
    std::string dataRate = "1Mbps";// 默认瓶颈链路数据率1Mbps
    std::string delay = "10ms";// 默认瓶颈链路延迟10毫秒
    double errorRate = 0.0;          // 默认丢包率0.0%

    CommandLine cmd; // 创建命令行解析器
    cmd.AddValue("numBlocks", "Number of data blocks to transfer", numBlocks);
    cmd.AddValue("redundancy", "Redundancy factor for Raptor encoding (e.g., 1.5 for K+2 when K=4)", redundancy);
    cmd.AddValue("dataRate", "Bottleneck link data rate", dataRate);
    cmd.AddValue("delay", "Bottleneck link delay", delay);
    cmd.AddValue("errorRate", "Packet error rate on the link", errorRate);
    cmd.Parse(argc, argv);

    // --- 根据参数计算总数据量 ---
    uint32_t singleBlockOriginalDataSize = static_cast<uint32_t>(raptorK) * raptorSymbolSize;
    uint32_t totalData = numBlocks * singleBlockOriginalDataSize;

    // --- 日志 ---
    LogComponentEnable("RaptorTcpTest", LOG_LEVEL_INFO);
    LogComponentEnable("RaptorTcpSenderApp", LOG_LEVEL_INFO); 
    LogComponentEnable("RaptorTcpReceiverAppInitial", LOG_LEVEL_INFO); // 确保这个与 .cc 文件中的定义匹配
    LogComponentEnable("RaptorEncoder", LOG_LEVEL_INFO);
    LogComponentEnable("RaptorDecoder", LOG_LEVEL_INFO); 


    // --- 网络拓扑 ---
    NodeContainer nodes;
    nodes.Create(2);
    NodeContainer senderNode = NodeContainer(nodes.Get(0));
    NodeContainer receiverNode = NodeContainer(nodes.Get(1));

    PointToPointHelper pointToPoint;
    pointToPoint.SetDeviceAttribute("DataRate", StringValue(dataRate));
    pointToPoint.SetChannelAttribute("Delay", StringValue(delay));
    NetDeviceContainer devices = pointToPoint.Install(nodes);

    if (errorRate > 0) {
        Ptr<RateErrorModel> em = CreateObject<RateErrorModel>();
        em->SetAttribute("ErrorRate", DoubleValue(errorRate));
        devices.Get(1)->SetAttribute("ReceiveErrorModel", PointerValue(em));
    }

    InternetStackHelper stack;
    stack.Install(nodes);

    Ipv4AddressHelper address;
    address.SetBase("10.1.1.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces = address.Assign(devices);

    // --- 创建并配置接收端应用 ---
    uint16_t sinkPort = 9090; 
    Address receiverSinkAddress(InetSocketAddress(interfaces.GetAddress(1), sinkPort)); // Renamed variable

    Ptr<RaptorTcpReceiverApp> receiverApp = CreateObject<RaptorTcpReceiverApp>();
    receiverApp->Setup(sinkPort, totalData, raptorK,raptorSymbolSize); 
    receiverNode.Get(0)->AddApplication(receiverApp);
    receiverApp->SetStartTime(Seconds(0.5)); 
    
    // 仿真停止时间估计
    double estimatedStopTime = 5.0 + (static_cast<double>(totalData) * 8.0 / DataRate(dataRate).GetBitRate()) * (1.0 + redundancy) * 2.5; 
    estimatedStopTime += static_cast<double>(numBlocks) * Time(delay).GetSeconds() * 6.0; 
    if (errorRate > 0) estimatedStopTime *= 2.0; 
    if (estimatedStopTime < 30.0) estimatedStopTime = 30.0; 
    if (numBlocks > 50 && estimatedStopTime < 200) estimatedStopTime = 200.0; 
    if (estimatedStopTime > 3600.0) estimatedStopTime = 3600.0; 

    receiverApp->SetStopTime(Seconds(estimatedStopTime - 1.0 < 0.6 ? 0.6 : estimatedStopTime - 1.0)); // Ensure stop time is > start time


    // --- 创建并配置发送端应用 ---
    Ptr<RaptorTcpSenderApp> senderApp = CreateObject<RaptorTcpSenderApp>();
    senderApp->Setup(receiverSinkAddress, totalData, raptorK, raptorSymbolSize, redundancy); 
    senderNode.Get(0)->AddApplication(senderApp);
    senderApp->SetStartTime(Seconds(1.0)); 
    senderApp->SetStopTime(Seconds(estimatedStopTime - 2.0 < 1.1 ? 1.1 : estimatedStopTime - 2.0)); // Ensure stop time is > start time and after receiver's start

    NS_LOG_INFO("Starting Raptor+TCP simulation with " << numBlocks << " block(s).");
    NS_LOG_INFO("  Total Original Data: " << totalData << "B");
    NS_LOG_INFO("  Raptor K (fixed): " << raptorK);
    NS_LOG_INFO("  Raptor SymbolSize (fixed): " << raptorSymbolSize << "B");
    NS_LOG_INFO("  Single Block Original Data Size: " << singleBlockOriginalDataSize << "B");
    NS_LOG_INFO("  Redundancy Factor: " << redundancy);
    uint32_t symbolsPerBlock = static_cast<uint32_t>(std::ceil(static_cast<double>(raptorK) * redundancy));
    if (symbolsPerBlock < raptorK && raptorK > 0) symbolsPerBlock = raptorK; 
    else if (raptorK == 0 && symbolsPerBlock > 0) symbolsPerBlock = 0; 
    NS_LOG_INFO("  Encoder will generate " << symbolsPerBlock << " symbols per block.");
    NS_LOG_INFO("  Receiver expects " << totalData << "B total.");
    NS_LOG_INFO("  Calculated simulation stop time: " << estimatedStopTime << "s");


    // --- 运行仿真 ---
    Simulator::Stop(Seconds(estimatedStopTime)); 
    Simulator::Run();

    NS_LOG_INFO("Simulation Finished.");
    // 示例：获取最终恢复的数据量 (你需要为 RaptorTcpReceiverApp 添加 GetTotalRecoveredData 方法)
    // Ptr<RaptorTcpReceiverApp> finalReceiver = DynamicCast<RaptorTcpReceiverApp>(nodes.Get(1)->GetApplication(0));
    // if(finalReceiver)
    // {
    //    NS_LOG_INFO("Final total data recovered by receiver: " << finalReceiver->GetTotalRecoveredData() << " bytes.");
    // }

    Simulator::Destroy();
    return 0;
}