/*
 * SOURCE: https://github.com/Aldalbahias/VLC/blob/master/VPPMtest.cc
 * License: GPL-2.0 (as published in that repository)
 * Saved for reference on 2026-09-24. This is the repo author's original
 * example demonstrating VPPM-modulated VLC downlink + WiFi uplink,
 * sweeping receiver distance from 50m down to 0 and logging BER/SNR/goodput.
 */

/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/*
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation;
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA 02111-1307 USA
 */

#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/applications-module.h"
#include "ns3/vlcnew-module.h"
#include "ns3/vlcnew.h"
#include "ns3/pointer.h"
#include "ns3/ptr.h"
#include "ns3/object.h"
#include <vector>
#include <fstream>
#include <iostream>
#include <ostream>
#include <string>
#include <cassert>
#include <sstream>
#include "ns3/vlcChannelHelper.h"
#include "ns3/vlcDeviceHelper.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/ipv4-static-routing-helper.h"
#include "ns3/ipv4-list-routing-helper.h"
#include "ns3/netanim-module.h"
#include <cmath>
#include "ns3/applications-module.h"
#include "ns3/packet-sink.h"
#include "ns3/gnuplot.h"
#include "ns3/mobility-module.h"
#include "ns3/wifi-module.h"
#include "ns3/drop-tail-queue.h"

using namespace ns3;
using namespace std;
using namespace vlc;

std::vector<double>& GenerateSignal(int size,double dutyRatio);
void StartFlow(Ptr<Socket>, Ipv4Address, uint16_t); //send data
void WriteUntilBufferFull(Ptr<Socket>, uint32_t);
void SendStuff(Ptr<Socket> sock, Ipv4Address dstaddr, uint16_t port);
void BindSock(Ptr<Socket> sock, Ptr<NetDevice> netdev);

std::vector<double> Received(1, 0);
std::vector<double> theTime(1, 0);

static void RxEnd(Ptr<const Packet> p) { // used for tracing and calculating throughput
    Received.push_back(Received.back() + p->GetSize());
    theTime.push_back(Simulator::Now().GetSeconds());
}

static void TxEnd(Ptr<const Packet> p) { // also used as a trace and for calculating throughput
    Received.push_back(Received.back() + p->GetSize());
    theTime.push_back(Simulator::Now().GetSeconds());
}

static const uint32_t totalTxBytes = 100000; // send 100000 bytes in data packets (not including overhead)
static uint32_t currentTxBytes = 0;
static const uint32_t writeSize = 1040; // packet size, default TCP is 536 w/out headers
uint8_t data[writeSize];

NS_LOG_COMPONENT_DEFINE ("MyFirst");

int main (int argc, char *argv[])
{
    // #################### VPPM TESTING ####################
    double PhotoDetectorArea = (1.0e-4);
    double Band_factor_Noise_Signal = (10.0);

    Ptr<PacketSink> sink1;
    std::vector<double> Received(1, 0);
    std::vector<double> theTime(1, 0);

    std::ofstream myfile;   myfile.open("VPPMBER.dat");
    std::ofstream myfile2;  myfile2.open("VPPMSNR.dat");
    std::ofstream myfile3;  myfile3.open("VPPMGOODPUT.dat");
    std::ofstream myfile4;  myfile4.open("GvS_VPPM.dat");
    std::ofstream myfile5;  myfile5.open("BvS_VPPM.dat");

    for(double dist = 50; dist > 0; dist -= .5){

        Ptr<Node> wifiAp   = CreateObject<Node>();
        Ptr<Node> relayAp  = CreateObject<Node>();
        Ptr<Node> relayMt  = CreateObject<Node>();
        Ptr<Node> wifiMt   = CreateObject<Node>();

        NodeContainer c = NodeContainer(wifiAp, relayAp, relayMt, wifiMt);

        InternetStackHelper internet;
        internet.Install(c);

        PointToPointHelper p2p;
        p2p.SetDeviceAttribute("DataRate", StringValue("200Mbps"));
        p2p.SetChannelAttribute("Delay", StringValue("2ms"));
        NetDeviceContainer ndAp_Relay = p2p.Install(wifiAp, relayAp);

        // #################### VLC NETWORK CONFIG ####################
        vlc_DeviceHelper devHelperVPPM;
        devHelperVPPM.CreateTransmitter("THE_TRANSMITTER");
        devHelperVPPM.SetTXSignal("THE_TRANSMITTER",1000,0.5,0.2e-3,4.5e-3,0.5e-3);
        devHelperVPPM.SetTrasmitterParameter("THE_TRANSMITTER","Bias",0.5e-3);
        devHelperVPPM.SetTrasmitterBoost("THE_TRANSMITTER");
        devHelperVPPM.SetTrasmitterParameter("THE_TRANSMITTER","SemiAngle",70);
        devHelperVPPM.SetTrasmitterParameter("THE_TRANSMITTER","Azimuth",0);
        devHelperVPPM.SetTrasmitterParameter("THE_TRANSMITTER","Elevation",180.0);
        devHelperVPPM.SetTrasmitterPosition("THE_TRANSMITTER",0.0,0.0,52.0);
        devHelperVPPM.SetTrasmitterParameter("THE_TRANSMITTER","Gain",70);
        devHelperVPPM.SetTrasmitterParameter("THE_TRANSMITTER","DataRateInMBPS",5);

        devHelperVPPM.CreateReceiver("THE_RECEIVER");
        devHelperVPPM.SetReceiverParameter("THE_RECEIVER","FilterGain",1);
        devHelperVPPM.SetReceiverParameter("THE_RECEIVER","RefractiveIndex",1.5);
        devHelperVPPM.SetReceiverParameter("THE_RECEIVER","FOVAngle",70);
        devHelperVPPM.SetReceiverParameter("THE_RECEIVER","ConcentrationGain",0);
        devHelperVPPM.SetReceiverParameter("THE_RECEIVER","PhotoDetectorArea",1.0e-4);
        devHelperVPPM.SetReceiverParameter("THE_RECEIVER","RXGain",0);
        devHelperVPPM.SetReceiverPosition("THE_RECEIVER",0.0,0.0,dist);
        devHelperVPPM.SetReceiverParameter("THE_RECEIVER","DutyCycle",0.85);
        devHelperVPPM.SetReceiverParameter("THE_RECEIVER","PhotoDetectorArea", PhotoDetectorArea);
        devHelperVPPM.SetReceiverParameter("THE_RECEIVER","Beta", 1);
        devHelperVPPM.SetReceiverParameter("THE_RECEIVER","SetModulationScheme", 2);

        vlcChannelHelper chHelperVPPM;
        chHelperVPPM.CreateChannel("THE_CHANNEL");
        chHelperVPPM.SetPropagationLoss("THE_CHANNEL","VLCPropagationLoss");
        chHelperVPPM.SetPropagationDelay("THE_CHANNEL",2);
        chHelperVPPM.AttachTransmitter("THE_CHANNEL","THE_TRANSMITTER",&devHelperVPPM);
        chHelperVPPM.AttachReceiver("THE_CHANNEL","THE_RECEIVER",&devHelperVPPM);
        chHelperVPPM.SetChannelParameter("THE_CHANNEL","TEMP",295);
        chHelperVPPM.SetChannelParameter("THE_CHANNEL","BAND_FACTOR_NOISE_SIGNAL",Band_factor_Noise_Signal);
        chHelperVPPM.SetChannelWavelength("THE_CHANNEL",380,780);
        chHelperVPPM.SetChannelParameter("THE_CHANNEL","ElectricNoiseBandWidth",5 * 1e6);

        NetDeviceContainer ndRelayAp_RelayMt2 = chHelperVPPM.Install("THE_CHANNEL",relayAp,relayMt);

        // ---------------- WiFi uplink ----------------
        std::string phyMode("DsssRate11Mbps");
        double rss = -80; // dBm

        NodeContainer cont = NodeContainer(relayMt, relayAp);

        WifiHelper wifi;
        wifi.SetStandard(WIFI_PHY_STANDARD_80211b);
        YansWifiPhyHelper wifiPhy = YansWifiPhyHelper::Default();
        wifiPhy.Set("RxGain", DoubleValue(0));
        wifiPhy.SetPcapDataLinkType(YansWifiPhyHelper::DLT_IEEE802_11_RADIO);

        YansWifiChannelHelper wifiChannel;
        wifiChannel.SetPropagationDelay("ns3::ConstantSpeedPropagationDelayModel");
        wifiChannel.AddPropagationLoss("ns3::FixedRssLossModel", "Rss",DoubleValue(rss));
        wifiPhy.SetChannel(wifiChannel.Create());

        NqosWifiMacHelper wifiMac = NqosWifiMacHelper::Default();
        wifi.SetRemoteStationManager("ns3::ConstantRateWifiManager", "DataMode",
            StringValue(phyMode), "ControlMode", StringValue(phyMode));
        wifiMac.SetType("ns3::AdhocWifiMac");
        NetDeviceContainer ndRelayAp_RelayMt3 = wifi.Install(wifiPhy, wifiMac,cont);

        MobilityHelper mobility;
        Ptr<ListPositionAllocator> positionAlloc = CreateObject<ListPositionAllocator>();
        positionAlloc->Add(Vector(0.0, 0.0, 52.0));
        positionAlloc->Add(Vector(0.0, 0.0, dist ));
        mobility.SetPositionAllocator(positionAlloc);
        mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
        mobility.Install(cont);

        NetDeviceContainer ndRelay_Mt = p2p.Install(relayMt, wifiMt);

        // ---------------- Addressing & routing ----------------
        Ipv4AddressHelper ipv4;
        ipv4.SetBase("10.1.1.0", "255.255.255.0");
        Ipv4InterfaceContainer iAp = ipv4.Assign(ndAp_Relay);
        ipv4.SetBase("10.1.2.0", "255.255.255.0");
        Ipv4InterfaceContainer iRelayApMt = ipv4.Assign(ndRelayAp_RelayMt2);
        ipv4.SetBase("10.1.3.0", "255.255.255.0");
        Ipv4InterfaceContainer iRelayMtAp = ipv4.Assign(ndRelayAp_RelayMt3);
        ipv4.SetBase("10.1.4.0", "255.255.255.0");
        Ipv4InterfaceContainer iMt = ipv4.Assign(ndRelay_Mt);

        Ptr<Ipv4> ipv4Ap = wifiAp->GetObject<Ipv4>();
        Ptr<Ipv4> ipv4RelayAp = relayAp->GetObject<Ipv4>();
        Ptr<Ipv4> ipv4RelayMt = relayMt->GetObject<Ipv4>();
        Ptr<Ipv4> ipv4Mt = wifiMt->GetObject<Ipv4>();

        Ipv4StaticRoutingHelper ipv4RoutingHelper;
        Ptr<Ipv4StaticRouting> staticRoutingAp = ipv4RoutingHelper.GetStaticRouting(ipv4Ap);
        Ptr<Ipv4StaticRouting> staticRoutingRelayAp = ipv4RoutingHelper.GetStaticRouting(ipv4RelayAp);
        Ptr<Ipv4StaticRouting> staticRoutingRelayMt = ipv4RoutingHelper.GetStaticRouting(ipv4RelayMt);
        Ptr<Ipv4StaticRouting> staticRoutingMt = ipv4RoutingHelper.GetStaticRouting(ipv4Mt);

        staticRoutingAp->AddHostRouteTo(Ipv4Address("10.1.4.2"), Ipv4Address("10.1.1.2"), 1, 1);
        staticRoutingRelayAp->AddHostRouteTo(Ipv4Address("10.1.4.2"), Ipv4Address("10.1.2.2"), 2, 1);
        staticRoutingRelayMt->AddHostRouteTo(Ipv4Address("10.1.4.2"), Ipv4Address("10.1.4.2"), 3, 1);
        staticRoutingMt->AddHostRouteTo(Ipv4Address("10.1.1.1"), Ipv4Address("10.1.4.1"), 1, 1);
        staticRoutingRelayMt->AddHostRouteTo(Ipv4Address("10.1.1.1"), Ipv4Address("10.1.3.2"), 2, 1);
        staticRoutingRelayAp->AddHostRouteTo(Ipv4Address("10.1.1.1"), Ipv4Address("10.1.1.1"), 1, 1);

        // ---------------- Sockets & apps ----------------
        Ptr<Socket> srcSocket1 = Socket::CreateSocket(wifiAp, TypeId::LookupByName("ns3::TcpSocketFactory"));
        Ptr<Socket> srcSocket2 = Socket::CreateSocket(wifiAp, TypeId::LookupByName("ns3::TcpSocketFactory"));
        Ptr<Socket> srcSocket3 = Socket::CreateSocket(wifiAp, TypeId::LookupByName("ns3::TcpSocketFactory"));
        Ptr<Socket> srcSocket4 = Socket::CreateSocket(wifiAp, TypeId::LookupByName("ns3::TcpSocketFactory"));

        uint16_t dstport = 12345;
        Ipv4Address dstaddr("10.1.4.2");

        PacketSinkHelper sink("ns3::TcpSocketFactory",
            InetSocketAddress(Ipv4Address::GetAny(), dstport));
        ApplicationContainer apps = sink.Install(wifiMt);
        sink1 = DynamicCast<PacketSink>(apps.Get(0));
        apps.Start(Seconds(0.0));
        apps.Stop(Seconds(10.0));

        AsciiTraceHelper ascii;
        p2p.EnableAsciiAll(ascii.CreateFileStream("RoutingTestCase.tr"));
        p2p.EnablePcapAll("RoutingTestCase");

        Ptr<OutputStreamWrapper> stream1 = Create<OutputStreamWrapper>("Table3", std::ios::out);
        ipv4RoutingHelper.PrintRoutingTableAllAt(Seconds(2.0), stream1);

        ndRelay_Mt.Get(1)->TraceConnectWithoutContext("PhyRxEnd", MakeCallback(&RxEnd));
        ndRelay_Mt.Get(1)->TraceConnectWithoutContext("PhyTxEnd", MakeCallback(&TxEnd));

        Simulator::Schedule(Seconds(0.1), &StartFlow, srcSocket1, dstaddr,dstport);
        Simulator::Run();

        double throughput = ((Received.back() * 8)) / theTime.back();

        std::cout << "-------------------------" << std::endl;
        std::cout << "Distance : " << dist << std::endl;
        myfile2 << 52 - dist << "\t" << chHelperVPPM.GetChannelSNR("THE_CHANNEL") << std::endl;
        myfile  << 52 - dist << "\t" << devHelperVPPM.GetReceiverParameter("THE_RECEIVER","BER") << std::endl;
        myfile3 << 52 - dist << "\t" << throughput << std::endl;
        myfile4 << chHelperVPPM.GetChannelSNR("THE_CHANNEL") << "\t" << throughput << std::endl;
        std::cout << chHelperVPPM.GetChannelSNR("THE_CHANNEL") << "\t" << throughput << std::endl;
        myfile5 << devHelperVPPM.GetReceiverParameter("THE_RECEIVER","BER") << "\t" << std::endl;

        Received.clear();
        Simulator::Destroy();
    }

    Simulator::Destroy ();
    return 0;
}

std::vector<double>& GenerateSignal(int size,double dutyRatio){
    std::vector<double> *result = new std::vector<double>();
    result->reserve(size);
    double bias = 0;
    double Vmax = 4.5;
    double Vmin = 0.5;
    for(int i=0;i<size;i++){
        if(i<size*dutyRatio){
            result->push_back(Vmax+bias);
        } else {
            result->push_back(Vmin+bias);
        }
    }
    return *result;
}

void BindSock(Ptr<Socket> sock, Ptr<NetDevice> netdev) {
    sock->BindToNetDevice(netdev);
    return;
}

void StartFlow(Ptr<Socket> localSocket, Ipv4Address servAddress,uint16_t servPort) {
    currentTxBytes = 0;
    localSocket->Bind();
    localSocket->Connect(InetSocketAddress(servAddress, servPort));
    localSocket->SetSendCallback(MakeCallback(&WriteUntilBufferFull));
    WriteUntilBufferFull(localSocket, localSocket->GetTxAvailable());
}

void WriteUntilBufferFull(Ptr<Socket> localSocket, uint32_t txSpace) {
    while (currentTxBytes < totalTxBytes && localSocket->GetTxAvailable() > 0) {
        uint32_t left = totalTxBytes - currentTxBytes;
        uint32_t dataOffset = currentTxBytes % writeSize;
        uint32_t toWrite = writeSize - dataOffset;
        toWrite = std::min(toWrite, left);
        toWrite = std::min(toWrite, localSocket->GetTxAvailable());
        int amountSent = localSocket->Send(&data[dataOffset], toWrite, 0);
        if (amountSent < 0) {
            return;
        }
        currentTxBytes += amountSent;
    }
    localSocket->Close();
}
