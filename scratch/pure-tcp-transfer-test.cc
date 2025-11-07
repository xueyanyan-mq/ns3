#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/applications-module.h"
#include "ns3/ipv4-global-routing-helper.h"
#include "ns3/tcp-data-sender.h"   // 确保路径正确或模块已包含
#include "ns3/tcp-data-receiver.h" // 确保路径正确或模块已包含

// 将你的 tcp-data-sender.h 和 tcp-data-receiver.h 放在
// scratch 目录或者你的自定义模块的 model 目录下，并正确配置wscript以包含它们
// 如果放在自定义模块 (e.g., src/raptor-coding/model/):
// #include "ns3/raptor-coding-module.h" // 如果你创建了这个模块
// 否则，如果直接放在 scratch, 你可能需要将 .h 和 .cc 文件添加到 scratch/wscript
// 或者更简单地，将 .h 和 .cc 文件复制到 scratch 目录，并在脚本中 #include "tcp-data-sender.h" 等。
// 为了简单起见，假设你将这两个应用的 .h 和 .cc 文件与此脚本放在同一个 ns-3 模块中，
// 或者已经正确地将它们构建为一个可用的 ns-3 模块。
// 这里我们假设它们在某个模块中，所以使用 ns3:: 前缀。
// 你需要确保你的 Waf 构建系统知道如何找到和编译这些新类。
// 如果你把它们放在了 src/raptor-coding/applications/ 目录下，
// 并在 src/raptor-coding/wscript 中添加了这些文件，那么应该是可以的。



using namespace ns3;

NS_LOG_COMPONENT_DEFINE("PureTcpTransferTest");

int main(int argc, char *argv[]) {
    // --- 配置参数 ---
    uint32_t totalDataToSend = 1024;  // 默认发送 1MB 数据
    // 你可以通过命令行参数来设置这个值，例如：./waf --run pure-tcp-transfer-test --totalData=1048576
    uint32_t packetSize = 8;       // bytes
    std::string dataRate = "1Mbps";
    std::string delay = "10ms";
    double errorRate = 0.0; // 0.0% 丢包率

    CommandLine cmd;
    cmd.AddValue("totalData", "Total data to send in bytes", totalDataToSend);
    cmd.AddValue("packetSize", "Size of TCP segments payload part from app", packetSize);
    cmd.AddValue("dataRate", "Bottleneck link data rate", dataRate);
    cmd.AddValue("delay", "Bottleneck link delay", delay);
    cmd.AddValue("errorRate", "Packet error rate on the link", errorRate);
    cmd.Parse(argc, argv);

    // --- 日志 ---
    LogComponentEnable("TcpDataSender", LOG_LEVEL_INFO);
    LogComponentEnable("TcpDataReceiver", LOG_LEVEL_INFO);
    LogComponentEnable("PureTcpTransferTest", LOG_LEVEL_INFO);
    // LogComponentEnable("Socket", LOG_LEVEL_INFO); // 查看TCP套接字行为
    // LogComponentEnable("TcpL4Protocol", LOG_LEVEL_INFO); // 查看TCP协议行为


    // --- 创建节点 ---
    NodeContainer nodes;
    nodes.Create(2);
    NodeContainer senderNode = NodeContainer(nodes.Get(0));
    NodeContainer receiverNode = NodeContainer(nodes.Get(1));

    // --- 配置信道和网络设备 ---
    PointToPointHelper pointToPoint;
    pointToPoint.SetDeviceAttribute("DataRate", StringValue(dataRate));
    pointToPoint.SetChannelAttribute("Delay", StringValue(delay));

    NetDeviceContainer devices = pointToPoint.Install(nodes);

    // --- 配置丢包模型 (可选，用于对比实验) ---
    if (errorRate > 0) {
        Ptr<RateErrorModel> em = CreateObject<RateErrorModel>();
        em->SetAttribute("ErrorRate", DoubleValue(errorRate));
        devices.Get(1)->SetAttribute("ReceiveErrorModel", PointerValue(em)); // 在接收端网卡上设置
    }

    // --- 安装协议栈 ---
    InternetStackHelper stack;
    stack.Install(nodes);

    // --- 分配IP地址 ---
    Ipv4AddressHelper address;
    address.SetBase("10.1.1.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces = address.Assign(devices);

    // --- 创建并配置接收端应用 ---
    uint16_t sinkPort = 8080;
    Address sinkAddress(InetSocketAddress(interfaces.GetAddress(1), sinkPort));

    Ptr<TcpDataReceiver> receiverApp = CreateObject<TcpDataReceiver>();
    receiverApp->Setup(sinkPort, totalDataToSend);
    receiverNode.Get(0)->AddApplication(receiverApp);
    receiverApp->SetStartTime(Seconds(0.5)); // 确保接收方先启动监听
    receiverApp->SetStopTime(Seconds(200.0)); // 足够长的停止时间

    // --- 创建并配置发送端应用 ---
    Ptr<TcpDataSender> senderApp = CreateObject<TcpDataSender>();
    senderApp->Setup(sinkAddress, packetSize, totalDataToSend);
    senderNode.Get(0)->AddApplication(senderApp);
    senderApp->SetStartTime(Seconds(1.0)); // 发送方稍后启动
    senderApp->SetStopTime(Seconds(199.0));

    NS_LOG_INFO("Starting simulation. Total Data: " << totalDataToSend << " bytes. Packet Size: " << packetSize);

    // --- 运行仿真 ---
    Simulator::Stop(Seconds(201.0));
    Simulator::Run();

    NS_LOG_INFO("Simulation Finished.");
    Simulator::Destroy();

    return 0;
}