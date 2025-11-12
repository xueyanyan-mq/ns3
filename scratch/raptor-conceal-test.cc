#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/applications-module.h"
#include "ns3/tcp-westwood.h"
#include "ns3/raptor-tcp-sender.h"
#include "ns3/raptor-tcp-receiver.h"
#include "ns3/flow-monitor-module.h"

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("RaptorFinalTest");

int main(int argc, char *argv[])
{
    uint32_t dataSize = 64;//64KB
    double errorRate = 0.01;   // 1%
    double redundancy = 1.5;   // 提高冗余度
    double simulationDuration = 300.0;
    
    const uint16_t raptorK = 4; // 每个块的原始数据符号数
    const uint16_t raptorSymbolSize = 8;// 每个符号的大小（字节）

    CommandLine cmd;
    cmd.AddValue("dataSize", "Total original data size in bytes", dataSize);
    cmd.AddValue("errorRate", "Packet error rate on the final link", errorRate);
    cmd.AddValue("redundancy", "Raptor encoding redundancy factor", redundancy);
    cmd.AddValue("simTime", "Total simulation time in seconds", simulationDuration);
    cmd.Parse(argc, argv);

    uint32_t blockSize = raptorK * raptorSymbolSize;
    uint32_t numBlocks = (dataSize + blockSize - 1) / blockSize;
    const uint32_t totalData = numBlocks * blockSize;

    // 更详细的日志以便调试（符号级别的发送/接收动作）
    LogComponentEnable("RaptorFinalTest", LOG_LEVEL_DEBUG);
    LogComponentEnable("RaptorTcpSenderApp", LOG_LEVEL_DEBUG);
    LogComponentEnable("RaptorTcpReceiverApp", LOG_LEVEL_DEBUG);
    
    Config::SetDefault("ns3::TcpL4Protocol::SocketType", TypeIdValue(TcpWestwood::GetTypeId()));

    NS_LOG_INFO("----------------------------------------------------");
    NS_LOG_INFO("Starting RAPTOR-TCP Test");
    NS_LOG_INFO("  Total Original Data: " << totalData << " bytes (" << dataSize << " requested)");
    NS_LOG_INFO("  Error Rate: " << errorRate * 100 << "%");
    NS_LOG_INFO("  Redundancy: " << redundancy);
    NS_LOG_INFO("----------------------------------------------------");

    NodeContainer allNodes;
    allNodes.Create(6);
    Ptr<Node> n0 = allNodes.Get(0); Ptr<Node> n1 = allNodes.Get(1);
    Ptr<Node> n2 = allNodes.Get(2); Ptr<Node> n3 = allNodes.Get(3);
    Ptr<Node> n4 = allNodes.Get(4); Ptr<Node> n5 = allNodes.Get(5);

    PointToPointHelper p2p;
    p2p.SetDeviceAttribute("DataRate", StringValue("10Mbps"));
    p2p.SetChannelAttribute("Delay", StringValue("2ms"));
    // Enable pcap capture on all point-to-point devices for post-run analysis
    p2p.EnablePcapAll("raptor-test");

    NetDeviceContainer d03 = p2p.Install(n0, n3);
    NetDeviceContainer d32 = p2p.Install(n3, n2);
    NetDeviceContainer d34 = p2p.Install(n3, n4);
    NetDeviceContainer d35 = p2p.Install(n3, n5);
    NetDeviceContainer d25 = p2p.Install(n2, n5);
    NetDeviceContainer d45 = p2p.Install(n4, n5);
    NetDeviceContainer d51 = p2p.Install(n5, n1);

    // 为每个具体的 NetDevice 启用 pcap，确保在运行目录生成 pcap 文件
    // dXX.Get(0) 对应第一个节点端，Get(1) 对应第二个节点端
        p2p.EnablePcap("raptor-d03-n0", d03.Get(0));
        p2p.EnablePcap("raptor-d03-n3", d03.Get(1));
        p2p.EnablePcap("raptor-d32-n3", d32.Get(0));
        p2p.EnablePcap("raptor-d32-n2", d32.Get(1));
        p2p.EnablePcap("raptor-d34-n3", d34.Get(0));
        p2p.EnablePcap("raptor-d34-n4", d34.Get(1));
        p2p.EnablePcap("raptor-d35-n3", d35.Get(0));
        p2p.EnablePcap("raptor-d35-n5", d35.Get(1));
        p2p.EnablePcap("raptor-d25-n2", d25.Get(0));
        p2p.EnablePcap("raptor-d25-n5", d25.Get(1));
        p2p.EnablePcap("raptor-d45-n4", d45.Get(0));
        p2p.EnablePcap("raptor-d45-n5", d45.Get(1));
        p2p.EnablePcap("raptor-d51-n5", d51.Get(0));
        p2p.EnablePcap("raptor-d51-n1", d51.Get(1));

    if (errorRate > 0)
    {
        Ptr<RateErrorModel> em = CreateObject<RateErrorModel>();
        em->SetAttribute("ErrorRate", DoubleValue(errorRate));
        d51.Get(1)->SetAttribute("ReceiveErrorModel", PointerValue(em));
    }

    InternetStackHelper stack;
    stack.Install(allNodes);

    // Install FlowMonitor to collect flow-level statistics
    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();

    Ipv4AddressHelper ipv4;
    ipv4.SetBase("10.1.1.0", "255.255.255.0"); Ipv4InterfaceContainer i03 = ipv4.Assign(d03);
    ipv4.SetBase("10.1.2.0", "255.255.255.0"); Ipv4InterfaceContainer i32 = ipv4.Assign(d32);
    ipv4.SetBase("10.1.3.0", "255.255.255.0"); Ipv4InterfaceContainer i34 = ipv4.Assign(d34);
    ipv4.SetBase("10.1.4.0", "255.255.255.0"); Ipv4InterfaceContainer i35 = ipv4.Assign(d35);
    ipv4.SetBase("10.1.5.0", "255.255.255.0"); Ipv4InterfaceContainer i25 = ipv4.Assign(d25);
    ipv4.SetBase("10.1.6.0", "255.255.255.0"); Ipv4InterfaceContainer i45 = ipv4.Assign(d45);
    ipv4.SetBase("10.1.7.0", "255.255.255.0"); Ipv4InterfaceContainer i51 = ipv4.Assign(d51);
    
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

    uint16_t port = 8080;

    Ptr<RaptorTcpReceiverApp> receiverApp = CreateObject<RaptorTcpReceiverApp>();
    receiverApp->Setup(port, totalData, raptorK, raptorSymbolSize);
    n1->AddApplication(receiverApp);
    receiverApp->SetStartTime(Seconds(1.0)); 
    receiverApp->SetStopTime(Seconds(simulationDuration - 1.0));

    Address receiverAddress(InetSocketAddress(destAddr, port));
    Ptr<RaptorTcpSenderApp> senderApp = CreateObject<RaptorTcpSenderApp>();
    senderApp->Setup(receiverAddress, totalData, raptorK, raptorSymbolSize, redundancy);
    n0->AddApplication(senderApp);
    senderApp->SetStartTime(Seconds(2.0)); 
    senderApp->SetStopTime(Seconds(simulationDuration - 2.0));

    Simulator::Stop(Seconds(simulationDuration));
    Simulator::Run();
    // Dump FlowMonitor results to XML for later inspection
    monitor->SerializeToXmlFile("flowmon-results.xml", true, true);
    Simulator::Destroy();

    NS_LOG_INFO("Simulation Finished.");
    return 0;
}