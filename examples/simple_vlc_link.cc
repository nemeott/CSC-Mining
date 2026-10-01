/*
 * simple_vlc_link.cc
 *
 * A minimal, heavily-commented VLC point-to-point example built on the
 * Aldalbahias/VLC ns-3 module (vlcnew). Two nodes only: one LED transmitter,
 * one photodiode receiver, no WiFi uplink, no distance sweep — just a
 * single UDP flow over one VLC link, so you can see the module's API
 * clearly before building anything more complex (based on the structure
 * of the module's own VPPMtest.cc example, simplified).
 *
 * Place this file in ns-3's scratch/ directory and run with:
 *   ./waf --run scratch/simple_vlc_link
 *
 * Requires: the vlcnew module already installed into src/ and built
 * (see the module install steps discussed earlier).
 */

#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/applications-module.h"
#include "ns3/vlcnew-module.h"
#include "ns3/vlcnew.h"
#include "ns3/vlcChannelHelper.h"
#include "ns3/vlcDeviceHelper.h"
#include "ns3/ipv4-static-routing-helper.h"
#include "ns3/mobility-module.h"

using namespace ns3;
using namespace vlc;

NS_LOG_COMPONENT_DEFINE ("SimpleVlcLink");

int
main (int argc, char *argv[])
{
  // Let the user override the link distance from the command line, e.g.:
  //   ./waf --run "scratch/simple_vlc_link --distance=3.0"
  double distance = 2.0; // metres between LED and photodiode
  CommandLine cmd;
  cmd.AddValue ("distance", "Vertical distance (m) between transmitter and receiver", distance);
  cmd.Parse (argc, argv);

  LogComponentEnable ("SimpleVlcLink", LOG_LEVEL_INFO);

  // --- 1. Create the two nodes ---
  NodeContainer nodes;
  nodes.Create (2); // nodes.Get(0) = transmitter side, nodes.Get(1) = receiver side

  InternetStackHelper internet;
  internet.Install (nodes);

  // --- 2. Configure the VLC transmitter (an LED) ---
  vlc_DeviceHelper devHelper;
  devHelper.CreateTransmitter ("LED_TX");

  // SetTXSignal(name, size, dutyRatio, Vmin, Vmax, bias) -- shapes the
  // drive signal sent to the LED; values below mirror typical indoor
  // VLC test parameters from the module's own examples.
  devHelper.SetTXSignal ("LED_TX", 1000, 0.5, 0.2e-3, 4.5e-3, 0.5e-3);
  devHelper.SetTrasmitterParameter ("LED_TX", "Bias", 0.5e-3);
  devHelper.SetTrasmitterBoost ("LED_TX");
  devHelper.SetTrasmitterParameter ("LED_TX", "SemiAngle", 60);      // LED half-power semiangle (deg)
  devHelper.SetTrasmitterParameter ("LED_TX", "Azimuth", 0);
  devHelper.SetTrasmitterParameter ("LED_TX", "Elevation", 180.0);   // pointing straight down
  devHelper.SetTrasmitterPosition ("LED_TX", 0.0, 0.0, distance);    // mounted on the "ceiling"
  devHelper.SetTrasmitterParameter ("LED_TX", "Gain", 70);
  devHelper.SetTrasmitterParameter ("LED_TX", "DataRateInMBPS", 5);

  // --- 3. Configure the VLC receiver (a photodiode) ---
  devHelper.CreateReceiver ("PD_RX");
  devHelper.SetReceiverParameter ("PD_RX", "FilterGain", 1);
  devHelper.SetReceiverParameter ("PD_RX", "RefractiveIndex", 1.5);
  devHelper.SetReceiverParameter ("PD_RX", "FOVAngle", 60);          // receiver field of view (deg)
  devHelper.SetReceiverParameter ("PD_RX", "ConcentrationGain", 0);
  devHelper.SetReceiverParameter ("PD_RX", "PhotoDetectorArea", 1.0e-4); // m^2
  devHelper.SetReceiverParameter ("PD_RX", "RXGain", 0);
  devHelper.SetReceiverPosition ("PD_RX", 0.0, 0.0, 0.0);            // sitting on the "desk"
  devHelper.SetReceiverParameter ("PD_RX", "DutyCycle", 0.85);
  devHelper.SetReceiverParameter ("PD_RX", "Beta", 1);
  devHelper.SetReceiverParameter ("PD_RX", "SetModulationScheme", 2); // e.g. VPPM — check module docs for scheme IDs

  // --- 4. Create the VLC channel and attach both ends ---
  vlcChannelHelper chHelper;
  chHelper.CreateChannel ("VLC_CHANNEL");
  chHelper.SetPropagationLoss ("VLC_CHANNEL", "VLCPropagationLoss");
  chHelper.SetPropagationDelay ("VLC_CHANNEL", 2);
  chHelper.AttachTransmitter ("VLC_CHANNEL", "LED_TX", &devHelper);
  chHelper.AttachReceiver ("VLC_CHANNEL", "PD_RX", &devHelper);
  chHelper.SetChannelParameter ("VLC_CHANNEL", "TEMP", 295);              // ambient temp, Kelvin
  chHelper.SetChannelParameter ("VLC_CHANNEL", "BAND_FACTOR_NOISE_SIGNAL", 10.0);
  chHelper.SetChannelWavelength ("VLC_CHANNEL", 380, 780);                // visible spectrum, nm
  chHelper.SetChannelParameter ("VLC_CHANNEL", "ElectricNoiseBandWidth", 5 * 1e6);

  NetDeviceContainer devices = chHelper.Install ("VLC_CHANNEL", nodes.Get (0), nodes.Get (1));

  // --- 5. Give both nodes fixed positions (required by ns-3's mobility model) ---
  MobilityHelper mobility;
  Ptr<ListPositionAllocator> positionAlloc = CreateObject<ListPositionAllocator> ();
  positionAlloc->Add (Vector (0.0, 0.0, distance)); // transmitter
  positionAlloc->Add (Vector (0.0, 0.0, 0.0));      // receiver
  mobility.SetPositionAllocator (positionAlloc);
  mobility.SetMobilityModel ("ns3::ConstantPositionMobilityModel");
  mobility.Install (nodes);

  // --- 6. Assign IP addresses over the VLC net devices ---
  Ipv4AddressHelper ipv4;
  ipv4.SetBase ("10.1.1.0", "255.255.255.0");
  Ipv4InterfaceContainer interfaces = ipv4.Assign (devices);

  // --- 7. A simple UDP echo-style app: server on the receiver, client on the transmitter ---
  uint16_t port = 9000;
  UdpServerHelper server (port);
  ApplicationContainer serverApp = server.Install (nodes.Get (1));
  serverApp.Start (Seconds (0.5));
  serverApp.Stop (Seconds (10.0));

  UdpClientHelper client (interfaces.GetAddress (1), port);
  client.SetAttribute ("MaxPackets", UintegerValue (200));
  client.SetAttribute ("Interval", TimeValue (Seconds (0.02)));
  client.SetAttribute ("PacketSize", UintegerValue (1024));
  ApplicationContainer clientApp = client.Install (nodes.Get (0));
  clientApp.Start (Seconds (1.0));
  clientApp.Stop (Seconds (10.0));

  // --- 8. Report the channel SNR after the run ---
  Simulator::Stop (Seconds (11.0));
  Simulator::Run ();

  NS_LOG_INFO ("Distance: " << distance << " m");
  NS_LOG_INFO ("Channel SNR: " << chHelper.GetChannelSNR ("VLC_CHANNEL"));
  NS_LOG_INFO ("Receiver BER: " << devHelper.GetReceiverParameter ("PD_RX", "BER"));

  Simulator::Destroy ();
  return 0;
}
