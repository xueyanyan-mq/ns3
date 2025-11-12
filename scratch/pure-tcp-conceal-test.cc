#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/applications-module.h"
#include "ns3/tcp-westwood.h" // 引入Westwood TCP头文件
#include <sstream>
#include <iomanip>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("PureTcpMultiPathTestWithTime");

// --- 用于统计会话时间的全局变量 ---
uint64_t g_totalBytesReceived = 0;
bool g_sessionCompleted = false;
Time g_firstByteTime;
Time g_lastByteTime;

// 【修正】去掉const，并改为与g_totalBytesReceived匹配的类型
uint64_t totalDataToSend = 65536; // 默认值，后续会根据命令行参数修改

/**
 * @brief 每当接收端PacketSink收到数据包时，此回调函数就会被调用
 */
void PacketReceivedCallback(Ptr<const Packet> packet, const Address &address)
{
    if (g_sessionCompleted)
    {
        return;
    }
    if (g_totalBytesReceived == 0)
    {
        g_firstByteTime = Simulator::Now();
    }
    
    g_totalBytesReceived += packet->GetSize();

    if (g_totalBytesReceived >= totalDataToSend)
    {
        g_lastByteTime = Simulator::Now();
        Time sessionDuration = g_lastByteTime - g_firstByteTime;
        
        double durationMs = sessionDuration.GetMilliSeconds();
        std::stringstream ss;
        ss << std::fixed << std::setprecision(2) << durationMs;
        
        NS_LOG_UNCOND("----------------------------------------------------");
        NS_LOG_UNCOND("TCP Session Completed!");
        NS_LOG_UNCOND("  Total data received: " << g_totalBytesReceived << " bytes.");
        NS_LOG_UNCOND("  Session Completion Time: " << ss.str() << " ms");
        NS_LOG_UNCOND("----------------------------------------------------");
        
        g_sessionCompleted = true;
    }
}


int main(int argc, char *argv[])
{
    // 配置默认的TCP拥塞控制算法为 Westwood，它在有损网络下表现更好
    Config::SetDefault("ns3::TcpL4Protocol::SocketType", TypeIdValue(TcpWestwood::GetTypeId()));

    // 将总数据量和丢包率设为可配置参数
    uint32_t dataSize = 21000;// bytes
    double errorRate = 0.0002; // 0.1% 丢包率
    double simulationDuration = 6000.0;
    
    CommandLine cmd;
    cmd.AddValue("dataSize", "Total bytes to send", dataSize);
    cmd.AddValue("errorRate", "Link error rate", errorRate);
    cmd.AddValue("simTime", "Total simulation time in seconds", simulationDuration);
    cmd.Parse(argc, argv);
    
    // 【修正】使用安全的直接赋值，而不是const_cast
    totalDataToSend = dataSize;

    LogComponentEnable("PureTcpMultiPathTestWithTime", LOG_LEVEL_INFO);

    // --- 网络拓扑、IP地址和静态路由部分 ---
    NS_LOG_INFO("Creating Network Topology...");
    NodeContainer allNodes;
    allNodes.Create(6);
    Ptr<Node> n0 = allNodes.Get(0); Ptr<Node> n1 = allNodes.Get(1);
    Ptr<Node> n2 = allNodes.Get(2); Ptr<Node> n3 = allNodes.Get(3);
    Ptr<Node> n4 = allNodes.Get(4); Ptr<Node> n5 = allNodes.Get(5);

    PointToPointHelper p2p;
    p2p.SetDeviceAttribute("DataRate", StringValue("10Mbps"));
    p2p.SetChannelAttribute("Delay", StringValue("2ms"));

    NetDeviceContainer d03 = p2p.Install(n0, n3); NetDeviceContainer d32 = p2p.Install(n3, n2);
    NetDeviceContainer d34 = p2p.Install(n3, n4); NetDeviceContainer d35 = p2p.Install(n3, n5);
    NetDeviceContainer d25 = p2p.Install(n2, n5); NetDeviceContainer d45 = p2p.Install(n4, n5);
    NetDeviceContainer d51 = p2p.Install(n5, n1);

    if (errorRate > 0)
    {
        Ptr<RateErrorModel> em = CreateObject<RateErrorModel>();
        em->SetAttribute("ErrorRate", DoubleValue(errorRate));
        d51.Get(1)->SetAttribute("ReceiveErrorModel", PointerValue(em));
        NS_LOG_INFO("Packet Error Rate configured on link to n1: " << errorRate * 100 << "%");
    }

    NS_LOG_INFO("Installing Internet Stack and Assigning IP Addresses...");
    InternetStackHelper stack;
    stack.Install(allNodes);

    Ipv4AddressHelper ipv4;
    ipv4.SetBase("10.1.1.0", "255.255.255.0"); Ipv4InterfaceContainer i03 = ipv4.Assign(d03);
    ipv4.SetBase("10.1.2.0", "255.255.255.0"); Ipv4InterfaceContainer i32 = ipv4.Assign(d32);
    ipv4.SetBase("10.1.3.0", "255.255.255.0"); Ipv4InterfaceContainer i34 = ipv4.Assign(d34);
    ipv4.SetBase("10.1.4.0", "255.255.255.0"); Ipv4InterfaceContainer i35 = ipv4.Assign(d35);
    ipv4.SetBase("10.1.5.0", "255.255.255.0"); Ipv4InterfaceContainer i25 = ipv4.Assign(d25);
    ipv4.SetBase("10.1.6.0", "255.255.255.0"); Ipv4InterfaceContainer i45 = ipv4.Assign(d45);
    ipv4.SetBase("10.1.7.0", "255.255.255.0"); Ipv4InterfaceContainer i51 = ipv4.Assign(d51);
    
    NS_LOG_INFO("Configuring Full Bi-Directional Static Routing...");
    Ipv4StaticRoutingHelper staticRoutingHelper;
    Ptr<Ipv4StaticRouting> sr_n0 = staticRoutingHelper.GetStaticRouting(n0->GetObject<Ipv4>());
    Ptr<Ipv4StaticRouting> sr_n1 = staticRoutingHelper.GetStaticRouting(n1->GetObject<Ipv4>());
    Ptr<Ipv4StaticRouting> sr_n2 = staticRoutingHelper.GetStaticRouting(n2->GetObject<Ipv4>());
    Ptr<Ipv4StaticRouting> sr_n3 = staticRoutingHelper.GetStaticRouting(n3->GetObject<Ipv4>());
    Ptr<Ipv4StaticRouting> sr_n4 = staticRoutingHelper.GetStaticRouting(n4->GetObject<Ipv4>());
    Ptr<Ipv4StaticRouting> sr_n5 = staticRoutingHelper.GetStaticRouting(n5->GetObject<Ipv4>());
    Ipv4Address destAddr = i51.GetAddress(1); 
    Ipv4Address senderNetwork("10.1.1.0"); Ipv4Mask senderMask("255.255.255.0");
    sr_n0->AddHostRouteTo(destAddr, i03.GetAddress(1), 1);
    sr_n3->AddHostRouteTo(destAddr, i32.GetAddress(1), 2);
    sr_n3->AddHostRouteTo(destAddr, i34.GetAddress(1), 3);
    sr_n3->AddHostRouteTo(destAddr, i35.GetAddress(1), 4);
    sr_n2->AddHostRouteTo(destAddr, i25.GetAddress(1), 2);
    sr_n4->AddHostRouteTo(destAddr, i45.GetAddress(1), 2);
    sr_n5->AddHostRouteTo(destAddr, i51.GetAddress(1), 4);
    sr_n1->AddNetworkRouteTo(senderNetwork, senderMask, i51.GetAddress(0), 1);
    sr_n5->AddNetworkRouteTo(senderNetwork, senderMask, i35.GetAddress(0), 1);
    sr_n4->AddNetworkRouteTo(senderNetwork, senderMask, i34.GetAddress(0), 1);
    sr_n2->AddNetworkRouteTo(senderNetwork, senderMask, i32.GetAddress(0), 1);
    
    NS_LOG_INFO("Installing Standard TCP Applications...");
    uint16_t port = 8080;
    
    PacketSinkHelper sinkHelper("ns3::TcpSocketFactory", InetSocketAddress(Ipv4Address::GetAny(), port));
    ApplicationContainer sinkApp = sinkHelper.Install(n1);
    sinkApp.Start(Seconds(1.0));
    sinkApp.Stop(Seconds(simulationDuration - 0.5));

    // 【修正】使用 ConnectWithoutContext，因为我们的回调函数不需要context参数
    std::string sinkTracePath = "/NodeList/1/ApplicationList/0/$ns3::PacketSink/Rx";
    Config::ConnectWithoutContext(sinkTracePath, MakeCallback(&PacketReceivedCallback));

    BulkSendHelper senderHelper("ns3::TcpSocketFactory", InetSocketAddress(destAddr, port));
    senderHelper.SetAttribute("MaxBytes", UintegerValue(totalDataToSend));
    senderHelper.SetAttribute("SendSize", UintegerValue(1024));
    ApplicationContainer senderApp = senderHelper.Install(n0);
    senderApp.Start(Seconds(2.0));
    senderApp.Stop(Seconds(simulationDuration - 1.0));

    NS_LOG_INFO("Starting Simulation...");
    NS_LOG_INFO("Sender (n0) will send " << totalDataToSend << " bytes to Receiver (n1) using standard TCP.");

    Simulator::Stop(Seconds(simulationDuration));
    Simulator::Run();
    Simulator::Destroy();

    NS_LOG_INFO("Simulation Finished.");

    return 0;
}